/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Name     : Windows.c
 * File Authors  : @Mikachu2333
 * Contributors  : @ccmywish
 *               |
 * Created On    : <2026-11-12>
 * Last Modified : <2026-12-01>
 *
 * Win32 后端：使用 ReplaceFileW/MoveFileExW 暂存并原子替换目标文件。
 * 已有文件通过 ReplaceFileW 保留目标 ACL；新建文件继承父目录 ACL。
 * 路径使用普通 Win32 表示，长度超限按文件系统错误返回。
 * ------------------------------------------------------------*/

#ifdef XY_Build_On_Windows

/**
 * 将 Windows 文件系统错误映射为统一入口使用的 errno。
 *
 * @param error 紧接失败的系统调用取得的 GetLastError() 值
 */
static void
txfu_seterrno (DWORD error)
{
  switch (error)
    {
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
    case ERROR_INVALID_DRIVE:        errno = ENOENT; break;
    case ERROR_ACCESS_DENIED:
    case ERROR_PRIVILEGE_NOT_HELD:
    case ERROR_CANT_ACCESS_FILE:     errno = EACCES; break;
    case ERROR_ALREADY_EXISTS:
    case ERROR_FILE_EXISTS:          errno = EEXIST; break;
    case ERROR_SHARING_VIOLATION:
    case ERROR_LOCK_VIOLATION:       errno = EBUSY;  break;
    case ERROR_DISK_FULL:
    case ERROR_HANDLE_DISK_FULL:     errno = ENOSPC; break;
    case ERROR_WRITE_PROTECT:        errno = EROFS;  break;
    case ERROR_NOT_SAME_DEVICE:      errno = EXDEV;  break;
    case ERROR_INVALID_NAME:
    case ERROR_INVALID_PARAMETER:    errno = EINVAL; break;
    case ERROR_DIRECTORY:            errno = ENOTDIR; break;
    case ERROR_OUTOFMEMORY:
    case ERROR_NOT_ENOUGH_MEMORY:    errno = ENOMEM; break;
    case ERROR_TOO_MANY_OPEN_FILES:  errno = EMFILE; break;
    case ERROR_FILENAME_EXCED_RANGE:
    case ERROR_BUFFER_OVERFLOW:      errno = ENAMETOOLONG; break;
    default:                         errno = EIO;    break;
    }
}


/**
 * 解析链接后的最终路径，并输出文件信息。
 * 将 API 返回的设备前缀还原为普通盘符或 UNC 路径。
 *
 * @param path 目标路径
 * @param out_info 可为 NULL；非空时写入文件信息
 * @return 调用方负责 free 的宽字符路径；失败返回 NULL 并设置 errno
 */
