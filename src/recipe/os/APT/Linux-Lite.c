/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(os_linuxlite, "linuxlite");

void
os_linuxlite_prepare ()
{
  recipe_prepare_this (os_linuxlite, gsr);

  recipe_set_created_on   (this, "2023-09-29");
  recipe_set_last_updated (this, "2025-08-10");
  recipe_set_revision_times (this, 1);

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 1, "@Yangmoooo");

  recipe_set_OS_scope (this);

  recipe_deny_english(this);
  recipe_allow_user_define(this);

  recipe_set_note(this, NULL, NULL);

  def_sources_begin()
  {&UpstreamProvider, "http://repo.linuxliteos.com/linuxlite/",    DelegateToUpstream},
  {&MirrorZ,          "https://mirrors.cernet.edu.cn/linuxliteos/",    DelegateToMirror},
  {&Sjtug_Zhiyuan,    "https://mirrors.sjtug.sjtu.edu.cn/linuxliteos/", DelegateToMirror},
  {&Nju,              "https://mirror.nju.edu.cn/linuxliteos/",         DelegateToMirror}
  def_sources_end()
}


void
os_linuxlite_getsrc (char *option)
{
  chsrc_view_file (OS_Apt_SourceList);
}

/**
 * @consult https://help.mirrors.cernet.edu.cn/linuxliteos/
 */
void
os_linuxlite_setsrc (char *option)
{
  chsrc_MUST_be_root ();

  chsrc_use_this_source (os_linuxlite);

  chsrc_backup (OS_Apt_SourceList);

  char *cmd = xy_strcat (3, "sed -E -i 's@https?://.*/.*/?@", source.url, "@g' " OS_Apt_SourceList);

  chsrc_run ("apt-get update", RunOpt_No_Last_New_Line);

  chsrc_determine_chgtype (ChgType_Auto);
  chsrc_conclude (&source);
}


void
os_linuxlite_resetsrc (char *option)
{
  os_linuxlite_setsrc (option);
}
