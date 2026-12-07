/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Name     : file.c
 * File Authors  : @ccmywish
 *               | @G_I_Y
 * Contributors  : @rocascent
 *               | @happy-game
 *               | @Mikachu2333
 *               | @NewbieXvwu
 *               |
 * Created On    : <2026-12-05>
 * Last Modified : <2026-12-06>
 *
 * chsrc file and directory operations
 * ------------------------------------------------------------*/

#ifdef XY_Build_On_Windows
#include <ntsecapi.h>
#include <fcntl.h>
#include <io.h>
#endif

typedef enum
{
  FileWriteOp_Append,
  FileWriteOp_Prepend,
  FileWriteOp_Overwrite,
  FileWriteOp_Createwrite,
}
FileWriteOp;

static void
log_for_file_write (const char *filename, FileWriteOp op)
{
  char *op_str = NULL;

  switch (op)
    {
      case FileWriteOp_Append:
        op_str = CHINESE ? "追加文件内容" : "APPEND";
        break;
      case FileWriteOp_Prepend:
        op_str = CHINESE ? "文件开头插入" : "PREPEND";
        break;
      case FileWriteOp_Overwrite:
        op_str = CHINESE ? "覆写文件" : "OVERWRITE";
        break;
      case FileWriteOp_Createwrite:
        op_str = CHINESE ? "写入文件" : "WRITE";
        break;
      default:
        chsrc_breakdown ("错误的写入操作。这是谁写的代码？");
    }

  log_for_os_operation (op_str, filename);
}

static void
log_for_file_backup_op (const char *filename)
{
  char *op = CHINESE ? "备份" : "BACKUP";
  char *bak = xy_2strcat (filename, ".bak");
  char *target = xy_strcat (3, filename, " -> ", bak);
  log_for_os_operation (op, target);

  free (target);
  free (bak);
}

bool
chsrc_check_file (char *path)
{
  char *msg = ENGLISH ? "file" : "文件";
  if (xy_file_exist (path))
    {
      log_for_check_result (path, msg, true);
      return true;
    }
  else
    {
      log_for_check_result (path, msg, false);
      return false;
    }
}



static void
chsrc_run_as_a_service (const char *cmd)
{
  int run_option = RunOpt_Default;
  ProgStatus.chsrc_run_faas = true;
    run_option |= RunOpt_Dont_Notify_On_Success|RunOpt_No_Last_New_Line;
    chsrc_run (cmd, run_option);
  ProgStatus.chsrc_run_faas = false;
}


#ifdef XY_Build_On_Windows
/**
 * @brief 使用加密安全随机源生成十六进制字符串
 *
 * @param[in] nbytes 随机字节数，上限 64，越界时终止程序
 *
 * @return 长度为 2 * nbytes 的随机字符串，调用者需要 free
 */
static char *
_chsrc_random_hex_string (size_t nbytes)
{
  unsigned char rnd[64];
  if (nbytes > sizeof (rnd))
    {
      chsrc_error2 (CHINESE
        ? "随机字符串的随机字节数不能超过 64"
        : "The random byte count for a random string must not exceed 64");
      abort ();
    }

  if (!RtlGenRandom (rnd, (ULONG) nbytes))
    {
      chsrc_error2 (CHINESE
        ? "无法生成随机字符串"
        : "Unable to generate a random string");
      exit (Exit_ExternalError);
    }

  char *out = xy_malloc0 (2 * nbytes + 1);
  static const char hex_digits[] = "0123456789abcdef";
  for (size_t i = 0; i < nbytes; i++)
    {
      out[2 * i]     = hex_digits[rnd[i] >> 4];
      out[2 * i + 1] = hex_digits[rnd[i] & 0x0F];
    }
  out[2 * nbytes] = '\0';
  return out;
}
#endif


/**
 * @brief 在系统临时目录创建一个临时文件
 *
 * @param[in]  filename    文件名，不包含后缀名
 * @param[in]  postfix     后缀名，需要自己加 '.'
 * @param[in]  loud        是否突出显示创建成功的日志
 * @param[out] tmpfilepath 生成的临时文件名，非 Windows 可以为 NULL
 *
 * @return 返回一个 FILE*，调用者需要关闭该文件
 */
