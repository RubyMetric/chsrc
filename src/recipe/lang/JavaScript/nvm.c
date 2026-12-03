/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_dish(pl_nvm, "nvm");

void
pl_nvm_prepare (void)
{
  chef_prep_this_dish (pl_nvm, gsr);

  chef_set_recipe_created_on   (this, "2024-09-23");
  chef_set_recipe_last_updated (this, "2025-06-19");

  chef_set_chefs (this, 1, "@ccmywish");
  chef_set_sauciers (this, 0);

  chef_set_scope_cap (this, ProjectScope, ScopeCap_Unknown);
  chef_set_scope_cap (this, UserScope,    ScopeCap_Able_And_Implemented);
  chef_set_scope_cap (this, SystemScope,  ScopeCap_Unable);
  chef_set_default_scope (this, UserScope);

  chef_allow_english(this);
  chef_allow_user_define(this);

  chef_set_note (this, "nvm 不支持 Fish shell", "nvm does not support Fish");

  chef_use_other_dish_sources (this, &pl_nodejs_binary_dish);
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
  Source_t source = chsrc_yield_source_and_confirm (&pl_nodejs_binary_dish, option);

  char *w = xy_strcat (3, "export NVM_NODEJS_ORG_MIRROR=", source.url, "\n");

  char *zshrc  = xy_zshrc;
  char *bashrc = xy_bashrc;

  if (!chsrc_append_to_file (w, bashrc)) exit (Exit_UserCause);

  if (xy_file_exist (zshrc))
    {
      if (!chsrc_append_to_file (w, zshrc)) exit (Exit_UserCause);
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
