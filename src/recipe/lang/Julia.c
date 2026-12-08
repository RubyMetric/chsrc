/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(pl_julia, "julia");

void
pl_julia_prepare ()
{
  recipe_prepare_this (pl_julia, gs);

  recipe_set_created_on   (this, "2023-08-31");
  recipe_set_last_updated (this, "2025-08-22");
  recipe_set_revision_times (this, 2);

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 1, "@hezonglun");

  recipe_set_scope_cap (this, ProjectScope, ScopeCap_Unknown);
  recipe_set_scope_cap (this, UserScope,    ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, SystemScope,  ScopeCap_Unknown);
  recipe_set_default_scope (this, UserScope);

  recipe_allow_english(this);
  recipe_allow_user_define(this);

  def_sources_begin()
  {&UpstreamProvider, "https://pkg.julialang.org", DelegateToUpstream},
  {&Pku,              "https://mirrors.pku.edu.cn/julia", DelegateToMirror},
  {&Nju,              "https://mirror.nju.edu.cn/julia",   DelegateToMirror},
  {&Iscas,            "https://mirror.iscas.ac.cn/julia",  DelegateToMirror}
  def_sources_end()
}

#define PL_Julia_Config "~/.julia/config/startup.jl"

/**
 * Julia的换源可以通过两种方式
 * 1. 写入 startup.jl
 * 2. 使用环境变量
 *
 * 我们采用第一种
 */
void
pl_julia_getsrc (char *option)
{
  chsrc_view_file (PL_Julia_Config);
}

/**
 * @consult
 *  1. https://help.mirrors.cernet.edu.cn/julia/
 *  2. https://docs.julialang.org/en/v1/manual/command-line-interface/#Startup-file
 */
void
pl_julia_setsrc (char *option)
{
  chsrc_use_this_source (pl_julia);

  char *w = xy_strcat (3, "ENV[\"JULIA_PKG_SERVER\"] = \"", source.url, "\"");

  chsrc_MUST_append_to_file (w, PL_Julia_Config);

  chsrc_conclude (&source);
}
