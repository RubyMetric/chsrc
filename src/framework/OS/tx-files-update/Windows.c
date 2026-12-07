/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Name     : Windows.c
 * File Authors  : @Mikachu2333
 * Contributors  : @ccmywish
 *               |
 * Created On    : <2026-11-12>
 * Last Modified : <2026-12-07>
 *
 * 事务性文件更新的 Windows 后端。
 * 已有文件用 ReplaceFileW 替换以保留目标 ACL，新建文件用 MoveFileExW 避免覆盖并发创建的文件（继承父目录 ACL）。
 * 直接使用标准 Win32 路径，不做 \\?\ 长路径扩展，路径超限按普通文件系统错误返回。
 * ------------------------------------------------------------*/

#ifdef XY_Build_For_Windows

/**
 * @brief 将 Win32 错误码映射后写入 errno，供公共入口统一报错
 *
 * @param[in] error 失败的系统调用产生的 GetLastError() 值
 */
static void
txfu_set_errno (DWORD error)
{
  errno = xy_win_error_to_errno (error);
}


/**
 * @brief 解析符号链接/重解析点得到最终路径，同时可选输出文件信息
 *
 * 会把 GetFinalPathNameByHandleW() 返回的 \\?\ 和 \\?\UNC\ 前缀还原为普通盘符或 UNC 路径。
 *
 * @param[in]  path     目标路径
 * @param[out] out_info 可为 NULL；非空时写入文件信息
 * @return 最终宽字符路径（调用方负责 free）；失败返回 NULL 并设置 errno
 */
