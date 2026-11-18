/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Name     : file.c
 * File Authors  : @Mikachu2333
 * Contributors  : @ccmywish
 * Created On    : <2026-12-05>
 * Last Modified : <2026-12-06>
 *
 * File operation tests, included by ../fw.c
 * ------------------------------------------------------------*/

#ifdef XY_Build_For_Windows
#include <process.h>
#else
#include <sys/wait.h>
#endif

/**
 * @brief 在子进程内触发失败，由父进程检查退出码，确认 MUST 接口不会继续执行
 *
 * @param[in] operation 要测试的操作名（append/prepend/overwrite/mkdir/read）
 */
static void
test_must_file_failure (const char *operation)
{
  char *root = chsrc_create_temp_dir ("must-file", NULL);
  assert (root);
  char *path = xy_path_join (root, "config");
  assert (chsrc_overwrite_file ("original", path));
  char *blocked = xy_path_join (path, "child");

  if (xy_streql (operation, "append"))
    chsrc_MUST_append_to_file ("new", blocked);
  else if (xy_streql (operation, "prepend"))
    chsrc_MUST_prepend_to_file ("new", blocked);
  else if (xy_streql (operation, "overwrite"))
    chsrc_MUST_overwrite_file ("new", blocked);
  else if (xy_streql (operation, "mkdir"))
    chsrc_MUST_ensure_dir (blocked);
  else if (xy_streql (operation, "read"))
    free (chsrc_MUST_read_file (blocked));
  else
    assert (false);
}

static void
test_must_file_exit (void)
{
  const char *operations[] = {"append", "prepend", "overwrite", "mkdir", "read"};
  for (size_t i = 0; i < sizeof (operations) / sizeof (*operations); i++)
    {
      assert (0 == fflush (NULL));
#ifdef XY_Build_For_Windows
      wchar_t program[32768];
      DWORD len = GetModuleFileNameW (NULL, program, 32768);
      assert (len > 0 && len < 32768);
      wchar_t *operation = xy_utf8_to_wstr (operations[i]);
      assert (operation);
      intptr_t status = _wspawnl (_P_WAIT, program, L"fw", L"--test-must-file-failure",
                                  operation, (wchar_t *) NULL);
      free (operation);
      assert (Exit_UserCause == status);
#else
      pid_t child = fork ();
      assert (child >= 0);
      if (0 == child)
        {
          test_must_file_failure (operations[i]);
          _exit (Exit_OK);
        }
      int status;
      assert (child == waitpid (child, &status, 0));
      assert (WIFEXITED (status) && Exit_UserCause == WEXITSTATUS (status));
#endif
    }
}

static FILE *
capture_file_logs (int *saved_stdout)
{
  FILE *capture = tmpfile ();
  assert (capture);
  assert (0 == fflush (stdout));
#ifdef XY_Build_For_Windows
  *saved_stdout = _dup (_fileno (stdout));
  assert (*saved_stdout >= 0);
  assert (0 == _dup2 (_fileno (capture), _fileno (stdout)));
#else
  *saved_stdout = dup (fileno (stdout));
  assert (*saved_stdout >= 0);
  assert (0 <= dup2 (fileno (capture), fileno (stdout)));
#endif
  return capture;
}

static char *
finish_file_logs (FILE *capture, int saved_stdout)
{
  assert (0 == fflush (stdout));
#ifdef XY_Build_For_Windows
  assert (0 == _dup2 (saved_stdout, _fileno (stdout)));
  assert (0 == _close (saved_stdout));
#else
  assert (0 <= dup2 (saved_stdout, fileno (stdout)));
  assert (0 == close (saved_stdout));
#endif
  assert (0 == fseek (capture, 0, SEEK_END));
  long size = ftell (capture);
  assert (size >= 0);
  rewind (capture);
  char *logs = xy_malloc0 (size + 1);
  assert ((size_t) size == fread (logs, 1, size, capture));
  assert (0 == fclose (capture));
  return logs;
}

