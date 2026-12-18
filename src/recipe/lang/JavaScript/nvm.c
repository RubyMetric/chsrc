/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(pl_nvm, "nvm");

static void
pl_nvm_check_platform (void)
{
  if (xy.on_windows)
    {
      char *msg = ENGLISH
        ? "Official nvm (nvm-sh) is only supported on POSIX systems; on Windows (nvm-windows), use `nvm node_mirror <url>` instead"
        : "官方 nvm (nvm-sh) 仅支持 POSIX 环境；Windows 下的 nvm-windows 机制不同，请使用 `nvm node_mirror <url>` 命令";
      chsrc_error (msg);
      exit (Exit_Unsupported);
    }
}

void
pl_nvm_prepare (void)
{
  recipe_prepare_this (pl_nvm, gsr);

  recipe_set_created_on   (this, "2024-09-23");
  recipe_set_last_updated (this, "2026-12-15");
  recipe_set_revision_times (this, 2);

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 1, "@Mikachu2333");

  recipe_set_scope_cap (this, ProjectScope, ScopeCap_Unable);
  recipe_set_scope_cap (this, UserScope,    ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, SystemScope,  ScopeCap_Able_And_Implemented);
  recipe_set_default_scope (this, UserScope);

  recipe_allow_english(this);
  recipe_allow_user_define(this);

  recipe_set_note (this, "nvm-sh 原生不支持 Fish，Windows 上的 nvm-windows 使用不同的换源方式",
                         "nvm-sh lacks native Fish support. nvm-windows uses a different mirror setting");

  target_use_other_target_sources (this, &pl_nodejs_binary_target);
}


void
pl_nvm_getsrc (char *option)
{
  pl_nvm_check_platform ();
  chsrc_get_env ("NVM_NODEJS_ORG_MIRROR", NULL);
}


/**
 * @consult https://github.com/nvm-sh/nvm?tab=readme-ov-file#use-a-mirror-of-node-binaries
 * @consult https://mirrors.tuna.tsinghua.edu.cn/help/nodejs-release/
 * @issue   https://github.com/RubyMetric/chsrc/issues/81
 */
void
pl_nvm_setsrc (char *option)
{
  pl_nvm_check_platform ();
  Source source = chsrc_yield_source_and_confirm (&pl_nodejs_binary_target, option);

  char *url = hp_remove_trailing_slash (source.url);
  chsrc_set_env ("NVM_NODEJS_ORG_MIRROR", url);
  free (url);

  chsrc_determine_chgtype (ChgType_Auto);
  chsrc_conclude (&source);
}


void
pl_nvm_resetsrc (char *option)
{
  pl_nvm_check_platform ();

  chsrc_set_env ("NVM_NODEJS_ORG_MIRROR", NULL);

  chsrc_determine_chgtype (ChgType_Reset);
  chsrc_conclude (NULL);
}
