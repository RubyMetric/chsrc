/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Name     : source.c
 * File Authors  : @ccmywish
 *               | @G_I_Y
 * Contributors  : @Mikachu2333
 *               |
 * Created On    : <2023-08-29>
 * Last Modified : <2026-12-09>
 *
 * 由 chsrc-main.c 拆分而来
 * ------------------------------------------------------------*/

void
cli_print_all_mirror_sites ()
{
  {
  char *msg = ENGLISH ? "To specify a source, use chsrc set " : "指定使用某源，请使用 chsrc set ";
  println (bdblue(xy_strcat (3, msg, "<target>", " <code>\n")));
  }

  {
  char *msg = ENGLISH ? "Available Mirror Sites: \n" : "可用镜像站: \n";
  println (bdgreen(msg));
  }

  {
  char *msg1 = ENGLISH ? "Mirror abbr" : "镜像站简写";
  char *msg2 = ENGLISH ? "Mirror URL"  : "镜像站URL";
  char *msg3 = ENGLISH ? "Mirror Name" : "镜像站";
  char *format = ENGLISH ? "  %-13s%-28s%-35s%s\n" : "  %-13s%-33s%-42s%s\n";
  printf (format, "code", msg1, msg2, msg3);
  println ("---------    --------------    -------------------------------------     ---------------------");
  }

  for (size_t i=0; i<xy_seq_len(ProgStore.mirror_sites); i++)
    {
      MirrorSite *mir = xy_seq_at(ProgStore.mirror_sites, i);
      printf ("  %-13s%-28s%-35s%s\n", mir->code, mir->abbr, mir->site, mir->name);
    }
}



/**
 * @brief 遍历以 / 为分隔符的别名字符串，对每个别名调用回调函数
 *
 * @param  aliases    空格分隔的 alias 字符串
 * @param  callback   对每个 alias 调用的回调函数
 * @param  user_data  传递给回调函数的用户数据
 *
 * @return 如果回调函数返回true则停止遍历并返回true，否则返回false
 */
bool
iterate_aliases (const char *aliases, bool (*callback)(const char *alias, void *user_data), void *user_data)
{
  char *aliases_copy = xy_strdup (aliases);
  char *tok_start = aliases_copy;
  char *cursor;
  bool result = false;

  while (*tok_start != '\0')
    {
      cursor = tok_start;
      while (*cursor != '/' && *cursor != '\0') cursor++;

      // 结束当前token
      char space_or_eos = *cursor;
      *cursor = '\0';

      // 调用回调函数
      if (callback(tok_start, user_data))
        {
          result = true;
          break;
        }

      *cursor = space_or_eos;
      if (space_or_eos == '\0') { break; }
      tok_start = cursor+1;
    }

  return result;
}


/**
 * 用于 cli_print_targets_for_menu() 的回调函数，打印每个别名
 */
bool
callback_print_alias (const char *alias, void *DUMMY)
{
  printf ("%s  ", alias);
  return false; // 继续遍历，不停止
}

void
cli_print_targets_for_menu (XySeq *menu)
{
  for (size_t i=0; i<xy_seq_len(menu); i++)
    {
      Target *target = xy_seq_at (menu, i);
      // 使用通用的别名遍历函数打印所有别名
      iterate_aliases (target->aliases, callback_print_alias, NULL);
      br(); // 每个 target 换行
    }
  br(); // 最后额外换行
}

void
cli_print_supported_targets ()
{
  {
  char *msg = CHINESE ? "支持对以下目标换源 (同一行表示这些目标兼容)"
                      : "Support following targets (same line indicates these targets are compatible)";
  say (bdblue(msg)); br();
  }

  {
  char *msg = CHINESE ? "编程语言" : "Programming Languages";
  say (bdgreen(msg));
  say ("-------------------------");
  cli_print_targets_for_menu (ProgStore.pl);
  }

  {
  char *msg = CHINESE ? "操作系统" : "Operating Systems";
  say (bdgreen(msg));
  say ("-------------------------");
  cli_print_targets_for_menu (ProgStore.os);
  }

  {
  char *msg = CHINESE ? "软件" : "Softwares";
  say (bdgreen(msg));
  say ("-------------------------");
  cli_print_targets_for_menu (ProgStore.wr);
  }
}

