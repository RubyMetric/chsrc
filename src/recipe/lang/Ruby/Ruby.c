/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

static MirrorSite RubyChina =
{
  IS_DedicatedMirrorSite,
  "rubychina", "RubyChina", "Ruby China 社区", "https://gems.ruby-china.com/",
  {NotSkip, NA, NA, "https://gems.ruby-china.com/rubygems/gems/nokogiri-1.15.0-java.gem", ACCURATE} // 9.9 MB
};

def_target(pl_ruby, "gem/ruby/rb/rubygem/rubygems/bundler");

void
pl_ruby_prepare (void)
{
  recipe_prepare_this (pl_ruby, gsr);

  recipe_set_created_on   (this, "2023-08-29");
  recipe_set_last_updated (this, "2026-12-09");
  recipe_set_revision_times (this, 9);

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 1, "@BingChunMoLi");

  /* 支持 bundler. 不支持 gem */
  recipe_set_scope_cap (this, ProjectScope, ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, UserScope,    ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, SystemScope,  ScopeCap_Unable);
  recipe_set_default_scope (this, UserScope);

  recipe_allow_english(this);
  recipe_allow_user_define(this);

  def_sources_begin()
  {&UpstreamProvider, "https://rubygems.org/",        "https://rubygems.org/gems/nokogiri-1.15.0-java.gem"},

  // https://ruby-china.org/topics/44619
  // {&RubyChina,        "https://gems.ruby-china.com/",                   DelegateToMirror},

  {&Ustc,             "https://mirrors.ustc.edu.cn/rubygems/",          DelegateToMirror}

  // {&Tuna,          "https://mirrors.tuna.tsinghua.edu.cn/rubygems/", DelegateToMirror},
  // {&Bfsu,          "https://mirrors.bfsu.edu.cn/rubygems/",          DelegateToMirror},

  // {&Tencent,       "https://mirrors.tencent.com/rubygems/",                DelegateToMirror},
  // {&Tencent_Intra, "https://mirrors.tencentyun.com/rubygems/",             DelegateToMirror},
  // {&Ali,           "https://mirrors.aliyun.com/rubygems/",                 DelegateToMirror},
  // {&Huawei,        "https://mirrors.huaweicloud.com/repository/rubygems/", DelegateToMirror},
  def_sources_end()
}


void
pl_ruby_getsrc (char *option)
{
  chsrc_run ("gem sources", RunOpt_Default);
  // 当还没有换源的时候，Bundler 会输出:
  // You have not configured a value for `mirror.https://rubygems.org`
  // 并返回错误退出码，我们不能此时终止我们的程序
  chsrc_run ("bundle config get mirror.https://rubygems.org", RunOpt_Dont_Abort_On_Failure);
}

bool
pl_ruby_remove_gem_source (const char *source)
{
  char *cmd = NULL;
  if (helper_is_url (source))
    {
      cmd = xy_2strcat ("gem sources -r ", source);
      chsrc_run (cmd, RunOpt_Default);
    }
  return false;
}

/**
 * @consult https://gitee.com/RubyMetric/rbenv-cn
 */
void
pl_ruby_setsrc (char *option)
{
  chsrc_MUST_exist_program ("gem");

  chsrc_use_this_source (pl_ruby);

  char *cmd = NULL;

  // step1
  xy_run_iter_lines ("gem sources -l", 0, pl_ruby_remove_gem_source);

  cmd = xy_2strcat ("gem source -a ", source.url);
  chsrc_run (cmd, RunOpt_Default);

  // 我们在 step1 中，把源全部清空了，但是现在 RubyGems 的行为是: 当清空会自动给你把默认源给加回来
  // 所以我们在这一步，最后一次删除默认源，确保它不存在
  pl_ruby_remove_gem_source (this->sources[0].url);


  chsrc_MUST_exist_program ("bundle");

  char *where = " --global ";
  if (chsrc_in_project_scope_mode())
    {
      where = " --local ";
    }

  cmd = xy_strcat (4, "bundle config set", where, "'mirror.https://rubygems.org' ", source.url);
  chsrc_run (cmd, RunOpt_No_Last_New_Line);

  chsrc_determine_chgtype (ChgType_Auto);
  chsrc_conclude (&source);
}

void
pl_ruby_resetsrc (char *option)
{
  pl_ruby_setsrc (option);
}