static void
test_file_operation_logs (void)
{
  bool saved_english = ProgMode.EnglishMode;
  bool saved_color = xy.enable_color;
  xy.enable_color = false;
  for (int english = 0; english <= 1; english++)
    {
      ProgMode.EnglishMode = english;
      char *root = chsrc_create_temp_dir ("file-logs", NULL);
      assert (root);
      char *dir = xy_path_join (root, "parent/nested");
      char *path = xy_path_join (dir, "config");
      char *backup = xy_2strcat (path, ".bak");
      int saved_stdout;
      FILE *capture = capture_file_logs (&saved_stdout);

      ProgMode.DryRunMode = true;
      chsrc_MUST_ensure_dir (root);
      assert (0 == fflush (stdout));
      assert (0 == ftell (capture)); /* 已存在的目录没有创建日志。 */
      chsrc_MUST_overwrite_file ("dry", path);
      chsrc_MUST_append_to_file ("dry", path);
      chsrc_MUST_prepend_to_file ("dry", path);
      chsrc_run_as_a_service ("exit 99");
      assert (0 == chsrc_run_directly ("exit 98"));
      chsrc_run_as_script_file ("exit 97", "audit-script", ".txt", "unused-shell \"", "script preview");
      ProgMode.DryRunMode = false;
      assert (!xy_path_exist (dir));
      char *logs = finish_file_logs (capture, saved_stdout);
      char *mkdir_log = strstr (logs, english ? "[chsrc Planned MKDIR] " : "[chsrc 计划创建目录] ");
      char *write_log = strstr (logs, english ? "[chsrc Planned OVERWRITE] " : "[chsrc 计划覆写文件] ");
      assert (mkdir_log && write_log && mkdir_log < write_log);
      assert (strstr (logs, dir) && strstr (logs, path));
      assert (strstr (logs, english ? "[chsrc Planned APPEND] " : "[chsrc 计划追加文件内容] "));
      assert (strstr (logs, english ? "[chsrc Planned PREPEND] " : "[chsrc 计划文件开头插入] "));
      assert (strstr (logs, english ? "[chsrc Planned WRITE] " : "[chsrc 计划写入文件] "));
      assert (strstr (logs, english ? "[chsrc Planned EXECUTE] exit 99" : "[chsrc 计划执行命令] exit 99"));
      assert (strstr (logs, english ? "[chsrc Planned EXECUTE] exit 98" : "[chsrc 计划执行命令] exit 98"));
      assert (strstr (logs, english ? "[chsrc Planned CREATE TEMP SCRIPT] " : "[chsrc 计划创建临时脚本] "));
      assert (strstr (logs, english ? "[chsrc Planned DELETE TEMP SCRIPT] " : "[chsrc 计划删除临时脚本] "));
      assert (!strstr (logs, "Temporary file created:") && !strstr (logs, "已创建临时文件:"));
      free (logs);

      capture = capture_file_logs (&saved_stdout);
      chsrc_MUST_overwrite_file ("original", path);
      chsrc_MUST_append_to_file (" suffix", path);
      chsrc_MUST_prepend_to_file ("prefix ", path);
      logs = finish_file_logs (capture, saved_stdout);
      mkdir_log = strstr (logs, english ? "[chsrc MKDIR]" : "[chsrc 创建目录]");
      write_log = strstr (logs, english ? "[chsrc OVERWRITE]" : "[chsrc 覆写文件]");
      assert (mkdir_log && write_log && mkdir_log < write_log);
      assert (strstr (logs, dir) && strstr (logs, path));
      assert (strstr (logs, english ? "[chsrc APPEND]" : "[chsrc 追加文件内容]"));
      assert (strstr (logs, english ? "[chsrc PREPEND]" : "[chsrc 文件开头插入]"));
      assert (!strstr (logs, "Planned ") && !strstr (logs, "计划"));
      char *content = chsrc_MUST_read_file (path);
      assert_str (content, "prefix original suffix");
      free (content);
      free (logs);

      capture = capture_file_logs (&saved_stdout);
      ProgMode.DryRunMode = true;
      chsrc_backup (path);
      ProgMode.DryRunMode = false;
      logs = finish_file_logs (capture, saved_stdout);
      assert (strstr (logs, english ? "[chsrc Planned BACKUP] " : "[chsrc 计划备份] "));
      assert (strstr (logs, path) && strstr (logs, backup));
      assert (!xy_path_exist (backup));
      assert_str (xy_file_read (path), "prefix original suffix");
      free (logs);

      capture = capture_file_logs (&saved_stdout);
      assert (chsrc_ensure_dir (dir, true));
      logs = finish_file_logs (capture, saved_stdout);
      assert_str (logs, "");
      free (logs);
      free (backup);
      free (path);
      free (dir);
      free (root);
    }
  xy.enable_color = saved_color;
  ProgMode.EnglishMode = saved_english;
}