void
cli_print_menu (char *menu)
{
  if (xy_streql_ci (menu, "pl"))
    {
      char *msg =
        CHINESE ? "支持对以下编程语言生态换源 (同一行表示这些目标兼容)\n"
                : "Support following Programming Languages (same line indicates these targets are compatible)\n";
      say (bdgreen(msg));
      cli_print_targets_for_menu (ProgStore.pl);
    }
  else if (xy_streql_ci (menu, "os"))
    {
      char *msg =
        CHINESE ? "支持对以下操作系统换源 (同一行表示这些目标兼容)\n"
                : "Support following Operating Systems (same line indicates these targets are compatible)\n";
      say (bdgreen(msg));
      cli_print_targets_for_menu (ProgStore.os);
    }
  else if (xy_streql_ci (menu, "wr"))
    {
      char *msg =
        CHINESE ? "支持对以下软件换源 (同一行表示这些目标兼容)\n"
                : "Support following Softwares (same line indicates these targets are compatible)\n";
      say (bdgreen(msg));
      cli_print_targets_for_menu (ProgStore.wr);
    }
}



/**
 * 用于 chsrc list <target>
 */
void
cli_print_target_available_sources (Target *target)
{
  size_t size = target->sources_n;
  for (int i=0; i<size; i++)
    {
      Source src = target->sources[i];
      const MirrorSite *mir = src.mirror;
      if (NULL == src.url)
        {
          src.url = "Please help to add the upstream url!";
        }
      printf ("%-12s %-55s %-4s %s\n", mir->code, src.url, " ", mir->name);
    }
}


void
cli_print_target_features (Target *target, const char *input_target_name)
{
  {
  char *msg = CHINESE ? "\n可用功能:\n" : "\nAvailable Features:\n";
  say (bdgreen(msg));
  }

  {
  char *msg = CHINESE ? " Get: 查看当前源状态 " : " Get: View the current source state ";
  char *get_msg = xy_strcat (3, msg, "| chsrc get ", input_target_name);
  if (target->getfn != NULL) printf (" %s%s\n", bdgreen(YesMark), purple(get_msg));
  else printf (" %s%s\n", bdred(NoMark), get_msg);br();
  }

  {
  char *msg = CHINESE ? " Reset: 重置回默认源 " : " Reset: Reset to the default source ";
  char *reset_msg = xy_strcat (3, msg, "| chsrc reset ", input_target_name);
  if (target->resetfn != NULL) printf (" %s%s\n", bdgreen(YesMark), purple(reset_msg));
  else printf (" %s%s\n", bdred(NoMark), reset_msg);br();
  }

  {
  char *msg = CHINESE ? " UserDefine: 用户自定义换源链接 " : " UserDefine: using user-defined source link ";
  char *user_define_msg = xy_strcat (5, msg, "| chsrc set ", input_target_name, " https://user-define-url.org/", input_target_name);
  if (target->can_user_define) printf (" %s%s\n", bdgreen(YesMark), purple(user_define_msg));
  else printf (" %s%s\n", bdred(NoMark), user_define_msg);br();
  }

  {
  char *scope_msg = NULL;

  for (int i=0; i<NumberOfScopeType; i++)
    {
      ScopeCapability cap = target->scope_caps[i];
      char *scope_name;
      if (i == 0)
        {
          scope_name = CHINESE ? " 项目级换源" : " project scope";
          scope_msg = xy_strcat (3, scope_name, " | chsrc set -scope=project ", input_target_name);
        }
      else if (i == 1)
        {
          scope_name = CHINESE ? " 用户级换源" : " user scope";
          scope_msg = xy_strcat (3, scope_name, " | chsrc set -scope=user    ", input_target_name);
        }
      else if (i == 2)
        {
          scope_name = CHINESE ? " 系统级换源" : " system scope";
          scope_msg = xy_strcat (3, scope_name, " | chsrc set -scope=system  ", input_target_name);
        }
      else
        {
          xy_unreachable();
        }

      char *msg = NULL;
      switch (cap)
        {
        case ScopeCap_Unknown:
          msg = xy_strcat (6, " ", bdred(NoMark), scope_msg, " (",
                           CHINESE ? "是否支持该作用域尚不了解，欢迎贡献" : "unknown, welcome to contribute", ")");
          puts (msg);
          break;
        case ScopeCap_Unable:
          msg = xy_strcat (6, " ", bdred(NoMark), scope_msg, " (",
                           CHINESE ? "不支持" : "unsupported", ")");
          puts (msg);
          break;
        case ScopeCap_Able_But_Not_Implemented:
          msg = xy_strcat (6, " ", bdyellow(HalfYesMark), scope_msg, " (",
                           CHINESE ? "支持但未实现" : "supported, but not implemented yet", ")");
          puts (msg);
          break;
        case ScopeCap_Able_But_Just_Docs:
          msg = xy_strcat (6, " ", bdyellow(HalfYesMark), scope_msg, " (",
                           CHINESE ? "支持但仅提供文档指引" : "supported, docs guidance only", ")");
          puts (msg);
          break;
        case ScopeCap_Able_And_Implemented:
          msg = xy_strcat (3, " ", bdgreen(YesMark),
            purple (xy_strcat (4, scope_msg, " (",
                               CHINESE ? "支持且已实现" : "supported and implemented", ")")));
          puts (msg);
          break;
        default:
          xy_unreachable();
        }
    }
    Scope default_scope = target->default_scope;
    char *default_scope_name = NULL;
    switch (default_scope)
      {
      case ProjectScope:
        default_scope_name = CHINESE ? "项目级" : "Project Scope";
        break;
      case UserScope:
        default_scope_name = CHINESE ? "用户级" : "User Scope";
        break;
      case SystemScope:
        default_scope_name = CHINESE ? "系统级" : "System Scope";
        break;
      case ImplementationDefinedScope:
        default_scope_name = CHINESE ? "由实现定义" : "Implementation Defined Scope";
        break;
      default:
        xy_unreachable();
      }
    char *default_prefix = CHINESE ? "默认作用域 | chsrc set -scope=default "
                                   : "Default Scope | chsrc set -scope=default ";
    char *msg = xy_strcat (2, bdblue (" = "),
      purple (xy_strcat (5, default_prefix, input_target_name, " (= ", default_scope_name, ")")));
    puts (msg);
    br();
  }

  {
  char *msg = ENGLISH ? " English: Output in English " : " English: 英文输出 ";
  char *english_msg = xy_strcat (3, msg, "| chsrc set -en ", input_target_name);
  if (target->can_english) printf (" %s%s\n", bdgreen(YesMark), purple(english_msg));
  else printf (" %s%s\n", bdred(NoMark), english_msg);br();
  }

  if (target->note)
    {
      char *msg = ENGLISH ? "NOTE: " : "备注: ";
      printf ("%s%s\n\n", bdyellow (msg), bdyellow (target->note));
    }
}


