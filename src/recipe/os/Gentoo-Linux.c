/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(os_gentoo, "gentoo");

void
os_gentoo_prepare ()
{
  recipe_prepare_this (os_gentoo, s);

  recipe_set_created_on   (this, "2023-09-05");
  recipe_set_last_updated (this, "2025-08-10");
  recipe_set_revision_times (this, 1);

  recipe_set_authors (this, 1, "@G_I_Y");
  recipe_set_contributors (this, 1, "@ccmywish");

  recipe_set_OS_scope (this);

  recipe_allow_english(this);
  recipe_deny_user_define(this);

  recipe_set_note(this, NULL, NULL);

  def_sources_begin()
  {&UpstreamProvider, "rsync://rsync.gentoo.org/gentoo-portage", DelegateToUpstream},
  {&Ali,              "mirrors.aliyun.com", DelegateToMirror},
  {&Bfsu,             "mirrors.bfsu.edu.cn", DelegateToMirror},
  {&Ustc,             "mirrors.ustc.edu.cn", DelegateToMirror},
  {&Tuna,             "mirrors.tuna.tsinghua.edu.cn", DelegateToMirror},
  {&Tencent,          "mirrors.tencent.com", DelegateToMirror}
  def_sources_end()
}


/**
 * HELP: 未经测试
 */
void
os_gentoo_setsrc (char *option)
{
  chsrc_MUST_be_root ();

  chsrc_use_this_source (os_gentoo);

  chsrc_backup ("/etc/portage/repos.conf/gentoo.conf");

  char *cmd = xy_strcat (3, "sed -i \"s#rsync://.*/gentoo-portage#rsync://",
                             source.url,
                            "gentoo-portage#g");
  chsrc_run (cmd, RunOpt_Default);

  char *w = xy_strcat (3, "GENTOO_MIRRORS=\"https://", source.url, "gentoo\"\n");

  chsrc_MUST_append_to_file (w, "/etc/portage/make.conf");

  chsrc_determine_chgtype (ChgType_Untested);
  chsrc_conclude (&source);
}
