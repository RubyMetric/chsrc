/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Name     : OS.c
 * File Authors  : @ccmywish
 *               | @G_I_Y
 * Contributors  : @rocascent
 *               | @happy-game
 *               | @Mikachu2333
 *               | @NewbieXvwu
 *               |
 * Created On    : <2023-08-29>
 * Last Modified : <2026-12-05>
 *
 * chsrc OS operations
 * ------------------------------------------------------------*/

#define YesMark "✓"
#define NoMark "x"
#define HalfYesMark "⍻"

static void
log_for_os_operation (const char *op, const char *details)
{
  char *planned_op = CHINESE ?
    xy_2strcat ("计划", op) : xy_2strcat ("Planned ", op);

  char *prompt2 = in_dry_run_mode ()
    ? xy_strdup (planned_op)
    : xy_strdup (op);

  xy_log_brkt (blue (App_Name), bdblue (prompt2), blue (details));

  free (planned_op);
  free (prompt2);
  fflush (stdout);
}

static void
log_for_check_result (const char *check_what, const char *check_type, bool exist)
{
  char *chk_msg       = NULL;
  char *not_exist_msg = NULL;
  char *exist_msg     = NULL;

  if (ENGLISH)
    {
      chk_msg       = "CHECK";
      not_exist_msg = " doesn't exist";
      exist_msg     = " exists";
    }
  else
    {
      chk_msg       = "检查";
      not_exist_msg = " 不存在";
      exist_msg     = " 存在";
    }


  if (!exist)
    {
      xy_log_brkt (App_Name, bdred (chk_msg), xy_strcat (5,
                   red (NoMark " "), check_type, " ", red (check_what), not_exist_msg));
    }
  else
    {
      xy_log_brkt (App_Name, bdgreen (chk_msg), xy_strcat (5,
                   green (YesMark " "), check_type, " ", green (check_what), exist_msg));
    }
}


static void
log_for_run_cmd_result (bool result, int exit_status, bool use_yellow_for_error)
{
  char *run_msg  = NULL;
  char *succ_msg = NULL;
  char *fail_msg = NULL;

  if (ENGLISH)
    {
      run_msg  = "EXECUTE";
      succ_msg = YesMark " executed successfully";
      fail_msg = NoMark  " executed unsuccessfully, exit status: ";
    }
  else
    {
      run_msg  = "执行命令";
      succ_msg = YesMark " 执行成功";
      fail_msg = NoMark  " 执行失败，退出状态: ";
    }

  if (result)
    xy_log_brkt (green (App_Name), bdgreen (run_msg), green (succ_msg));
  else
    {
      char buf[8] = {0};
      sprintf (buf, "%d", exit_status);

      if (use_yellow_for_error)
        {
          char *log = xy_2strcat (yellow (fail_msg), bdyellow (buf));
          xy_log_brkt (yellow (App_Name), bdyellow (run_msg), log);
        }
      else
        {
          char *log = xy_2strcat (red (fail_msg), bdred (buf));
          xy_log_brkt (red (App_Name), bdred (run_msg), log);
        }
    }
}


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



#define Quiet_When_Exist    0x00
#define Noisy_When_Exist    0x01
#define Quiet_When_NonExist 0x00
#define Noisy_When_NonExist 0x10

/**
 * 检测二进制程序是否存在
 *
 * @param  check_cmd  检测 `prog_name` 是否存在的一段命令，一般来说，填 `prog_name` 本身即可，
 *                    但是某些情况下，需要使用其他命令绕过一些特殊情况，比如 python 这个命令在Windows上
 *                    会自动打开 Microsoft Store，需避免
 *
 * @param  prog_name  要检测的二进制程序名
 *
 */
