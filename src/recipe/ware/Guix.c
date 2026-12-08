/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_dish(wr_guix, "guix");

void
wr_guix_prepare ()
{
  chef_prep_this_dish (wr_guix, s);

  chef_set_recipe_created_on   (this, "2023-09-11");
  chef_set_recipe_last_updated (this, "2025-08-09");

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 0);

  chef_set_scope_cap (this, ProjectScope, ScopeCap_Unable);
  chef_set_scope_cap (this, UserScope,    ScopeCap_Able_And_Implemented);
  chef_set_scope_cap (this, SystemScope,  ScopeCap_Unable);
  chef_set_default_scope (this, UserScope);

  chef_deny_english(this);
  chef_allow_user_define(this);

  chef_set_note (this, "目前只有一个源, guixcn 的源不知道是否可用",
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
