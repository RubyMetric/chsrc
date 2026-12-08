/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * ------------------------------------------------------------*/

def_comboTarget(pl_py_group, "py/python");

void
pl_py_group_prepare (void)
{
  recipe_prepare_this_comboTarget (pl_py_group);

  recipe_set_created_on   (this, "2023-09-03");
  recipe_set_last_updated (this, "2026-09-01");
  recipe_set_revision_times (this, 4);

  target_set_subTargets (this, 3, &pl_pip_target, &pl_pdm_target, &pl_poetry_target);

  target_all_subTargets_use_same_source_from (this, &pl_pypi_target);
}