bool
query_program_exist (char *check_cmd, char *prog_name, int mode)
{
  char *which = check_cmd;

  int status = xy_system (which);

  // char buf[32] = {0}; sprintf(buf, "错误码: %d", status);

  char *msg = ENGLISH ? "command" : "命令";

  if (0 != status)
    {
      if (mode & Noisy_When_NonExist)
        {
          // xy_warn (xy_strcat(4, "× 命令 ", progname, " 不存在，", buf));
          log_for_check_result (prog_name, msg, false);
        }
      return false;
    }
  else
    {
      if (mode & Noisy_When_Exist)
        log_for_check_result (prog_name, msg, true);
      return true;
    }
}


/**
 * @brief 生成用于 “检测一个程序是否存在” 的命令，该内部函数由 chsrc_check_program() 家族调用
 *
 * @note
 *   1. Unix 中，'where' 命令仅在 Zsh 中可以使用，sh 和 Bash 中均无法使用，因为其并非二进制程序
 *   2. 因部分 Linux 发行版中没有 'which' 和 'whereis' 命令，使用 'command -v' 代替
 */
static char *
cmd_to_check_program (char *prog_name)
{
  char *check_tool = xy.on_windows ?  "where " : "command -v ";

  char *quiet_cmd = xy_quiet_cmd (xy_2strcat (check_tool, prog_name));

  return quiet_cmd;
}


/**
 * @brief 通过 `调用程序名 --version` 的方式检测程序是否存在
 *
 * @deprecated 因存在以下三个问题弃用：
 *
 *  1. 该程序得到直接执行，可能不太安全 (虽然基本不可能)
 *  2. 有一些程序启动速度太慢，即使只调用 --version，也依旧会花费许多时间，比如 mvn
 *  3. 有些程序并不支持 --version 选项 (虽然基本不可能)
 */
XY_Deprecate_This("Use cmd_to_check_program() instead")
static char *
cmd_to_check_program2 (char *prog_name)
{
  char *quiet_cmd = xy_quiet_cmd (xy_2strcat (prog_name, " --version"));
  return quiet_cmd;
}


/**
 * @brief 检测程序是否存在
 *
 * @note
 *  1. 一般只在 recipe 中使用，显式检测每一个需要用到的 program
 *  2. 无论存在与否，*均输出检测信息*
 *
 */
bool
chsrc_check_program (char *prog_name)
{
  return query_program_exist (cmd_to_check_program(prog_name), prog_name, Noisy_When_Exist|Noisy_When_NonExist);
}

/**
 * @brief 检测程序是否存在
 *
 * @note
 *  1. 此函数没有强制性，只返回检查结果
 *  2. 无论存在与否，*均不输出检测信息*
 */
bool
chsrc_check_program_quietly (char *prog_name)
{
  return query_program_exist (cmd_to_check_program(prog_name), prog_name, Quiet_When_Exist|Quiet_When_NonExist);
}

/**
 * @brief 检测程序是否存在
 *
 * @note 存在时不输出检测信息，不存在时才输出检测信息
 *
 */
bool
chsrc_check_program_quietly_when_exist (char *prog_name)
{
  return query_program_exist (cmd_to_check_program(prog_name), prog_name, Quiet_When_Exist|Noisy_When_NonExist);
}


/**
 * @brief 确保程序一定存在
 *
 * @note
 *  1. 此函数具有强制性，检测不到就直接退出
 *  2. 存在时不输出检测信息，不存在时才输出检测信息
 *
 */
void
chsrc_ensure_program (char *prog_name)
{
  bool exist = query_program_exist (cmd_to_check_program(prog_name), prog_name, Quiet_When_Exist|Noisy_When_NonExist);
  if (exist)
    {
      // OK, nothing should be done
    }
  else
    {
      char *msg1 = ENGLISH ? "not found " : "未找到 ";
      char *msg2 = ENGLISH ? " command, please check for existence" : " 命令，请检查是否存在";
      chsrc_error (xy_strcat (3, msg1, prog_name, msg2));
      exit (Exit_UserCause);
    }
}