FILE *
chsrc_make_tmpfile (const char *filename, const char *postfix, bool loud, char **tmpfilepath)
{
  char *tmpfile = NULL;
  FILE *f = NULL;

#ifdef XY_Build_On_Windows
  /**
   * Windows 上自行生成不可预测的临时文件名，并通过 CREATE_NEW 原子创建。
   *
   * GetTempFileNameW() 不支持指定后缀；若先创建、删除再用目标后缀重建，
   * 删除和重新创建之间会产生竞态。因此这里直接生成随机文件名。
   */
  /* 与 chsrc_make_tmpdir() 相同：返回值 MAX_PATH + 1 表示缓冲区不足，路径不保证以 NUL 结尾。 */
  WCHAR temp_dir[MAX_PATH + 2] = {0};
  DWORD temp_dir_len = GetTempPathW (MAX_PATH + 1, temp_dir);

  if (0 == temp_dir_len || temp_dir_len >= MAX_PATH + 1)
    {
      chsrc_error2 (CHINESE
        ? "无法获取系统临时目录"
        : "Unable to get system temp directory");
      exit (Exit_ExternalError);
    }

  char *temp_path = xy_wstr_to_utf8 (temp_dir);
  if (!temp_path)
    {
      chsrc_error2 (CHINESE
        ? "无法转换系统临时目录"
        : "Unable to convert the system temp directory");
      exit (Exit_ExternalError);
    }

  /*
   * CREATE_NEW 保证文件名已存在时不会覆盖原文件。
   * 极小概率随机名碰撞时重新生成名字。
   */
  for (int attempt = 0; attempt < 8; attempt++)
    {
      char *hex = _chsrc_random_hex_string (8);
      char *path = xy_strcat (6, temp_path, "chsrc_", hex, "_", filename, postfix);
      free (hex);

      WCHAR *wpath = xy_utf8_to_wstr (path);
      if (!wpath)
        {
          free (path);
          chsrc_error2 (CHINESE
            ? "无法转换临时文件路径"
            : "Unable to convert the temporary file path");
          exit (Exit_ExternalError);
        }

      HANDLE h = CreateFileW (
        wpath,
        GENERIC_READ | GENERIC_WRITE,
        0,
        NULL,
        CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL,
        NULL
      );

      if (INVALID_HANDLE_VALUE == h)
        {
          DWORD err = GetLastError ();

          free (wpath);
          free (path);

          if (ERROR_FILE_EXISTS == err || ERROR_ALREADY_EXISTS == err)
            continue;

          char *err_s = xy_int2str ((int) err);
          char *msg = CHINESE
            ? xy_2strcat ("无法创建临时文件，错误码: ", err_s)
            : xy_2strcat ("Unable to create temporary file, error: ", err_s);

          free (err_s);
          chsrc_error2 (msg);
          exit (Exit_ExternalError);
        }

      int fd = _open_osfhandle ((intptr_t) h, _O_RDWR | _O_TEXT);
      if (-1 == fd)
        {
          CloseHandle (h);
          log_for_os_operation (CHINESE ? "删除" : "DELETE", path);
          DeleteFileW (wpath);
          free (wpath);
          free (path);

          chsrc_error2 (CHINESE
            ? "无法创建临时文件"
            : "Unable to create temporary file");
          exit (Exit_ExternalError);
        }

      f = _fdopen (fd, "w+");
      if (!f)
        {
          /*
           * _open_osfhandle() 成功后 fd 拥有 HANDLE，
           * 因此这里只需关闭 fd，不能再次 CloseHandle(h)。
           */
          _close (fd);
          log_for_os_operation (CHINESE ? "删除" : "DELETE", path);
          DeleteFileW (wpath);
          free (wpath);
          free (path);

          chsrc_error2 (CHINESE
            ? "无法打开临时文件"
            : "Unable to open temporary file");
          exit (Exit_ExternalError);
        }

      tmpfile = path;
      free (wpath);
      break;
    }
  free (temp_path);

  if (!f)
    {
      chsrc_error2 (CHINESE
        ? "无法创建具有唯一名称的临时文件"
        : "Unable to create a uniquely named temporary file");
      exit (Exit_ExternalError);
    }

#else
  /**
   * 非 Windows 平台使用 mkstemps() 创建临时文件
   * 这是 Unix 系统上常见的扩展接口（非 POSIX 标准），可以指定后缀名
   */
  tmpfile = xy_strcat (
    5, "/tmp/", "chsrc_tmp_", filename, "_XXXXXX", postfix);

  size_t postfix_len = strlen (postfix);

  /* mkstemps() 会原子性地创建文件并返回文件描述符 */
  int fd = mkstemps (tmpfile, postfix_len);

  if (-1 == fd)
    {
      char *msg = CHINESE
        ? xy_2strcat ("无法创建临时文件: ", tmpfile)
        : xy_2strcat ("Unable to create temporary file: ", tmpfile);

      chsrc_error2 (msg);
      exit (Exit_ExternalError);
    }

  f = fdopen (fd, "w+");

  if (!f)
    {
      close (fd);  /* 关闭文件描述符以避免泄漏 */

      char *msg = CHINESE
        ? xy_2strcat ("无法打开临时文件: ", tmpfile)
        : xy_2strcat ("Unable to open temporary file: ", tmpfile);

      chsrc_error2 (msg);
      exit (Exit_ExternalError);
    }
#endif

  char *msg = CHINESE
    ? xy_2strcat ("已创建临时文件: ", tmpfile)
    : xy_2strcat ("Temporary file created: ", tmpfile);
  if (loud) chsrc_succ2 (msg);
  else chsrc_log2 (msg);
  free (msg);

  /**
   * 允许生成文件后不了解其文件名，调用者只了解 FILE*
   * 这样的话，其实是无法删除该文件的，但是生成在 /tmp 目录下我们恰好可以不用清理
   * 但是在 Windows 上，就没有办法了，所以我们禁止在 Windows 上不指定返回出的临时文件名
   */
  if (xy.on_windows && !tmpfilepath)
    {
      fclose (f);
      log_for_os_operation (CHINESE ? "删除" : "DELETE", tmpfile);
      xy_file_remove (tmpfile);
      free (tmpfile);

      chsrc_error2 ("在 Windows 上，创建临时文件时必须指定返回的临时文件名");
      xy_unreached ();
    }

  if (tmpfilepath)
    {
      *tmpfilepath = xy_normalize_path (xy_strdup (tmpfile));
    }

  free (tmpfile);

  return f;
}


