/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(os_anolis, "anolis/openanolis");

void
os_anolis_prepare ()
{
  recipe_prepare_this (os_anolis, s);

  recipe_set_created_on   (this, "2023-09-24");
  recipe_set_last_updated (this, "2025-08-10");
  recipe_set_revision_times (this, 1);

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 0);

  recipe_set_OS_scope (this);
  recipe_deny_english(this);
  recipe_allow_user_define(this);

  recipe_set_note(this, NULL, NULL);

  def_sources_begin()
  {&UpstreamProvider, "https://mirrors.openanolis.cn/anolis", DelegateToUpstream},
  {&Ali,              "https://mirrors.aliyun.com/anolis",  DelegateToMirror},
  {&Hust,             "https://mirrors.hust.edu.cn/anolis", DelegateToMirror}
  def_sources_end()
}


/**
 * @consult: https://mirrors.hust.edu.cn/docs/anolis
 */
void
os_anolis_setsrc (char *option)
{
  chsrc_MUST_be_root ();

  chsrc_use_this_source (os_anolis);

  char *cmd = xy_strcat (3, "sed -i.bak -E 's|https?://(mirrors\\.openanolis\\.cn/anolis)|", source.url, "|g' /etc/yum.repos.d/*.repo");
  chsrc_run (cmd, RunOpt_Default);

  chsrc_run ("dnf makecache", RunOpt_Default);
  chsrc_run ("dnf update", RunOpt_No_Last_New_Line);

  chsrc_determine_chgtype (ChgType_Untested);
  chsrc_conclude (&source);
}
