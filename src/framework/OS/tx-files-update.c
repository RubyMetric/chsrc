/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Name     : tx-files-update.c
 * File Authors  : @Mikachu2333
 * Contributors  : @ccmywish
 *               |
 * Created On    : <2026-10-28>
 * Last Modified : <2026-12-07>
 *
 * 事务性文件批量更新的统一入口，按平台引入 POSIX 或 Windows 后端。
 * 本层只负责把字节安全写盘，不关心具体的配置文件格式。
 * ------------------------------------------------------------*/

#include <errno.h>

#ifndef XY_Build_For_Windows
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
 * @brief 两个暂存项的目标关系
 *
 * - FileUpdate_SamePath：解析后是同一路径，新内容相同时只需提交一次
 * - FileUpdate_SameFile：路径不同但指向同一底层文件（硬链接），内容冲突则拒绝，相同仍需分别提交
 */
typedef enum FileUpdateIdentity_t
{
  FileUpdate_Different,
  FileUpdate_SamePath,
  FileUpdate_SameFile
}
FileUpdateIdentity_t;

/**
 * @brief 单个文件的更新计划
 *
 * 路径和内容缓冲区均由调用方持有，事务更新返回前不得修改或释放。
 * old_len / new_len 只算有效字节数（不含末尾可能多补的 '\0'）。
 * 已有非空文件的新内容为空时会将其清空；原本不存在且新内容为空则视为无变化，不创建文件。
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
/* 仅测试用：把提交阶段下标等于该值的那一项强制判为失败，用来测回滚逻辑；-1 表示关闭 */
static int FileUpdate_Test_Fail_Commit = -1;
#endif

#ifdef XY_Build_For_Windows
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
#ifdef XY_Build_For_Windows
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
  /* 文件系统唯一标识（POSIX 为 dev+ino，Windows 为卷序列号+文件索引），用来识别硬链接；
   * 新建文件在暂存时还不存在，has_id 为 false */
  bool  has_id;
#ifdef XY_Build_For_Windows
  FileID_Windows_t id;
#else
  FileID_POSIX_t id;
#endif
}
StagedFileUpdate_t;

/**
 * @brief 逐字节比较两段内容（允许包含 '\0'）
 *
 * @param[in] a     第一段缓冲区；a_len 为 0 时可为 NULL
 * @param[in] a_len 第一段长度
 * @param[in] b     第二段缓冲区；b_len 为 0 时可为 NULL
 * @param[in] b_len 第二段长度
 * @return 内容完全一致返回 true，否则返回 false
 */
static bool
txfu_bytes_equal (const char *a, size_t a_len, const char *b, size_t b_len)
{
  return a_len == b_len && (0 == a_len || 0 == memcmp (a, b, a_len));
}

/**
 * @brief 判断更新计划中的新旧字节内容是否有变化
 *
 * @param[in] op 已通过参数校验的更新计划
 * @return 内容有变化返回 true，完全一致返回 false
 */
static bool
txfu_is_content_changed (const FileUpdate_Plan_t *op)
{
  return !txfu_bytes_equal (op->old_content, op->old_len, op->new_content, op->new_len);
}

/**
 * @brief 核对磁盘上的目标文件与更新计划中的旧快照是否仍一致
 *
 * @param[in] target_path 已解析链接的目标路径（UTF-8）
 * @param[in] op          已有目标的更新计划
 * @return 与旧快照一致返回 true；若文件已被外部修改则设置 errno = EAGAIN 并返回 false，
 *         读取失败则保留原 errno 并返回 false
 */
static bool
txfu_verify_content_snapshot (const char *target_path, const FileUpdate_Plan_t *op)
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

#ifdef XY_Build_For_Windows
#include "tx-files-update/Windows.c"
#else
#include "tx-files-update/POSIX.c"
#endif

/* 记录当前正在处理的批次（单线程模型，同一时刻只会有一批）。
 * 如果中途触发了 exit()（比如 chsrc_backup() 失败直接退出进程），
 * 通过 atexit 钩子把已经生成的临时文件清掉，避免残留在用户目录里。 */
static StagedFileUpdate_t *FileUpdate_Active_Stages = NULL;
static size_t FileUpdate_Active_Count = 0;
static bool FileUpdate_Exit_Hook_Installed = false;

/**
 * @brief atexit 回调：清理提前退出时残留的临时文件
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
 * @brief 事务性批量更新一组文件
 *
 * 流程：先跳过新旧内容一致的项；若为 Dry Run 则只打印待写路径；
 * 否则逐项暂存（核对旧快照、检查同路径/硬链接冲突、写同目录临时文件和回滚备份），
 * 全部暂存后再调用 chsrc_backup() 做持久备份，最后按顺序替换目标文件。
 * 若某一项提交失败，会逆序回滚前面已提交的文件。
 *
 * @note
 * - 仅保证单文件原子替换和失败回滚，进程崩溃或断电时无法保证多文件一致
 * - 符号链接会改写其最终目标以保留链接本身；硬链接替换后会断开与其余链接的关联
 * - chsrc_backup() 失败时会直接退出进程（退出钩子会尽力清理临时文件）
 *
 * @param[in]  ops     更新计划数组；count 为 0 时可为 NULL
 * @param[in]  count   计划项数
 * @param[out] out_err 可为 NULL；失败时写入错误说明（调用方负责 free），其余情况置 NULL
 * @return 全部无变化（或空批次）返回 TxFilesUpdate_Unchanged；
 *         提交成功或 Dry Run 返回 TxFilesUpdate_OK；失败返回 TxFilesUpdate_Failed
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
      /* 批次结束时会把全局指针清空，所以正常退出时钩子什么也不会做 */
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
      /* 不同路径可能通过符号链接指向同一个文件：新内容一样就合并提交，不一样则整批拒绝。
       * 硬链接解析出来的路径不同但底层是同一个文件：内容冲突同样拒绝，内容一致则要分别提交，
       * 因为原子替换只更新当前目录项，合并会漏改另一个路径。 */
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
              break;
            }
          else if (FileUpdate_SamePath == identity)
            {
              stages[i].duplicate = true;
              break;
            }
          /* 内容一致的硬链接仍需继续检查，后面可能还有相同路径。 */
        }
      if (!ok) break;
    }

  /* 全部暂存通过后再统一备份，全部备份完才开始真正替换目标文件 */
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
              const char *instruction = ops[i].existed
                ? (ENGLISH ? "Rollback failed; recover using backup: " : "回滚失败，请使用备份恢复: ")
                : (ENGLISH ? "Rollback failed; remove the newly created file manually: "
                           : "回滚失败，请手动删除新建文件: ");
              char *recover = xy_2strcat (instruction, recovery_path);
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