static wchar_t *
txfu_final_path (const wchar_t *path, BY_HANDLE_FILE_INFORMATION *out_info)
{
  HANDLE handle = CreateFileW (path, 0,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
  if (INVALID_HANDLE_VALUE == handle)
    {
      txfu_seterrno (GetLastError ());
      return NULL;
    }

  BY_HANDLE_FILE_INFORMATION info;
  if (!GetFileInformationByHandle (handle, &info))
    {
      DWORD error = GetLastError ();
      CloseHandle (handle);
      txfu_seterrno (error);
      return NULL;
    }
  if (out_info) *out_info = info;

  /**
   * 512 个宽字符作为初始容量；不足时按 API 返回的实际需求扩容。
   */
  DWORD cap = 512;
  wchar_t *buf = NULL;
  for (;;)
    {
      buf = xy_malloc0 ((size_t) cap * sizeof (wchar_t));
      DWORD len = GetFinalPathNameByHandleW (handle, buf, cap, VOLUME_NAME_DOS);
      if (0 == len)
        {
          DWORD error = GetLastError ();
          free (buf);
          CloseHandle (handle);
          txfu_seterrno (error);
          return NULL;
        }
      if (len < cap) break;
      free (buf);
      buf = NULL;
      cap = len + 1;
    }
  CloseHandle (handle);
  if (0 == wcsncmp (buf, L"\\\\?\\UNC\\", 8))
    memmove (buf + 2, buf + 8, (wcslen (buf + 8) + 1) * sizeof (wchar_t));
  else if (0 == wcsncmp (buf, L"\\\\?\\", 4))
    memmove (buf, buf + 4, (wcslen (buf + 4) + 1) * sizeof (wchar_t));
  return buf;
}


/**
 * 取得绝对路径并消除 . 和 ..，供新文件解析父目录。
 *
 * @param path 待展开的宽字符路径
 * @return 调用方负责 free 的绝对路径；失败返回 NULL 并设置 errno
 */
static wchar_t *
txfu_full_path (const wchar_t *path)
{
  wchar_t *ret = xy_win_to_full_path (path);
  if (!ret)
    txfu_seterrno (GetLastError ());
  return ret;
}


/**
 * 逐级创建目标文件的父目录；已存在的目录视为成功。
 * 路径组件被普通文件占用时返回 false，并将 errno 设为 ENOTDIR。
 *
 * @param path 目标文件的绝对路径
 * @return 父目录已存在或全部创建成功时返回 true；失败返回 false 并设置 errno
 */
static bool
txfu_create_parent_dirs (const wchar_t *path)
{
  wchar_t *dir = _wcsdup (path);

  wchar_t *slash = wcsrchr (dir, L'\\');
  if (!slash) { free (dir); return true; }
  *slash = L'\0';

  size_t len = wcslen (dir);
  if (0 == len) { free (dir); return true; }
  if (2 == len && L':' == dir[1]) { free (dir); return true; }

  size_t start = 0;
  if (len >= 2 && L':' == dir[1])
    {
      start = (len >= 3) ? 3 : len;
    }
  else if (len >= 2 && L'\\' == dir[0] && L'\\' == dir[1])
    {
      /**
       * UNC 路径从共享根目录之后开始创建子目录。
       */
      wchar_t *share = wcschr (dir + 2, L'\\');
      if (share)
        {
          wchar_t *next = wcschr (share + 1, L'\\');
          start = next ? (size_t) (next - dir + 1) : len;
        }
      else
        {
          start = len;
        }
    }

  for (wchar_t *p = dir + start; ; p++)
    {
      if (L'\\' != *p && L'\0' != *p) continue;
      wchar_t saved = *p;
      *p = L'\0';
      if (0 == CreateDirectoryW (dir, NULL))
        {
          DWORD error = GetLastError ();
          if (ERROR_ALREADY_EXISTS == error)
            {
              DWORD attrs = GetFileAttributesW (dir);
              if (INVALID_FILE_ATTRIBUTES == attrs) error = GetLastError ();
              else if (!(attrs & FILE_ATTRIBUTE_DIRECTORY)) error = ERROR_DIRECTORY;
              else error = ERROR_SUCCESS;
            }
          if (ERROR_SUCCESS != error)
            {
              *p = saved;
              free (dir);
              txfu_seterrno (error);
              return false;
            }
        }
      *p = saved;
      if (L'\0' == saved) break;
    }
  free (dir);
  return true;
}


/**
 * 在目标文件同目录创建 .chsrc-XXXXXX 临时文件。
 * 文件名开头的点号与 POSIX 后端一致，便于识别并清理临时文件。
 *
 * @param target_file 目标文件的绝对路径
 * @param out_handle 成功时接收可写句柄，调用方负责 CloseHandle
 * @param out_path 成功时接收临时文件路径，调用方负责 free 及删除文件
 * @return 成功返回 true；失败返回 false 并设置 errno，输出参数不变
 */
static bool
txfu_make_tmpfile_in_same_dir (const wchar_t *target_file, HANDLE *out_handle, wchar_t **out_path)
{
  const wchar_t *slash = wcsrchr (target_file, L'\\');
  if (!slash) { errno = EINVAL; return false; }
  size_t dir_len = (size_t) (slash - target_file) + 1;
  const wchar_t suffix[] = L".chsrc-XXXXXX";
  /**
   * 目录部分加完整后缀，sizeof suffix 已包含结尾 NUL。
   */
  wchar_t *pattern = xy_malloc0 (dir_len * sizeof (wchar_t) + sizeof suffix);
  memcpy (pattern, target_file, dir_len * sizeof (wchar_t));
  memcpy (pattern + dir_len, suffix, sizeof suffix);

  /**
   * 16 次是命名竞争的重试上限：容忍短暂冲突，同时避免持续竞争时无限循环。
   */
  for (int i = 0; i < 16; i++)
    {
      wchar_t *candidate = _wcsdup (pattern);
      errno_t retcode = _wmktemp_s (candidate, wcslen (candidate) + 1);
      if (0 != retcode)
        {
          free (candidate);
          free (pattern);
          errno = retcode;
          return false;
        }
      /**
       * CREATE_NEW 保证不覆盖其他进程在生成名字后抢先创建的文件。
       */
      HANDLE handle = CreateFileW (candidate, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                                   FILE_ATTRIBUTE_NORMAL, NULL);
      if (INVALID_HANDLE_VALUE != handle)
        {
          *out_handle = handle;
          *out_path = candidate;
          free (pattern);
          return true;
        }
      DWORD error = GetLastError ();
      free (candidate);
      if (ERROR_FILE_EXISTS != error && ERROR_ALREADY_EXISTS != error)
        {
          free (pattern);
          txfu_seterrno (error);
          return false;
        }
    }
  free (pattern);
  errno = EEXIST;
  return false;
}


/**
 * 将指定字节写入目标同目录的临时文件，刷新并关闭句柄，再复制所需属性。
 * 新内容和回滚快照共用此写入过程，ACL 在后续替换目标时保留。
 *
 * @param target_file 目标文件的绝对路径，用于确定暂存目录
 * @param bytes 待写入字节；len 为零时可为 NULL
 * @param len 字节数，不包含额外的字符串结束符
 * @param preserve_attrs 是否复制已有目标的普通文件属性
 * @param attrs 已有目标的属性；preserve_attrs 为 false 时忽略
 * @param out_path 成功时接收调用方负责 free 的路径，失败时为 NULL
 * @return 成功返回 true；失败删除临时文件、返回 false 并设置 errno
 */
static bool
txfu_write_temp_file (const wchar_t *target_file, const char *bytes, size_t len,
                                   bool preserve_attrs, DWORD attrs, wchar_t **out_path)
{
  *out_path = NULL;

  HANDLE handle;
  wchar_t *path;
  if (!txfu_make_tmpfile_in_same_dir (target_file, &handle, &path)) return false;

  bool ok = true;
  DWORD error = 0;
  size_t written = 0;
  /**
   * 每次最多写 64 KiB，避免将任意 size_t 长度直接截断为 WriteFile 的 DWORD。
   * 该值只决定分块大小，文件总长度和内容不受限制。
   */
  const DWORD write_chunk_size = 64 * 1024;
  while (written < len)
    {
      DWORD chunk = (DWORD) ((len - written) > write_chunk_size ? write_chunk_size : (len - written));
      DWORD n = 0;
      if (!WriteFile (handle, bytes + written, chunk, &n, NULL))
        {
          ok = false;
          error = GetLastError ();
          break;
        }
      if (n != chunk)
        {
          ok = false;
          error = ERROR_WRITE_FAULT;
          break;
        }
      written += n;
    }
  if (ok && !FlushFileBuffers (handle)) { ok = false; error = GetLastError (); }
  if (!CloseHandle (handle) && ok) { ok = false; error = GetLastError (); }
  if (!ok)
    {
      DeleteFileW (path);
      free (path);
      txfu_seterrno (error ? error : ERROR_WRITE_FAULT);
      return false;
    }

  if (preserve_attrs)
    {
      DWORD keep = attrs & (FILE_ATTRIBUTE_ARCHIVE | FILE_ATTRIBUTE_HIDDEN
                            | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_NOT_CONTENT_INDEXED);
      if (0 != keep && !SetFileAttributesW (path, keep))
        {
          error = GetLastError ();
          DeleteFileW (path);
          free (path);
          txfu_seterrno (error);
          return false;
        }
    }

  *out_path = path;
  return true;
}


/**
 * 将计划中的旧字节快照写成目标同目录的回滚备份。
 * 快照已在暂存阶段与磁盘内容复核；此备份供失败回滚使用，与 .bak 备份独立。
 *
 * @param target_file 已解析链接的目标文件绝对路径
 * @param op 已有文件的更新计划，提供旧快照及长度
 * @param attrs 当前目标的文件属性
 * @param out_path 成功时接收调用方负责 free 的备份路径，失败时为 NULL
 * @return 成功返回 true；失败返回 false 并设置 errno
 */
static bool
txfu_backup_target_file_in_same_dir (const wchar_t *target_file, const FileUpdate_Plan_t *op,
                                    DWORD attrs, wchar_t **out_path)
{
  return txfu_write_temp_file (target_file, op->old_content, op->old_len, true, attrs, out_path);
}


/**
 * 解析已有符号链接/重解析点，替换最终目标以保留链接本身；再把新内容与
 * 回滚内容写入同目录临时文件。旧快照已被外部修改时以 EAGAIN 拒绝整批更新。
 * 记录卷序列号与文件索引，供重复检测识别硬链接。
 *
 * @param op 待暂存的单文件更新计划
 * @param stage 已清零的暂存项；无论成功或失败，调用方最后均须调用 txfu_discard
 * @return 成功返回 true；失败返回 false 并设置 errno
 */
static bool
txfu_stage (const FileUpdate_Plan_t *op, StagedFileUpdate_t *stage)
{
  char *norm = xy_normalize_path (op->norm_path);
  wchar_t *wnorm = xy_utf8_to_wstr (norm);
  free (norm);
  if (!wnorm) { errno = EINVAL; return false; }

  bool ok = false;
  if (op->existed)
    {
      BY_HANDLE_FILE_INFORMATION info;
      wchar_t *target_file = txfu_final_path (wnorm, &info);
      if (!target_file) goto done;
      if (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
          errno = EINVAL;
          free (target_file);
          goto done;
        }

      HANDLE access = CreateFileW (target_file, GENERIC_WRITE,
                                   FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                   NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
      if (INVALID_HANDLE_VALUE == access)
        {
          txfu_seterrno (GetLastError ());
          free (target_file);
          goto done;
        }
      CloseHandle (access);

      stage->target_file = target_file;

      stage->has_id = true;
      stage->id.volume = info.dwVolumeSerialNumber;
      stage->id.index_high = info.nFileIndexHigh;
      stage->id.index_low = info.nFileIndexLow;

      char *current = NULL;
      size_t current_len = 0;
      char *target_utf8 = xy_wstr_to_utf8 (target_file);
      bool read_ok = xy_file_read_bytes (target_utf8, &current, &current_len);
      free (target_utf8);
      if (!read_ok) goto done;
      bool same = current_len == op->old_len
               && (0 == current_len || 0 == memcmp (current, op->old_content, current_len));
      free (current);
      if (!same) { errno = EAGAIN; goto done; }

      if (!txfu_write_temp_file (target_file, op->new_content, op->new_len,
                                              true, info.dwFileAttributes,
                                              &stage->tmp_file_to_replace_target_later)) goto done;

      if (!txfu_backup_target_file_in_same_dir (target_file, op, info.dwFileAttributes,
                                                &stage->target_backup_file)) goto done;
    }
  else
    {
      DWORD attrs = GetFileAttributesW (wnorm);
      if (INVALID_FILE_ATTRIBUTES != attrs) { errno = EEXIST; goto done; }
      DWORD error = GetLastError ();
      if (ERROR_FILE_NOT_FOUND != error && ERROR_PATH_NOT_FOUND != error)
        {
          txfu_seterrno (error);
          goto done;
        }

      /**
       * GetFileAttributesW 对悬空重解析点也返回失败，这里用
       * OPEN_REPARSE_POINT 再确认路径没有被占用。
       */
      HANDLE occupied = CreateFileW (
        wnorm, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, NULL);
      if (INVALID_HANDLE_VALUE != occupied)
        {
          CloseHandle (occupied);
          errno = EEXIST;
          goto done;
        }
      error = GetLastError ();
      if (ERROR_FILE_NOT_FOUND != error && ERROR_PATH_NOT_FOUND != error)
        {
          txfu_seterrno (error);
          goto done;
        }

      wchar_t *full = txfu_full_path (wnorm);
      if (!full) goto done;

      wchar_t *parent = _wcsdup (full);
      wchar_t *slash = wcsrchr (parent, L'\\');
      size_t base_off = slash ? (size_t) (slash - parent) + 1 : 0;
      const wchar_t *base = full + base_off;
      if (slash)
        {
          /**
           * C:\\ 的末尾斜杠必须保留；C: 表示该驱动器的当前目录。
           */
          if (slash == parent + 2 && L':' == parent[1]) slash[1] = L'\0';
          else *slash = L'\0';
        }
      if (L'\0' == *base || 0 == wcscmp (base, L".") || 0 == wcscmp (base, L".."))
        {
          free (parent);
          free (full);
          errno = EINVAL;
          goto done;
        }

      /**
       * 先校验最终组件，再创建父目录，避免非法计划留下空目录。
       */
      if (!txfu_create_parent_dirs (full))
        {
          free (parent);
          free (full);
          goto done;
        }

      wchar_t *parent_final = txfu_final_path (parent, NULL);
      free (parent);
      if (!parent_final) { free (full); goto done; }

      size_t parent_len = wcslen (parent_final);
      size_t base_len = wcslen (base);
      bool need_sep = parent_len > 0 && L'\\' != parent_final[parent_len - 1];
      wchar_t *target_file = xy_malloc0 ((parent_len + (need_sep ? 1 : 0) + base_len + 1)
                                    * sizeof (wchar_t));
      memcpy (target_file, parent_final, parent_len * sizeof (wchar_t));
      if (need_sep) target_file[parent_len++] = L'\\';
      memcpy (target_file + parent_len, base, (base_len + 1) * sizeof (wchar_t));
      free (parent_final);
      free (full);

      stage->target_file = target_file;

      if (!txfu_write_temp_file (target_file, op->new_content, op->new_len,
                                              false, 0, &stage->tmp_file_to_replace_target_later)) goto done;
    }
  ok = true;

done:
  free (wnorm);
  return ok;
}


/**
 * 替换已有文件并保留目标 ACL；无法合并权限时让系统调用失败。
 *
 * @param target_file 已有目标文件
 * @param tmp_file_to_replace_target_later 已写入并关闭的同目录临时文件
 * @return 成功返回非零；失败返回零，调用方通过 GetLastError() 取得错误
 */
static BOOL
txfu_replace (const wchar_t *target_file, const wchar_t *tmp_file_to_replace_target_later)
{
  return ReplaceFileW (target_file, tmp_file_to_replace_target_later, NULL, 0, NULL, NULL);
}


/**
 * 提交暂存内容；已有文件原位替换，新文件拒绝覆盖后来出现的同名路径。
 *
 * @param stage 暂存完成的更新项，成功后清空已消耗的临时路径
 * @param op 更新计划，existed 决定替换或新建
 * @return 成功返回 true；失败返回 false 并设置 errno
 */
static bool
txfu_commit (StagedFileUpdate_t *stage, const FileUpdate_Plan_t *op)
{
  BOOL ok = op->existed
    ? txfu_replace (stage->target_file, stage->tmp_file_to_replace_target_later)
    : MoveFileExW (stage->tmp_file_to_replace_target_later, stage->target_file, MOVEFILE_WRITE_THROUGH);
  if (!ok)
    {
      txfu_seterrno (GetLastError ());
      return false;
    }
  free (stage->tmp_file_to_replace_target_later);
  stage->tmp_file_to_replace_target_later = NULL;
  return true;
}


/**
 * 恢复已提交的文件；已有文件换回旧快照，新建文件直接删除。
 *
 * @param stage 已提交的暂存项，成功后清空已消耗的回滚备份路径
 * @param op 原更新计划
 * @return 成功返回 true；失败返回 false 并设置 errno，保留恢复路径
 */
static bool
txfu_rollback (StagedFileUpdate_t *stage, const FileUpdate_Plan_t *op)
{
  BOOL ok = op->existed
    ? txfu_replace (stage->target_file, stage->target_backup_file)
    : DeleteFileW (stage->target_file);
  if (!ok)
    {
      txfu_seterrno (GetLastError ());
      return false;
    }
  if (op->existed)
    {
      free (stage->target_backup_file);
      stage->target_backup_file = NULL;
    }
  return true;
}


/**
 * 返回供错误消息显示的 UTF-8 恢复路径。
 *
 * @param stage 回滚失败的暂存项；有备份时优先使用备份路径
 * @return 调用方负责 free 的路径
 */
static char *
txfu_recovery_path (const StagedFileUpdate_t *stage)
{
  return xy_wstr_to_utf8 (stage->target_backup_file ? stage->target_backup_file : stage->target_file);
}


/**
 * 尝试删除未消耗的临时文件并释放路径；回滚失败的备份按标志保留。
 *
 * @param stage 待清理的暂存项，可为部分暂存或全零状态，清理后不再使用
 */
static void
txfu_discard (StagedFileUpdate_t *stage)
{
  if (stage->tmp_file_to_replace_target_later) DeleteFileW (stage->tmp_file_to_replace_target_later);
  if (stage->target_backup_file && !stage->need_to_keep_backup_file) DeleteFileW (stage->target_backup_file);
  free (stage->target_file);
  free (stage->tmp_file_to_replace_target_later);
  free (stage->target_backup_file);
}


/**
 * 判断两个暂存项是否指向同一文件。
 * 路径相同（大小写不敏感）表示同一条目录项；路径不同但卷序列号与文件
 * 索引相同表示硬链接。硬链接必须分别提交，因此仅在冲突检测时使用。
 *
 * @param a 第一个暂存项
 * @param b 第二个暂存项
 * @return 相同路径、同一文件的不同硬链接或不同文件
 */
static FileUpdateIdentity_t
txfu_identity (const StagedFileUpdate_t *a, const StagedFileUpdate_t *b)
{
  if (a->target_file && b->target_file)
    {
      int result = CompareStringOrdinal (a->target_file, -1, b->target_file, -1, TRUE);
      bool same_path = 0 == result ? 0 == _wcsicmp (a->target_file, b->target_file)
                                   : CSTR_EQUAL == result;
      if (same_path) return FileUpdate_SamePath;
    }

  if (a->has_id && b->has_id
      && a->id.volume == b->id.volume
      && a->id.index_high == b->id.index_high
      && a->id.index_low == b->id.index_low)
    return FileUpdate_SameFile;

  return FileUpdate_Different;
}

#endif /* XY_Build_On_Windows */