static void
test_file_io (void)
{
  char *err = NULL;
  char *root = chsrc_create_temp_dir ("file-io", &err);
  assert (root && !err);
#ifdef XY_Build_For_Windows
  char *dir = xy_path_join (root, "quoted ' & directory");
#else
  char *dir = xy_path_join (root, "quoted ' \" $HOME `printf wrong` $(printf wrong)");
#endif
  char *path = xy_path_join (dir, "nested/config");
  assert (NULL == xy_file_read (path));
  ProgMode.DryRunMode = true;
  assert (chsrc_ensure_dir (dir, true));
  assert (chsrc_overwrite_file ("dry", path));
  assert (chsrc_append_to_file ("dry", path));
  assert (chsrc_prepend_to_file ("dry", path));
  ProgMode.DryRunMode = false;
  assert (!xy_path_exist (dir));
  assert (chsrc_overwrite_file ("text", path));
  assert_str (xy_file_read (path), "text");

  /* Dry Run 对已有文件同样不能产生写入。 */
  ProgMode.DryRunMode = true;
  chsrc_MUST_overwrite_file ("dry", path);
  chsrc_MUST_append_to_file ("dry", path);
  chsrc_MUST_prepend_to_file ("dry", path);
  ProgMode.DryRunMode = false;
  assert_str (xy_file_read (path), "text");

  assert (chsrc_ensure_dir (dir, false));
  assert (!chsrc_ensure_dir (path, false));
  char *blocked = xy_path_join (path, "child");
  assert (!chsrc_ensure_dir (blocked, false));
  assert (!chsrc_overwrite_file ("new", blocked));
  assert (!chsrc_append_to_file ("new", blocked));
  assert (!chsrc_prepend_to_file ("new", blocked));
  assert (!xy_path_exist (blocked));
  assert_str (xy_file_read (path), "text");

  /* 父目录有效，但不能把目录当成文件打开。 */
  assert (!chsrc_overwrite_file ("new", dir));
  assert (!chsrc_append_to_file ("new", dir));
  assert (!chsrc_prepend_to_file ("new", dir));
  assert (xy_dir_exist (dir));
  assert (NULL == xy_file_read (dir));

  assert (chsrc_append_to_file ("", path));
  assert (chsrc_prepend_to_file ("", path));
  assert_str (xy_file_read (path), "text");
  assert (chsrc_append_to_file (" suffix", path));
  assert (chsrc_prepend_to_file ("prefix ", path));
  assert_str (xy_file_read (path), "prefix text suffix");
  /* 用二进制写入准备混合换行，避免 Windows 文本模式再次转换 CRLF。 */
  const char *mixed_lines = "line1\r\nline2\rline3\n";
  FILE *mixed_file = xy_fopen (path, "wb");
  assert (mixed_file);
  assert (strlen (mixed_lines) == fwrite (mixed_lines, 1, strlen (mixed_lines), mixed_file));
  assert (0 == fclose (mixed_file));
  assert (chsrc_prepend_to_file ("prefix\n", path));
  assert_str (xy_file_read (path), "prefix\nline1\nline2\nline3\n");
  assert (chsrc_overwrite_file ("", path));
  assert_str (xy_file_read (path), "");

  /* append 和 prepend 也应能创建缺失的父目录与文件。 */
  char *append_path = xy_path_join (dir, "append/config");
  assert (chsrc_append_to_file ("", append_path));
  assert (xy_file_exist (append_path));
  assert_str (xy_file_read (append_path), "");
  char *prepend_path = xy_path_join (dir, "prepend/config");
  assert (chsrc_prepend_to_file ("first", prepend_path));
  assert_str (xy_file_read (prepend_path), "first");

#ifndef XY_Build_For_Windows
  /* 只写文件不能被 prepend 当成空文件覆盖。 */
  char *write_only = xy_path_join (dir, "write-only");
  assert (chsrc_overwrite_file ("original", write_only));
  assert (0 == chmod (write_only, 0200));
  if (0 != geteuid ())
    assert (!chsrc_prepend_to_file ("prefix", write_only));
  assert (0 == chmod (write_only, 0600));
  assert_str (xy_file_read (write_only), "original");
  free (write_only);

  /* /dev/full 是设备，不能使用只接受普通文件的 xy_file_exist()。 */
  if (xy_path_exist ("/dev/full"))
    {
      assert (NULL == xy_file_read ("/dev/full"));
      assert (!chsrc_overwrite_file ("buffered output", "/dev/full"));
      assert (!chsrc_append_to_file ("buffered output", "/dev/full"));
      assert (!chsrc_prepend_to_file ("buffered output", "/dev/full"));

      char large_output[BUFSIZ * 2 + 1];
      memset (large_output, 'x', sizeof (large_output) - 1);
      large_output[sizeof (large_output) - 1] = '\0';
      assert (!chsrc_overwrite_file (large_output, "/dev/full"));
      assert (!chsrc_append_to_file (large_output, "/dev/full"));
      assert (!chsrc_prepend_to_file (large_output, "/dev/full"));
    }
#endif

  free (prepend_path);
  free (append_path);
  free (blocked);
  free (path);
  free (dir);
  free (root);
}