/**
 * @brief 贡献者的去重标识: 优先 id，其次 email，最后 name
 */
static const char *
contributor_identity (Contributor *c)
{
  if (c->id    && c->id[0])    return c->id;
  if (c->email && c->email[0]) return c->email;
  return c->name;
}


static void
collect_unique_contributors (XySeq *from, XySeq *unique)
{
  if (!from) return;

  for (size_t i=0; i<xy_seq_len(from); i++)
    {
      Contributor *c = xy_seq_at (from, i);
      const char *key = contributor_identity (c);
      bool dup = false;

      for (size_t j=0; key && j<xy_seq_len(unique); j++)
        {
          const char *other = contributor_identity (xy_seq_at (unique, j));
          if (other && xy_streql (key, other)) { dup = true; break; }
        }
      if (!dup) xy_seq_push (unique, c);
    }
}


/**
 * @param unique  是用来存储所有维护者的非重复序列
 * @param visited 是用来记录已经处理过的 target 的序列，用于防止循环处理
 */
static void
collect_target_maintainers (Target *target, XySeq *unique, XySeq *visited)
{
  if (!target) return;

  for (size_t i=0; i<xy_seq_len(visited); i++)
    {
      if (xy_seq_at (visited, i) == target) return; /* 防止循环引用 */
    }
  /* 将当前 target 标记为已访问 */
  xy_seq_push (visited, target);

  collect_unique_contributors (target->authors,      unique);
  collect_unique_contributors (target->contributors, unique);

  /* 使用了其它 target 的源，则也要计入其维护者 */
  collect_target_maintainers (target->sources_target, unique, visited);

  if (target->subTargets)
    {
      for (size_t i=0; i<xy_seq_len(target->subTargets); i++)
        {
          collect_target_maintainers (xy_seq_at (target->subTargets, i), unique, visited);
        }

    }
}


/**
 * @brief 计算一个 target 真正的全部维护人数
 *
 * 包含 authors 与 contributors，并递归计入其 sources_target 和 subTargets
 * 的维护者，同一个人(按 id/email/name)只计一次
 */
