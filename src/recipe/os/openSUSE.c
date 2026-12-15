/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(os_opensuse, "opensuse/opensuse-leap/opensuse-tumbleweed");

void
os_opensuse_prepare ()
{
  recipe_prepare_this (os_opensuse, s);

  recipe_set_created_on   (this, "2023-09-17");
  recipe_set_last_updated (this, "2025-08-10");
  recipe_set_revision_times (this, 6);

  recipe_set_authors (this, 2, "@ccmywish", "@G_I_Y");
  recipe_set_contributors (this, 0);

  recipe_set_OS_scope (this);

  recipe_deny_english(this);
  recipe_allow_user_define(this);

  recipe_set_note(this, NULL, NULL);

  def_sources_begin()
  {&UpstreamProvider, "https://download.opensuse.org/", DelegateToUpstream},
  {&Ali,              "https://mirrors.aliyun.com/opensuse", DelegateToMirror},
  {&Volcengine,       "https://mirrors.volces.com/opensuse", DelegateToMirror},
  {&Bfsu,             "https://mirrors.bfsu.edu.cn/opensuse", DelegateToMirror},
  {&Ustc,             "https://mirrors.ustc.edu.cn/opensuse", DelegateToMirror},
  {&Tuna,             "https://mirrors.tuna.tsinghua.edu.cn/opensuse", DelegateToMirror},
  {&Tencent,          "https://mirrors.tencent.com/opensuse", DelegateToMirror}
  def_sources_end()
}


/**
 * @consult https://mirrors.tuna.tsinghua.edu.cn/help/opensuse/
 */
void
os_opensuse_setsrc (char *option)
{
  // chsrc_MUST_be_root ();

  chsrc_use_this_source (os_opensuse);

  while (1) {
    chsrc_note2 ("请选择你的操作系统为:");
    printf ("%s",
      "1. openSUSE Leap\n"
      "2. openSUSE Tumbleweed\n"
      "\n"
      "==> ");

    int choice = 0;

    /* 接受到一个数字时返回1，非法为0，流结束为-1 */
    if (scanf ("%d", &choice) != 1)
      {
        /* 清除输入缓冲区 */
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF);
        chsrc_error2 ("输入无效！请输入数字");
        continue;
      }
    if (choice == 1)
      {
        char *script = xy_str_gsub (RAWSTR_os_openSUSE_leap_in_bash, "@url@", source.url);
        chsrc_run_as_bash_file (script);
        break;
      }
    if (choice == 2)
      {
        char *script = xy_str_gsub (RAWSTR_os_openSUSE_tumbleweed_in_bash, "@url@", source.url);
        chsrc_run_as_bash_file (script);
        break;
      }
    else
      {
        chsrc_error2 ("无效的选择，请输入 1 或 2 ");
      }
  }

  chsrc_determine_chgtype (ChgType_Untested);
  chsrc_conclude (&source);
}
