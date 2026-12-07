/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Name     : POSIX.c
 * File Authors  : @Mikachu2333
 * Contributors  : @ccmywish
 *               |
 * Created On    : <2026-11-12>
 * Last Modified : <2026-12-01>
 *
 * POSIX 后端：Linux、macOS、BSD 共用 mkstemp/rename/link 暂存与提交流程。
 * 三者均保留目标属主和权限位；Linux 上额外尽力复制 ACL 等扩展属性。
 * macOS、BSD 的 ACL、扩展属性和文件标志尚未复制。
 * rename 后刷新父目录，尽可能保证替换在崩溃后仍然可见。
 * ------------------------------------------------------------*/

#ifndef XY_Build_On_Windows

#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef XY_Build_For_Linux
#include <sys/xattr.h>
#endif


/**
 * 刷新目录项，尽力使 rename/unlink 的结果持久化。
 * 目录 fsync 失败不改变已完成的替换，因此不返回错误。
 *
 * @param target_file 目标文件路径，用于定位父目录
 *
 * @warning
 *
 *   1. `O_DIRECTORY` 非 POSIX 标准，需要单独用预处理指令检测。
 *
 *   2. fsync 失败后持久性是不确定的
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
 * 尽力把 from_file_path 的扩展属性复制到 to_fd；ACL 在 Linux 上以 xattr 形式保存。
 * 复制失败（权限不足、文件系统不支持等）时忽略，不影响更新结果。
 * macOS 和 BSD 的扩展属性接口不同，此处不复制其 ACL 或扩展属性。
 *
 * @param from_file_path 已有目标文件路径
 * @param to_fd 临时文件的打开描述符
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
      /**
       * 默认 ACL 只对目录有意义，普通文件的 ACL 位于 system.posix_acl_access。
       */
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
 * 在目标文件同目录创建临时文件并写入指定字节。
 * target_file_stat 非空时复制目标的属主、权限与（Linux）扩展属性；否则按 umask 设置权限。
 *
 * @param target_file 目标文件路径，用于确定暂存目录
 * @param target_file_path 已有目标的路径，用于读取扩展属性；新建目标时为 NULL
 * @param target_file_stat 已有目标的文件状态；新建目标时为 NULL
 * @param content_bytes 待写入字节；content_len 为零时可为 NULL
 * @param content_len 字节数，不包含额外的字符串结束符
 * @return 临时文件路径（调用方负责 free）；失败返回 NULL 并保留 errno
 *
 * @note 目标是否存在由调用方判断；已有目标的 target_file_path 与 target_file 相同，
 *       新建目标只传 target_file。暂时保留两个路径参数，后续可依据 target_file_stat
 *       是否为空决定复制属性，从而合并重复路径参数。
 */
static char *
txfu_create_pending_file (const char *target_file, const char *target_file_path,
                          const struct stat *target_file_stat, const char *content_bytes, size_t content_len)
{
  char *dir = xy_parent_dir (target_file);

  /**
   * 临时文件名只取固定短名，避免受目标 basename 的 NAME_MAX 限制。
   */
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
      /**
       * 与普通配置文件的创建方式保持一致：/etc/environment 必须能被
       * 登录会话读取。本 CLI 为单线程，读取并恢复 umask 不会产生竞争。
       */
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
  /**
   * 短写时 fwrite 可能不设置 errno。
   */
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
 * 解析已有符号链接，替换其目标以保留链接本身；再把新内容与回滚内容
 * 写入同目录临时文件。旧快照已被外部修改时以 EAGAIN 拒绝整批更新。
 * 已有文件记录 (st_dev, st_ino)，供重复检测识别硬链接与其他别名。
 *
 * @param op 待暂存的单文件更新计划
 * @param stage 已清零的暂存项；无论成功或失败，调用方最后均须调用 txfu_discard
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
      /**
       * access() 按真实 UID 判断，root 或 ACL 场景可能偏乐观；这里只作为
       * 尽早失败的前置检查，最终权限由临时文件写入与替换决定。
       */
      if (0 != access (stage->target_file, W_OK)) goto done;

      if (!txfu_verify_content_snapshot (stage->target_file, op)) goto done;

      target_file_stat = &st;
      stage->has_id = true;
      stage->id.dev = st.st_dev;
      stage->id.ino = st.st_ino;
    }
  else
    {
      /**
       * 不替换悬空符号链接，也不替换计划生成后才出现的路径。
       */
      if (0 == lstat (norm, &st)) { errno = EEXIST; goto done; }
      if (ENOENT != errno) goto done;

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

      const char *name = strrchr (norm, '/');
      const char *base = name ? name + 1 : norm;
      if ('\0' == *base)
        {
          free (resolved);
          errno = EINVAL;
          goto done;
        }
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
 * 提交暂存内容；已有文件使用 rename，新文件使用 link 避免覆盖同名路径。
 *
 * @param stage 暂存完成的更新项，成功后清空已消耗的临时路径
 * @param op 更新计划，existed 决定替换或新建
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
      /**
       * 目标可能在计划生成后被其他程序创建。Win32 后端的 MoveFileExW 不带
       * REPLACE_EXISTING，会拒绝覆盖；这里用 link 取得同样的不覆盖语义。
       */
      if (0 != link (stage->tmp_file_to_replace_target_later, stage->target_file))
        {
          int err = errno;
          /**
           * 无法保证“不覆盖”时失败，不能退回会覆盖其他程序新文件的 rename。
           */
          errno = err;
          return false;
        }
      else if (0 != unlink (stage->tmp_file_to_replace_target_later))
        {
          /**
           * 目标已建立、提交已经生效；临时名留给 discard 再清理一次。
           */
          txfu_fsync_parent_dir (stage->target_file);
          return true;
        }
    }

  /**
   * 提交成功后清空指针，避免 discard 误删已不存在的临时路径。
   */
  free (stage->tmp_file_to_replace_target_later);
  stage->tmp_file_to_replace_target_later = NULL;
  txfu_fsync_parent_dir (stage->target_file);
  return true;
}


/**
 * 恢复已提交的文件；已有文件换回旧快照，新建文件直接删除。
 *
 * @param stage 已提交的暂存项，成功后清空已消耗的回滚备份路径
 * @param op 原更新计划
 * @return 成功返回 true；失败返回 false 并保留 errno，保留恢复路径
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
 * 返回供错误消息显示的恢复路径。
 *
 * @param stage 回滚失败的暂存项；有备份时优先使用备份路径
 * @return 调用方负责 free 的路径副本
 */
static char *
txfu_recovery_path (const StagedFileUpdate_t *stage)
{
  return xy_strdup (stage->target_backup_file ? stage->target_backup_file : stage->target_file);
}


/**
 * 尝试删除未消耗的临时文件并释放路径；回滚失败的备份按标志保留。
 *
 * @param stage 待清理的暂存项，可为部分暂存或全零状态，清理后不再使用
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
 * 判断两个暂存项是否指向同一文件。
 * 路径相同表示同一条目录项；路径不同但 inode 相同表示硬链接。
 * 硬链接必须分别提交，因此调用方只在冲突检测和同路径合并时使用本函数。
 *
 * @param a 第一个暂存项
 * @param b 第二个暂存项
 * @return 相同路径、同一文件的不同硬链接或不同文件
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

#endif /* !XY_Build_On_Windows */
