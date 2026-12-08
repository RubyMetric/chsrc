/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Name     : chef.c
 * File Authors  : @ccmywish
 * Contributors  : @BingChunMoLi
 *               | @Mikachu2333
 * Created On    : <2025-08-09>
 * Last Modified : <2026-12-08>
 *
 * 本文件的函数能够为一个 target 定义 recipe
 * ------------------------------------------------------------*/

#define def_target(t, aliases) void t##_getsrc(char *option);void t##_setsrc(char *option);void t##_resetsrc(char *option); Target t##_target={aliases};

/* combo target 不需要实现任何操作(除了preparefn)即可使用 */
#define def_comboTarget(t, aliases) Target t##_target={aliases};

/* 仅内部使用的 target，只用来存储源信息，请参考 pl_nodejs_binary 以及 pl_pypi */
#define def_sources_only_target(t, name) Target t##_target={"__internal__sources_only_target__" name "__"}



#define recipe_allow_gsr(t) this->getfn = t##_getsrc; this->setfn = t##_setsrc; this->resetfn = t##_resetsrc;
#define recipe_allow_s(t)   this->getfn = NULL;       this->setfn = t##_setsrc; this->resetfn = NULL;
#define recipe_allow_sr(t)  this->getfn = NULL;       this->setfn = t##_setsrc; this->resetfn = t##_resetsrc;
#define recipe_allow_gs(t)  this->getfn = t##_getsrc; this->setfn = t##_setsrc; this->resetfn = NULL;
#define recipe_allow_NOOP(t)
#define recipe_prepare_this(t,op) Target *this = &t##_target; this->prepared = true; recipe_allow_##op(t);

/* 简化 sources only target 的编写 */
#define recipe_prep_this_sources_only_target(t) Target *this = &t##_target; this->prepared = true; recipe_allow_NOOP(t);

#define recipe_prepare_this_comboTarget(t) Target *this = &t##_target; this->prepared = true; recipe_allow_NOOP(t);

/* 内部 sources only target 的 preparefn 未通过 menu.c 的 add() 注册, 手动挂载 */
#define chef_set_preparefn_for_sources_only_target(t) t##_target.preparefn = t##_prepare;


#define chef_use_this(t) Target *this = &t##_target;
#define chsrc_use_this_source(t) Target *this = &t##_target; Source source = chsrc_yield_source_and_confirm (this, option);

/**
 * 用于定义换源列表
 *
 *   def_sources_begin()
 *   {&UpstreamProvider, "换源URL", "精准测速链接"},
 *   {&某镜像站1,        "换源URL", "精准测速链接"},
 *   {&某镜像站2,        "换源URL",  NULL },  // 若精准测速链接为空，则为模糊测速，默认使用该镜像站的整体测速链接
 *   def_sources_end()
 *
 *   出于代码美观考虑，上述第三列可以写 FeedByPrepare，然后下面使用文档 ./doc/11-如何设置换源链接与测速链接.md 中的函数来填充
 */
#define def_sources_begin()  Source sources[] = {
#define def_sources_end()    }; \
  this->sources_n = xy_c_array_len(sources); \
  char *_sources_storage = xy_malloc0 (sizeof(sources)); \
  memcpy (_sources_storage, sources, sizeof(sources)); \
  this->sources = (Source *)_sources_storage;


void
chef_debug_target (Target *target)
{
#ifdef XY_DEBUG
  if (!target)
    {
      chsrc_debug2 ("target", "Target is NULL");
      return;
    }

  say ("DEBUG Target Information:");
  printf ("  Aliases: %s\n", target->aliases);
  printf ("  Prepare Function: %p\n", target->preparefn);
  printf ("  Prepared?: %d\n", target->prepared);

  if (target_has_subTargets(target))
    {
      printf ("  Sub Targets Count: %d\n", xy_seq_len(target->subTargets));
    }
  else
    {
      printf ("  Get Function: %p\n", target->getfn);
      printf ("  Set Function: %p\n", target->setfn);
      printf ("  Reset Function: %p\n", target->resetfn);

      printf ("  Sources: %p\n", target->sources);
      printf ("  Sources Count: %d\n", target->sources_n);

      printf ("  Chefs Count: %d\n", xy_seq_len(target->authors));
      printf ("  Sauciers Count: %d\n", xy_seq_len(target->contributors));
    }
#endif
}


