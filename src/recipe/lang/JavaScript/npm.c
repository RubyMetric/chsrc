/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(pl_npm, "npm");

void
pl_npm_prepare (void)
{
  recipe_prepare_this (pl_npm, gsr);

  recipe_set_created_on   (this, "2023-08-30");
  recipe_set_last_updated (this, "2026-08-12");
  recipe_set_revision_times (this, 3);

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 1, "@MrWillCom");

  recipe_set_scope_cap (this, ProjectScope, ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, UserScope,    ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, SystemScope,  ScopeCap_Unable);
  recipe_set_default_scope (this, UserScope);

  recipe_allow_english(this);
  recipe_allow_user_define(this);

  def_sources_begin()
  {&UpstreamProvider, "https://registry.npmjs.org/",      FeedByPrepare}, /* @note 根据 pnpm 官网，有最后的斜线 */
  {&NpmMirror,        "https://registry.npmmirror.com/",  FeedByPrepare},
  {&Huawei,           "https://mirrors.huaweicloud.com/repository/npm/", FeedByPrepare},
  {&Tencent,          "https://mirrors.tencent.com/npm/", FeedByPrepare}
  def_sources_end()

  // 65MB 大小
  chef_set_rest_smURL_with_postfix (this, "@kenotron/100mb/-/100mb-100.0.0.tgz");
}


void
pl_npm_getsrc (char *option)
{
  chsrc_run ("npm config get registry", RunOpt_No_Last_New_Line);
}


/**
 * @consult https://npmmirror.com/
 */
void
pl_npm_setsrc (char *option)
{
  Source source = chsrc_yield_source (&pl_npm_target, option);
  if (chsrc_in_standalone_mode())
    chsrc_confirm_source(&source);

  char *cmd = NULL;

  if (chsrc_in_project_scope_mode())
    cmd = xy_2strcat ("npm config --location project set registry ", source.url);
  else
    cmd = xy_2strcat ("npm config set registry ", source.url);

  chsrc_run (cmd, RunOpt_No_Last_New_Line);

  if (chsrc_in_standalone_mode())
    {
      chsrc_determine_chgtype (ChgType_Auto);
      chsrc_conclude (&source);
    }
}


void
pl_npm_resetsrc (char *option)
{
  pl_npm_setsrc (option);
}