static int
get_target_total_maintainers_count (Target *target)
{
  XySeq *unique  = xy_seq_new ();
  XySeq *visited = xy_seq_new ();

  collect_target_maintainers (target, unique, visited);
  return (int) xy_seq_len (unique);
}


/**
 * @brief 简略打印维护信息
 *
 * 用于 chsrc get/set/reset <target>
 */
void
cli_print_target_maintain_info_briefly (Target *target, const char *input_target_name)
{
  if (target->last_updated)
    {
      char *msg = ENGLISH ? "Last Updated: " : "最后更新: ";
      printf ("%s%s  ", msg, purple(target->last_updated));
    }

  char num[32]; sprintf(num, "%d", get_target_total_maintainers_count (target));
  char *msg = ENGLISH ? "Contributors: " : "维护人数: ";
  printf ("%s%s  ", msg, purple(num));

  msg = ENGLISH ? xy_strcat (3, "(See chsrc ls ",  input_target_name, ")")
                : xy_strcat (3, "(详查 chsrc ls ", input_target_name, ")");
  printf ("%s\n", msg);
}



static char *
indent_level_to_string (unsigned int indent_level)
{
  const int indent_max = 64;
  char *indent_str = xy_malloc0 (indent_max);
  memset (indent_str, ' ', indent_max);

  indent_str[indent_max - 1] = '\0';
  if (indent_level > indent_max - 1)
    {
      chsrc_breakdown ("Indentation too deep!");
    }
  else
    {
      indent_str[indent_level] = '\0';
    }
  return indent_str;
}


/**
 * @brief 详细打印维护信息
 *
 * 用于 chsrc ls <target>
 */
void
cli_print_target_maintain_info (Target *target, const char *input_target_name, unsigned int indent)
{
  char *indent_str = indent_level_to_string (indent);

  if (target->last_updated)
    {
      char *msg = CHINESE ? "最后更新: " : "Recipe Last Updated: ";
      printf ("%s%s%s ", indent_str, bdblue(msg), target->last_updated);
    }

  if (target->revision_times > 0)
    {
      char *msg = CHINESE ? "修订次数: " : "Recipe Revisions: ";
      printf ("%s%d ", bdblue(msg), target->revision_times);
    }

  if (target->created_on)
    {
      char *msg = CHINESE ? "创建时间: " : "Recipe Created On: ";
      printf ("%s%s\n", bdblue(msg), target->created_on);
    }

  {
    char *msg = CHINESE ? "主要作者: " : "Authors: ";
    if (target->authors && xy_seq_len(target->authors) > 0)
      {
        printf ("%s%s", indent_str, bdblue(msg));
        for (size_t i=0; i<xy_seq_len(target->authors); i++)
          {
            if (i > 0) printf (", ");
            Contributor *author = xy_seq_at (target->authors, i);
            printf ("%s", author->name ? author->name : "Unknown");
            if (in_verbose_mode ())
              printf (" <%s>", author->email ? author->email : "unknown@example.com");
          }
        printf ("\n");
      }
    else
      {
        char *msg1 = CHINESE ? "暂空缺, 欢迎参与贡献" : "Vacant, Welcome to contribute!";
        printf ("%s%s\n", bdblue(msg), bdgreen(msg1));
      }
  }

  {
    char *msg = CHINESE ? "参与贡献: " : "Contributors: ";
    if (target->contributors && xy_seq_len(target->contributors) > 0)
      {
        printf ("%s%s", indent_str, bdblue(msg));
        for (size_t i=0; i<xy_seq_len(target->contributors); i++)
          {
            if (i > 0) printf (", ");
            Contributor *contributor = xy_seq_at (target->contributors, i);
            printf ("%s", contributor->name);
            if (in_verbose_mode ())
              printf (" <%s>", contributor->email);
          }
        br();
      }
    else
      {
        char *msg1 = CHINESE ? "暂空缺, 请加入我们持续改进" : "Vacant, Welcome to join and improve!";
        printf ("%s%s\n", bdblue(msg), bdgreen(msg1));
      }
  }

  if (chsrc_in_target_group_mode() && current_comboTarget()->all_subTargets_use_same_source)
    {
      /**
       * 这种情况下，list 已经帮我们展示了所有 sub target 共享的这个 sources target，
       * 我们不要再对每个 sub target 重复显示它了
       */
      xy_noop();
    }
  else
    {
      if (target_is_using_other_target_sources(target))
        {
          char *alias = target_get_first_alias(target->sources_target);

          indent_str[indent] = ' ';
          indent_str[indent + 4] = '\0';

          printf ("\n%s%s %s%s\n", indent_str, bdpurple(input_target_name),
            CHINESE ? "使用其它目标的源: " : "uses other target's source: ", bdpurple(alias));

          Target *sources_target = target->sources_target;
          cli_print_target_maintain_info (sources_target, alias, indent + 4);
        }
    }
}