bool
chsrc_is_root (void)
{
#ifdef XY_Build_For_Windows
  BOOL is_admin = FALSE;
  SID_IDENTIFIER_AUTHORITY nt_authority = SECURITY_NT_AUTHORITY;
  PSID admin_group = NULL;

  if (AllocateAndInitializeSid (&nt_authority, 2,
                                SECURITY_BUILTIN_DOMAIN_RID,
                                DOMAIN_ALIAS_RID_ADMINS,
                                0, 0, 0, 0, 0, 0, &admin_group))
    {
      if (!CheckTokenMembership (NULL, admin_group, &is_admin))
        {
          is_admin = FALSE;
        }
      FreeSid (admin_group);
    }
  return (is_admin != FALSE);
#else
  return (0 == geteuid ());
#endif
}


void
chsrc_ensure_root ()
{
  if (chsrc_is_root ())
    return;

  char *msg = NULL;
  if (xy.on_windows)
    {
      msg = ENGLISH ? "Please run the terminal as Administrator to ensure the necessary permissions"
                    : "请以管理员身份运行终端来保证必要的权限";
    }
  else
    {
      msg = ENGLISH ? "Use sudo before the command or switch to root to ensure the necessary permissions"
                    : "请在命令前使用 sudo 或切换为root用户来保证必要的权限";
    }
  chsrc_error (msg);
  exit (Exit_UserCause);
}


#define RunOpt_Default                0x0000  // 默认若命令执行失败，直接退出
#define RunOpt_Dont_Notify_On_Success 0x0010  // 执行成功不提示用户，只有执行失败时才提示用户
#define RunOpt_No_Last_New_Line       0x0100  // 不输出最后的空行
#define RunOpt_Dont_Abort_On_Failure  0x1000  // 命令执行失败也不退出

static void
chsrc_run (const char *cmd, int run_option)
{
  if (ProgStatus.chsrc_run_faas)
    {
      run_option |= RunOpt_Dont_Notify_On_Success|RunOpt_No_Last_New_Line;
    }

  log_for_os_operation (CHINESE ? "执行命令" : "EXECUTE", cmd);

  if (in_dry_run_mode())
    {
      return; // Dry Run 此时立即结束，并不真正执行
    }

  int status = xy_system (cmd);
  bool use_yellow_for_error = (run_option & RunOpt_Dont_Abort_On_Failure) != 0;

  if (0==status)
    {
      if (! (RunOpt_Dont_Notify_On_Success & run_option))
        {
          log_for_run_cmd_result (true, status, use_yellow_for_error);
        }
    }
  else
    {
      log_for_run_cmd_result (false, status, use_yellow_for_error);
      if (! (run_option & RunOpt_Dont_Abort_On_Failure))
        {
          char *msg = ENGLISH ? "Fatal error, forced end" : "关键错误，强制结束";
          chsrc_error (msg);
          exit (Exit_ExternalError);
        }
    }

  if (! (RunOpt_No_Last_New_Line & run_option))
    {
      br();
    }
}


/**
 * @brief 以纯粹的方式直接执行命令，不做任何多余处理，
 *        命令执行前显示给用户，并保留所有输出给用户
 *
 * @return 返回命令的退出状态
 */
int
chsrc_run_directly (const char *cmd)
{
  log_for_os_operation (CHINESE ? "执行命令" : "EXECUTE", cmd);

  if (in_dry_run_mode())
    {
      return 0; // Dry Run 此时立即结束，并不真正执行
    }
  int status = xy_system (cmd);
  return status;
}


/* OS/file.c 依赖上面的 chsrc_run()，而下面的脚本执行函数又依赖 OS/file.c 中的 chsrc_run_as_script_file()，因此在此处引入 */
#include "OS/file.c"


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


/**
 * @param cmdline 需要自己负责转义
 *
 * @danger 需要经过 Bash 的转义，很容易出错，不要用这个函数
 */
XY_Deprecate_This("Don't use this function")
void
chsrc_run_in_inline_bash_shell (const char *cmdline)
{
  char *cmd = xy_strcat (3, "bash -c '", cmdline, "'");
  chsrc_run (cmd, RunOpt_Dont_Abort_On_Failure);
}


