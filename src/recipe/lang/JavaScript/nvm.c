/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(pl_nvm, "nvm");

void
pl_nvm_prepare (void)
{
  recipe_prepare_this (pl_nvm, gsr);

  recipe_set_created_on   (this, "2024-09-23");
  recipe_set_last_updated (this, "2025-06-19");
  recipe_set_revision_times (this, 1);

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 0);

  recipe_set_scope_cap (this, ProjectScope, ScopeCap_Unknown);
  recipe_set_scope_cap (this, UserScope,    ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, SystemScope,  ScopeCap_Unable);
  recipe_set_default_scope (this, UserScope);

  recipe_allow_english(this);
  recipe_allow_user_define(this);

  recipe_set_note (this, "nvm 不支持 Fish shell", "nvm does not support Fish");

  target_use_other_target_sources (this, &pl_nodejs_binary_target);
}


void
pl_nvm_getsrc (char *option)
{
  chsrc_view_env ("NVM_NODEJS_ORG_MIRROR", NULL);
}


/**
 * @consult https://github.com/nvm-sh/nvm?tab=readme-ov-file#use-a-mirror-of-node-binaries
 * @consult https://mirrors.tuna.tsinghua.edu.cn/help/nodejs-release/
 * @issue   https://github.com/RubyMetric/chsrc/issues/81
 *
 * @note nvm 不支持 Fish
 */
void
pl_nvm_setsrc (char *option)
{
  Source source = chsrc_yield_source_and_confirm (&pl_nodejs_binary_target, option);

  char *w = xy_strcat (3, "export NVM_NODEJS_ORG_MIRROR=", source.url, "\n");

  char *zshrc  = xy_zshrc;
  char *bashrc = xy_bashrc;

  chsrc_MUST_append_to_file (w, bashrc);

  if (xy_file_exist (zshrc))
    {
      chsrc_MUST_append_to_file (w, zshrc);
    }

  chsrc_determine_chgtype (ChgType_Auto);
  chsrc_conclude (&source);
}


void
pl_nvm_resetsrc (char *option)
{
  // pl_nvm_setsrc (ChgType_Reset);
  chsrc_error ("暂不支持对 nvm 重置");
  exit (Exit_Unsupported);
}
