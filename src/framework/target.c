/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Name     : target.c
 * File Authors  : @ccmywish
 * Contributors  : @Mikachu2333
 *               |
 * Created On    : <2026-08-13>
 * Last Modified : <2026-12-08>
 *
 * target 为主体的一些函数
 * ------------------------------------------------------------*/

/**
 * @brief 获取 target 的第一个别名
 */
char *
target_get_first_alias (Target *target)
{
  if (!target || !target->aliases || *target->aliases == '\0')
    return NULL;

  char *alias = xy_strdup (target->aliases);
  char *separator = strchr (alias, '/');
  if (separator)
    *separator = '\0';
  return alias;
}



void
target_set_subTargets (Target *target, uint32_t count, ...)
{
  xy_cant_be_null (target);

  target->subTargets = xy_seq_new ();

  if (count < 1)
    {
      chsrc_breakdown ("组合目标中必须至少有一个子目标");
    }

  va_list args;
  va_start (args, count);

  for (uint32_t i = 0; i < count; i++)
    {
      Target *subTarget = va_arg (args, Target*);
      xy_seq_push (target->subTargets, subTarget);
    }
  va_end (args);
}



bool
target_has_subTargets (Target *target)
{
  return (target->subTargets && xy_seq_len(target->subTargets) > 1);
}



bool
target_is_using_other_target_sources (Target *target)
{
  if (target->sources_target)
    {
      return true;
    }
  else
    {
      return false;
    }
}



void
push_combo_stack (Target *comboTarget)
{
  if (ProgStatus.ComboStackDepth >= MaxComboStackDepth)
    chsrc_breakdown ("combo target 嵌套层级过深");

  int depth = ProgStatus.ComboStackDepth;
  ProgStatus.ComboStack[depth] = comboTarget;
  ProgStatus.ComboBackedUpPaths[depth] = xy_seq_new ();
  ProgStatus.ComboStackDepth++;
}

void
pop_combo_stack (void)
{
  if (ProgStatus.ComboStackDepth <= 0)
    chsrc_breakdown ("combo target 栈已为空");

  ProgStatus.ComboStackDepth--;
}


int
current_combo_stack_depth ()
{
  return ProgStatus.ComboStackDepth;
}


Target *
current_comboTarget ()
{
  int depth = current_combo_stack_depth ();

  if (depth <= 0)
    return NULL;

  return ProgStatus.ComboStack[depth - 1];
}



/**
 * @brief 判断 target 是否拥有来自指定镜像站的源
 *
 * @note 支持两个 "伪 mirror code": `upstream` 与 `first`
 */
bool
target_has_source_from_mirror (Target *target, const char *mirror_code)
{
  if (!target || !target->sources || !mirror_code)
    return false;

  if (xy_streql_ci (mirror_code, "upstream"))
    return target->sources_n > 0;

  if (xy_streql_ci (mirror_code, "first"))
    return target->sources_n > 1;

  for (int i=0; i < target->sources_n; i++)
    {
      if (xy_streql_ci (target->sources[i].mirror->code, mirror_code))
        return true;
    }

  return false;
}


/**
 * @brief 判断 target 的兄弟 sub target 是否拥有来自指定镜像站的源
 *
 * @example
 *
 *          / `target`   current target as a sub target
 *   combo -  sibling 1 sub target
 *          \ sibling 2 sub target
 */
static bool
subTarget_sibling_has_source_from_mirror (Target *target, const char *mirror_code)
{
  Target *current = target;

  if (ProgStatus.ComboStackDepth <= 0)
    return false;

  Target *combo = ProgStatus.ComboStack[ProgStatus.ComboStackDepth - 1];
  if (!combo || !combo->subTargets)
    return false;

  for (size_t i=0; i < xy_seq_len(combo->subTargets); i++)
    {
      Target *subTarget = xy_seq_at (combo->subTargets, i);
      if (subTarget == current)
        continue;

      if (!subTarget->prepared)
        subTarget->preparefn ();

      if (target_has_source_from_mirror (subTarget, mirror_code))
        return true;
    }

  return false;
}

/**
 * @brief 判断 combo target 的所有 sub target 是否至少有一个拥有来自指定镜像站的源
 *
 * 用于 waiter_handle_Set_Source() 中对 combo target 的总处理
 */
