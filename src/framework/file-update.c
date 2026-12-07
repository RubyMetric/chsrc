/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Name     : file-update.c
 * File Authors  : @Mikachu2333
 * Contributors  : @ccmywish
 *               |
 * Created On    : <2026-10-28>
 * Last Modified : <2026-12-01>
 *
 * 文件更新统一入口；按平台包含 POSIX 或 Win32 后端。
 * 本层只处理字节，不解释配置语法、镜像地址或管理区块。
 * ------------------------------------------------------------*/

#include <errno.h>

#ifndef XY_Build_On_Windows
#include <sys/types.h>
#endif

typedef enum TxFilesUpdate_Result_t
{
  TxFilesUpdate_OK,
  TxFilesUpdate_Unchanged,
  TxFilesUpdate_Failed
}
TxFilesUpdate_Result_t;

/**
 * 两个暂存项的关系：路径相同可直接合并，inode 相同只能用于冲突检测。
 */
typedef enum FileUpdateIdentity_t
{
  FileUpdate_Different,
  FileUpdate_SamePath,
  FileUpdate_SameFile
}
FileUpdateIdentity_t;

/**
 * 路径与缓冲区均由调用方持有，提交完成前不得修改或释放。
 * norm_path 是平台相关路径；长度不包含用于方便文本处理的尾部 NUL。
 * 已有文件的新内容为空时截断文件；不存在且新内容为空时不创建文件。
 * 不提供删除文件操作，也不负责判断某条配置是否由 chsrc 管理。
 */
typedef struct FileUpdate_Plan_t
{
  const char *display_path;
  char       *norm_path;
  bool        existed;
  char       *old_content;
  size_t      old_len;
  char       *new_content;
  size_t      new_len;
}
FileUpdate_Plan_t;

#ifdef CHSRC_TESTING
/**
 * 仅测试构建可用：把批次中下标等于该值的提交强制判为失败，用于验证回滚；
 * -1 表示不注入。测试在调用前设为目标下标，验证完成后立即恢复为 -1。
 */
static int FileUpdate_Test_Fail_Commit = -1;
#endif

#ifdef XY_Build_On_Windows
typedef struct FileID_Windows_t
{
  DWORD volume;
  DWORD index_high;
  DWORD index_low;
}
FileID_Windows_t;
#else
typedef struct FileID_POSIX_t
{
  dev_t dev;
  ino_t ino;
}
FileID_POSIX_t;
#endif

typedef struct StagedFileUpdate_t
{
#ifdef XY_Build_On_Windows
  wchar_t *target_file;
  wchar_t *tmp_file_to_replace_target_later;
  wchar_t *target_backup_file;
#else
  char *target_file;
  char *tmp_file_to_replace_target_later;
  char *target_backup_file;
#endif
  bool  is_committed;
  bool  need_to_keep_backup_file;
  bool  duplicate;
  /**
   * id 是文件系统用于识别文件的标识：POSIX 下为设备号和 inode，
   * Windows 下为卷序列号和文件索引，用于判断不同路径是否为同一文件的硬链接。
   * 新建文件在暂存时尚无目标文件 ID，has_id 保持为 false。
   */
  bool  has_id;
#ifdef XY_Build_On_Windows
  FileID_Windows_t id;
#else
  FileID_POSIX_t id;
#endif
}
StagedFileUpdate_t;

/**
 * 按长度和字节比较两段缓冲区，支持内嵌 NUL 的二进制内容。
 *
 * @param a     第一段缓冲区；a_len 为零时可为 NULL
 * @param a_len 第一段长度
 * @param b     第二段缓冲区；b_len 为零时可为 NULL
 * @param b_len 第二段长度
 * @return 内容完全一致返回 true；否则返回 false
 */
static bool
txfu_bytes_equal (const char *a, size_t a_len, const char *b, size_t b_len)
{
  return a_len == b_len && (0 == a_len || 0 == memcmp (a, b, a_len));
}

/**
 * 按长度和字节比较新旧内容，支持内嵌 NUL 的二进制文件。
 *
 * @param op 已通过参数校验的更新计划
 * @return 内容不同返回 true；完全一致返回 false
 */
static bool
txfu_is_content_changed (const FileUpdate_Plan_t *op)
{
  return !txfu_bytes_equal (op->old_content, op->old_len, op->new_content, op->new_len);
}

