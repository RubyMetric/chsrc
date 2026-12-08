/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(wr_huggingface_cli, "huggingface-cli/huggingface/hf");



void
wr_huggingface_cli_prepare ()
{
  recipe_prepare_this (wr_huggingface_cli, gsr);

  recipe_set_created_on   (this, "2026-10-26");
  recipe_set_last_updated (this, "2026-10-28");
  recipe_set_revision_times (this, 2);

  recipe_set_authors (this, 1, "@Mikachu2333");
  recipe_set_contributors (this, 1, "@Mikachu2333");

  recipe_set_scope_cap (this, ProjectScope, ScopeCap_Unable);
  recipe_set_scope_cap (this, UserScope,    ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, SystemScope,  ScopeCap_Able_And_Implemented);
  recipe_set_default_scope (this, UserScope);

  recipe_deny_english(this);
  recipe_allow_user_define(this);

  def_sources_begin()
  {&UpstreamProvider, "https://huggingface.co", "https://huggingface.co/deepseek-ai/DeepSeek-V4.1-Flash-1017/resolve/main/model.safetensors.index.json"}
  def_sources_end()
}



void
wr_huggingface_cli_getsrc (char *option)
{
  chsrc_view_env ("HF_ENDPOINT", NULL);
}



void
wr_huggingface_cli_setsrc (char *option)
{
  char *repo_note = "请手动设置环境变量 HF_ENDPOINT 到您希望换源的站点，例如：\n";
  char *site_note = "HF_ENDPOINT=\"https://huggingface.co\"\n";
  char *end_note = "由于 Hugging Face 的体量极大，现有的镜像站点规模小、不保证运行及质量，因此不提供具体镜像站点，以上仅为示例。";


  char *w = xy_strcat (3, repo_note, site_note, end_note);
  say (w);

  chsrc_determine_chgtype (ChgType_Manual);
  chsrc_alert2 ("请重启终端使 HF_ENDPOINT 环境变量生效。");
}

void
wr_huggingface_cli_resetsrc (char *option)
{
  char *w = "请手动删除环境变量 HF_ENDPOINT，并重启终端。\n";
  say (w);
}