/**
 * @brief 在系统临时目录下创建一个本进程独占、名字不可预测的目录
 *
 * @details
 *   Windows 上用 RtlGenRandom 生成名字，POSIX 上用 mkdtemp；无论哪个平台，目录都必须由本进程
 *   创建成功（重名换名重试），绝不复用已存在的目录。可预测的名字（如 PID、操作序号）可能被
 *   提前占位，或以 junction / symlink 重定向，使后续写入落到攻击者指定的位置
 *
 * @param[in]  prefix  目录名前缀（UTF-8）
 * @param[out] out_err 失败原因，可为 NULL
 *
 * @return 目录路径，调用者需要 free；失败返回 NULL
 */
char *
chsrc_make_tmpdir (const char *prefix, char **out_err)
{
#ifdef XY_Build_On_Windows
  /*
   * GetTempPathW() 成功时返回不含结尾 NUL 的长度；缓冲区不足时返回所需长度（含 NUL），
   * 最大为 MAX_PATH + 1。故返回值等于 MAX_PATH + 1 一定是失败而非有效长度：若接受它，
   * temp_dir 可能没有 NUL 结尾，xy_wstr_to_utf8() 会越界读取。
   */
  WCHAR temp_dir[MAX_PATH + 2] = {0};
  DWORD tlen = GetTempPathW (MAX_PATH + 1, temp_dir);
  if (0 == tlen || tlen >= MAX_PATH + 1)
    {
      if (out_err)
        {
          *out_err = ENGLISH
            ? xy_strdup ("Failed to locate the system temp directory (GetTempPathW)")
            : xy_strdup ("无法获取系统临时目录路径");
        }
      return NULL;
    }

  char *temp_path = xy_wstr_to_utf8 (temp_dir);
  if (!temp_path)
    {
      if (out_err)
        {
          *out_err = ENGLISH
            ? xy_strdup ("Failed to convert the system temp directory to UTF-8")
            : xy_strdup ("无法将系统临时目录转换为 UTF-8");
        }
      return NULL;
    }

  for (int attempt = 0; attempt < 8; attempt++)
    {
      char *hex = _chsrc_random_hex_string (8);
      char *name = xy_strcat (3, prefix, "-", hex);
      char *path = xy_2strcat (temp_path, name);
      free (hex);

      WCHAR *wpath = xy_utf8_to_wstr (path);
      if (!wpath)
        {
          free (path);
          free (name);
          free (temp_path);
          if (out_err)
            {
              *out_err = ENGLISH
                ? xy_strdup ("Failed to convert the temporary directory path to UTF-16")
                : xy_strdup ("无法将临时目录路径转换为 UTF-16");
            }
          return NULL;
        }

      if (CreateDirectoryW (wpath, NULL))
        {
          free (wpath);
          free (name);
          free (temp_path);
          char *msg = xy_2strcat (ENGLISH ? "Temporary directory created: " : "已创建临时目录: ", path);
          chsrc_log2 (msg);
          free (msg);
          return path;
        }

      DWORD err = GetLastError ();
      free (wpath);
      free (path);
      if (ERROR_ALREADY_EXISTS != err)
        {
          char *err_s = xy_int2str ((int) err);
          if (out_err)
            {
              *out_err = ENGLISH
                ? xy_strcat (4, "Failed to create temporary directory `", name, "` (Win32 error ", err_s)
                : xy_strcat (4, "无法创建临时目录 `", name, "`，错误码: ", err_s);
            }
          free (err_s);
          free (name);
          free (temp_path);
          return NULL;
        }
      free (name);

      /* 名字已被占位（预先放置的目录或 junction），换一个随机名重试 */
    }
  free (temp_path);

  if (out_err)
    {
      *out_err = ENGLISH
        ? xy_strdup ("Failed to create a uniquely named temporary directory")
        : xy_strdup ("无法创建具有唯一名称的临时目录");
    }
  return NULL;
#else
  const char *tmp = getenv ("TMPDIR");
  if (!tmp || '\0' == tmp[0])
    tmp = "/tmp";

  char *tmpl = xy_strcat (4, tmp, "/", prefix, "-XXXXXX");
  if (!mkdtemp (tmpl))
    {
      if (out_err)
        {
          *out_err = ENGLISH
            ? xy_strcat (3, "Failed to create temporary directory `", tmpl, "`")
            : xy_strcat (3, "无法创建临时目录 `", tmpl, "`");
        }
      free (tmpl);
      return NULL;
    }
  char *msg = xy_2strcat (ENGLISH ? "Temporary directory created: " : "已创建临时目录: ", tmpl);
  chsrc_log2 (msg);
  free (msg);
  return tmpl;
#endif
}


