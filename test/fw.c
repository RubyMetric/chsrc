/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Authors  : @ccmywish
 * Contributors  : @Mikachu2333
 * Created On    : <2024-12-14>
 * Last Modified : <2026-12-03>
 *
 * 该文件最好启用 DEBUG mode 编译
 * ------------------------------------------------------------*/

#define Chsrc_Version "chsrc-framework-tester"

#include "../src/framework/base.c"
#include "../src/framework/OS.c"

static void
test_file_io (void)
{
  char *err = NULL;
  char *root = chsrc_make_tmpdir ("file-io", &err);
  assert (root && !err);
#ifdef XY_Build_On_Windows
  char *dir = xy_path_join (root, "quoted ' & directory");
#else
  char *dir = xy_path_join (root, "quoted ' \" $HOME `printf wrong` $(printf wrong)");
#endif
  char *path = xy_path_join (dir, "nested/config");
  ProgMode.DryRunMode = true;
  assert (chsrc_ensure_dir (dir));
  assert (chsrc_overwrite_file ("dry", path));
  assert (chsrc_append_to_file ("dry", path));
  assert (chsrc_prepend_to_file ("dry", path));
  ProgMode.DryRunMode = false;
  assert (!xy_path_exist (dir));
  assert (chsrc_overwrite_file ("text", path));
  assert_str (xy_file_read (path), "text");

  /* Dry Run 对已有文件同样不能产生写入。 */
  ProgMode.DryRunMode = true;
  assert (chsrc_overwrite_file ("dry", path));
  assert (chsrc_append_to_file ("dry", path));
  assert (chsrc_prepend_to_file ("dry", path));
  ProgMode.DryRunMode = false;
  assert_str (xy_file_read (path), "text");

  assert (chsrc_ensure_dir (dir));
  assert (!chsrc_ensure_dir (path));
  char *blocked = xy_path_join (path, "child");
  assert (!chsrc_ensure_dir (blocked));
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
  assert_str (xy_file_read (dir), "");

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

#ifndef XY_Build_On_Windows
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
      assert_str (xy_file_read ("/dev/full"), "");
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

int
main (int argc, char const *argv[])
{
  if (argc == 2 && xy_streql (argv[1], "--version"))
    {
      say (Chsrc_Version);
      return 0;
    }

  xy_init ();
  test_file_io ();
  if (argc == 2 && xy_streql (argv[1], "--test-file-io")) return 0;

  br();
  chsrc_log  ("chsrc_log");
  chsrc_succ ("chsrc_succ");
  chsrc_info ("chsrc_info");
  chsrc_warn ("chsrc_warn");
  chsrc_error ("chsrc_error");
  chsrc_debug ("fw", "chsrc_debug");
  chsrc_verbose ("chsrc_verbose");

  chsrc_succ2 ("chsrc_succ2");
  chsrc_log2  ("chsrc_log2");
  chsrc_note2 ("chsrc_note2");
  chsrc_alert2 ("chsrc_alert2");
  chsrc_warn2 ("chsrc_warn2");
  chsrc_error2 ("chsrc_error2");
  chsrc_debug2 ("fw", "chsrc_debug2");
  chsrc_verbose2 ("chsrc_verbose2");

  // 现在 chsrc_check_program() 无法检测本目录文件了
  assert (chsrc_check_program ("curl"));
  assert (chsrc_check_program_quietly ("curl"));
  assert (chsrc_check_program_quietly_when_exist ("curl"));
  chsrc_ensure_program ("curl");

  assert (chsrc_ensure_dir ("test"));

  char *tmpfile_content = "Line2\n\nLine3\n";
  char *tmpfile_name = "test";
  char *tmpfile_ext = ".txt";
  char *tmpfile = "";

  FILE *tmp = chsrc_make_tmpfile (tmpfile_name, tmpfile_ext, true, &tmpfile);
  fwrite (tmpfile_content, sizeof (char), strlen (tmpfile_content), tmp);
  fclose (tmp);

  char *tmpfile_bk = xy_2strcat (tmpfile, ".bak");

  assert (xy_file_exist (tmpfile));
  chsrc_backup (tmpfile);\
  assert (chsrc_check_file (tmpfile_bk));
  remove (tmpfile_bk);

  assert (chsrc_append_to_file ("Line4\n", tmpfile));
  assert_str (xy_file_read (tmpfile), "Line2\n\nLine3\nLine4\n");

  assert (chsrc_prepend_to_file ("Line1 \n", tmpfile));
  assert_str (xy_file_read (tmpfile), "Line1 \nLine2\n\nLine3\nLine4\n");

  assert (chsrc_overwrite_file ("Line999 \nLine998\nLine997\n", tmpfile));
  assert_str (xy_file_read (tmpfile), "Line999 \nLine998\nLine997\n");

  assert (chsrc_overwrite_file ("", tmpfile));
  assert_str (xy_file_read (tmpfile), "");

  chsrc_log (xy_2strcat ("CPU arch = ", chsrc_get_cpuarch ()));
  print ("chsrc: CPU cores = ");
  println (chsrc_get_cpucore ());

  remove (tmpfile);

  // chsrc_run_in_inline_pwsh_shell ("Write-Host \"Hello from inline PowerShell\"");

  if (xy.on_windows)
    {
      chsrc_view_env ("OS", "windir", NULL);
      chsrc_run_as_pwsh_file ("Write-Host \"Hello from PowerShell (v7) file\"");
      chsrc_run_as_powershellv5_file ("Write-Host \"Hello from PowerShell v5 file\"");
      chsrc_run_as_powershell_file ("Write-Host \"Hello from PowerShell file\"");
    }
  else
    {
      chsrc_view_env ("PWD", NULL);
      chsrc_run_as_sh_file ("echo Hello from sh file");
      chsrc_run_as_bash_file ("echo Hello from Bash file");
    }

  chsrc_run ("echo " Chsrc_Version " test pass!", RunOpt_Dont_Notify_On_Success);
  return 0;
}