/**
 * @param cmdline 需要自己负责转义
 *
 * @danger 需要经过 PowerShell 的转义，很容易出错，不要用这个函数
 */
XY_Deprecate_This("Don't use this function")
void
chsrc_run_in_inline_pwsh_shell (const char *cmdline)
{
  char *cmd = xy_strcat (3, "pwsh -Command '", cmdline, "'");
  chsrc_run (cmd, RunOpt_Dont_Abort_On_Failure);
}


static void
chsrc_view_env (const char *var1, ...)
{
  char *cmd = NULL;
  const char *var = var1;

  va_list vars;
  va_start (vars, var1);

  bool first = true;
  while (var)
    {
      if (xy.on_windows)
        {
          if (first)
            {
              cmd = xy_strcat (3, "set ", var, " ");
              first = false;
            }
          else
            {
              cmd = xy_strcat (4, cmd, "& set ", var, " ");
            }
        }
      else
       {
          if (first)
            {
              cmd = xy_strcat (5, "echo ", var, "=$", var, " ");
              first = false;
            }
          else
            {
              cmd = xy_strcat (6, cmd, "; echo ", var, "=$", var, " ");
            }
        }
      var = va_arg (vars, const char *);
    }

  va_end (vars);

  if (var1)
    {
      /**
       * 不用 chsrc_run()，因为在Windows上，set在遇到环境变量未定义时会返回非0，导致 chsrc_run() 报告执行失败
       * 这个错误过于醒目。我们应该像在 sh 一样，默默地没有输出即可，而不是报错
       */
      // chsrc_run (cmd, RunOpt_Dont_Notify_On_Success|RunOpt_No_Last_New_Line|RunOpt_Dont_Abort_On_Failure);
      int status = chsrc_run_directly (cmd);
      if (status!=0) { xy_noop(); }
    }
  else
    {
      /* 必须给一个参数 */
      xy_unreached();
    }
}


/**
 * @note 检查过程中全程保持安静
 */
static char *
chsrc_get_cpuarch ()
{
  char *ret;
  char *msg;

#ifdef XY_Build_For_Windows
  SYSTEM_INFO info;
  GetNativeSystemInfo (&info);
  WORD num = info.wProcessorArchitecture;
  switch (num)
    {
      case PROCESSOR_ARCHITECTURE_AMD64:
        ret = "x86_64"; break;
      case PROCESSOR_ARCHITECTURE_ARM64:
        ret = "aarch64"; break;
      case PROCESSOR_ARCHITECTURE_ARM:
        ret = "arm";    break;
      case PROCESSOR_ARCHITECTURE_INTEL:
        ret = "x86";    break;
      case PROCESSOR_ARCHITECTURE_IA64:
        ret = "IA-64";  break;
      case PROCESSOR_ARCHITECTURE_UNKNOWN:
      default:
        msg = ENGLISH ? "Unable to detect CPU type" : "无法检测到CPU类型";
        chsrc_error (msg);
        exit (Exit_UserCause);
    }
  return ret;
#else

  bool exist;

  exist = chsrc_check_program_quietly ("arch");
  if (exist)
    {
      ret = xy_run ("arch", 0);
      return ret;
    }

  exist = chsrc_check_program_quietly ("uname");
  if (exist)
    {
      ret = xy_run ("uname -m", 0);
      return ret;
    }
  else
    {
      msg = ENGLISH ? "Unable to detect CPU type" : "无法检测到CPU类型";
      chsrc_error (msg);
      exit (Exit_UserCause);
    }
#endif
}


static int
chsrc_get_cpucore ()
{
  int cores = 2;

#ifdef XY_Build_For_Windows
  SYSTEM_INFO info;
  GetSystemInfo (&info);
  DWORD num = info.dwNumberOfProcessors;
  cores = (int)num;
#else
  long num = sysconf(_SC_NPROCESSORS_ONLN);
  cores = (int)num;
#endif

  return cores;
}