static void
chsrc_run_as_script_file (const char *script_content, const char *filename, const char *postfix,
                          const char *cmd_prefix, const char *msg)
{
  chsrc_note2 (msg);
  println (faint(script_content));
  if (chsrc_in_dry_run_mode ())
    {
      char *script = xy_2strcat (filename, postfix);
      log_for_os_operation (CHINESE ? "创建临时脚本" : "CREATE TEMP SCRIPT", script);
      log_for_file_write (script, FileWriteOp_Createwrite);
      char *cmd = xy_strcat (3, cmd_prefix, script, "\"");
      chsrc_run (cmd, RunOpt_Dont_Abort_On_Failure);
      log_for_os_operation (CHINESE ? "删除临时脚本" : "DELETE TEMP SCRIPT", script);
      free (cmd);
      free (script);
      return;
    }

  char *tmpfile = NULL;
  FILE *f = chsrc_make_tmpfile (filename, postfix, false, &tmpfile);
  log_for_file_write (tmpfile, FileWriteOp_Createwrite);
  fwrite (script_content, strlen (script_content), 1, f);
  fclose (f);

  char *cmd = xy_strcat (3, cmd_prefix, tmpfile, "\"");
  chsrc_run (cmd, RunOpt_Dont_Abort_On_Failure);
  free (cmd);
  log_for_os_operation (CHINESE ? "删除临时脚本" : "DELETE TEMP SCRIPT", tmpfile);
  xy_file_remove (tmpfile);
  free (tmpfile);
}


/**
 * @brief 读取文件并统一换行，失败时报告错误并以 Exit_UserCause 退出
 * @return 文件内容，调用者需要 free；空文件返回空字符串
 */
static char *
chsrc_MUST_read_file (const char *filename)
{
  xy_cant_be_null (filename);
  char *file = xy_normalize_path (filename);
  char *content = xy_file_read (file);
  if (!content)
    {
      char *msg = xy_2strcat (ENGLISH ? "Unable to read file: " : "无法读取文件: ", file);
      chsrc_error2 (msg);
      free (msg);
      free (file);
      exit (Exit_UserCause);
    }
  free (file);
  return content;
}


