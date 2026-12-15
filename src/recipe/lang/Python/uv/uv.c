/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_comboTarget(pl_uv, "uv");

void
pl_uv_prepare (void)
{
  recipe_prepare_this_comboTarget (pl_uv);

  recipe_set_created_on   (this, "2026-08-12");
  recipe_set_last_updated (this, "2026-08-20");
  recipe_set_revision_times (this, 9);

  target_set_subTargets (this, 2, &pl_uv_pypi_index_target,
                                &pl_uv_python_build_target);
}