static wchar_t *
txfu_to_final_path (const wchar_t *path, BY_HANDLE_FILE_INFORMATION *out_info)
{
  /* CreateFileW() 默认会跟随符号链接，不需要额外处理 */
  HANDLE handle = CreateFileW (path, 0,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
  if (INVALID_HANDLE_VALUE == handle)
    {
      txfu_set_errno (GetLastError ());
      return NULL;
    }

  BY_HANDLE_FILE_INFORMATION info;
  if (!GetFileInformationByHandle (handle, &info))
    {
      DWORD error = GetLastError ();
      CloseHandle (handle);
      txfu_set_errno (error);
      return NULL;
    }
  if (out_info) *out_info = info;

  /* 先按 512 宽字符分配，不够时再按返回长度重分配 */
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
          txfu_set_errno (error);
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
 * @brief 将宽字符路径展开为规范的绝对路径（消除 . 和 ..）
 *
 * @param[in] path 待展开的宽字符路径
 * @return 绝对路径（调用方负责 free）；失败返回 NULL 并设置 errno
 */
static wchar_t *
txfu_to_full_path (const wchar_t *path)
{
  wchar_t *ret = xy_win_to_full_path (path);
  if (!ret)
    txfu_set_errno (GetLastError ());
  return ret;
}


/**
 * @brief 在目标同目录创建一个带随机后缀的 .chsrc- 临时文件
 *
 * 保留与 POSIX 后端一致的前缀，便于识别和清理残留临时文件。
 *
 * @param[in]  target_file_path   目标文件的绝对路径
 * @param[out] out_tmpfile_handle 成功时写入可写句柄，调用方负责 CloseHandle()
 * @param[out] out_tmpfile_path   成功时写入临时文件路径，调用方负责删文件和 free
 * @return 成功返回 true；失败返回 false 并设置 errno，不修改输出参数
 */
static bool
txfu_create_temp_file_in_same_dir (const wchar_t *target_file_path,
                                  HANDLE *out_tmpfile_handle, wchar_t **out_tmpfile_path)
{
  const wchar_t *slash = wcsrchr (target_file_path, L'\\');
  if (!slash) { errno = EINVAL; return false; }
  size_t dir_len = (size_t) (slash - target_file_path) + 1;
  const wchar_t prefix[] = L".chsrc-";
  const size_t prefix_len = wcslen (prefix);
  unsigned char random_bytes[8];
  wchar_t *candidate = xy_malloc0 ((dir_len + prefix_len + 2 * sizeof random_bytes + 1)
                                  * sizeof (wchar_t));
  memcpy (candidate, target_file_path, dir_len * sizeof (wchar_t));
  memcpy (candidate + dir_len, prefix, prefix_len * sizeof (wchar_t));
  static const wchar_t hex_digits[] = L"0123456789abcdef";

  /* 遇到文件名冲突时最多重试 16 次 */
  for (int i = 0; i < 16; i++)
    {
      /* 每次生成新的随机名，避免 CRT 临时文件模板只有 26 个可用名称的限制。 */
      if (!RtlGenRandom (random_bytes, (ULONG) sizeof random_bytes))
        {
          free (candidate);
          errno = EIO;
          return false;
        }
      for (size_t n = 0; n < sizeof random_bytes; n++)
        {
          candidate[dir_len + prefix_len + 2 * n]     = hex_digits[random_bytes[n] >> 4];
          candidate[dir_len + prefix_len + 2 * n + 1] = hex_digits[random_bytes[n] & 0x0F];
        }
      /* CREATE_NEW 保证文件已存在时失败，避免覆盖并发创建的同名文件 */
      HANDLE handle = CreateFileW (candidate, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                                   FILE_ATTRIBUTE_NORMAL, NULL);
      if (INVALID_HANDLE_VALUE != handle)
        {
          *out_tmpfile_handle = handle;
          *out_tmpfile_path = candidate;
          return true;
        }
      DWORD error = GetLastError ();
      if (ERROR_FILE_EXISTS != error && ERROR_ALREADY_EXISTS != error)
        {
          free (candidate);
          txfu_set_errno (error);
          return false;
        }
    }
  free (candidate);
  errno = EEXIST;
  return false;
}


/**
 * @brief 在目标同目录写好临时文件（新内容和回滚备份共用），刷盘关闭句柄并按需复制属性
 *
 * 目标的 ACL 由后续 ReplaceFileW() 保留，此处只复制归档、隐藏、系统和不索引属性。
 *
 * @param[in]  target_file_path      目标文件的绝对路径，用于确定暂存目录
 * @param[in]  preserve_target_attrs 是否复制已有目标的文件属性
 * @param[in]  target_file_attrs     已有目标的属性；preserve_target_attrs 为 false 时忽略
 * @param[in]  content_bytes         待写入的字节内容；content_len 为 0 时可为 NULL
 * @param[in]  content_len           字节数（不含末尾可能多补的 '\0'）
 * @param[out] out_pending_file_path 成功时写入暂存文件路径（调用方负责 free），失败时置 NULL
 * @return 成功返回 true；失败时删除临时文件、返回 false 并设置 errno
 */
static bool
txfu_create_pending_file (const wchar_t *target_file_path, bool preserve_target_attrs, DWORD target_file_attrs,
                          const char *content_bytes, size_t content_len, wchar_t **out_pending_file_path)
{
  *out_pending_file_path = NULL;

  HANDLE handle;
  wchar_t *tmpfile_path;
  if (!txfu_create_temp_file_in_same_dir (target_file_path, &handle, &tmpfile_path)) return false;

  bool ok = true;
  DWORD error = 0;
  size_t written = 0;
  /* WriteFile 的长度参数是 DWORD，按 64 KiB 分块写，避免 size_t 直接强转截断 */
  const DWORD write_chunk_size = 64 * 1024;
  while (written < content_len)
    {
      DWORD chunk = (DWORD) ((content_len - written) > write_chunk_size ? write_chunk_size : (content_len - written));
      DWORD n = 0;
      if (!WriteFile (handle, content_bytes + written, chunk, &n, NULL))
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
      DeleteFileW (tmpfile_path);
      free (tmpfile_path);
      txfu_set_errno (error ? error : ERROR_WRITE_FAULT);
      return false;
    }

  if (preserve_target_attrs)
    {
      DWORD keep = target_file_attrs & (FILE_ATTRIBUTE_ARCHIVE | FILE_ATTRIBUTE_HIDDEN
                                        | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_NOT_CONTENT_INDEXED);
      if (0 != keep && !SetFileAttributesW (tmpfile_path, keep))
        {
          error = GetLastError ();
          DeleteFileW (tmpfile_path);
          free (tmpfile_path);
          txfu_set_errno (error);
          return false;
        }
    }

  *out_pending_file_path = tmpfile_path;
  return true;
}


/**
 * @brief 把已核对过的旧内容快照写成目标同目录的回滚备份（与用户的 .bak 备份独立）
 *
 * @param[in]  target_file_path     已解析链接的目标文件绝对路径
 * @param[in]  target_file_attrs    当前目标的文件属性
 * @param[in]  update_plan          已有文件的更新计划，提供旧内容快照及长度
 * @param[out] out_backup_file_path 成功时写入回滚备份路径（调用方负责 free），失败时置 NULL
 * @return 成功返回 true；失败返回 false 并设置 errno
 */
static bool
txfu_backup_target_file_in_same_dir (const wchar_t *target_file_path, DWORD target_file_attrs,
                                    const FileUpdate_Plan_t *update_plan, wchar_t **out_backup_file_path)
{
  return txfu_create_pending_file (target_file_path, true, target_file_attrs,
                                   update_plan->old_content, update_plan->old_len, out_backup_file_path);
}


/**
 * @brief 暂存单个文件的更新
 *
 * - 已有文件：跟随链接取最终路径和文件 ID（供硬链接检测），检查写权限并核对旧快照
 *   （不一致时置 errno = EAGAIN），再在同目录写好新内容临时文件和回滚备份
 * - 新建文件：确认路径未被占用（含悬空重解析点），校验文件名后创建父目录并写好新内容临时文件
 *
 * @param[in]  op    单文件更新计划
 * @param[out] stage 已清零的暂存项；无论成败，调用方最后都须调用 txfu_discard() 清理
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
      wchar_t *target_file = txfu_to_final_path (wnorm, &info);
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
          txfu_set_errno (GetLastError ());
          free (target_file);
          goto done;
        }
      CloseHandle (access);

      stage->target_file = target_file;

      stage->has_id = true;
      stage->id.volume = info.dwVolumeSerialNumber;
      stage->id.index_high = info.nFileIndexHigh;
      stage->id.index_low = info.nFileIndexLow;

      char *target_utf8 = xy_wstr_to_utf8 (target_file);
      bool snap_ok = target_utf8 && txfu_verify_content_snapshot (target_utf8, op);
      int snap_err = target_utf8 ? errno : EINVAL;
      free (target_utf8);
      if (!snap_ok) { errno = snap_err; goto done; }

      if (!txfu_create_pending_file (target_file, true, info.dwFileAttributes,
                                     op->new_content, op->new_len,
                                     &stage->tmp_file_to_replace_target_later)) goto done;

      if (!txfu_backup_target_file_in_same_dir (target_file, info.dwFileAttributes, op,
                                               &stage->target_backup_file)) goto done;
    }
  else
    {
      DWORD attrs = GetFileAttributesW (wnorm);
      if (INVALID_FILE_ATTRIBUTES != attrs) { errno = EEXIST; goto done; }
      DWORD error = GetLastError ();
      if (ERROR_FILE_NOT_FOUND != error && ERROR_PATH_NOT_FOUND != error)
        {
          txfu_set_errno (error);
          goto done;
        }

      /* GetFileAttributesW 遇到悬空重解析点也会报找不到，这里用 OPEN_REPARSE_POINT 再查一次，确保路径没被占着 */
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
          txfu_set_errno (error);
          goto done;
        }

      wchar_t *full = txfu_to_full_path (wnorm);
      if (!full) goto done;

      wchar_t *parent = _wcsdup (full);
      wchar_t *slash = wcsrchr (parent, L'\\');
      size_t base_off = slash ? (size_t) (slash - parent) + 1 : 0;
      const wchar_t *base = full + base_off;
      if (slash)
        {
          /* 盘符根目录（如 C:\）必须保留末尾反斜杠，截成 C: 会变成该盘的当前目录 */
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

      /* 先校验文件名合法再建父目录，避免遇到非法路径时留下空目录 */
      char *parent_utf8 = xy_wstr_to_utf8 (parent);
      bool dir_ok = parent_utf8 && chsrc_ensure_dir (parent_utf8, false);
      int dir_err = parent_utf8 ? errno : EINVAL;
      free (parent_utf8);
      if (!dir_ok)
        {
          free (parent);
          free (full);
          errno = dir_err;
          goto done;
        }

      wchar_t *parent_final = txfu_to_final_path (parent, NULL);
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

      if (!txfu_create_pending_file (target_file, false, 0, op->new_content, op->new_len,
                                     &stage->tmp_file_to_replace_target_later)) goto done;
    }
  ok = true;

done:
  free (wnorm);
  return ok;
}


