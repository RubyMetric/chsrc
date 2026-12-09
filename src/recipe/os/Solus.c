/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(os_solus, "solus");

void
os_solus_prepare ()
{
  recipe_prepare_this (os_solus, s);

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
  {&UpstreamProvider, "https://packages.getsol.us/shannon/eopkg-index.xml.xz", DelegateToUpstream},
  {&Tuna,             "https://mirrors.tuna.tsinghua.edu.cn/solus/packages/shannon/eopkg-index.xml.xz", DelegateToMirror},
  {&Bfsu,             "https://mirrors.bfsu.edu.cn/solus/packages/shannon/eopkg-index.xml.xz", DelegateToMirror},
  {&Nju,              "https://mirror.nju.edu.cn/solus/packages/shannon/eopkg-index.xml.xz", DelegateToMirror}
  def_sources_end()
}


/**
 * @consult https://help.mirrors.cernet.edu.cn/solus/
 */
void
os_solus_setsrc (char *option)
{
  chsrc_MUST_be_root ();

  chsrc_use_this_source (os_solus);

  char *cmd = xy_2strcat ("eopkg add-repo Solus ", source.url);
  chsrc_run (cmd, RunOpt_Default);

  chsrc_determine_chgtype (ChgType_Auto);
  chsrc_conclude (&source);
}
