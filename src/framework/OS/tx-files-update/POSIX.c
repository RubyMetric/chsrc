/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Name     : POSIX.c
 * File Authors  : @Mikachu2333
 * Contributors  : @ccmywish
 *               |
 * Created On    : <2026-11-12>
 * Last Modified : <2026-12-07>
 *
 * 事务性文件更新的 POSIX 后端（Linux、macOS、BSD 共用）。
 * 通过同目录 mkstemp + rename/link 实现原子替换，保留目标的属主、属组和权限位；
 * Linux 下额外尽力复制 ACL 等扩展属性（macOS / BSD 暂未支持）。
 * ------------------------------------------------------------*/

#ifndef XY_Build_For_Windows

#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef XY_Build_For_Linux
#include <sys/xattr.h>
#endif


/**
 * @brief 对目标文件的父目录做 fsync，尽量保证 rename/link/unlink 的目录项变更落盘
 *
 * 此时文件替换已经生效，目录 fsync 失败无法也不应推翻结果，因此忽略错误。
 *
 * @param[in] target_file 目标文件路径，用于定位父目录
 *
 * @note O_DIRECTORY 从 POSIX.1-2008 起才纳入标准，用 #ifdef 兼容更老的 Unix 系统。
 */
static void
txfu_fsync_parent_dir (const char *target_file)
{
  char *dir = xy_parent_dir (target_file);

  int flags = O_RDONLY;
#ifdef O_DIRECTORY
  flags |= O_DIRECTORY;
#endif
  int dirfd = open (dir, flags);
  if (dirfd >= 0)
    {
      (void) fsync (dirfd);
      (void) close (dirfd);
    }

  free (dir);
}


/**
 * @brief 尽力把已有目标的扩展属性（Linux 下包括 POSIX ACL）复制到临时文件
 *
 * 遇到文件系统不支持或权限不足等情况直接忽略，不阻止文件更新。
 * macOS / BSD 的 xattr 接口不同，目前为空实现。
 *
 * @param[in] from_file_path 已有目标文件路径
 * @param[in] to_fd          临时文件的文件描述符
 */
static void
txfu_copy_xattrs (const char *from_file_path, int to_fd)
{
#ifdef XY_Build_For_Linux
  ssize_t size = listxattr (from_file_path, NULL, 0);
  if (size <= 0) return;

  char *names = xy_malloc0 ((size_t) size);

  ssize_t got = listxattr (from_file_path, names, size);
  if (got < 0) { free (names); return; }

  for (char *name = names; name < names + got; name += strlen (name) + 1)
    {
      /* 默认 ACL 仅对目录生效，普通文件的 ACL 存在 system.posix_acl_access 里 */
      if (xy_streql (name, "system.posix_acl_default")) continue;

      ssize_t value_size = getxattr (from_file_path, name, NULL, 0);
      if (value_size <= 0) continue;

      void *value = xy_malloc0 ((size_t) value_size);

      if (getxattr (from_file_path, name, value, (size_t) value_size) == value_size)
        (void) fsetxattr (to_fd, name, value, (size_t) value_size, 0);
      free (value);
    }

  free (names);
#else
  (void) from_file_path;
  (void) to_fd;
#endif
}


/**
 * @brief 在目标同目录创建临时文件，写入字节并刷盘
 *
 * 更新已有文件时（target_file_stat 非 NULL）复制属主、属组、权限位和（Linux 下）扩展属性；
 * 新建文件时按 0666 & ~umask 设置权限。
 *
 * @param[in] target_file      目标文件路径，用于确定暂存目录
 * @param[in] target_file_path 已有目标路径（供读取扩展属性）；新建目标传 NULL
 * @param[in] target_file_stat 已有目标的 stat 信息；新建目标传 NULL
 * @param[in] content_bytes    待写入的字节内容；content_len 为 0 时可为 NULL
 * @param[in] content_len      字节数（不含末尾可能多补的 '\0'）
 * @return 临时文件路径（调用方负责 free）；失败时清理临时文件、返回 NULL 并保留 errno
 *
 * @note 已有目标传入的 target_file_path 与 target_file 相同，新建目标传 NULL；
 *       目前暂保留两个参数，后续可直接根据 target_file_stat 是否为 NULL 判断，合并为一个。
 */