static void
chsrc_view_file (const char *path)
{
  char *cmd = NULL;
  path = xy_normalize_path (path);
  if (xy.on_windows)
    {
      cmd = xy_2strcat ("type ", path);
    }
  else
    {
      cmd = xy_2strcat ("cat ", path);
    }

  chsrc_run_as_a_service (cmd);
}

#ifdef XY_Build_On_Windows
/**
 * 将 Windows 文件系统错误映射为统一使用的 errno。
 *
 * @param error 紧接失败的系统调用取得的 GetLastError() 值
 * @return 对应的 errno 值
 */
static int
_chsrc_win_err_to_errno (DWORD error)
{
  switch (error)
    {
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
    case ERROR_INVALID_DRIVE:        return ENOENT;
    case ERROR_ACCESS_DENIED:
    case ERROR_PRIVILEGE_NOT_HELD:
    case ERROR_CANT_ACCESS_FILE:     return EACCES;
    case ERROR_ALREADY_EXISTS:
    case ERROR_FILE_EXISTS:          return EEXIST;
    case ERROR_SHARING_VIOLATION:
    case ERROR_LOCK_VIOLATION:       return EBUSY;
    case ERROR_DISK_FULL:
    case ERROR_HANDLE_DISK_FULL:     return ENOSPC;
    case ERROR_WRITE_PROTECT:        return EROFS;
    case ERROR_NOT_SAME_DEVICE:      return EXDEV;
    case ERROR_INVALID_NAME:
    case ERROR_INVALID_PARAMETER:    return EINVAL;
    case ERROR_DIRECTORY:            return ENOTDIR;
    case ERROR_OUTOFMEMORY:
    case ERROR_NOT_ENOUGH_MEMORY:    return ENOMEM;
    case ERROR_TOO_MANY_OPEN_FILES:  return EMFILE;
    case ERROR_FILENAME_EXCED_RANGE:
    case ERROR_BUFFER_OVERFLOW:      return ENAMETOOLONG;
    default:                         return EIO;
    }
}
#endif

static int
_chsrc_stat_err_to_errno (enum XyStatError err)
{
  switch (err)
    {
    case XY_Stat_Not_Found:      return ENOENT;
    case XY_Stat_Not_Directory:  return ENOTDIR;
    case XY_Stat_Invalid_Path:   return EINVAL;
    case XY_Stat_Access_Denied:  return EACCES;
    case XY_Stat_Link_Loop:      return ELOOP;
    case XY_Stat_Name_Too_Long:  return ENAMETOOLONG;
    case XY_Stat_Busy:           return EBUSY;
    case XY_Stat_Resource_Limit: return EMFILE;
    default:                     return EIO;
    }
}

/**
 * @brief 逐级确保目录存在；失败时设置 errno 并返回 false
 *
 * @param dir     目标目录路径（UTF-8）
 * @param log_ops 为 true 时输出操作/错误日志并遵守 Dry Run；
 *                为 false 时静默执行，供事务性文件更新层复用
 */
