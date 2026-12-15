/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * Trisquel基于Ubuntu开发，不含任何专有软件及专有固件，内核使用 Linux-libre
 * ------------------------------------------------------------*/

def_target(os_trisquel, "trisquel");

void
os_trisquel_prepare ()
{
  recipe_prepare_this (os_trisquel, gsr);

  recipe_set_created_on   (this, "2023-09-29");
  recipe_set_last_updated (this, "2025-08-10");
  recipe_set_revision_times (this, 1);

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 0);

  recipe_set_OS_scope (this);

  recipe_deny_english(this);
  recipe_allow_user_define(this);

  recipe_set_note(this, NULL, NULL);

  def_sources_begin()
  {&UpstreamProvider, "http://archive.trisquel.info/trisquel/", DelegateToUpstream},
  {&MirrorZ,          "https://mirrors.cernet.edu.cn/trisquel/", DelegateToMirror},
  {&Ali,              "https://mirrors.aliyun.com/trisquel/",    DelegateToMirror},
  {&Nju,              "https://mirror.nju.edu.cn/trisquel/",     DelegateToMirror},
  {&Ustc,             "https://mirrors.ustc.edu.cn/trisquel/",   DelegateToMirror},
  {&Iscas,            "https://mirror.iscas.ac.cn/trisquel/",    DelegateToMirror}
  def_sources_end()
}


void
os_trisquel_getsrc (char *option)
{
  chsrc_view_file (OS_Apt_SourceList);
}


/**
 * @consult https://help.mirrors.cernet.edu.cn/trisquel/
 */
void
os_trisquel_setsrc (char *option)
{
  chsrc_MUST_be_root ();

  chsrc_use_this_source (os_trisquel);

  chsrc_backup (OS_Apt_SourceList);

  char *cmd = xy_strcat (3, "sed -E -i 's@https?://.*/trisquel/?@", source.url, "@g' /etc/apt/sources.list");

  chsrc_run (cmd, RunOpt_Default);
  chsrc_run ("apt-get update", RunOpt_No_Last_New_Line);

  chsrc_determine_chgtype (ChgType_Untested);
  chsrc_conclude (&source);
}


void
os_trisquel_resetsrc (char *option)
{
  os_trisquel_setsrc (option);
}
