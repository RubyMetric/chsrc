/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

static MirrorSite NpmMirror =
{
  IS_DedicatedMirrorSite,
  "npmmirror", "npmmirror", "npmmirror (阿里云赞助)", "https://npmmirror.com/",
  {SKIP, NULL, NULL, NULL, ACCURATE}
};

def_sources_only_target(pl_nodejs_binary, "nodejs-binary");

void
pl_nodejs_binary_prepare (void)
{
  recipe_prep_this_sources_only_target (pl_nodejs_binary);

  recipe_set_created_on   (this, "2023-09-09");
  recipe_set_last_updated (this, "2026-08-12");
  recipe_set_revision_times (this, 1);

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 0);

  recipe_allow_user_define(this);

  def_sources_begin()
  {&UpstreamProvider,  "https://nodejs.org/dist/", FeedByPrepare},
  {&NpmMirror, "https://npmmirror.com/mirrors", FeedByPrepare},
  {&Tuna,      "https://mirrors.tuna.tsinghua.edu.cn/nodejs-release/",FeedByPrepare},
  {&Bfsu,      "https://mirrors.bfsu.edu.cn/nodejs-release/",FeedByPrepare},
  {&Ustc,      "https://mirrors.ustc.edu.cn/node/",FeedByPrepare},
  {&Huawei,    "https://mirrors.huaweicloud.com/nodejs/",FeedByPrepare},
  {&Tencent,   "https://mirrors.tencent.com/nodejs-release/", FeedByPrepare}
  def_sources_end()

  chef_set_rest_smURL_with_postfix (this, "/v23.4.0/node-v23.4.0-linux-x64.tar.xz");
}
