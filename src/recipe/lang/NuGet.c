/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(pl_nuget, "nuget/net/.net/dotnet");

void
pl_nuget_prepare ()
{
  recipe_prepare_this (pl_nuget, gs);

  recipe_set_created_on   (this, "2023-09-10");
  recipe_set_last_updated (this, "2025-08-10");
  recipe_set_revision_times (this, 1);

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 0);

  recipe_set_scope_cap (this, ProjectScope, ScopeCap_Unknown);
  recipe_set_scope_cap (this, UserScope,    ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, SystemScope,  ScopeCap_Unknown);
  recipe_set_default_scope (this, UserScope);

  recipe_deny_english(this);
  recipe_allow_user_define(this);

  def_sources_begin()
  {&UpstreamProvider, "https://www.nuget.org/api/v3/", DelegateToUpstream},
  {&Huawei,           "https://mirrors.huaweicloud.com/repository/nuget/v3", DelegateToMirror}
  def_sources_end()
}


void
pl_nuget_getsrc (char *option)
{
  chsrc_error ("暂时无法查看NuGet源，若有需求，请提交issue");
}


/**
 * 暂时未实现该换源功能，可参照 https://mirrors.huaweicloud.com/mirrorDetail/5ebf85de07b41baf6d0882ab?mirrorName=nuget&catalog=language
 */
void
pl_nuget_setsrc (char *option)
{
  chsrc_error ("暂时无法为NuGet换源，若有需求，请提交issue");
}
