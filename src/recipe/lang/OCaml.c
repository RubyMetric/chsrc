/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_target(pl_ocaml, "ocaml/opam");

void
pl_ocaml_prepare ()
{
  recipe_prepare_this (pl_ocaml, gs);

  recipe_set_created_on   (this, "2023-09-15");
  recipe_set_last_updated (this, "2025-08-10");
  recipe_set_revision_times (this, 1);

  recipe_set_authors (this, 1, "@ccmywish");
  recipe_set_contributors (this, 1, "@hezonglun");

  recipe_set_scope_cap (this, ProjectScope, ScopeCap_Unknown);
  recipe_set_scope_cap (this, UserScope,    ScopeCap_Able_And_Implemented);
  recipe_set_scope_cap (this, SystemScope,  ScopeCap_Unknown);
  recipe_set_default_scope (this, UserScope);

  recipe_deny_english(this);
  recipe_allow_user_define(this);

  def_sources_begin()
  {&UpstreamProvider,  "https://opam.ocaml.org/", DelegateToUpstream},
  {&Sjtug_Zhiyuan,     "https://mirrors.sjtug.sjtu.edu.cn/git/opam-repository.git", DelegateToMirror}
  def_sources_end()
}


void
pl_ocaml_check_cmd ()
{
  chsrc_MUST_exist_program ("opam");
}


void
pl_ocaml_getsrc (char *option)
{
  pl_ocaml_check_cmd ();
  chsrc_run ("opam repo get-url default", RunOpt_Default);
}


/**
 * @consult https://mirrors.sjtug.sjtu.edu.cn/docs/git/opam-repository.git
 */
void
pl_ocaml_setsrc (char *option)
{
  pl_ocaml_check_cmd ();

  chsrc_use_this_source (pl_ocaml);

  char *cmd = xy_strcat (3, "opam repo set-url default ",
                              source.url,
                             " --all --set-default");

  chsrc_run (cmd, RunOpt_Default);

  chsrc_alert2 ("如果是首次使用 opam ，请使用以下命令进行初始化");
  println (xy_2strcat ("opam init default ", source.url));

  chsrc_conclude (&source);
}