static bool
_chsrc_ensure_dir (const char *dir, bool log_ops)
{
  xy_cant_be_null (dir);

  char *norm_dir = xy_normalize_path (dir);
  enum XyStatError stat_err = XY_Stat_Ok;
  enum _XyStat type = xy_stat (norm_dir, &stat_err);
  if (_XY_Path_Dir == type)
    {
      free (norm_dir);
      return true;
    }

  bool ok = false;
  int err = 0;
  if (_XY_Path_Missing == type)
    {
      char *parent = xy_parent_dir (norm_dir);
      bool same_as_parent = xy_streql (parent, norm_dir);
      if (same_as_parent)
        {
          free (parent);
          err = _chsrc_stat_err_to_errno (stat_err);
        }
      else
        {
          ok = _chsrc_ensure_dir (parent, log_ops);
          err = errno;
          free (parent);
          if (!ok)
            {
              free (norm_dir);
              errno = err;
              return false;
            }

          if (log_ops)
            {
              log_for_os_operation (CHINESE ? "创建目录" : "MKDIR", norm_dir);
              if (chsrc_in_dry_run_mode ())
                {
                  free (norm_dir);
                  return true;
                }
            }

          ok = false;
#ifdef XY_Build_On_Windows
          wchar_t *wide = xy_utf8_to_wstr (norm_dir);
          if (!wide)
            {
              err = EINVAL;
            }
          else
            {
              if (CreateDirectoryW (wide, NULL))
                {
                  ok = true;
                }
              else
                {
                  DWORD win_err = GetLastError ();
                  if (ERROR_ALREADY_EXISTS == win_err)
                    {
                      DWORD attrs = GetFileAttributesW (wide);
                      if (INVALID_FILE_ATTRIBUTES == attrs)
                        err = _chsrc_win_err_to_errno (GetLastError ());
                      else if (attrs & FILE_ATTRIBUTE_DIRECTORY)
                        ok = true;
                      else
                        err = ENOTDIR;
                    }
                  else
                    {
                      err = _chsrc_win_err_to_errno (win_err);
                    }
                }
              free (wide);
            }
#else
          if (0 == mkdir (norm_dir, 0777))
            {
              ok = true;
            }
          else if (EEXIST == errno)
            {
              if (xy_dir_exist (norm_dir))
                ok = true;
              else
                err = ENOTDIR;
            }
          else
            {
              err = errno;
            }
#endif
        }
    }
  else if (_XY_Path_Error != type)
    {
      err = ENOTDIR;
    }
  else
    {
      err = _chsrc_stat_err_to_errno (stat_err);
    }

  if (!ok)
    {
      if (log_ops)
        {
          char *msg = xy_2strcat (ENGLISH ? "Unable to create directory: " : "无法创建目录: ", norm_dir);
          chsrc_error2 (msg);
          free (msg);
        }
      errno = err;
    }
  free (norm_dir);
  return ok;
}

/**
 * @brief 确保目录存在，失败时报告错误并返回 false，由调用方决定是否退出
 * @note 使用文件系统 API，目录名中的 shell 元字符不应被执行
 */
static bool
chsrc_ensure_dir (const char *dir)
{
  return _chsrc_ensure_dir (dir, true);

  /* 以前通过 shell 创建目录的实现，保留供参考。
  dir = xy_normalize_path (dir);

  if (xy_dir_exist (dir))
    {
      return;
    }

  // 不存在就生成
  char *mkdir_cmd = NULL;
  if (xy.on_windows)
    {
      mkdir_cmd = "md ";  // 已存在时返回 errorlevel = 1
    }
  else
    {
      mkdir_cmd = "mkdir -p ";
    }
  char *cmd = xy_2strcat (mkdir_cmd, dir);
  cmd = xy_quiet_cmd (cmd);

  chsrc_run_as_a_service (cmd);

  char *msg = ENGLISH ? "Directory doesn't exist, created automatically " : "目录不存在，已自动创建 ";
  chsrc_alert2 (xy_2strcat (msg, dir));
  */
}


/**
 * @return 成功或 Dry Run 时返回 true，失败时报告错误并返回 false，由调用方决定是否退出
 */
static bool
chsrc_write_file (const char *str, const char *filename, FileWriteOp op)
{
  xy_cant_be_null (str);
  xy_cant_be_null (filename);

  char *file = xy_normalize_path (filename);
  char *dir  = xy_parent_dir (file);
  bool ok = false;
  if (!chsrc_ensure_dir (dir)) goto cleanup;

  log_for_file_write (file, op);
  if (chsrc_in_dry_run_mode ())
    {
      ok = true;
      goto cleanup;
    }

  bool append = (op == FileWriteOp_Append);
  FILE *f = xy_fopen (file, append ? "a" : "w");
  if (NULL==f)
    {
      char *msg = ENGLISH ? xy_2strcat ("Unable to open file to write: ", file)
                          : xy_2strcat ("无法打开文件以写入: ", file);
      chsrc_error2 (msg);
      free (msg);
      goto cleanup;
    }

  size_t len = strlen (str);
  if (len > 0)
    {
      size_t ret = fwrite (str, 1, len, f);
      if (ret != len)
        {
          fclose (f);
          char *msg = ENGLISH ? xy_2strcat ("Write failed to ", file)
                              : xy_2strcat ("写入文件失败: ", file);
          chsrc_error2 (msg);
          free (msg);
          goto cleanup;
        }
    }

  if (0 != fclose (f))
    {
      char *msg = ENGLISH ? xy_2strcat ("Unable to flush file: ", file)
                          : xy_2strcat ("文件刷盘失败: ", file);
      chsrc_error2 (msg);
      free (msg);
      goto cleanup;
    }
  ok = true;

cleanup:
  free (dir);
  free (file);
  return ok;

  /*
  char *cmd = NULL;
  if (xy.on_windows)
    {
      cmd = xy_strcat (4, "echo ", str, " >> ", file);
    }
  else
    {
      cmd = xy_strcat (4, "echo '", str, "' >> ", file);
    }
  chsrc_run_a_service (cmd);
  */
}

