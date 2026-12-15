/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(wr_guix, "guix");

void
wr_guix_prepare ()
{
  recipe_prepare_this (wr_guix, s);

  recipe_set_created_on   (this, "2023-09-11");
  recipe_set_last_updated (this, "2025-08-09");
  recipe_set_revision_times (this, 1);

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 0);

  recipe_set_scope_cap (this, ProjectScope, ScopeCap_Unable);
  recipe_set_scope_cap (this, UserScope,    ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, SystemScope,  ScopeCap_Unable);
  recipe_set_default_scope (this, UserScope);

  recipe_deny_english(this);
  recipe_allow_user_define(this);

  recipe_set_note (this, "目前只有一个源, guixcn 的源不知道是否可用",
                       "Currently only one source available, guixcn source availability unknown");

  def_sources_begin()
  {&UpstreamProvider, "https://git.savannah.gnu.org/git/guix.git", DelegateToUpstream},
  {&Sjtug_Zhiyuan,    "https://mirror.sjtu.edu.cn/git/guix.git", DelegateToMirror}
  def_sources_end()
}


/**
 * @consult https://mirrors.sjtug.sjtu.edu.cn/docs/guix
 */
void
wr_guix_setsrc (char *option)
{
  chsrc_use_this_source (wr_guix);

  char *file =  xy_strcat (3, "(list (channel\n"
                               "       (inherit (car %default-channels))\n"
                               "       (url \"", source.url, "\")))");

  chsrc_note2 ("为防止扰乱配置文件，请手动写入以下内容到 ~/.config/guix/channels.scm 文件中");
  p(file);

  chsrc_determine_chgtype (ChgType_Manual);
  chsrc_conclude (&source);
}