static char *
txfu_create_pending_file (const char *target_file, const char *target_file_path,
                          const struct stat *target_file_stat, const char *content_bytes, size_t content_len)
{
  char *dir = xy_parent_dir (target_file);

  /* 用固定短名，避免拼接原文件名后超过 NAME_MAX */
  char *path = xy_path_join (dir, ".chsrc-XXXXXX");
  free (dir);

  int fd = mkstemp (path);
  if (fd < 0) { free (path); return NULL; }

  bool ok = true;
  if (target_file_stat)
    {
      struct stat created;
      ok = 0 == fstat (fd, &created);
      if (ok && (created.st_uid != target_file_stat->st_uid || created.st_gid != target_file_stat->st_gid))
        ok = 0 == fchown (fd, target_file_stat->st_uid, target_file_stat->st_gid);
      if (ok) ok = 0 == fchmod (fd, target_file_stat->st_mode & 07777);
      if (ok && target_file_path) txfu_copy_xattrs (target_file_path, fd);
    }
  else
    {
      /* mkstemp 默认创建 0600 文件，但像 /etc/environment 这类配置需要按常规 umask 让其他用户可读；
       * 本程序是单线程的，读取再恢复 umask 不会有竞态。 */
      mode_t mask = umask (0);
      umask (mask);
      ok = 0 == fchmod (fd, 0666 & ~mask);
    }

  FILE *fp = ok ? fdopen (fd, "wb") : NULL;
  if (!fp)
    {
      int err = errno;
      close (fd);
      unlink (path);
      free (path);
      errno = err;
      return NULL;
    }

  errno = 0;
  ok = 0 == content_len || content_len == fwrite (content_bytes, 1, content_len, fp);
  /* fwrite 写入不足时不一定设置 errno，兜底为 EIO */
  if (!ok && 0 == errno) errno = EIO;
  if (ok) ok = 0 == fflush (fp);
  if (ok) ok = 0 == fsync (fd);
  int err = errno;
  if (0 != fclose (fp)) { ok = false; err = errno; }
  if (!ok)
    {
      unlink (path);
      free (path);
      errno = err;
      return NULL;
    }
  return path;
}


/**
 * @brief 暂存单个文件的更新
 *
 * - 已有文件：解析符号链接得到最终目标，检查写权限并核对旧快照（不一致时置 errno = EAGAIN），
 *   记录 (st_dev, st_ino) 用于硬链接检测，再在同目录写好新内容临时文件和回滚备份
 * - 新建文件：确认路径未被占用（包括悬空符号链接），按需创建父目录，在同目录写好新内容临时文件
 *
 * @param[in]  op    单文件更新计划
 * @param[out] stage 已清零的暂存项；无论成败，调用方最后都须调用 txfu_discard() 清理
 * @return 成功返回 true；失败返回 false 并设置 errno
 */
static bool
txfu_stage (const FileUpdate_Plan_t *op, StagedFileUpdate_t *stage)
{
  char *norm = xy_normalize_path (op->norm_path);

  bool ok = false;
  struct stat st;
  const struct stat *target_file_stat = NULL;

  if (op->existed)
    {
      stage->target_file = realpath (norm, NULL);
      if (!stage->target_file) goto done;
      if (0 != stat (stage->target_file, &st)) goto done;
      if (!S_ISREG (st.st_mode)) { errno = EINVAL; goto done; }
      /* access() 按真实 UID 检查，在 root 或 ACL 场景下可能偏乐观，这里只作尽早失败的预检 */
      if (0 != access (stage->target_file, W_OK)) goto done;

      if (!txfu_verify_content_snapshot (stage->target_file, op)) goto done;

      target_file_stat = &st;
      stage->has_id = true;
      stage->id.dev = st.st_dev;
      stage->id.ino = st.st_ino;
    }
  else
    {
      /* 用 lstat 确认路径确实不存在：悬空符号链接或刚被别人创建的文件都算已占用 */
      if (0 == lstat (norm, &st)) { errno = EEXIST; goto done; }
      if (ENOENT != errno) goto done;

      const char *name = strrchr (norm, '/');
      const char *base = name ? name + 1 : norm;
      if ('\0' == *base || xy_streql (base, ".") || xy_streql (base, ".."))
        {
          errno = EINVAL;
          goto done;
        }

      /* 先校验文件名，再创建父目录，避免非法路径留下空目录。 */
      char *dir = xy_parent_dir (norm);
      if (!chsrc_ensure_dir (dir, false))
        {
          int err = errno;
          free (dir);
          errno = err;
          goto done;
        }

      char *resolved = realpath (dir, NULL);
      free (dir);
      if (!resolved) goto done;

      stage->target_file = xy_path_join (resolved, base);
      free (resolved);
    }

  stage->tmp_file_to_replace_target_later = txfu_create_pending_file (
    stage->target_file, op->existed ? stage->target_file : NULL, target_file_stat,
    op->new_content, op->new_len);
  if (!stage->tmp_file_to_replace_target_later) goto done;

  if (op->existed)
    {
      stage->target_backup_file = txfu_create_pending_file (
        stage->target_file, stage->target_file, target_file_stat, op->old_content, op->old_len);
      if (!stage->target_backup_file) goto done;
    }
  ok = true;

done:
  free (norm);
  return ok;
}