/**
 * @return 成功或 Dry Run 时返回 true，失败时报告错误并返回 false，由调用方决定是否退出
 */
static bool
chsrc_append_to_file (const char *str, const char *filename)
{
  return chsrc_write_file (str, filename, FileWriteOp_Append);
}

/**
 * @return 成功或 Dry Run 时返回 true，失败时报告错误并返回 false，由调用方决定是否退出
 * @note 本函数不会在 `str` 末尾添加换行符，所以你可能需要在 `str` 中手动添加
 */
static bool
chsrc_prepend_to_file (const char *str, const char *filename)
{
  xy_cant_be_null (str);
  xy_cant_be_null (filename);

  if (chsrc_in_dry_run_mode())
    {
      return chsrc_write_file (str, filename, FileWriteOp_Prepend);
    }

  char *file = xy_normalize_path (filename);
  char *file_content = NULL;
  char *content = NULL;
  bool ok = false;
  enum XyStatError error;
  if (xy_stat_is_file (file, &error))
    {
      file_content = xy_file_read (file);
    }
  else if (XY_Stat_Not_Found == error)
    file_content = xy_strdup ("");

  if (!file_content)
    {
      char *msg = ENGLISH ? xy_2strcat ("Unable to read file: ", file)
                          : xy_2strcat ("无法读取文件: ", file);
      chsrc_error2 (msg);
      free (msg);
      goto cleanup;
    }

  content = xy_2strcat (str, file_content);
  ok = chsrc_write_file (content, filename, FileWriteOp_Prepend);

cleanup:
  free (content);
  free (file_content);
  free (file);
  return ok;
}

/**
 * @return 成功或 Dry Run 时返回 true，失败时报告错误并返回 false，由调用方决定是否退出
 */
static bool
chsrc_overwrite_file (const char *str, const char *filename)
{
  return chsrc_write_file (str, filename, FileWriteOp_Overwrite);
}

/**
 * @brief 删除文件
 *
 * @note Dry Run 下仅打印，不真正删除
 *
 * @return 成功或 Dry Run 时返回 true，失败时报告错误并返回 false，由调用方决定是否退出
 */
static bool
chsrc_delete_file (const char *path)
{
  xy_cant_be_null (path);

  char *file = xy_normalize_path (path);
  log_for_os_operation (CHINESE ? "删除" : "DELETE", file);
  if (chsrc_in_dry_run_mode ())
    {
      free (file);
      return true;
    }

  bool ok = (0 == xy_file_remove (file));
  if (!ok)
    {
      char *msg = xy_2strcat (ENGLISH ? "Unable to delete file: " : "无法删除文件: ", file);
      chsrc_error2 (msg);
      free (msg);
    }

  free (file);
  return ok;
}

/**
 * @brief 以下 MUST 接口在失败时以 Exit_UserCause 退出，成功或 Dry Run 时正常返回
 * @note 具体错误由对应的基础接口报告
 */
static void
chsrc_MUST_ensure_dir (const char *dir)
{
  if (!chsrc_ensure_dir (dir)) exit (Exit_UserCause);
}

static void
chsrc_MUST_append_to_file (const char *str, const char *filename)
{
  if (!chsrc_append_to_file (str, filename)) exit (Exit_UserCause);
}

static void
chsrc_MUST_prepend_to_file (const char *str, const char *filename)
{
  if (!chsrc_prepend_to_file (str, filename)) exit (Exit_UserCause);
}

static void
chsrc_MUST_overwrite_file (const char *str, const char *filename)
{
  if (!chsrc_overwrite_file (str, filename)) exit (Exit_UserCause);
}

static void
chsrc_MUST_delete_file (const char *path)
{
  if (!chsrc_delete_file (path)) exit (Exit_UserCause);
}