/**
 * @brief 替换已有文件并保留目标的 ACL
 *
 * 不传 REPLACEFILE_IGNORE_MERGE_ERRORS，权限合并失败时直接报错。
 *
 * @param[in] target_file_path      被替换的已有目标路径
 * @param[in] replacement_file_path 已写完并关闭的同目录临时文件路径（提交时为新内容，回滚时为旧内容备份）
 * @return 成功返回非零；失败返回零，通过 GetLastError() 取错误码
 */
static BOOL
txfu_replace_file (const wchar_t *target_file_path, const wchar_t *replacement_file_path)
{
  return ReplaceFileW (target_file_path, replacement_file_path, NULL, 0, NULL, NULL);
}


/**
 * @brief 提交单个暂存项
 *
 * 已有文件用 ReplaceFileW() 原位替换；新建文件用不带 MOVEFILE_REPLACE_EXISTING 的
 * MoveFileExW()，拒绝覆盖中途出现的同名文件。
 *
 * @param[in,out] stage 暂存完成的更新项；成功后清空已消耗的临时路径指针
 * @param[in]     op    更新计划，通过 existed 区分替换还是新建
 * @return 成功返回 true；失败返回 false 并设置 errno
 */
static bool
txfu_commit (StagedFileUpdate_t *stage, const FileUpdate_Plan_t *op)
{
  BOOL ok = op->existed
    ? txfu_replace_file (stage->target_file, stage->tmp_file_to_replace_target_later)
    : MoveFileExW (stage->tmp_file_to_replace_target_later, stage->target_file, MOVEFILE_WRITE_THROUGH);
  if (!ok)
    {
      txfu_set_errno (GetLastError ());
      return false;
    }
  free (stage->tmp_file_to_replace_target_later);
  stage->tmp_file_to_replace_target_later = NULL;
  return true;
}