static void
test_file_helpers (void)
{
  assert (chsrc_ensure_dir ("test", false));

  char *tmpfile_content = "Line2\n\nLine3\n";
  char *tmpfile_name = "test";
  char *tmpfile_ext = ".txt";
  char *tmpfile = "";

  FILE *tmp = chsrc_create_temp_file (tmpfile_name, tmpfile_ext, true, &tmpfile);
  fwrite (tmpfile_content, sizeof (char), strlen (tmpfile_content), tmp);
  fclose (tmp);

  char *tmpfile_bk = xy_2strcat (tmpfile, ".bak");

  assert (xy_file_exist (tmpfile));
  chsrc_backup (tmpfile);
  assert (chsrc_check_file (tmpfile_bk));
  remove (tmpfile_bk);

  assert (chsrc_append_to_file ("Line4\n", tmpfile));
  assert_str (xy_file_read (tmpfile), "Line2\n\nLine3\nLine4\n");

  assert (chsrc_prepend_to_file ("Line1 \n", tmpfile));
  assert_str (xy_file_read (tmpfile), "Line1 \nLine2\n\nLine3\nLine4\n");

  assert (chsrc_overwrite_file ("Line999 \nLine998\nLine997\n", tmpfile));
  assert_str (xy_file_read (tmpfile), "Line999 \nLine998\nLine997\n");

  /* Dry Run 下不得修改或删除文件，也不得创建备份 */
  ProgMode.DryRunMode = true;

  chsrc_ensure_root ();

  assert (chsrc_overwrite_file ("DryRun\n", tmpfile));
  assert_str (xy_file_read (tmpfile), "Line999 \nLine998\nLine997\n");

  assert (chsrc_append_to_file ("DryRun\n", tmpfile));
  assert_str (xy_file_read (tmpfile), "Line999 \nLine998\nLine997\n");

  assert (chsrc_prepend_to_file ("DryRun\n", tmpfile));
  assert_str (xy_file_read (tmpfile), "Line999 \nLine998\nLine997\n");

  remove (tmpfile_bk);
  chsrc_backup (tmpfile);
  assert (!xy_file_exist (tmpfile_bk));

  assert (chsrc_delete_file (tmpfile));
  assert (xy_file_exist (tmpfile));

  char *missing_dir = xy_2strcat (tmpfile, ".missing");
  char *missing_file = xy_path_join (missing_dir, "config");
  assert (chsrc_ensure_dir (missing_dir));
  assert (chsrc_overwrite_file ("DryRun\n", missing_file));
  assert (chsrc_append_to_file ("DryRun\n", missing_file));
  assert (!xy_dir_exist (missing_dir));
  assert (!xy_file_exist (missing_file));

  char *write_cmd = xy_strcat (3, "echo changed > \"", tmpfile, "\"");
  chsrc_run (write_cmd, RunOpt_Default);
  assert (0 == chsrc_run_directly (write_cmd));
  assert_str (xy_file_read (tmpfile), "Line999 \nLine998\nLine997\n");

  /* 文件名含有不存在的目录；若试运行仍创建临时脚本，此调用会失败。 */
  chsrc_run_as_script_file (write_cmd, "missing/dry-run-script", ".sh", "sh \"", "Dry Run script");
  assert_str (xy_file_read (tmpfile), "Line999 \nLine998\nLine997\n");

  ProgMode.DryRunMode = false;

  char *unicode_file = NULL;
  FILE *unicode_tmp = chsrc_make_tmpfile ("测试删除", ".txt", false, &unicode_file);
  fclose (unicode_tmp);
  assert (xy_file_exist (unicode_file));
  assert (chsrc_delete_file (unicode_file));
  assert (!xy_file_exist (unicode_file));
  assert (!chsrc_delete_file (unicode_file));

  assert (chsrc_overwrite_file ("", tmpfile));
  assert_str (xy_file_read (tmpfile), "");

  remove (tmpfile);
}

static void
test_file (void)
{
  test_must_file_exit ();
  test_file_operation_logs ();
  test_file_io ();
  test_file_helpers ();
}