/**
 * 复核磁盘当前字节与更新计划中的旧快照是否一致。
 * 读取失败时保留 errno；内容已被外部修改时设置 errno = EAGAIN。
 *
 * @param target_path 已解析链接的目标路径（UTF-8）
 * @param op          已有目标的更新计划
 * @return 与旧快照一致返回 true；否则返回 false 并设置 errno
 */
static bool
txfu_verify_snapshot (const char *target_path, const FileUpdate_Plan_t *op)
{
  char *current = NULL;
  size_t len = 0;
  if (!xy_file_read_bytes (target_path, &current, &len))
    return false;
  bool same = txfu_bytes_equal (current, len, op->old_content, op->old_len);
  free (current);
  if (!same)
    {
      errno = EAGAIN;
      return false;
    }
  return true;
}

#ifdef XY_Build_On_Windows
#include "OS/transactional-files-update/Windows.c"
#else
#include "OS/transactional-files-update/POSIX.c"
#endif

/**
 * 暂存完成后若进程被 exit() 终止（例如备份命令失败会直接退出），临时文件
 * 不应留在用户目录里；这里记录当前批次，退出时复用各后端的 discard 清理。
 * 单线程模型：同一时刻只有一个批次处于暂存状态。
 */
static StagedFileUpdate_t *FileUpdate_Active_Stages = NULL;
static size_t FileUpdate_Active_Count = 0;
static bool FileUpdate_Exit_Hook_Installed = false;

/**
 * 通过 atexit 清理当前批次尚未释放的暂存文件；同一进程同时只运行一个批次。
 */
static void
txfu_cleanup_active_stages (void)
{
  for (size_t i = 0; i < FileUpdate_Active_Count; i++)
    {
      txfu_discard (&FileUpdate_Active_Stages[i]);
    }

  FileUpdate_Active_Stages = NULL;
  FileUpdate_Active_Count = 0;
}

/**
 * 全部内容由调用方预先生成。本层比较字节并复核旧快照，再暂存、备份、替换。
 * 无变化时不写入、不备份；Dry Run 只显示将要修改的文件。
 * 每个文件原子替换，后续失败回滚已替换文件；不保证崩溃时的多文件原子性。
 * 目标若为硬链接，只会重建其中一条目录项，其余链接仍指向旧内容。
 * 平台后端保留符号链接；权限及 ACL 的保留程度取决于平台。
 * 复核快照不能消除外部写入竞态；chsrc_backup 失败沿用其退出进程的行为。
 *
 * @param ops 更新计划数组；count 为零时可为 NULL
 * @param count 计划项数
 * @param out_err 可为 NULL；失败时接收调用方负责 free 的错误说明，其余情况置 NULL
 * @return 无变化返回 TxFilesUpdate_Unchanged；成功或 Dry Run 返回 TxFilesUpdate_OK；
 *         参数、暂存或提交失败返回 TxFilesUpdate_Failed
 */