void
chef_debug_contributor (Contributor *contributor)
{
#ifdef XY_DEBUG
  if (!contributor)
    {
      chsrc_debug2 ("contrib", "Contributor is NULL");
      return;
    }

  say ("DEBUG Contributor Information:");
  printf ("  ID:    %s\n", contributor->id);
  printf ("  Name:  %s\n", contributor->name);
  printf ("  Email: %s\n", contributor->email);
  printf ("  DisplayName: %s\n", contributor->display_name);
#endif
}


/**
 * @brief 登记贡献者
 *
 * @param     id       贡献者 ID，这个ID最好是GitHub用户名，但也可以不是，只需要在 chsrc 内部进行区分即可
 * @param display_name 如果没有提供该参数，则使用 name
 */
void
chef_register_contributor (char *id, char *name, char *email, char *display_name)
{
  if (!id || !name || !email)
    xy_unreached();

  Contributor *contributor = xy_malloc0 (sizeof (Contributor));
  contributor->id = xy_strdup (id);
  contributor->name = xy_strdup (name);
  contributor->email = xy_strdup (email);

  if (!display_name)
    contributor->display_name = xy_strdup (name);
  else
    contributor->display_name = xy_strdup (display_name);

  xy_map_set (ProgStore.contributors, id, contributor);
}


/**
 * @brief 修改 Provider 的测速地址
 *
 * @note 这个修改的是全局 Provider 里的信息。往往用来设置 UpstreamProvider
 */
void
chef_set_provider_smURL (SourceProvider *provider, char *url)
{
  provider->psmi.skip = NotSkip;
  provider->psmi.url = xy_strdup (url);
  chsrc_debug ("chef", xy_strcat (4, "recipe 重新为 ", provider->code, "(镜像站信息本身) 设置测速链接: ", url));
}


/**
 * @brief 修改 Provider 的测速精度
 *
 * @note 这个修改的是全局 Provider 里的信息。往往用来设置 UpstreamProvider
 */
void
chef_set_provider_sm_accuracy (SourceProvider *provider, bool accuracy)
{
  provider->psmi.accurate = accuracy;
  chsrc_debug ("chef", xy_strcat (4, "recipe 重新为 ", provider->code, "(镜像站信息本身) 设置测速精度: ", accuracy ? "精准" : "粗略"));
}


/**
 * @brief 修改 或 补充 某个镜像站的换源链接，即修改 Source.url
 *
 * @example 见 os_ubuntu_resetsrc() 中对非 x86_64 架构源地址的修改
 */
void
chef_set_repoURL (Target *target, SourceProvider *provider, char *url)
{
  xy_cant_be_null (target);
  xy_cant_be_null (provider);
  xy_cant_be_null (url);

  for (int i=0; i < target->sources_n; i++)
    {
      Source *src = &target->sources[i];
      SourceProvider *p = src->provider;
      if (p == provider)
        {
          src->url = xy_strdup (url);
          return;
        }
    }

  xy_unreached();
}


/**
 * @brief 提供一个函数，这个函数基于 "换源链接" 和用户提供的数据来构造和填充精准测速链接
 */
void
chef_set_smURL_with_func (
  Target *target,
  SourceProvider *provider,
  char *(*func)(const char *url, const char *user_data),
  char *user_data)
{
  xy_cant_be_null (target);
  xy_cant_be_null (provider);
  xy_cant_be_null (func);

  for (int i=0; i < target->sources_n; i++)
    {
      Source *src = &target->sources[i];
      SourceProvider *p = src->provider;
      if (p == provider)
        {
          if (src->url)
            {
              src->speed_measure_url = func (src->url, user_data);
              return;
            }
          else
            {
              chsrc_breakdown ("该函数基于已有的换源链接来生成测速链接，但该源的换源链接为空");
            }
        }
    }

  xy_unreached();
}


/**
 * @brief 给 "换源链接" 增加一个后缀来构造和填充专用测速链接
 */
void
chef_set_smURL_with_postfix (Target *target, SourceProvider *provider, char *postfix)
{
  chef_set_smURL_with_func (target, provider, xy_2strcat, postfix);
}