/**
 * @brief 回滚已提交的更新项
 *
 * 已有文件用回滚备份替换回去，新建文件直接删除。
 *
 * @param[in,out] stage 已提交的暂存项；成功后清空已消耗的回滚备份路径指针
 * @param[in]     op    原更新计划
 * @return 成功返回 true；失败返回 false 并设置 errno（备份路径不清空，供上层提示手动恢复）
 */
static bool
txfu_rollback (StagedFileUpdate_t *stage, const FileUpdate_Plan_t *op)
{
  BOOL ok = op->existed
    ? txfu_replace_file (stage->target_file, stage->target_backup_file)
    : DeleteFileW (stage->target_file);
  if (!ok)
    {
      DWORD error = GetLastError ();
#ifdef XY_DEBUG
      chsrc_debug2 ("tx-files-update", xy_2strcat ("rollback GetLastError=", xy_int2str ((int) error)));
#endif
      txfu_set_errno (error);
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
 * @brief 返回回滚失败时展示给用户的 UTF-8 恢复路径
 *
 * @param[in] stage 回滚失败的暂存项；有回滚备份时优先返回备份路径，否则返回目标路径
 * @return UTF-8 路径，调用方负责 free
 */
static char *
txfu_recovery_path (const StagedFileUpdate_t *stage)
{
  return xy_wstr_to_utf8 (stage->target_backup_file ? stage->target_backup_file : stage->target_file);
}


/**
 * @brief 删除尚未消耗的临时文件并释放暂存项中的路径
 *
 * @param[in,out] stage 待清理的暂存项（允许部分暂存或全零状态）；若标记了 need_to_keep_backup_file 则保留回滚备份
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
 * @brief 判断两个暂存项的目标关系
 *
 * 路径相同（忽略大小写）返回 FileUpdate_SamePath；路径不同但卷序列号和文件索引一致说明是硬链接，返回 FileUpdate_SameFile。
 *
 * @param[in] a 第一个暂存项
 * @param[in] b 第二个暂存项
 * @return 同路径、同文件硬链接或不同文件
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

#endif /* XY_Build_For_Windows */
