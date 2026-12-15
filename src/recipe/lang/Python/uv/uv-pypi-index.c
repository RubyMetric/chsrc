/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(pl_uv_pypi_index, "uv-pypi-index");

void
pl_uv_pypi_index_prepare (void)
{
  recipe_prepare_this (pl_uv_pypi_index, gsr);

  recipe_set_created_on   (this, "2024-12-11");
  recipe_set_last_updated (this, "2026-08-19");
  recipe_set_revision_times (this, 5);

  recipe_set_authors (this, 3, "@happy-game", "@LinRanAstra", "@Mikachu2333");
  recipe_set_contributors (this, 2, "@ccmywish", "@Kattos");

  recipe_set_scope_cap (this, ProjectScope, ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, UserScope,    ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, SystemScope,  ScopeCap_Able_But_Not_Implemented);
  recipe_set_default_scope (this, UserScope);

  recipe_allow_english(this);
  recipe_allow_user_define(this);

  target_use_other_target_sources (this, &pl_pypi_target);
}



void
pl_uv_pypi_index_getsrc (char *option)
{
  char *uv_config = pl_uv_find_uv_config ();

  if (!uv_config || !chsrc_check_file (uv_config))
    {
      if (!uv_config)
        chsrc_error2 ("无法获取 uv 配置文件路径");
      else
        chsrc_error2 ("未找到 uv 配置文件");
      return;
    }

  // uv.toml 与 pyproject.toml 均使用同一套受限 TOML 读取逻辑。
  char *content = chsrc_MUST_read_file (uv_config);

  bool pyproject = xy_str_end_with (uv_config, PL_uv_PyprojectConfigFile);
  const char *index_header = pyproject ? "[[tool.uv.index]]" : "[[index]]";

  char *url = pl_uv_toml_get_index_url (content, index_header);
  if (url)
    {
      println (url);
    }
  else
    {
      if (ENGLISH)
        chsrc_note2 ("No source configured in uv, showing default upstream source:");
      else
        chsrc_note2 ("uv 中未配置源，显示默认上游源：");
      Source default_source = chsrc_yield_source (&pl_pypi_target, "upstream");
      println (default_source.url);
    }
}



/**
 * chsrc set uv
 */
void
pl_uv_pypi_index_setsrc (char *option)
{
  char *uv_config = pl_uv_find_uv_config ();
  if (!uv_config)
    {
      chsrc_error2 ("无法获取 uv 配置文件路径");
      return;
    }

  XyStatError error;
  xy_stat_is_file (uv_config, &error);
  char *content = XY_Stat_Not_Found == error ? xy_strdup ("") : chsrc_MUST_read_file (uv_config);

  chsrc_use_this_source (pl_uv_pypi_index);

  bool pyproject = xy_str_end_with (uv_config, PL_uv_PyprojectConfigFile);
  const char *index_header = pyproject ? "[[tool.uv.index]]" : "[[index]]";
  const char *parent_table = pyproject ? "[tool.uv]" : NULL;

  char *updated = pl_uv_toml_replace_index_url (content, source.url, index_header, parent_table);

  chsrc_backup (uv_config);
  chsrc_MUST_overwrite_file (updated, uv_config);

  chsrc_determine_chgtype (ChgType_Auto);
  chsrc_conclude (&source);
}


void
pl_uv_pypi_index_resetsrc (char *option)
{
  pl_uv_pypi_index_setsrc (option);
}
