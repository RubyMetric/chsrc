/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(pl_pdm, "pdm");

void
pl_pdm_prepare (void)
{
  recipe_prepare_this (pl_pdm, gsr);

  recipe_set_created_on   (this, "2024-06-05");
  recipe_set_last_updated (this, "2026-12-09");
  recipe_set_revision_times (this, 6);

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 0);

  recipe_set_scope_cap (this, ProjectScope, ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, UserScope,    ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, SystemScope,  ScopeCap_Unable);
  recipe_set_default_scope (this, UserScope);

  recipe_allow_english(this);
  recipe_allow_user_define(this);

  target_use_other_target_sources (this, &pl_pypi_target);
}


void
pl_pdm_getsrc (char *option)
{
  if (chsrc_check_program_quietly_when_exist("pdm"))
    {
      // @HELP 不加 --global 时，会检测到本项目的配置吗？
      // 如果不行的话，就要分别改成 --global 和 --local
      char *cmd = "pdm config pypi.url";
      chsrc_run (cmd, RunOpt_Default);
    }
}


/**
 * @consult https://github.com/RubyMetric/chsrc/issues/19
 */
void
pl_pdm_setsrc (char *option)
{
  if (!chsrc_check_program_quietly_when_exist("pdm"))
    {
      // 不要退出程序，会影响 combo target 的完整执行
      return;
    }

  Source source = chsrc_yield_source_and_confirm (&pl_pypi_target, option);

  char *cmd = NULL;

  if (chsrc_in_project_scope_mode())
    cmd = xy_2strcat ("pdm config --local pypi.url ", source.url);
  else
    cmd = xy_2strcat ("pdm config --global pypi.url ", source.url);

  chsrc_run (cmd, RunOpt_No_Last_New_Line);

  chsrc_determine_chgtype (ChgType_Auto);
  chsrc_conclude (&source);
}

void
pl_pdm_resetsrc (char *option)
{
  pl_pdm_setsrc (option);
}
