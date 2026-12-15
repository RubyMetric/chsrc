/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(pl_poetry, "poetry");

void
pl_poetry_prepare (void)
{
  recipe_prepare_this (pl_poetry, gsr);

  recipe_set_created_on   (this, "2024-08-08");
  recipe_set_last_updated (this, "2025-07-11");
  recipe_set_revision_times (this, 3);

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 0);

  /* Poetry 仅支持项目级换源 */
  recipe_set_scope_cap (this, ProjectScope, ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, UserScope,    ScopeCap_Unable);
  recipe_set_scope_cap (this, SystemScope,  ScopeCap_Unable);
  recipe_set_default_scope (this, ProjectScope);

  recipe_allow_english(this);
  recipe_allow_user_define(this);

  target_use_other_target_sources (this, &pl_pypi_target);
}

void
pl_poetry_getsrc (char *option)
{
  chsrc_note2 ("poetry换源情况: 请查看本项目 pyproject.toml 中 [[tool.poetry.source]]");
}


/**
 * @consult https://python-poetry.org/docs/repositories/#project-configuration
 */
void
pl_poetry_setsrc (char *option)
{
  Source source = chsrc_yield_source_and_confirm (&pl_pypi_target, option);

  char *cmd = xy_2strcat ("poetry source add my_mirror ", source.url);
  chsrc_run (cmd, RunOpt_No_Last_New_Line);

  chsrc_determine_chgtype (ChgType_Auto);
  chsrc_conclude (&source);
}


void
pl_poetry_resetsrc (char *option)
{
  pl_poetry_setsrc (option);
}