/**
 * @internal 该函数仅用于实现 chef_set_smURL()
 */
char *
_chef_strdup_2nd_argument (const char *DUMMY, const char *str)
{
  return xy_strdup (str);
}

/**
 * @breif 设置 或 修改 某个镜像站的 *精准*测速链接，即修改 Source.speed_measure_url
 */
void
chef_set_smURL (Target *target, SourceProvider *provider, char *url)
{
  chef_set_smURL_with_func (target, provider, _chef_strdup_2nd_argument, url);
}


/**
 * @brief 针对每一个剩下的还未设置专用测速链接的源，对其 "换源链接" 使用函数 `func` 来生成专用测速链接
 */
void
chef_set_rest_smURL_with_func (
  Target *target,
  char *(*func)(const char *url, const char *user_data),
  char *user_data)
{
  xy_cant_be_null (target);

  Source *sources = target->sources;
  int n = target->sources_n;

  for (int i=0; i<n; i++)
    {
      Source *src = &sources[i];
      ProviderType type = src->provider->type;
      if (src->url)
        {
          /* 为空时才修改 或者里面是脏数据 */
          if (NULL==src->speed_measure_url || !hp_is_url (src->speed_measure_url))
            {
              src->speed_measure_url = func (src->url, user_data);
            }
        }
    }
}


/**
 * @brief 针对每一个剩下的还未设置专用测速链接的源，对其 "换源链接" 增加一个后缀来生成专用测速链接
 */
void
chef_set_rest_smURL_with_postfix (Target *target, char *postfix)
{
  chef_set_rest_smURL_with_func (target, xy_2strcat, postfix);
}


void
chef_use_other_target_sources (Target *this, Target *other)
{
  if (!other->prepared)
    {
      if (other->preparefn)
        other->preparefn();
      else
        {
          chef_debug_target (other);
          chsrc_breakdown ("`other` 未定义 _prepare() !");
        }
    }

  this->sources_target = other;
  this->sources = other->sources;
  this->sources_n = other->sources_n;
}


void
recipe_allow_english (Target *target)
{
  xy_cant_be_null (target);
  target->can_english = true;
}

void
recipe_deny_english (Target *target)
{
  xy_cant_be_null (target);
  target->can_english = false;
}


/**
 * @brief 设置该 target 的作用域能力
 */
void
recipe_set_scope_cap (Target *target, Scope scope, ScopeCapability cap)
{
  xy_cant_be_null (target);

  /* 我们在这里固定好索引的位置，而不是直接用 enum 的值，防止以后顺序或者新增枚举值 */
  if (scope == ProjectScope)
    {
      target->scope_caps[ScopeCap_Slot_Project] = cap;
    }
  else if (scope == UserScope)
    {
      target->scope_caps[ScopeCap_Slot_User] = cap;
    }
  else if (scope == SystemScope)
    {
      target->scope_caps[ScopeCap_Slot_System] = cap;
    }
  else
    {
      chsrc_breakdown ("无效的 scope 参数");
    }
}


/**
 * @brief 设置该 target 的默认作用域
 *
 * @note 该函数必须在 recipe_set_scope_cap() 之后调用，以确保默认作用域的能力已经被明确了
 */
void
recipe_set_default_scope (Target *target, Scope scope)
{
  xy_cant_be_null (target);
  target->default_scope = scope;

  ScopeCapability cap = ScopeCap_Unknown;

  if (scope == ProjectScope)
    cap = target->scope_caps[ScopeCap_Slot_Project];
  else if (scope == UserScope)
    cap = target->scope_caps[ScopeCap_Slot_User];
  else if (scope == SystemScope)
    cap = target->scope_caps[ScopeCap_Slot_System];
  else if (scope == ImplementationDefinedScope)
    {
      /* ImplementationDefinedScope 即由 chsrc 根据实际情况来决定，因此我们不对它检查 */
      return;
    }
  else
    {
      chsrc_breakdown ("无效的 scope 参数");
    }

  /* 防止 chef 们写错 */
  if (!scope_cap_is_runnable (cap))
    {
      chsrc_breakdown ("该作用域未被明确支持，无法设置为默认作用域");
    }
}


