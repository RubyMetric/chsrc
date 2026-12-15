/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_comboTarget(pl_js_group, "js/javascript/node/nodejs");

void
pl_js_group_prepare (void)
{
  recipe_prepare_this_comboTarget (pl_js_group);

  recipe_set_created_on   (this, "2023-09-09");
  recipe_set_last_updated (this, "2026-08-19");
  recipe_set_revision_times (this, 9);

  target_set_subTargets (this, 3, &pl_npm_target, &pl_yarn_target, &pl_pnpm_target);
  target_all_subTargets_use_same_source_from (this, &pl_npm_target);
}
