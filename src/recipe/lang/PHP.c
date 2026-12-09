/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(pl_php, "php/composer");

void
pl_php_prepare ()
{
  recipe_prepare_this (pl_php, gs);

  recipe_set_created_on   (this, "2023-08-30");
  recipe_set_last_updated (this, "2025-08-24");
  recipe_set_revision_times (this, 3);

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 1, "@hezonglun");

  recipe_set_scope_cap (this, ProjectScope, ScopeCap_Unknown);
  recipe_set_scope_cap (this, UserScope,    ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, SystemScope,  ScopeCap_Unknown);
  recipe_set_default_scope (this, UserScope);

  recipe_deny_english(this);
  recipe_allow_user_define(this);

  def_sources_begin()
  {&UpstreamProvider, "https://packagist.org/", DelegateToUpstream},
  {&Ali,              "https://mirrors.aliyun.com/composer/",     DelegateToMirror},
  {&Tencent,          "https://mirrors.tencent.com/composer/",    DelegateToMirror},
  // {&Tencent_Intra, "https://mirrors.tencentyun.com/composer/", DelegateToMirror},
  {&Huawei,           "https://mirrors.huaweicloud.com/repository/php/", DelegateToMirror}
  def_sources_end()
}


void
pl_php_check_cmd ()
{
  chsrc_MUST_exist_program ("composer");
}

/**
 * 已在Windows上测试通过，待其他平台PHP用户确认
 */
void
pl_php_getsrc (char *option)
{
  pl_php_check_cmd ();
  chsrc_run ("composer config -g repositories", RunOpt_Default);
}

/**
 * @consult https://developer.aliyun.com/composer
 */
void
pl_php_setsrc (char *option)
{
  pl_php_check_cmd ();

  chsrc_use_this_source (pl_php);

  char *where = " -g ";
  if (chsrc_in_project_scope_mode())
    {
      where = " ";
    }

  char *cmd = xy_strcat (4, "composer config", where, "repo.packagist composer ", source.url);
  chsrc_run (cmd, RunOpt_Default);

  chsrc_conclude (&source);
}
