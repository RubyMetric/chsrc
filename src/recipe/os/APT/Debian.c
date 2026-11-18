/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(os_debian, "debian");

void
os_debian_prepare ()
{
  recipe_prepare_this (os_debian, gsr);

  recipe_set_created_on   (this, "2023-09-02");
  recipe_set_last_updated (this, "2026-08-11");
  recipe_set_revision_times (this, 13);

  recipe_set_authors (this, 3, "@ccmywish", "@G_I_Y", "@daocoder");
  recipe_set_contributors (this, 2, "@Yangmoooo", "@wcbing");

  recipe_set_OS_scope (this);

  recipe_deny_english(this);
  recipe_allow_user_define(this);

  recipe_set_note(this, NULL, NULL);

  def_sources_begin()
  {&UpstreamProvider, "http://deb.debian.org/debian",          FeedByPrepare},
  {&MirrorZ,          "https://mirrors.cernet.edu.cn/debian",  FeedByPrepare},
  {&Ali,              "https://mirrors.aliyun.com/debian", FeedByPrepare},
  {&Volcengine,       "https://mirrors.volces.com/debian", FeedByPrepare},
  {&Bfsu,             "https://mirrors.bfsu.edu.cn/debian", FeedByPrepare},
  {&Ustc,             "https://mirrors.ustc.edu.cn/debian", FeedByPrepare},
  {&Tuna,             "https://mirrors.tuna.tsinghua.edu.cn/debian", FeedByPrepare},
  {&Tencent,          "https://mirrors.tencent.com/debian", FeedByPrepare}

  // {&Tencent_Intra, "https://mirrors.tencentyun.com/debian", FeedByPrepare},

  /* 不启用原因：过慢 */
  // {&Netease,     "https://mirrors.163.com/debian", FeedByPrepare},

  /* 不启用原因：过慢 */
  // {&Sohu,        "https://mirrors.sohu.com/debian", FeedByPrepare}
  def_sources_end()

  chef_set_rest_smURL_with_postfix (this, "/dists/bookworm/main/Contents-all.gz");
}


void
os_debian_getsrc (char *option)
{
  if (chsrc_check_file (OS_Debian_SourceList_DEB822))
    {
      chsrc_view_file (OS_Debian_SourceList_DEB822);
      return;
    }

  if (chsrc_check_file (OS_Debian_old_SourceList))
    {
      chsrc_view_file (OS_Debian_old_SourceList);
      return;
    }

  char *msg = ENGLISH ? "Source list file missing! However, you can still run `chsrc set debian` to add and use new sources"
                      : "缺少源配置文件！但仍可直接通过 chsrc set debian 来添加使用新的源";
  chsrc_error2 (msg);
  return;
}


static bool
os_debian_does_old_sourcelist_use_cdrom (void)
{
  /* 我们只检查旧版sourcelist，因为 common.h 中的填充只支持旧版 */
  char *cmd = xy_2strcat ("grep -q '^deb cdrom:' ", OS_Debian_old_SourceList);
  int ret = xy_run_get_status (cmd);
  bool use_cdrom = ret == 0;

  return use_cdrom;
}


void
os_debian_setsrc_for_deb822 (char *option)
{
  chsrc_use_this_source (os_debian);

  check_https_support (&source);

  chsrc_backup (OS_Debian_SourceList_DEB822);

  char *cmd = xy_strcat (3, "sed -E -i 's@https?://.*/debian/?@", source.url, "@g' " OS_Debian_SourceList_DEB822);
  chsrc_run (cmd, RunOpt_Default);

  /* debian-security 源和其他源不一样 */
  cmd = xy_strcat (3, "sed -E -i 's@https?://.*/debian-security/?@", source.url, "-security@g' " OS_Debian_SourceList_DEB822);
  chsrc_run (cmd, RunOpt_Default);

  /* 清理 sources.list.d/ 下旧格式 deb-src.list 等残留的官方源 (deb.debian.org) */
  chsrc_backup (OS_Apt_SourceList_D "deb-src.list");
  cmd = xy_strcat (3,
    "find " OS_Apt_SourceList_D " -name '*.list' -exec sed -i -E 's@https?://deb\\.debian\\.org/debian(-security)?@",
    source.url, "\\1@g' {} +");
  chsrc_run (cmd, RunOpt_Dont_Abort_On_Failure);

  chsrc_run ("apt-get update", RunOpt_No_Last_New_Line);

  chsrc_determine_chgtype (ChgType_Auto);
  chsrc_conclude (&source);
}


void
os_debian_setsrc (char *option)
{
  chsrc_MUST_be_root ();

  if (chsrc_check_file (OS_Debian_SourceList_DEB822))
    {
      chsrc_note2 ("将基于新格式(DEB822)换源");
      os_debian_setsrc_for_deb822 (option);
      return;
    }

  chsrc_alert2 ("将基于旧格式(非DEB822)换源");

  /* Docker环境下，Debian镜像可能不存在该文件 */
  bool sourcelist_exist = ensure_debian_or_ubuntu_old_sourcelist (OS_Is_Debian_Literally, false);

  /**
   * 处理带有CDROM源的sourcelist
   *
   * https://github.com/RubyMetric/chsrc/issues/185#issuecomment-2746072917
   */
  if (sourcelist_exist)
    {
      bool use_cdrom = os_debian_does_old_sourcelist_use_cdrom();
      if (use_cdrom)
        {
          chsrc_backup (OS_Debian_old_SourceList);
          if (!chsrc_delete_file (OS_Debian_old_SourceList))
            exit (Exit_UserCause);

          if (chsrc_in_dry_run_mode())
            chsrc_warn2 ("Dry Run: 旧版源配置文件中使用了 CDROM 源，实际运行时将备份并删除该配置文件，重新配置");
          else
            chsrc_warn2 ("旧版源配置文件中使用了 CDROM 源，已删除(但备份)该配置文件，重新配置");

          /* 现在的情况是：系统中已经没有配置文件了（Dry Run 下仅模拟） */
          sourcelist_exist = ensure_debian_or_ubuntu_old_sourcelist (OS_Is_Debian_Literally, chsrc_in_dry_run_mode());
        }
    }

  chsrc_use_this_source (os_debian);

  check_https_support (&source);

  /* 不存在的时候，用的是我们生成的用来填充占位的无效文件，不要备份 */
  if (sourcelist_exist)
    {
      chsrc_backup (OS_Debian_old_SourceList);
    }

  char *cmd = xy_strcat (3, "sed -E -i \'s@https?://.*/debian/?@", source.url, "@g\' " OS_Debian_old_SourceList);

  chsrc_run (cmd, RunOpt_Default);

  /* 清理 sources.list.d/ 下旧格式 deb-src.list 等残留的官方源 (deb.debian.org) */
  chsrc_backup (OS_Apt_SourceList_D "deb-src.list");
  cmd = xy_strcat (3,
    "find " OS_Apt_SourceList_D " -name '*.list' -exec sed -i -E 's@https?://deb\\.debian\\.org/debian(-security)?@",
    source.url, "\\1@g' {} +");
  chsrc_run (cmd, RunOpt_Dont_Abort_On_Failure);

  chsrc_run ("apt-get update", RunOpt_No_Last_New_Line);

  chsrc_determine_chgtype (ChgType_Auto);
  chsrc_conclude (&source);
}


void
os_debian_resetsrc (char* option)
{
  os_debian_setsrc (option);
}
