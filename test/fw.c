/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Authors  : @ccmywish
 * Contributors  : @Mikachu2333
 * Created On    : <2024-12-14>
 * Last Modified : <2026-12-05>
 *
 * 该文件最好启用 DEBUG mode 编译
 * ------------------------------------------------------------*/

#define Chsrc_Version "chsrc-framework-tester"

#include "../src/framework/base.c"
#include "../src/framework/OS.c"

#include "framework/file.c"

int
main (int argc, char const *argv[])
{
  if (argc == 2 && xy_streql (argv[1], "--version"))
    {
      say (Chsrc_Version);
      return 0;
    }

  xy_init ();
  if (argc == 2 && xy_streql (argv[1], "--ensure-root"))
    {
      chsrc_ensure_root ();
      return Exit_OK;
    }
  if (argc == 3 && xy_streql (argv[1], "--test-must-file-failure"))
    {
      test_must_file_failure (argv[2]);
      return Exit_OK;
    }

  /* 正常执行必须接受管理员/root，拒绝普通用户且不能崩溃。 */
  assert (0 == fflush (NULL));
#ifdef XY_Build_On_Windows
  wchar_t program[32768];
  DWORD len = GetModuleFileNameW (NULL, program, 32768);
  assert (len > 0 && len < 32768);
  intptr_t root_status = _wspawnl (_P_WAIT, program, L"fw", L"--ensure-root", (wchar_t *) NULL);
  assert (root_status == (chsrc_is_root () ? Exit_OK : Exit_UserCause));
#else
  pid_t child = fork ();
  assert (child >= 0);
  if (0 == child)
    {
      chsrc_ensure_root ();
      _exit (Exit_OK);
    }
  int root_status;
  assert (child == waitpid (child, &root_status, 0));
  assert (WIFEXITED (root_status));
  assert (WEXITSTATUS (root_status) == (chsrc_is_root () ? Exit_OK : Exit_UserCause));
#endif

  test_file ();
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
  chsrc_MUST_exist_program ("curl");

  chsrc_log (xy_2strcat ("CPU arch = ", chsrc_get_cpuarch ()));
  print ("chsrc: CPU cores = ");
  println (chsrc_get_cpucore ());

  assert (helper_is_shell_safe_url ("https://user:pass%26word@mirrors.example.com:8080/repository/npm/"));
  assert (helper_is_shell_safe_url ("http://[::1]:4873/~me/a-b_c.d+e,f=g"));
  assert (!helper_is_shell_safe_url (NULL));
  assert (!helper_is_shell_safe_url ("mirrors.example.com"));
  char *shell_special_chars = " \t\n;&|<>()$`\\\"'*?{}!#^";
  for (size_t i=0; i<strlen (shell_special_chars); i++)
    {
      char url[] = "https://mirrors.example.com/_/";
      url[strlen (url) - 2] = shell_special_chars[i];
      assert (!helper_is_shell_safe_url (url));
    }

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
