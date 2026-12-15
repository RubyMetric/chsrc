/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(os_manjaro, "manjaro");

void
os_manjaro_prepare ()
{
  recipe_prepare_this (os_manjaro, s);

  recipe_set_created_on   (this, "2023-09-06");
  recipe_set_last_updated (this, "2025-08-10");
  recipe_set_revision_times (this, 1);

  recipe_set_authors (this, 1, "@G_I_Y");
  recipe_set_contributors (this, 0);

  recipe_set_OS_scope (this);
  recipe_deny_english(this);
  recipe_deny_user_define(this);

  def_sources_begin()
  {&UpstreamProvider, NULL, DelegateToUpstream}
  /* Manjaro uses GUI tool, no manual sources needed */
  def_sources_end()
}

/**
 * 似乎会弹出GUI，待确定
 */
void
os_manjaro_setsrc (char *option)
{
  chsrc_MUST_be_root ();
  char *cmd = "pacman-mirrors -i -c China -m rank";
  chsrc_run (cmd, RunOpt_Default);

  chsrc_run ("pacman -Syy", RunOpt_No_Last_New_Line);

  chsrc_conclude (NULL);
}