void
cli_print_version ()
{
  char *version_string = "v" Chsrc_Version " (" Chsrc_Release_Date ")";

  char *str = xy_str_gsub (CHINESE ? RAWSTR_chsrc_for_v_CHINESE : RAWSTR_chsrc_for_v_ENGLISH,
                           "@ver@", version_string);
  println (str);
}


void
cli_print_help ()
{
  char *version_string = "v" Chsrc_Version " (" Chsrc_Release_Date ")";

  const char *raw = CHINESE ? RAWSTR_chsrc_USAGE_CHINESE : RAWSTR_chsrc_USAGE_ENGLISH;

  char *str = xy_str_gsub (raw, "@ver@", version_string);
  println (str);
}


void
cli_print_issues ()
{
  println (RAWSTR_chsrc_for_issue);

  /*
  if (chsrc_check_program ("gh"))
    {
      char *cmd = xy_quiet_cmd ("gh browse --repo RubyMetric/chsrc");
      system (cmd);
    }
  */
}


/**
 * @brief 用于 callback_is_one_of_target_aliases() 的回调函数，检查别名是否匹配用户输入
 */
bool
callback_match_alias (const char *alias, void *user_data)
{
  const char *input = (const char *)user_data;
  return xy_streql_ci (input, alias);
}

/**
 * @brief 用于 iterate_menu() 的回调函数
 */
bool
callback_is_one_of_target_aliases (void *data, void *input)
{
  Target *target = (Target *) data;
  if (iterate_aliases (target->aliases, callback_match_alias, input))
    {
      return true;
    }
  else
    return false;
}

/**
 * 查询用户输入 `input` 是否与该 `menu` 中的某个 target 匹配
 *
 * @param[in]   menu    menu
 * @param[in]   input   用户输入的目标名
 * @param[out]  target  返回匹配到的 Target 指针
 *
 * @return 匹配到则返回true，未匹配到则返回false
 */
bool
iterate_menu (XySeq *menu, const char *input, Target **target)
{
  Target *d = xy_seq_find (menu, callback_is_one_of_target_aliases, (void *) input);

  if (d)
    {
      *target = d;
      return true;
    }
  else
    {
      *target = NULL;
      return false;
    }
}


void
callback_perform_all_prepare_for_menu (void *data, void *DUMMY)
{
  Target *target = (Target *) data;

  if (!target->preparefn)
    {
      chsrc_debug_target (target);
      chsrc_breakdown ("未定义 _prepare() !");
    }

  target->preparefn();
}

/**
 * @brief 用于检查所有 _prepare() 是否能正常工作
 *
 * 为了防止 DEBUG 模式下运行流程和普通模式下运行流程不一样，我们只在 Get, Set, Reset
 * 之后才调用该函数
 */
void
chsrc_perform_all_prepare ()
{
  chsrc_debug ("prepare", "DEBUG模式下, 额外检查所有 _prepare() 是否能正常工作");
  xy_seq_each (ProgStore.pl, callback_perform_all_prepare_for_menu, NULL);
  xy_seq_each (ProgStore.os, callback_perform_all_prepare_for_menu, NULL);
  xy_seq_each (ProgStore.wr, callback_perform_all_prepare_for_menu, NULL);
}


/**
 * @brief 在必要的时期，最后告诉用户一些信息
 */
void
chsrc_op_epilogue ()
{
  br();
  chsrc_note2 (RAWSTR_chsrc_op_epilogue);
}



/**
 * 寻找 target，并填充其 recipe 信息
 *
 * @param  input   用户输入的目标名
 *
 * @return 找到时返回 target 指针，否则返回 NULL
 */
