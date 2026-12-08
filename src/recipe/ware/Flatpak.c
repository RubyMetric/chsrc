/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(wr_flatpak, "flatpak/flathub");

void
wr_flatpak_prepare ()
{
  recipe_prepare_this (wr_flatpak, gsr);

  recipe_set_created_on   (this, "2023-09-11");
  recipe_set_last_updated (this, "2025-08-09");
  recipe_set_revision_times (this, 7);

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 1, "@jialinlvcn");

  recipe_set_scope_cap (this, ProjectScope, ScopeCap_Unable);
  recipe_set_scope_cap (this, UserScope,    ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, SystemScope,  ScopeCap_Unable);
  recipe_set_default_scope (this, UserScope);

  recipe_deny_english(this);
  recipe_allow_user_define(this);

  recipe_set_note (this, "对 Flathub 目标进行测速的文件非常小，测速效果严重失真，若你知道可供测速的URL，欢迎参与贡献: chsrc issue", "The test file for Flathub is very small, causing inaccurate speed test results. If you know a URL suitable for speed testing, welcome to contribute: chsrc issue");

  def_sources_begin()
  {&UpstreamProvider, "https://flathub.org/repo",                  DelegateToUpstream},
  {&Sjtug_Siyuan,     "https://mirror.sjtu.edu.cn/flathub",        DelegateToMirror},
  {&Sjtug_Zhiyuan,    "https://mirrors.sjtug.sjtu.edu.cn/flathub", DelegateToMirror},
  def_sources_end()


  chef_set_provider_smURL (&UpstreamProvider, "https://flathub.org/repo/flathub.gpg");
  /* upstream 默认是 ACCURATE 的，但是我们给了一个超小的文件，测速效果严重失真，所以改为 ROUGH */
  chef_set_provider_sm_accuracy (&UpstreamProvider, ROUGH);

  /**
   * @note 下述上海交大两个镜像站都可使用，但实际使用时出现过无法访问的情况 (GitHub-#178)，
   *       所以额外定义两个镜像站以更改测速链接为一个很小的文件: flathub.gpg
   *       若无速度，则证明无法访问。
   *       注意，这会使得测速的效果严重失真。
   */
  chef_set_provider_smURL (&Sjtug_Siyuan,  "https://mirror.sjtu.edu.cn/flathub/flathub.gpg");
  chef_set_provider_smURL (&Sjtug_Zhiyuan, "https://mirrors.sjtug.sjtu.edu.cn/flathub/flathub.gpg");
  /* 由于实在找不到其他可测文件，所以这也只能是 ROUGH */
  chef_set_provider_sm_accuracy (&Sjtug_Siyuan, ROUGH);
  chef_set_provider_sm_accuracy (&Sjtug_Zhiyuan, ROUGH);
}


void
wr_flatpak_getsrc (char *option)
{
  chsrc_run ("flatpak remotes", RunOpt_Default);
  chsrc_run ("flatpak remote-info flathub", RunOpt_Default);
}


/**
 * @consult https://mirrors.sjtug.sjtu.edu.cn/docs/flathub
 */
void
wr_flatpak_setsrc (char *option)
{
  chsrc_use_this_source (wr_flatpak);

  chsrc_alert2 ("若出现问题，可先调用以下命令:");
  char *note = xy_strcat (3,
    "wget ", source.url, "/flathub.gpg\n"
    "flatpak remote-modify --gpg-import=flathub.gpg flathub"
  );
  say (note);

  char *repo_note = "Flathub 中部分软件由于重分发授权问题，需要从官方服务器下载，无法使用镜像站加速\n"
    "比如 NVIDIA 驱动、JetBrains 系列软件等\n"
    "尝试运行 flatpak remote-modify flathub --url=https://flathub.org/repo";
  say (repo_note);

  char *cmd = xy_2strcat ("flatpak remote-modify flathub --url=", source.url);
  chsrc_run (cmd, RunOpt_Default);

  chsrc_determine_chgtype (ChgType_Auto);
  chsrc_conclude (&source);
}


void
wr_flatpak_resetsrc (char *option)
{
  wr_flatpak_setsrc (option);
}