/**
 * @brief 提交单个暂存项
 *
 * 已有文件用 rename() 原子替换；新建文件用 link() + unlink()，避免覆盖暂存后被其他程序抢先创建的同名文件。
 *
 * @param[in,out] stage 暂存完成的更新项；成功后清空已消耗的临时路径指针
 * @param[in]     op    更新计划，通过 existed 区分替换还是新建
 * @return 成功返回 true；失败返回 false 并保留 errno
 */
static bool
txfu_commit (StagedFileUpdate_t *stage, const FileUpdate_Plan_t *op)
{
  if (op->existed)
    {
      if (0 != rename (stage->tmp_file_to_replace_target_later, stage->target_file)) return false;
    }
  else
    {
      /* 新建文件不用 rename，因为 rename 会静默覆盖并发创建的同名文件；
       * 用 link 可以在目标已存在时报错（与 Windows 后端语义一致）。 */
      if (0 != link (stage->tmp_file_to_replace_target_later, stage->target_file))
        {
          int err = errno;
          /* link 失败直接报错，绝不退回 rename */
          errno = err;
          return false;
        }
      else if (0 != unlink (stage->tmp_file_to_replace_target_later))
        {
          /* link 已成功，目标文件已经到位；删临时名失败也算提交成功，留给 txfu_discard 再试 */
          txfu_fsync_parent_dir (stage->target_file);
          return true;
        }
    }

  /* 临时文件已经变成目标（或已删除），清空指针以免 txfu_discard 重复删除 */
  free (stage->tmp_file_to_replace_target_later);
  stage->tmp_file_to_replace_target_later = NULL;
  txfu_fsync_parent_dir (stage->target_file);
  return true;
}


/**
 * @brief 回滚已提交的更新项
 *
 * 已有文件用回滚备份 rename() 换回去，新建文件直接 unlink() 删除。
 *
 * @param[in,out] stage 已提交的暂存项；成功后清空已消耗的回滚备份路径指针
 * @param[in]     op    原更新计划
 * @return 成功返回 true；失败返回 false 并保留 errno（备份路径不清空，供上层提示手动恢复）
 */
static bool
txfu_rollback (StagedFileUpdate_t *stage, const FileUpdate_Plan_t *op)
{
  if (op->existed)
    {
      if (0 != rename (stage->target_backup_file, stage->target_file)) return false;
      free (stage->target_backup_file);
      stage->target_backup_file = NULL;
    }
  else if (0 != unlink (stage->target_file)) return false;

  txfu_fsync_parent_dir (stage->target_file);
  return true;
}


/**
 * @brief 返回回滚失败时展示给用户的恢复路径
 *
 * @param[in] stage 回滚失败的暂存项；有回滚备份时优先返回备份路径，否则返回目标路径
 * @return 路径副本，调用方负责 free
 */
static char *
txfu_recovery_path (const StagedFileUpdate_t *stage)
{
  return xy_strdup (stage->target_backup_file ? stage->target_backup_file : stage->target_file);
}


/**
 * @brief 删除尚未消耗的临时文件并释放暂存项中的路径
 *
 * @param[in,out] stage 待清理的暂存项（允许部分暂存或全零状态）；若标记了 need_to_keep_backup_file 则保留回滚备份
 */
static void
txfu_discard (StagedFileUpdate_t *stage)
{
  if (stage->tmp_file_to_replace_target_later) unlink (stage->tmp_file_to_replace_target_later);
  if (stage->target_backup_file && !stage->need_to_keep_backup_file) unlink (stage->target_backup_file);
  free (stage->target_file);
  free (stage->tmp_file_to_replace_target_later);
  free (stage->target_backup_file);
}


/**
 * @brief 判断两个暂存项的目标关系
 *
 * 解析后路径一致返回 FileUpdate_SamePath；路径不同但 (st_dev, st_ino) 相同说明是硬链接，返回 FileUpdate_SameFile。
 *
 * @param[in] a 第一个暂存项
 * @param[in] b 第二个暂存项
 * @return 同路径、同文件硬链接或不同文件
 */
static FileUpdateIdentity_t
txfu_identity (const StagedFileUpdate_t *a, const StagedFileUpdate_t *b)
{
  if (a->target_file && b->target_file && xy_streql (a->target_file, b->target_file))
    return FileUpdate_SamePath;

  if (a->has_id && b->has_id && a->id.dev == b->id.dev && a->id.ino == b->id.ino)
    return FileUpdate_SameFile;

  return FileUpdate_Different;
}

#endif /* !XY_Build_For_Windows */
