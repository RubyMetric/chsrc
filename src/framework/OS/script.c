/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Name     : script.c
 * File Authors  : @ccmywish
 * Contributors  :  Nil Nil  <nil@nil.nil>
 * Created On    : <2026-12-08>
 * Last Modified : <2026-12-08>
 *
 * chsrc 执行脚本
 * ------------------------------------------------------------*/


/**
 * 精简模式下，脚本执行的提示与结果，对应 `[chsrc 执行脚本] ...`
 */
static void
log_for_execute_script (const char *details)
{
  xy_log_brkt (blue (App_Name), bdblue (CHINESE ? "执行脚本" : "EXECUTE SCRIPT"), details);
  fflush (stdout);
}

static void
log_for_execute_script_result (int exit_status)
{
  if (0 == exit_status)
    {
      char *msg = CHINESE ? YesMark " 执行成功" : YesMark " executed successfully";
      xy_log_brkt (green (App_Name), bdgreen (CHINESE ? "执行脚本" : "EXECUTE SCRIPT"), green (msg));
    }
  else
    {
      char buf[16] = {0};
      sprintf (buf, "%d", exit_status);
      char *msg = CHINESE ? NoMark " 执行失败，退出状态: " : NoMark " executed unsuccessfully, exit status: ";
      xy_log_brkt (yellow (App_Name), bdyellow (CHINESE ? "执行脚本" : "EXECUTE SCRIPT"),
                   xy_2strcat (yellow (msg), bdyellow (buf)));
    }
  fflush (stdout);
}


static void
chsrc_run_as_script_file (const char *script_content, const char *filename, const char *postfix,
                          const char *cmd_prefix, const char *msg)
{
  log_for_execute_script (msg);
  println (faint(script_content));
  /* Windows 的 CRT 不支持行缓冲，或 stdout 被重定向时为全缓冲，需手动刷新，保证先于子进程输出 */
  fflush (stdout);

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
  FILE *f = chsrc_create_temp_file (filename, postfix, false, &tmpfile);
  if (in_verbose_mode ())
    log_for_file_write (tmpfile, FileWriteOp_Createwrite);
  fwrite (script_content, strlen (script_content), 1, f);
  fclose (f);

  char *cmd = xy_strcat (3, cmd_prefix, tmpfile, "\"");
  if (in_verbose_mode ())
    {
      chsrc_run (cmd, RunOpt_Dont_Abort_On_Failure);
    }
  else
    {
      log_for_execute_script_result (xy_system (cmd));
    }
  free (cmd);
  xy_file_remove (tmpfile);
  if (in_verbose_mode ())
    log_for_os_operation (CHINESE ? "删除临时脚本" : "DELETE TEMP SCRIPT", tmpfile);
  free (tmpfile);
}


/**
 * 以 bash file.bash 的形式执行脚本内容
 */
void
chsrc_run_as_bash_file (const char *script_content)
{
  chsrc_run_as_script_file (script_content, "bash_script", ".bash", "bash \"",
                            CHINESE ? "执行 Bash 脚本，代码为:" : "Execute Bash script, code:");
}


/**
 * 以 sh file.sh 的形式执行脚本内容
 */
void
chsrc_run_as_sh_file (const char *script_content)
{
  chsrc_run_as_script_file (script_content, "sh_script", ".sh", "sh \"",
                            CHINESE ? "执行 sh 脚本，代码为:" : "Execute sh script, code:");
}


/**
 * 以 pwsh file.ps1 的形式执行脚本内容
 */
void
chsrc_run_as_pwsh_file (const char *script_content)
{
  chsrc_run_as_script_file (script_content, "pwsh_script", ".ps1", "pwsh -ExecutionPolicy Bypass -File \"",
                            CHINESE ? "执行 PowerShell (v7及以上) 脚本，代码为:" : "Execute PowerShell (v7 or above) script, code:");
}


/**
 * 以 powershell file.ps1 的形式执行脚本内容
 */
void
chsrc_run_as_powershellv5_file (const char *script_content)
{
  chsrc_run_as_script_file (script_content, "psv5_script", ".ps1", "powershell -ExecutionPolicy Bypass -File \"",
                            CHINESE ? "执行 PowerShell v5 脚本，代码为:" : "Execute PowerShell v5 script, code:");
}


/**
 * 使用 pwsh 或 旧的 powershell (v5) 执行脚本内容，优先使用 pwsh
 */
void
chsrc_run_as_powershell_file (const char *script_content)
{
  // if (chsrc_check_program_quietly_when_exist ("pwsh"))
  if (chsrc_check_program_quietly ("pwsh"))
    {
      chsrc_run_as_pwsh_file (script_content);
    }
  else
    {
      chsrc_alert2 (CHINESE ? "未检测到 PowerShell 7 及以上版本，默认使用 PowerShell v5"
                            : "PowerShell 7 or above not detected, switch to PowerShell v5");
      chsrc_run_as_powershellv5_file (script_content);
    }
}
