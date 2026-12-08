/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_dish(os_almalinux, "alma/almalinux");

void
os_almalinux_prepare ()
{
  chef_prep_this_dish (os_almalinux, s);

  chef_set_recipe_created_on   (this, "2024-06-12");
  chef_set_recipe_last_updated (this, "2025-08-22");

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 1, "@Yangmoooo");

  chef_set_os_scope (this);
  chef_deny_english(this);
  chef_allow_user_define(this);

  chef_set_note(this, NULL, NULL);

  def_sources_begin()
  {&UpstreamProvider, "http://repo.almalinux.org/almalinux",  DelegateToUpstream},
  {&Ali,              "https://mirrors.aliyun.com/almalinux", FeedByPrepare},
  {&Volcengine,       "https://mirrors.volces.com/almalinux", FeedByPrepare},
  {&Sjtug_Zhiyuan,    "https://mirrors.sjtug.sjtu.edu.cn/almalinux", FeedByPrepare},
  {&Zju,              "https://mirrors.zju.edu.cn/almalinux",        FeedByPrepare},
  {&Nju,              "https://mirror.nju.edu.cn/almalinux",         FeedByPrepare}
  def_sources_end()

#define link "/9.6/isos/x86_64/AlmaLinux-9-latest-x86_64-minimal.iso"
  chef_set_rest_smURL_with_postfix (this, link);
  chef_set_provider_smURL (&UpstreamProvider, "https://raw.repo.almalinux.org/almalinux" link);
#undef link
}

/**
 * @consult: https://developer.aliyun.com/mirror/almalinux
 */
void
os_almalinux_setsrc (char *option)
{
  chsrc_ensure_root ();

  chsrc_use_this_source (os_almalinux);

  char *cmd = xy_strcat (3,
    "sed -e 's|^mirrorlist=|#mirrorlist=|g' -e 's|^#\\s*baseurl=https://repo.almalinux.org/almalinux|baseurl=", source.url, "|g'  -i.bak  /etc/yum.repos.d/almalinux*.repo");

  chsrc_run (cmd, RunOpt_Default);
  chsrc_run ("dnf makecache", RunOpt_No_Last_New_Line);

  chsrc_determine_chgtype (ChgType_Auto);
  chsrc_conclude (&source);
}