Target *
find_target (const char *input)
{
  /**
   * 由于具体需要某一个 target 时，才会表达贡献者信息，所以像
   *
   *   $ chsrc -v
   *   $ chsrc issue
   *
   * 等命令不需要 target 时，就不需要注册贡献者信息，加快执行速度
   */
  chsrc_register_all_contributors ();

  Target *target = NULL;

           bool matched = iterate_menu (ProgStore.pl, input, &target);
  if (!matched) matched = iterate_menu (ProgStore.os, input, &target);
  if (!matched) matched = iterate_menu (ProgStore.wr, input, &target);

  if (matched)
    {
      /* 按需加载 recipe 信息: 填充好该 recipe 所有信息，其他 recipe 信息不填充 */
      target->preparefn();
      return target;
    }
  else
    {
      return NULL;
    }
}

typedef enum {
  TargetCmd_Get_Source = 1,
  TargetCmd_Set_Source,
  TargetCmd_Reset_Source,
  TargetCmd_Measure_Source,
  TargetCmd_List_Info
} TargetCmd;


/**
 * 由 waiter_handle_user_command() 拆分而来
 */
void
waiter_handle_List_Info (Target *target, const char *input, char *option)
{
  /* combo target 仅展示维护信息 */
  if (target_has_subTargets(target))
    {
      push_combo_stack (target);

      int sub_count = xy_seq_len (target->subTargets);

      char *zh_msg = xy_strcat (3,
        bdyellow(xy_strcat (4, input, " 由以下", xy_int2str(sub_count), "个子目标组成，可使用 chsrc ls <")),
        bdpurple("sub-target"),
        bdyellow("> 分别查看\n"));

      char *en_msg = xy_strcat (3,
        bdyellow(xy_strcat (4, input, " consists of the following ", xy_int2str(sub_count), " sub targets, you can use `chsrc ls <")),
        bdpurple("sub-target"),
        bdyellow("> to view each\n"));

      chsrc_log (CHINESE ? zh_msg : en_msg);

      for (size_t i=0; i<sub_count; i++)
        {
          Target *subTarget = xy_seq_at (target->subTargets, i);
          subTarget->preparefn();

          printf ("%s%s\n",
            indent_level_to_string((current_combo_stack_depth()-1) * 2),
            bdpurple (subTarget->aliases));

          /* 嵌套的 combo 的处理 */
          char *subTarget_alias = target_get_first_alias(subTarget);
          if (target_has_subTargets(subTarget))
            {
              waiter_handle_List_Info (subTarget, subTarget_alias, option);
            }
          else
            {
              cli_print_target_maintain_info (subTarget, subTarget_alias, (current_combo_stack_depth()-1) * 2);
              br();
            }
        }

      if (target->all_subTargets_use_same_source)
        {
          char *msg = CHINESE ? "上述所有子目标借用本目标源"
                              : "All above sub targets use the same source from this";

          Target *shared_target = target->sources_target;

          if (comboTarget_has_subTarget(target, shared_target))
            {
              /* 如果上述已经打印过了，就不再多余打印，参考 JavaScript combo target */
              xy_noop();
            }
          else
            {
              char *alias = target_get_first_alias(shared_target);
              printf ("%s (%s)\n", bdpurple(alias), msg);
              cli_print_target_maintain_info (shared_target, alias, (current_combo_stack_depth()-1) * 2);
            }
        }

      pop_combo_stack();
      return;
    }

  {
  char *msg = CHINESE ? "指定使用某源，请使用 chsrc set " : "To specify a source, use chsrc set ";
  say (bdblue(xy_strcat (3, msg, input, " <code>\n")));
  }

  {
  char *msg = CHINESE ? "可用源: \n" : "Available Sources: \n";
  say (bdgreen(msg));
  }

  {
  char *msg1 = CHINESE ? "换源链接" : "Source URL";
  char *msg2 = CHINESE ? "镜像站"   : "Mirror Name";
  char *format = CHINESE ?
    "  %-13s %-18s %-38s %-10s %s\n" :
    "  %-13s %-18s %-38s %-10s %s\n";
  printf (format,
    "code",  " ",  msg1, " ", msg2);

  say    ("---------    ---------------------------------------------------------    ------------------------");
  cli_print_target_available_sources (target);
  }

  cli_print_target_features (target, input);

  {
  char *msg = CHINESE ? "维护信息:\n" : "Maintainer Information:\n";
  say (bdgreen(msg));
  cli_print_target_maintain_info (target, input, 0);
  }
}


/**
 * 由 waiter_handle_user_command() 拆分而来
 */