bool
comboTarget_at_least_1_subTarget_has_source_from_mirror (Target *comboTarget, const char *mirror_code)
{
  if (!comboTarget || !comboTarget->subTargets)
    {
      chsrc_breakdown ("该 combo target 没有子目标");
    }

  for (size_t i=0; i < xy_seq_len(comboTarget->subTargets); i++)
    {
      Target *subTarget = xy_seq_at (comboTarget->subTargets, i);
      if (!subTarget->prepared)
        subTarget->preparefn ();

      if (target_has_source_from_mirror (subTarget, mirror_code))
        return true;
    }

  return false;
}



/**
 * @brief 判断 `comboTarget` 是否包含指定的 `subTarget`
 */
bool
comboTarget_has_subTarget (Target *comboTarget, Target *subTarget)
{
  if (!comboTarget || !target_has_subTargets(comboTarget))
    chsrc_breakdown ("该 combo target 的定义存在问题");

  for (size_t i=0; i < xy_seq_len(comboTarget->subTargets); i++)
    {
      Target *d = xy_seq_at (comboTarget->subTargets, i);
      if (d == subTarget)
        return true;
    }

  return false;
}



Source
target_select_source_by_mirror_code (Target *target, char *mirror_code)
{
  char *target_name = target->aliases;
  Source *sources = target->sources;
  size_t size = target->sources_n;

  if (0==size)
    {
      char *msg1 = CHINESE ? "当前 " : "Currently ";
      char *msg2 = CHINESE ? " 无任何可用源，请联系维护者" : " doesn't have any source available. Please contact the maintainers";
      chsrc_error (xy_strcat (3, msg1, target_name, msg2));
      exit (Exit_MaintainerCause);
    }

  if (1==size)
    {
      char *msg1 = CHINESE ? "当前 " : "Currently ";
      char *msg2 = CHINESE ? " 仅存在上游默认源，请联系维护者" : " only the upstream source exists. Please contact the maintainers";
      chsrc_error (xy_strcat (3, msg1, target_name, msg2));
      exit (Exit_MaintainerCause);
    }

  if (chsrc_in_reset_mode())
    {
      char *msg = CHINESE ? "将重置为上游默认源"
                          : "Will reset to the upstream's default source";
      say (msg);
      return sources[0]; /* 返回第1个，因为第1个是上游默认源 */
    }

  if (2==size)
    {
      char *msg1 = CHINESE ? " 是 " : " is ";
      char *msg2 = CHINESE ? " 目前唯一可用镜像站，感谢他们的慷慨支持"
                           : "'s ONLY mirror available currently, thanks for their generous support";
      const char *name = CHINESE ? sources[1].mirror->name
                                 : sources[1].mirror->abbr;
      chsrc_succ (xy_strcat (4, name, msg1, target_name, msg2));
    }

  if (xy_streql_ci ("first", mirror_code))
    {
      char *msg = ENGLISH ? "Will use the first speedy source measured by maintainers" : "将使用维护团队测速第一的源";
      say (msg);
      return sources[1]; /* 返回第2个，因为第1个是上游默认源 */
    }



  Source src = sources[0];

  bool exist = false;

  for (int i=0; i<size; i++)
    {
      src = sources[i];
      if (xy_streql_ci (src.mirror->code, mirror_code))
        {
          exist = true;
          break;
        }
    }

  if (!exist)
    {
      bool mirror_site_exist = false;
      for (int i=0; i<xy_seq_len(ProgStore.mirror_sites); i++)
        {
          MirrorSite *mir = xy_seq_at (ProgStore.mirror_sites, i);
          if (xy_streql_ci (mir->code, mirror_code))
            {
              mirror_site_exist = true;
              break;
            }
        }

      if (mirror_site_exist)
        {
          char *msg1 = CHINESE ? "镜像站 "   : "Mirror site ";
          char *msg2 = CHINESE ? " 存在，但未提供该软件源" : " exists, but is not available for this software";
          chsrc_error (xy_strcat (3, msg1, mirror_code, msg2));
          exit (Exit_UserCause);
        }
      else
        {
          char *msg1 = CHINESE ? "镜像站 "   : "Mirror site ";
          char *msg2 = CHINESE ? " 不存在" : " doesn't exist";
          chsrc_error (xy_strcat (3, msg1, mirror_code, msg2));
        }

      char *msg = CHINESE ? "查看可使用源，请使用 chsrc list "
                          : "To see available sources, use chsrc list ";
      chsrc_error (xy_2strcat (msg, target_name));
      exit (Exit_UserCause);
    }
  return src;
}