/**
 * @brief 由于操作系统相关的 target 换源都是系统级，所以 scope 都是固定的，我们提供此快捷函数来设置
 */
void
recipe_set_OS_scope (Target *target)
{
  xy_cant_be_null (target);

  recipe_set_scope_cap (target, ProjectScope, ScopeCap_Unable);
  recipe_set_scope_cap (target, UserScope,    ScopeCap_Unable);
  recipe_set_scope_cap (target, SystemScope,  ScopeCap_Able_And_Implemented);

  recipe_set_default_scope (target, SystemScope);
}



void
recipe_allow_user_define (Target *target)
{
  xy_cant_be_null (target);

  target->can_user_define = true;
  target->user_define_cap_explain = NULL;
}

void
recipe_deny_user_define (Target *target)
{
  xy_cant_be_null (target);

  target->can_user_define = false;

  target->user_define_cap_explain = NULL;
}


void
recipe_set_note (Target *target, const char *note_zh, const char *note_en)
{
  xy_cant_be_null (target);

  const char *msg = CHINESE ? note_zh : note_en;

  if (msg)
    target->note = xy_strdup (msg);
}



/**
 * @brief 验证该 `id` 所指的贡献者确有其人
 */
Contributor *
chef_verify_contributor (const char *id)
{
  xy_cant_be_null (id);

  Contributor *c = xy_map_get (ProgStore.contributors, id);
  if (!c)
    {
      char error[256];
      snprintf (error, sizeof (error), "贡献者 %s 不存在, 是否写错？或请在 chsrc-main.c 中登记该贡献者", id);
      chsrc_breakdown (error);
    }
  return c;
}



/**
 * @brief 设置 Chefs (recipe 主要作者)
 */
void
recipe_set_authors (Target *target, size_t count, ...)
{
  xy_cant_be_null (target);

  if (count == 0)
    {
      chsrc_breakdown ("recipe 一定至少有1位主要作者(authors)");
      return;
    }

  va_list args;
  va_start (args, count);

  target->authors = xy_seq_new ();

  for (size_t i = 0; i < count; i++)
    {
      char *id = va_arg (args, char*);
      xy_seq_push (target->authors, chef_verify_contributor (id));
    }

  va_end (args);
}

void
recipe_set_contributors (Target *target, uint32_t count, ...)
{
  xy_cant_be_null (target);

  target->contributors = xy_seq_new ();

  if (count == 0)
    {
      return;
    }

  va_list args;
  va_start (args, count);

  for (uint32_t i = 0; i < count; i++)
    {
      char *id = va_arg (args, char*);
      xy_seq_push (target->contributors, chef_verify_contributor (id));
    }
  va_end (args);
}



void
chef_set_subTargets (Target *target, uint32_t count, ...)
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



void
recipe_set_created_on (Target *target, char *date)
{
  xy_cant_be_null (target);
  xy_cant_be_null (date);

  target->created_on = xy_strdup (date);
}


void
recipe_set_last_updated (Target *target, char *date)
{
  xy_cant_be_null (target);
  xy_cant_be_null (date);

  target->last_updated = xy_strdup (date);
}


/**
 * @brief 设置 recipe 文件的修订次数，该文件每被修改一次，就加1
 *
 * 可通过 `git log --oneline --follow -- <recipe文件>` 查看已有提交，但应忽略同一提交里改动 3 个及以上
 * recipe 文件的批量提交（如全局重命名），它们不算该 recipe 自身的修订
 */
void
recipe_set_revision_times (Target *target, int times)
{
  xy_cant_be_null (target);

  target->revision_times = times;
}



/**
 * @note 某些 target 需要修改 User-Agent
 * 由于单独测速 (chsrc measure) 的时候也需要进行此项修改，
 * 所以该函数不能仅仅放在 _setsrc() 里，而是应当放在 _prepare() 里
 */
void
recipe_set_user_agent (char *user_agent)
{
  ProgStatus.user_agent = user_agent;
}


void
chef_all_subTargets_use_same_source_from (Target *comboTarget, Target *sources_target)
{
  xy_cant_be_null (comboTarget);

  comboTarget->all_subTargets_use_same_source = true;
  comboTarget->sources_target = sources_target;
}