void
waiter_handle_Measure_Source (Target *target, const char *input, char *option)
{
  /* 指定了镜像站代码: 仅测速该镜像站的源 */
  if (option && target_has_subTargets(target))
    {
      if (!comboTarget_at_least_1_subTarget_has_source_from_mirror (target, option))
        {
          char *default_msg = "该combo target的所有子目标都不支持你指定的镜像站";
          chsrc_error (default_msg);
          exit (Exit_UserCause);
        }

      for (size_t i=0; i<xy_seq_len(target->subTargets); i++)
        {
          Target *subTarget = xy_seq_at (target->subTargets, i);
          subTarget->preparefn();
          if (target_has_source_from_mirror (subTarget, option))
            {
              println (bdpurple(subTarget->aliases));
              target_measure_source_by_mirror_code (subTarget, option);
              br();
            }
        }
      return;
    }

  if (option)
    {
      target_measure_source_by_mirror_code (target, option);
      return;
    }

  /* target group 不测速，让用户自己分别测速 */
  if (target_has_subTargets(target))
    {
      int sub_count = xy_seq_len (target->subTargets);

      char *zh_msg = xy_strcat (3,
        bdyellow(xy_strcat (4, input, " 由以下", xy_int2str(sub_count), "个子目标组成，可使用 chsrc measure <")),
        bdpurple("sub-target"),
        bdyellow("> 分别测速"));

      char *en_msg = xy_strcat (3,
        bdyellow(xy_strcat (4, input, " consists of the following ", xy_int2str(sub_count), " sub targets, you can use `chsrc measure <")),
        bdpurple("sub-target"),
        bdyellow("> to measure each"));

      chsrc_log (CHINESE ? zh_msg : en_msg);

      for (size_t i=0; i<sub_count; i++)
        {
          Target *subTarget = xy_seq_at (target->subTargets, i);
          subTarget->preparefn();
          println (bdpurple (subTarget->aliases));
        }
    }
  else
    {
      target_select_fastest_source (target);
      return;
    }
}


/**
 * 由 waiter_handle_user_command() 拆分而来
 */
void
waiter_handle_Get_Source (Target *target, const char *input, char *option)
{
  if (target_has_subTargets(target))
    {
      for (size_t i=0; i<xy_seq_len(target->subTargets); i++)
        {
          Target *subTarget = xy_seq_at (target->subTargets, i);
          subTarget->preparefn();
          println (bdpurple(subTarget->aliases));
          waiter_handle_Get_Source (subTarget, target_get_first_alias(subTarget), option);
          br();
        }
      return;
    }

  if (target->getfn)
    {
      target->getfn("");
    }
  else
    {
      chsrc_error (xy_strcat (3, "暂未对 ", input, " 实现 get 功能，邀您帮助: chsrc issue"));
    }
}


/**
 * 由 waiter_handle_user_command() 拆分而来
 */
void
waiter_handle_Set_Source (Target *target, const char *input, char *option)
{
  char *user_defined_url = NULL;
  char *mirror_code = NULL;

  if (helper_is_url (option))
    {
      user_defined_url = option;
    }
  else if (option)
    {
      mirror_code = option;
    }

  if (target_has_subTargets(target))
    {
      push_combo_stack (target);

      if (user_defined_url)
        {
          if (!target->all_subTargets_use_same_source)
            {
              char *default_msg = "该 combo target 不支持用户自定义源，因为它的多个子目标所需要的源不同，无法确定你提供的源到底适用于哪个子目标，因此请尝试单独为每个子目标指定源";
              chsrc_error (default_msg);
              exit (Exit_Unsupported);
            }
        }
      else if (mirror_code)
        {
          if (!comboTarget_at_least_1_subTarget_has_source_from_mirror (target, mirror_code))
            {
              char *default_msg = "该 combo target 的所有子目标都不支持你指定的镜像站，请尝试使用其他镜像站或自定义源";
              chsrc_error (default_msg);
              exit (Exit_Unsupported);
            }
        }

      for (size_t i=0; i<xy_seq_len(target->subTargets); i++)
        {
          Target *subTarget = xy_seq_at (target->subTargets, i);
          subTarget->preparefn();
          println (bdpurple(subTarget->aliases));
          waiter_handle_Set_Source (subTarget, target_get_first_alias(subTarget), option);
          br();
        }

      pop_combo_stack ();
      return;
    }

  if (target->setfn)
    {
      /**
       * Hook时机: 开始运行前可以在这里进行一些拦截操作，当前仅有的拦截为:
       *
       *    1. 检查用户要求设置的作用域，是否真的可以执行
       *
       * 而检查用户自己提供换源URL 与 target->can_user_define 的冲突，则是
       * 在 `chsrc_yield_source()` 里完成的
       */
      if (target_has_subTargets(target))
        {
          /* group target 不要检查，留给后续 sub targets 检查 */
          xy_noop();
        }
      else
        {
          chsrc_check_scope_capability (target);
        }

      target->setfn(option);
    }
  else
    {
      chsrc_error (xy_strcat (3, "暂未对 ", input, " 实现 set 功能，邀您帮助: chsrc issue"));
    }
}