static TxFilesUpdate_Result_t
chsrc_update_files_transactionally (const FileUpdate_Plan_t *ops, size_t count, char **out_err)
{
  if (out_err) *out_err = NULL;
  if (count > 0 && !ops)
    {
      if (out_err) *out_err = xy_strdup (ENGLISH ? "Missing file update plan" : "缺少文件更新计划");
      return TxFilesUpdate_Failed;
    }

  bool any_changed = false;
  for (size_t i = 0; i < count; i++)
    {
      if (!ops[i].display_path || !ops[i].norm_path || !*ops[i].norm_path
          || (ops[i].old_len > 0 && !ops[i].old_content)
          || (ops[i].new_len > 0 && !ops[i].new_content)
          || (!ops[i].existed && ops[i].old_len > 0))
        {
          if (out_err) *out_err = xy_strdup (ENGLISH ? "Invalid file update plan" : "无效的文件更新计划");
          return TxFilesUpdate_Failed;
        }
      if (txfu_is_content_changed (&ops[i])) any_changed = true;
    }
  if (!any_changed) return TxFilesUpdate_Unchanged;

  if (chsrc_in_dry_run_mode ())
    {
      for (size_t i = 0; i < count; i++)
        {
          if (txfu_is_content_changed (&ops[i]))
            log_for_file_write (ops[i].display_path,
                                ops[i].existed ? FileWriteOp_Overwrite : FileWriteOp_Createwrite);
        }
      return TxFilesUpdate_OK;
    }

  StagedFileUpdate_t *stages = xy_malloc0 (count * sizeof (StagedFileUpdate_t));
  if (!FileUpdate_Exit_Hook_Installed)
    {
      /**
       * 批次结束时指针会复位，正常退出时钩子不会访问已释放的内存。
       */
      atexit (txfu_cleanup_active_stages);
      FileUpdate_Exit_Hook_Installed = true;
    }
  FileUpdate_Active_Stages = stages;
  FileUpdate_Active_Count = count;

  size_t failed = 0;
  bool ok = true;
  bool rollback_ok = true;
  bool duplicate_conflict = false;
  int err = 0;
  for (size_t i = 0; i < count; i++)
    {
      if (!txfu_is_content_changed (&ops[i])) continue;
      if (!txfu_stage (&ops[i], &stages[i]))
        { failed = i; err = errno; ok = false; break; }
      /**
       * Shell 启动文件可能互为符号链接：相同更新合并，冲突更新拒绝。
       * 硬链接解析出的路径不同但 inode 相同，必须分别提交，否则会漏写。
       */
      for (size_t j = 0; j < i; j++)
        {
          FileUpdateIdentity_t identity = txfu_identity (&stages[j], &stages[i]);
          if (FileUpdate_Different == identity) continue;

          if (!txfu_bytes_equal (ops[j].new_content, ops[j].new_len, ops[i].new_content, ops[i].new_len))
            {
              failed = i;
              err = EINVAL;
              duplicate_conflict = true;
              ok = false;
            }
          else if (FileUpdate_SamePath == identity)
            stages[i].duplicate = true;
          break;
        }
      if (!ok) break;
    }

  /**
   * 先完成全部暂存与备份，再开始写入第一个目标文件。
   */
  if (ok)
    {
      for (size_t i = 0; i < count; i++)
        {
          if (txfu_is_content_changed (&ops[i]) && !stages[i].duplicate && ops[i].existed)
            chsrc_backup (ops[i].display_path);
        }
    }

  for (size_t i = 0; ok && i < count; i++)
    {
      if (!txfu_is_content_changed (&ops[i]) || stages[i].duplicate) continue;
      int retcode;
#ifdef CHSRC_TESTING
      if ((int) i == FileUpdate_Test_Fail_Commit) { errno = EIO; retcode = -1; }
      else
#endif
        retcode = txfu_commit (&stages[i], &ops[i]) ? 0 : -1;
      if (0 != retcode) { failed = i; err = errno; ok = false; break; }
      stages[i].is_committed = true;
    }

  if (!ok)
    {
      for (size_t n = count; n > 0; n--)
        {
          size_t i = n - 1;
          if (!stages[i].is_committed) continue;
          if (!txfu_rollback (&stages[i], &ops[i]))
            {
              rollback_ok = false;
              stages[i].need_to_keep_backup_file = true;
              char *recovery_path = txfu_recovery_path (&stages[i]);
              char *recover = xy_2strcat (
                ENGLISH ? "Rollback failed; recover using backup: " : "回滚失败，请使用备份恢复: ",
                recovery_path);
              chsrc_error2 (recover);
              free (recover);
              free (recovery_path);
            }
        }
      if (out_err)
        {
          char reason_buf[128];
          const char *reason;
          if (duplicate_conflict)
            reason = ENGLISH ? "another path in the plan updates the same file with different content"
                             : "计划中另有路径更新同一文件且内容不同";
          else if (EAGAIN == err)
            reason = ENGLISH ? "file changed on disk before it could be updated"
                             : "文件在写入前已被其他程序修改";
          else
            {
              snprintf (reason_buf, sizeof reason_buf, "%s", strerror (err));
              reason = reason_buf;
            }

          *out_err = xy_strcat (6,
            ENGLISH ? "Unable to update file: " : "无法更新文件: ", ops[failed].norm_path,
            " (", reason, ")",
            rollback_ok ? (ENGLISH ? "; configuration changes rolled back" : "；配置修改已回滚")
                        : (ENGLISH ? "; rollback incomplete, see recovery paths above" : "；回滚未完成，请使用上述恢复路径"));
        }
    }
  else
    {
      for (size_t i = 0; i < count; i++)
        {
          if (txfu_is_content_changed (&ops[i]) && !stages[i].duplicate)
            log_for_file_write (ops[i].display_path,
                                ops[i].existed ? FileWriteOp_Overwrite : FileWriteOp_Createwrite);
        }
    }

  FileUpdate_Active_Stages = NULL;
  FileUpdate_Active_Count = 0;
  for (size_t i = 0; i < count; i++)
    {
      txfu_discard (&stages[i]);
    }
  free (stages);
  return ok ? TxFilesUpdate_OK : TxFilesUpdate_Failed;
}
