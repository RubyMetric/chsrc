/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

static MirrorSite GoProxyCN =
{
  IS_DedicatedMirrorSite,
  "goproxy.cn", "Goproxy.cn", "Goproxy.cn (七牛云)", "https://goproxy.cn/",
  {NotSkip, NA, NA, "https://goproxy.cn/github.com/aws/aws-sdk-go/@v/v1.45.2.zip", ACCURATE} // 30 MB
},

GoProxyIO =
{
  IS_DedicatedMirrorSite,
  "goproxy.io", "GOPROXY.IO", "GOPROXY.IO", "https://goproxy.io/",
  {NotSkip, NA, NA, "https://goproxy.io/github.com/aws/aws-sdk-go/@v/v1.45.2.zip", ACCURATE} // 30 MB
};

def_target(pl_go, "go/golang/goproxy");

void
pl_go_prepare ()
{
  recipe_prepare_this (pl_go, gsr);

  recipe_set_created_on   (this, "2023-08-30");
  recipe_set_last_updated (this, "2025-08-10");
  recipe_set_revision_times (this, 7);

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 2, "@czyt", "@techoc");

  recipe_set_scope_cap (this, ProjectScope, ScopeCap_Unknown);
  recipe_set_scope_cap (this, UserScope,    ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, SystemScope,  ScopeCap_Unable);
  recipe_set_default_scope (this, UserScope);

  recipe_deny_english(this);
  recipe_allow_user_define(this);


  def_sources_begin()
  {&UpstreamProvider, "https://proxy.golang.org", DelegateToUpstream},
  {&GoProxyCN,        "https://goproxy.cn", DelegateToMirror},
  {&Ali,              "https://mirrors.aliyun.com/goproxy/", DelegateToMirror},

  // 暂时停用华为镜像源, 详见 https://github.com/RubyMetric/chsrc/issues/227
  // {&Huawei,        "https://mirrors.huaweicloud.com/goproxy/", DelegateToMirror},

  {&GoProxyIO,        "https://goproxy.io", DelegateToMirror}
  def_sources_end()
}



void
pl_go_getsrc (char *option)
{
  chsrc_MUST_exist_program ("go");
  chsrc_run ("go env GOPROXY", RunOpt_Default);
}


/**
 * @consult https://goproxy.cn/
 */
void
pl_go_setsrc (char *option)
{
  chsrc_MUST_exist_program ("go");

  chsrc_use_this_source (pl_go);

  char *cmd = "go env -w GO111MODULE=on";
  chsrc_run (cmd, RunOpt_Default);

  cmd = xy_strcat (3, "go env -w GOPROXY=", source.url, ",direct");
  chsrc_run (cmd, RunOpt_Default);

  chsrc_conclude (&source);
}


void
pl_go_resetsrc (char *option)
{
  pl_go_setsrc (option);
}