/**
 * 由 waiter_handle_user_command() 拆分而来
 */
void
waiter_handle_Reset_Source (Target *target, const char *input, char *option)
{
  if (target_has_subTargets(target))
    {
      for (size_t i=0; i<xy_seq_len(target->subTargets); i++)
        {
          Target *subTarget = xy_seq_at (target->subTargets, i);
          subTarget->preparefn();
          println (bdpurple(subTarget->aliases));
          waiter_handle_Reset_Source (subTarget, target_get_first_alias(subTarget), option);
          br();
        }
      return;
    }

  if (target->resetfn)
    {
      chsrc_check_scope_capability (target);
      target->resetfn(option);
    }
  else
    {
      chsrc_error (xy_strcat (3, "暂未对 ", input, " 实现 reset 功能，邀您帮助: chsrc issue"));
    }
}


/**
 * 某一个 target 的 authors 们 开始处理用户的某个请求
 *
 * @param  code    对 target 要执行的操作
 * @param  input   用户输入的原目标字符串(为了在提示中还原用户的输入)
 * @param  option  额外的选项/参数，可为NULL
 */
void
waiter_handle_user_command (Target *target, TargetCmd code, const char *input, char *option)
{
  if (TargetCmd_Get_Source==code || TargetCmd_Set_Source==code || TargetCmd_Reset_Source==code)
    {
      if (target_has_subTargets(target))
        {
          int sub_count = xy_seq_len(target->subTargets);
          char *zh_msg = bdyellow(xy_strcat (5, "combo target ", input, " 由 ", xy_int2str(sub_count), " 个子目标组成: "));
          char *en_msg = bdyellow(xy_strcat (5, "Combo target '", input, "' consists of ", xy_int2str(sub_count), " sub targets\n"));

          for (size_t i=0; i<sub_count; i++)
            {
              Target *subTarget = xy_seq_at (target->subTargets, i);
              zh_msg = xy_strcat (3, zh_msg, bdpurple(target_get_first_alias(subTarget)),
                (i < sub_count-1) ? ", " : "");
            }

          chsrc_log (CHINESE ? zh_msg : en_msg);
          br();
        }
    }

  if (TargetCmd_Set_Source==code)
    {
      waiter_handle_Set_Source (target, input, option);
    }
  else if (TargetCmd_Reset_Source==code)
    {
      waiter_handle_Reset_Source (target, input, option);
    }
  else if (TargetCmd_Get_Source==code)
    {
      waiter_handle_Get_Source (target, input, option);
    }
  else if (TargetCmd_List_Info==code)
    {
      waiter_handle_List_Info (target, input, option);
    }
  else if (TargetCmd_Measure_Source==code)
    {
      waiter_handle_Measure_Source (target, input, option);
    }

  /* 核心命令 get, set, reset 完成后需要简短显示维护信息 */
  if (TargetCmd_Get_Source==code || TargetCmd_Set_Source==code || TargetCmd_Reset_Source==code)
    {
      if (target_has_subTargets(target))
        {
          for (size_t i=0; i<xy_seq_len(target->subTargets); i++)
            {
              Target *subTarget = xy_seq_at (target->subTargets, i);
              /* 递归显示 sub targets 信息 */
              subTarget->preparefn();
              cli_print_target_maintain_info_briefly (subTarget, subTarget->aliases);
              // waiter_handle_user_command (subTarget, code, input, option);
            }
        }
      else
        {
          cli_print_target_maintain_info_briefly (target, input);
        }
    }

  if (TargetCmd_Set_Source==code || TargetCmd_Measure_Source==code)
    {
      // 2025-09-19: 已告知该消息给用户一个多月，我们不再告知
      // chsrc_op_epilogue ();
    }

#ifdef XY_DEBUG
  chsrc_debug_target (target);
  chsrc_perform_all_prepare ();
#endif

  return;
}
