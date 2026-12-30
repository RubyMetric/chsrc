/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * 由于Rye已经有后继uv了，所以我们不把该管理器纳入Python group中
 * ------------------------------------------------------------*/

def_target(pl_rye, "rye");

void
pl_rye_prepare (void)
{
  recipe_prepare_this (pl_rye, gsr);

  recipe_set_created_on   (this, "2024-12-06");
  recipe_set_last_updated (this, "2026-12-30");
  recipe_set_revision_times (this, 4);

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 0);

  recipe_set_scope_cap (this, ProjectScope, ScopeCap_Unknown);
  recipe_set_scope_cap (this, UserScope,    ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, SystemScope,  ScopeCap_Unable);
  recipe_set_default_scope (this, UserScope);

  recipe_allow_english(this);
  recipe_allow_user_define(this);

  target_use_other_target_sources (this, &pl_pypi_target);
}

char *
pl_py_find_rye_config ()
{
  char *buf = xy_run ("rye config --show-path", 0);
  char *rye_config = xy_normalize_path (buf);

  return rye_config;
}



void
pl_rye_getsrc (char *option)
{
  char *rye_config = pl_py_find_rye_config ();
  chsrc_note2 (xy_strcat (3, "请查看 ", rye_config, " 配置文件中的 [[sources]] 节内容"));
}


/**
 * @consult https://github.com/TrueObject/chsrc/issues/127
 */
void
pl_rye_setsrc (char *option)
{
  /* 并不在 Python combo 中，所以不考虑 target group mode 情况，仅使用 PyPI 提供的源 */
  Source source = chsrc_yield_source_and_confirm (&pl_pypi_target, option);

  const char *content = RAWSTR_pl_py_rye_config;

  content = xy_str_gsub (content, "@1@", source.mirror->abbr);
  content = xy_str_gsub (content, "@2@", source.url);

  char *rye_config = pl_py_find_rye_config ();
  chsrc_note2 (xy_strcat (3, "请在配置文件 ", rye_config, " 中添加:"));
  println (content);

  chsrc_determine_chgtype (ChgType_Manual);
  chsrc_conclude (&source);
}


void
pl_rye_resetsrc (char *option)
{
  pl_rye_setsrc (option);
}