static void
chsrc_backup (const char *path)
{
  xy_cant_be_null (path);

  char *norm_path = xy_normalize_path (path);
  bool exist = xy_file_exist (norm_path);

  if (!exist)
    {
      free (norm_path);
      char *msg = ENGLISH ? "File doesn't exist, skip backup: " : "文件不存在,跳过备份: ";
      chsrc_alert2 (xy_2strcat (msg, path));
      return;
    }

  /* combo dish 中多个 sub dish 可能操作同一配置文件。首个 sub dish
   * 已经保留原始内容后，后续 sub dish 不应再覆盖该备份。 */
  if (chsrc_in_dish_group_mode())
    {
      int depth = ProgStatus.ComboStackDepth - 1;
      XySeq_t *backed_up_paths = ProgStatus.ComboBackedUpPaths[depth];

      for (size_t i=0; i < xy_seq_len(backed_up_paths); i++)
        {
          if (xy_streql (xy_seq_at (backed_up_paths, i), norm_path))
            {
              free (norm_path);
              char *msg = ENGLISH ? "Original backup already preserved, skip backup: " : "已保留原始备份，跳过备份: ";
              chsrc_alert2 (xy_2strcat (msg, path));
              return;
            }
        }

      if (!chsrc_in_dry_run_mode ())
        xy_seq_push (backed_up_paths, xy_strdup (norm_path));
    }

  log_for_file_backup_op (path);
  if (chsrc_in_dry_run_mode ())
    {
      free (norm_path);
      return;
    }

  /* POSIX shell 的双引号仍会展开 $、反引号和命令替换。 */
  char *quoted = NULL;
  if (!xy.on_windows)
    {
      char *escaped = xy_str_gsub (norm_path, "'", "'\\''");
      quoted = xy_strcat (3, "'", escaped, "'");
      free (escaped);
    }
  char *cmd = NULL;
  if (xy.on_bsd || xy.on_macos)
    {
      /* BSD 和 macOS 的 cp 不支持 --backup 选项 */
      /**
       * 原先直接拼接传入路径，保留实现供参考。
       * 当前先规范化并引用路径，使空格和 shell 特殊字符保持字面值。
       */
      // cmd = xy_strcat (5, "cp -f ", path, " ", path, ".bak");
      cmd = xy_strcat (5, "cp -f -- ", quoted, " ", quoted, ".bak");
    }
  else if (xy.on_windows)
    {
#ifdef XY_Build_On_Windows
      /**
       * 原先通过 cmd 的 copy 命令备份，保留实现供参考。
       * /Y 表示覆盖，1>nul 隐藏“已复制 1 个文件”的输出。
       * 现在直接使用 CopyFileW，使文件名中的 &、% 等字符保持字面值。
       */
      // cmd = xy_strcat (5, "copy /Y ", path, " ", path, ".bak 1>nul");
      char *backup = xy_2strcat (norm_path, ".bak");
      wchar_t *source_w = xy_utf8_to_wstr (norm_path);
      wchar_t *backup_w = xy_utf8_to_wstr (backup);
      bool copied = source_w && backup_w && CopyFileW (source_w, backup_w, FALSE);
      free (source_w);
      free (backup_w);
      free (backup);
      if (!copied)
        {
          chsrc_error2 (ENGLISH ? "Unable to back up file" : "无法备份文件");
          exit (Exit_UserCause);
        }
#endif
    }
  else
    {
      /**
       * @see https://github.com/RubyMetric/chsrc/issues/152#issuecomment-2542673273
       *
       * busybox cp 会在 stderr 输出 unrecognized option: version
       * stderr 导入到 stdout，以便我们 xy_run() 可以接受到输出
       *
       */
      char *ver = xy_run ("cp --version 2>&1", 1);
      /* cp (GNU coreutils) 9.4 */
      if (ver && strstr (ver, "GNU coreutils"))
        {
          /**
           * 保留原先直接拼接路径的 GNU cp 实现供参考。
           */
          // cmd = xy_strcat (5, "cp ", path, " ", path, ".bak --backup='t'");
          cmd = xy_strcat (5, "cp --backup=t -- ", quoted, " ", quoted, ".bak");
        }
      else
        {
          /* 非 GNU 的 cp 可能不支持 --backup ，如 busybox cp */
          /**
           * 保留原先直接拼接路径的通用 cp 实现供参考。
           */
          // cmd = xy_strcat (5, "cp -f ", path, " ", path, ".bak");
          cmd = xy_strcat (5, "cp -f -- ", quoted, " ", quoted, ".bak");
        }
      if (ver) free (ver);
    }

  if (cmd) chsrc_run_as_a_service (cmd);
  free (cmd);
  free (quoted);
  free (norm_path);
}
