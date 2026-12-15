/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Name     : env-var.c
 * File Authors  : @Mikachu2333
 * Contributors  : @ccmywish
 *               |
 * Created On    : <2026-10-28>
 * Last Modified : <2026-11-08>
 *
 * 跨平台环境变量持久化管理模块
 * ------------------------------------------------------------*/

typedef enum EnvOp_t
{
  Env_OK,                /* 已完成操作，Dry Run 时表示已生成计划 */
  Env_Unchanged,         /* 所有目标持久化值已与期望一致，未备份、未写盘 */
  Env_NoPermission,      /* SystemScope 权限不足，未做任何修改 */
  Env_TargetUnwritable,  /* 目标文件/目录/注册表键不可写或备份创建失败 */
  Env_BadName,           /* 变量名不匹配 ^[A-Za-z_][A-Za-z0-9_]*$ */
  Env_BadValue,          /* 值含目标方言危险字符（引号/$/`/换行等） */
  Env_AmbiguousTarget,   /* 未知 shell、多文件值冲突或现有行含复杂动态语法 */
  Env_ScopeUnsupported   /* ProjectScope 等不支持的作用域（防御性） */
}
EnvOp_t;

typedef struct EnvKV_t
{
  const char *name;
  const char *value;     /* NULL 表示删除该变量；"" 表示设为空串 */
}
EnvKV_t;

typedef enum PosixShell_t
{
  PosixShell_Unknown = 0,
  PosixShell_Bash    = 1,
  PosixShell_Zsh     = 2,
  PosixShell_Fish    = 3
}
PosixShell_t;

typedef enum EnvDialect_t
{
  EnvDialect_PosixShell,
  EnvDialect_Fish,
  EnvDialect_EtcEnv,
  EnvDialect_WinRegistry
}
EnvDialect_t;

typedef enum EnvLineMatch_t
{
  EnvLine_NoMatch,
  EnvLine_SafeMatch,
  EnvLine_ComplexMatch
}
EnvLineMatch_t;

/* 仅供 test/fw.c 单元测试注入使用，生产环境保持默认值 */
static int         Env_Test_Force_Shell  = -1;
static const char *Env_Test_Etc_Env_Path = NULL;


/* ============================================================
 * 动态字节缓冲与字符串切片辅助
 * ============================================================ */

static char *
env_strndup (const char *s, size_t n)
{
  char *out = xy_malloc0 (n + 1);
  if (n > 0)
    memcpy (out, s, n);
  out[n] = '\0';
  return out;
}

typedef struct EnvBuf_t
{
  char   *data;
  size_t  len;
  size_t  cap;
}
EnvBuf_t;

static void
env_buf_init (EnvBuf_t *b)
{
  b->cap  = 256;
  b->len  = 0;
  b->data = xy_malloc0 (b->cap);
}

static void
env_buf_reserve (EnvBuf_t *b, size_t extra)
{
  size_t needed = b->len + extra + 1;
  if (needed <= b->cap)
    return;

  size_t new_cap = b->cap;
  while (new_cap < needed)
    {
      new_cap *= 2;
    }

  char *new_data = realloc (b->data, new_cap);
  if (!new_data)
    {
      xy_breakdown ("Memory allocation failed in env_buf_reserve");
    }
  b->data = new_data;
  b->cap  = new_cap;
}

static void
env_buf_append_mem (EnvBuf_t *b, const char *s, size_t n)
{
  if (0 == n)
    return;
  env_buf_reserve (b, n);
  memcpy (b->data + b->len, s, n);
  b->len += n;
  b->data[b->len] = '\0';
}

static void
env_buf_append_str (EnvBuf_t *b, const char *s)
{
  if (!s)
    return;
  env_buf_append_mem (b, s, strlen (s));
}

static void
env_buf_append_char (EnvBuf_t *b, char c)
{
  env_buf_reserve (b, 1);
  b->data[b->len++] = c;
  b->data[b->len]   = '\0';
}

static char *
env_buf_take (EnvBuf_t *b)
{
  char *ret = b->data;
  b->data   = NULL;
  b->len    = 0;
  b->cap    = 0;
  return ret;
}

static void
env_buf_free (EnvBuf_t *b)
{
  if (b->data)
    {
      free (b->data);
      b->data = NULL;
    }
  b->len = 0;
  b->cap = 0;
}


/* ============================================================
 * 变量名与变量值合法性校验（防注入）
 * ============================================================ */

static bool
env_is_ident_start (char c)
{
  return (   ('A' <= c && c <= 'Z')
          || ('a' <= c && c <= 'z')
          || ('_' == c));
}

static bool
env_is_ident_char (char c)
{
  return (   env_is_ident_start (c)
          || ('0' <= c && c <= '9'));
}

static bool
env_validate_name (const char *name)
{
  if (!name || '\0' == name[0])
    return false;

  if (!env_is_ident_start (name[0]))
    return false;

  for (size_t i = 1; name[i] != '\0'; i++)
    {
      if (!env_is_ident_char (name[i]))
        return false;
    }
  return true;
}

static bool
env_validate_value (const char *value, EnvDialect_t dialect, char *out_bad_ch)
{
  if (NULL == value)
    return true; /* NULL 表示删除变量 */

  for (size_t i = 0; value[i] != '\0'; i++)
    {
      unsigned char uc = (unsigned char) value[i];
      char c = value[i];

      /* 所有平台均禁止换行与回车及控制字符（除制表符视方言而定） */
      if ('\r' == c || '\n' == c || (uc < 0x20 && '\t' != c) || 0x7F == uc)
        {
          if (out_bad_ch) *out_bad_ch = c;
          return false;
        }

      if (EnvDialect_WinRegistry == dialect)
        {
          continue;
        }

      /* POSIX Shell / fish / /etc/environment 共同危险字符 */
      if ('$' == c || '`' == c || '"' == c || '\\' == c)
        {
          if (out_bad_ch) *out_bad_ch = c;
          return false;
        }

      /* /etc/environment 使用无引号 NAME=value，额外禁止空白符、# 与单引号 */
      if (EnvDialect_EtcEnv == dialect)
        {
          if (' ' == c || '\t' == c || '#' == c || '\'' == c)
            {
              if (out_bad_ch) *out_bad_ch = c;
              return false;
            }
        }
    }

  return true;
}


/* ============================================================
 * POSIX 行级语法精确识别与改写引擎
 * ============================================================ */

static const char *
env_skip_ws (const char *p)
{
  while (' ' == *p || '\t' == *p)
    {
      p++;
    }
  return p;
}

/**
 * 检查值结尾后是否仅剩空白或合法行尾注释
 * @param require_ws_before_hash  POSIX shell 中引号/裸值后必须有空白才能将 # 视为注释
 */
static bool
env_valid_line_trailer (const char *p, bool require_ws_before_hash)
{
  if ('\0' == *p)
    return true;

  if (require_ws_before_hash && (' ' != *p && '\t' != *p))
    return false;

  p = env_skip_ws (p);
  return ('\0' == *p || '#' == *p);
}

static bool
env_is_unquoted_bad_shell_char (char c)
{
  return (   '$' == c || '`' == c || '"' == c || '\'' == c || '\\' == c
          || ';' == c || '&' == c || '|' == c || '<'  == c || '>'  == c
          || '(' == c || ')' == c || '*' == c || '?'  == c || '['  == c
          || ']' == c || '~' == c);
}

/**
 * 解析 NAME= 右侧字面值（供 PosixShell 与 EtcEnv 共用）
 */
static EnvLineMatch_t
env_parse_posix_rhs (const char *rhs, EnvDialect_t dialect, char **out_val)
{
  if ('\0' == *rhs)
    {
      if (out_val) *out_val = xy_strdup ("");
      return EnvLine_SafeMatch;
    }

  /* NAME= 后直接跟空白：仅当后面为空或 # 注释时才表示空串，否则如 `NAME= cmd` 属于命令前缀 */
  if (' ' == *rhs || '\t' == *rhs)
    {
      const char *after_ws = env_skip_ws (rhs);
      if ('\0' == *after_ws || '#' == *after_ws)
        {
          if (out_val) *out_val = xy_strdup ("");
          return EnvLine_SafeMatch;
        }
      return EnvLine_ComplexMatch;
    }

  if ('#' == *rhs)
    {
      /* `NAME=#foo` 在 shell 中并非注释而是字面 `#foo`，但对 /etc/environment 存在歧义 */
      if (EnvDialect_EtcEnv == dialect)
        return EnvLine_ComplexMatch;
    }

  if ('"' == *rhs)
    {
      const char *start = rhs + 1;
      const char *p     = start;
      while ('\0' != *p && '"' != *p)
        {
          if ('$' == *p || '`' == *p || '\\' == *p)
            return EnvLine_ComplexMatch;
          p++;
        }
      if ('"' != *p)
        return EnvLine_ComplexMatch; /* 未闭合双引号 */

      if (!env_valid_line_trailer (p + 1, true))
        return EnvLine_ComplexMatch;

      if (out_val) *out_val = env_strndup (start, (size_t) (p - start));
      return EnvLine_SafeMatch;
    }

  if ('\'' == *rhs)
    {
      const char *start = rhs + 1;
      const char *p     = start;
      while ('\0' != *p && '\'' != *p)
        {
          /* 若单引号内含有双引号写出时不安全的字符，拒绝自动改写以防语义变化 */
          if ('$' == *p || '`' == *p || '"' == *p || '\\' == *p)
            return EnvLine_ComplexMatch;
          p++;
        }
      if ('\'' != *p)
        return EnvLine_ComplexMatch; /* 未闭合单引号 */

      if (!env_valid_line_trailer (p + 1, true))
        return EnvLine_ComplexMatch;

      if (out_val) *out_val = env_strndup (start, (size_t) (p - start));
      return EnvLine_SafeMatch;
    }

  /* 裸值形式（如 export NVM_NODEJS_ORG_MIRROR=https://... 或 /etc/environment 的 K=V） */
  const char *start = rhs;
  const char *p     = start;
  while ('\0' != *p && ' ' != *p && '\t' != *p)
    {
      if (env_is_unquoted_bad_shell_char (*p))
        return EnvLine_ComplexMatch;
      if (EnvDialect_EtcEnv == dialect && '#' == *p)
        return EnvLine_ComplexMatch;
      p++;
    }

  if (!env_valid_line_trailer (p, true))
    return EnvLine_ComplexMatch;

  if (out_val) *out_val = env_strndup (start, (size_t) (p - start));
  return EnvLine_SafeMatch;
}

/**
 * 检查一行中在 export 之后是否以任意形式出现了目标变量名（用于捕获多变量同行定义，如 `export A=1 TARGET=2`）
 */
static bool
env_export_line_mentions_name (const char *p, const char *name, size_t name_len)
{
  bool in_squote = false;
  bool in_dquote = false;

  while ('\0' != *p)
    {
      if (!in_squote && !in_dquote && '#' == *p)
        break;

      if ('\'' == *p && !in_dquote)
        {
          in_squote = !in_squote;
          p++;
          continue;
        }
      if ('"' == *p && !in_squote)
        {
          in_dquote = !in_dquote;
          p++;
          continue;
        }
      if ('\\' == *p && !in_squote && '\0' != p[1])
        {
          p += 2;
          continue;
        }

      if (!in_squote && !in_dquote && env_is_ident_start (*p))
        {
          const char *id_start = p;
          while (env_is_ident_char (*p))
            p++;
          size_t id_len = (size_t) (p - id_start);
          if (   id_len == name_len
              && 0 == memcmp (id_start, name, name_len)
              && ('=' == *p || ' ' == *p || '\t' == *p || '\0' == *p || ';' == *p))
            {
              return true;
            }
          continue;
        }

      p++;
    }
  return false;
}

static EnvLineMatch_t
env_classify_posix_or_etc_line (const char *line, size_t line_len,
                                const char *name, EnvDialect_t dialect,
                                char **out_val)
{
  /* 行内含有嵌入 NUL 或孤立 CR 视为异常，仅在疑似提及时拒绝，否则忽略 */
  if (memchr (line, '\0', line_len) || memchr (line, '\r', line_len))
    {
      char *copy = xy_malloc0 (line_len + 1);
      for (size_t i = 0; i < line_len; i++)
        copy[i] = ('\0' == line[i]) ? ' ' : line[i];
      bool mentions = (NULL != strstr (copy, name));
      free (copy);
      return mentions ? EnvLine_ComplexMatch : EnvLine_NoMatch;
    }

  char *buf = env_strndup (line, line_len);
  const char *p = env_skip_ws (buf);
  size_t name_len = strlen (name);

  if ('\0' == *p || '#' == *p)
    {
      free (buf);
      return EnvLine_NoMatch;
    }

  bool had_export = false;
  if (0 == strncmp (p, "export", 6) && (' ' == p[6] || '\t' == p[6]))
    {
      had_export = true;
      p = env_skip_ws (p + 6);
    }

  /* 直接以 NAME= 开头 */
  if (0 == strncmp (p, name, name_len) && '=' == p[name_len])
    {
      EnvLineMatch_t res = env_parse_posix_rhs (p + name_len + 1, dialect, out_val);
      free (buf);
      return res;
    }

  /* `export NAME`（无 `=`）或 `export OTHER=1 NAME=2` 等复杂形式 */
  if (had_export && env_export_line_mentions_name (p, name, name_len))
    {
      free (buf);
      return EnvLine_ComplexMatch;
    }

  free (buf);
  return EnvLine_NoMatch;
}

static EnvLineMatch_t
env_classify_fish_line (const char *line, size_t line_len,
                        const char *name, char **out_val)
{
  if (memchr (line, '\0', line_len) || memchr (line, '\r', line_len))
    {
      char *copy = xy_malloc0 (line_len + 1);
      for (size_t i = 0; i < line_len; i++)
        copy[i] = ('\0' == line[i]) ? ' ' : line[i];
      bool mentions = (NULL != strstr (copy, name));
      free (copy);
      return mentions ? EnvLine_ComplexMatch : EnvLine_NoMatch;
    }

  char *buf = env_strndup (line, line_len);
  const char *p = env_skip_ws (buf);
  size_t name_len = strlen (name);

  if ('\0' == *p || '#' == *p)
    {
      free (buf);
      return EnvLine_NoMatch;
    }

  /* 必须是独立的 `set` 命令 */
  if (0 != strncmp (p, "set", 3) || (' ' != p[3] && '\t' != p[3]))
    {
      free (buf);
      return EnvLine_NoMatch;
    }

  p = env_skip_ws (p + 3);

  bool has_export   = false;
  bool has_bad_flag = false;

  while ('-' == *p)
    {
      if ('-' == p[1] && (' ' == p[2] || '\t' == p[2] || '\0' == p[2]))
        {
          p = env_skip_ws (p + 2);
          break;
        }
      else if ('-' == p[1])
        {
          /* 长选项 */
          const char *opt_start = p;
          while ('\0' != *p && ' ' != *p && '\t' != *p)
            p++;
          size_t opt_len = (size_t) (p - opt_start);
          if (8 == opt_len && 0 == memcmp (opt_start, "--export", 8))
            has_export = true;
          else if (8 == opt_len && 0 == memcmp (opt_start, "--global", 8))
            xy_noop ();
          else
            has_bad_flag = true;
        }
      else
        {
          /* 短选项组合，如 -x, -gx, -xg, -Ux, -e */
          p++;
          if ('\0' == *p || ' ' == *p || '\t' == *p)
            {
              has_bad_flag = true;
            }
          while ('\0' != *p && ' ' != *p && '\t' != *p)
            {
              if ('x' == *p)
                has_export = true;
              else if ('g' == *p)
                xy_noop ();
              else
                has_bad_flag = true;
              p++;
            }
        }
      p = env_skip_ws (p);
    }

  /* 读取变量名 token */
  const char *var_start = p;
  while ('\0' != *p && ' ' != *p && '\t' != *p && ';' != *p && '#' != *p)
    p++;
  size_t var_len = (size_t) (p - var_start);

  if (0 == var_len)
    {
      free (buf);
      return EnvLine_NoMatch;
    }

  bool matched_var = (var_len == name_len && 0 == memcmp (var_start, name, name_len));
  if (!matched_var)
    {
      /* 如 `set -e OTHER TARGET` 一类多变量操作 */
      if (has_bad_flag && env_export_line_mentions_name (p, name, name_len))
        {
          free (buf);
          return EnvLine_ComplexMatch;
        }
      free (buf);
      return EnvLine_NoMatch;
    }

  /* 命中了变量名，但选项不是纯导出（如 -Ux universal、-e erase、无 -x 等），拒绝自动覆写 */
  if (!has_export || has_bad_flag)
    {
      free (buf);
      return EnvLine_ComplexMatch;
    }

  if (';' == *p)
    {
      free (buf);
      return EnvLine_ComplexMatch;
    }

  p = env_skip_ws (p);
  if ('\0' == *p || '#' == *p)
    {
      /* `set -x NAME` 无参数在 fish 中为空列表而非空串，视为复杂语法保护 */
      free (buf);
      return EnvLine_ComplexMatch;
    }

  /* 解析单个值参数 */
  if ('"' == *p)
    {
      const char *vstart = p + 1;
      const char *vp     = vstart;
      while ('\0' != *vp && '"' != *vp)
        {
          if ('$' == *vp || '`' == *vp || '\\' == *vp)
            {
              free (buf);
              return EnvLine_ComplexMatch;
            }
          vp++;
        }
      if ('"' != *vp || !env_valid_line_trailer (vp + 1, true))
        {
          free (buf);
          return EnvLine_ComplexMatch;
        }
      if (out_val) *out_val = env_strndup (vstart, (size_t) (vp - vstart));
      free (buf);
      return EnvLine_SafeMatch;
    }

  if ('\'' == *p)
    {
      const char *vstart = p + 1;
      const char *vp     = vstart;
      while ('\0' != *vp && '\'' != *vp)
        {
          if ('$' == *vp || '`' == *vp || '"' == *vp || '\\' == *vp)
            {
              free (buf);
              return EnvLine_ComplexMatch;
            }
          vp++;
        }
      if ('\'' != *vp || !env_valid_line_trailer (vp + 1, true))
        {
          free (buf);
          return EnvLine_ComplexMatch;
        }
      if (out_val) *out_val = env_strndup (vstart, (size_t) (vp - vstart));
      free (buf);
      return EnvLine_SafeMatch;
    }

  const char *vstart = p;
  const char *vp     = vstart;
  while ('\0' != *vp && ' ' != *vp && '\t' != *vp)
    {
      if (env_is_unquoted_bad_shell_char (*vp) || '#' == *vp)
        {
          free (buf);
          return EnvLine_ComplexMatch;
        }
      vp++;
    }
  if (!env_valid_line_trailer (vp, true))
    {
      free (buf);
      return EnvLine_ComplexMatch;
    }

  if (out_val) *out_val = env_strndup (vstart, (size_t) (vp - vstart));
  free (buf);
  return EnvLine_SafeMatch;
}

static EnvLineMatch_t
env_classify_line (const char *line, size_t line_len,
                   const char *name, EnvDialect_t dialect,
                   char **out_val)
{
  if (out_val) *out_val = NULL;

  EnvLineMatch_t match;
  switch (dialect)
    {
    case EnvDialect_PosixShell:
    case EnvDialect_EtcEnv:
      match = env_classify_posix_or_etc_line (line, line_len, name, dialect, out_val);
      break;
    case EnvDialect_Fish:
      match = env_classify_fish_line (line, line_len, name, out_val);
      break;
    default:
      xy_unreached ();
      return EnvLine_NoMatch;
    }
  /* 未匹配的命令仍可能改动目标变量。复杂赋值、取消导出或删除不能当作
   * 无关行跳过，否则 reset 会漏删，get 也会报告错误的持久化值。 */
  if (EnvLine_NoMatch == match && EnvDialect_EtcEnv != dialect)
    {
      char *copy = env_strndup (line, line_len);
      const char *p = env_skip_ws (copy);
      const char *commands[] = { "readonly", "declare", "typeset", "local", "unset",
                                 "export", "set", "builtin", "command", "eval" };
      bool mutates = false;
      for (size_t i = 0; i < xy_c_array_len (commands); i++)
        {
          size_t n = strlen (commands[i]);
          if (0 == strncmp (p, commands[i], n) && (' ' == p[n] || '\t' == p[n]))
            { mutates = true; break; }
        }
      bool single = false, doub = false;
      size_t name_len = strlen (name);
      for (size_t i = 0; p[i]; i++)
        {
          char c = p[i];
          if (!single && '\\' == c && p[i + 1]) { i++; continue; }
          if (!single && !doub && '#' == c
              && (0 == i || strchr (" \t;|&", p[i - 1]))) break;
          if (!single && !doub && strchr (";|&", c))
            {
              const char *next = env_skip_ws (p + i + 1);
              for (size_t j = 0; j < xy_c_array_len (commands); j++)
                {
                  size_t n = strlen (commands[j]);
                  if (0 == strncmp (next, commands[j], n)
                      && (' ' == next[n] || '\t' == next[n])) mutates = true;
                }
            }
          if (!doub && '\'' == c) { single = !single; continue; }
          if (!single && '"' == c) { doub = !doub; continue; }
          if ((mutates || (!single && !doub)) && (0 == i || !env_is_ident_char (p[i - 1]))
              && 0 == strncmp (p + i, name, name_len)
              && !env_is_ident_char (p[i + name_len])
              && (mutates || '=' == p[i + name_len]))
            {
              match = EnvLine_ComplexMatch;
              break;
            }
        }
      free (copy);
    }
  return match;
}

static char *
env_format_canonical_line (const char *name, const char *value, EnvDialect_t dialect)
{
  switch (dialect)
    {
    case EnvDialect_PosixShell:
      return xy_strcat (5, "export ", name, "=\"", value, "\"");
    case EnvDialect_Fish:
      return xy_strcat (5, "set -x ", name, " \"", value, "\"");
    case EnvDialect_EtcEnv:
      return xy_strcat (3, name, "=", value);
    default:
      xy_unreached ();
      return NULL;
    }
}


/* ============================================================
 * 文件读写与内容转换
 * ============================================================ */

#include "env-shell.c"

/**
 * 在内存中对单个配置文件内容应用 kvs 修改：
 * - 第 1 处安全匹配原位替换为标准格式；
 * - 同文件后续重复安全匹配行剔除；
 * - value == NULL 删除所有安全匹配行；
 * - 仅在生效的配置文件中追加缺失的变量，旧配置只同步已有定义；
 * - 遇到复杂动态行立即返回 Env_AmbiguousTarget 并携带精确文件路径与行号。
 */
static EnvOp_t
env_transform_content (const char   *old_content,
                       size_t        old_len,
                       EnvDialect_t  dialect,
                       const EnvKV_t *kvs,
                       size_t        kv_count,
                       const char   *display_path,
                       char        **out_new_content,
                       size_t       *out_new_len,
                       bool          append_missing,
                       char        **out_err)
{
  *out_new_content = NULL;
  *out_new_len     = 0;

  bool *seen = xy_malloc0 (kv_count > 0 ? kv_count * sizeof (bool) : 1);
  EnvBuf_t out;
  env_buf_init (&out);

  size_t pos    = 0;
  size_t lineno = 0;
  EnvShellContext_t context = {0};

  while (pos < old_len)
    {
      lineno++;
      const char *nl = memchr (old_content + pos, '\n', old_len - pos);
      size_t raw_len = nl ? (size_t) (nl - (old_content + pos) + 1) : (old_len - pos);
      const char *raw_line = old_content + pos;

      size_t body_len = raw_len;
      const char *eol = "\n";
      size_t eol_len  = 1;

      if (body_len > 0 && '\n' == raw_line[body_len - 1])
        {
          body_len--;
          if (body_len > 0 && '\r' == raw_line[body_len - 1])
            {
              body_len--;
              eol     = "\r\n";
              eol_len = 2;
            }
        }

      bool top_level = env_shell_scan_line (&context, raw_line, body_len, dialect);
      int matched_idx = -1;
      for (size_t k = 0; k < kv_count; k++)
        {
          EnvLineMatch_t m = env_classify_line (raw_line, body_len, kvs[k].name, dialect, NULL);
          if (!top_level && env_shell_mentions_name (raw_line, body_len, kvs[k].name))
            {
              free (seen);
              env_buf_free (&out);
              return env_shell_context_error (display_path, lineno, out_err);
            }
          if (EnvLine_ComplexMatch == m)
            {
              char *line_str = xy_int2str ((int) lineno);
              if (out_err)
                {
                  *out_err = ENGLISH
                    ? xy_strcat (7, "Complex or dynamic syntax for `", kvs[k].name,
                                 "` in ", display_path, ":", line_str,
                                 "; refusing automatic modification to protect your configuration. Please edit it manually.")
                    : xy_strcat (7, "配置文件 ", display_path, ":", line_str,
                                 " 处的变量 `", kvs[k].name,
                                 "` 含有动态展开或复杂语法，为保护您的配置已拒绝自动修改，请手工编辑");
                }
              free (line_str);
              free (seen);
              env_buf_free (&out);
              return Env_AmbiguousTarget;
            }
          if (EnvLine_SafeMatch == m && matched_idx < 0)
            {
              matched_idx = (int) k;
            }
        }

      if (matched_idx < 0)
        {
          /* 无关行（含注释、历史 # ------ chsrc BLOCK 注释等）原样保留 */
          env_buf_append_mem (&out, raw_line, raw_len);
        }
      else
        {
          size_t k = (size_t) matched_idx;
          if (NULL == kvs[k].value)
            {
              /* 删除该行 */
              xy_noop ();
            }
          else if (!seen[k])
            {
              seen[k] = true;
              char *canon = env_format_canonical_line (kvs[k].name, kvs[k].value, dialect);
              env_buf_append_str (&out, canon);
              env_buf_append_mem (&out, eol, eol_len);
              free (canon);
            }
          else
            {
              /* 同文件后续重复定义直接折叠剔除 */
              xy_noop ();
            }
        }

      pos += raw_len;
    }

  if (EnvDialect_EtcEnv != dialect && !env_shell_at_top_level (&context))
    {
      free (seen);
      env_buf_free (&out);
      return env_shell_context_error (display_path, lineno, out_err);
    }

  /* 追加文件中尚未出现且非删除的变量 */
  for (size_t k = 0; k < kv_count; k++)
    {
      if (append_missing && NULL != kvs[k].value && !seen[k])
        {
          if (out.len > 0 && '\n' != out.data[out.len - 1])
            {
              env_buf_append_char (&out, '\n');
            }
          char *canon = env_format_canonical_line (kvs[k].name, kvs[k].value, dialect);
          env_buf_append_str (&out, canon);
          env_buf_append_char (&out, '\n');
          free (canon);
        }
    }

  free (seen);

  *out_new_len     = out.len;
  *out_new_content = env_buf_take (&out);
  return Env_OK;
}


/* ============================================================
 * POSIX Shell 检测与配置文件集合
 * ============================================================ */

#ifndef XY_Build_For_Windows
#include <sys/types.h>

static PosixShell_t
env_shell_from_name (const char *raw_name, bool *out_known_unsupported)
{
  if (out_known_unsupported) *out_known_unsupported = false;
  if (!raw_name || '\0' == raw_name[0])
    return PosixShell_Unknown;

  /* 取路径 basename */
  const char *base = strrchr (raw_name, '/');
  base = base ? (base + 1) : raw_name;

  /* 登录 shell 可能带有前导 '-'，如 -zsh、-bash */
  while ('-' == *base)
    base++;

  if (xy_streql (base, "bash"))
    return PosixShell_Bash;
  if (xy_streql (base, "zsh"))
    return PosixShell_Zsh;
  if (xy_streql (base, "fish"))
    return PosixShell_Fish;

  if (   xy_streql (base, "csh")      || xy_streql (base, "tcsh")
      || xy_streql (base, "nu")       || xy_streql (base, "nushell")
      || xy_streql (base, "pwsh")     || xy_streql (base, "powershell")
      || xy_streql (base, "elvish")   || xy_streql (base, "xonsh")
      || xy_streql (base, "ksh")      || xy_streql (base, "mksh"))
    {
      if (out_known_unsupported) *out_known_unsupported = true;
    }

  return PosixShell_Unknown;
}

static char *
env_get_parent_comm (const char *proc_path)
{
  pid_t ppid = getppid ();
  if (ppid <= 1)
    return NULL;

  /* Linux 优先直读 /proc/<ppid>/comm，零子进程开销且安静 */
  char *comm = xy_file_read (proc_path);
  if (comm)
    {
      char *name = xy_str_strip (comm);
      free (comm);
      if (*name) return name;
      free (name);
    }

  /* macOS / BSD 回退至 ps */
  char ps_cmd[96];
  snprintf (ps_cmd, sizeof (ps_cmd), "ps -p %d -o comm= 2>/dev/null", (int) ppid);
  char *out = xy_run (ps_cmd, 1);
  if (out)
    {
      char *stripped = xy_str_strip (out);
      free (out);
      if ('\0' == stripped[0])
        {
          free (stripped);
          return NULL;
        }
      return stripped;
    }
  return NULL;
}

static PosixShell_t
env_detect_posix_shell (void)
{
  if (Env_Test_Force_Shell >= 0)
    return (PosixShell_t) Env_Test_Force_Shell;

  /* 1. 优先检查直接父进程名（支持用户在 bash 登录下临时进入交互式 zsh/fish/nu） */
  char proc_path[64];
  snprintf (proc_path, sizeof (proc_path), "/proc/%d/comm", (int) getppid ());
  char *ppid_comm = env_get_parent_comm (proc_path);
  if (ppid_comm)
    {
      bool unsupported_interactive = false;
      PosixShell_t s = env_shell_from_name (ppid_comm, &unsupported_interactive);
      free (ppid_comm);
      if (PosixShell_Unknown != s)
        return s;
      if (unsupported_interactive)
        return PosixShell_Unknown;
    }

  /* 2. 父进程为 sh/dash 包装器或脚本解释器时，回退精确匹配 $SHELL */
  const char *shell_env = getenv ("SHELL");
  if (shell_env && '\0' != shell_env[0])
    {
      return env_shell_from_name (shell_env, NULL);
    }

  return PosixShell_Unknown;
}

static bool
env_is_migrated_legacy_fish_var (const char *name)
{
  static const char *const legacy_vars[] = {
    "RUSTUP_DIST_SERVER",
    "RUSTUP_UPDATE_ROOT",
    "PUB_HOSTED_URL",
    "FLUTTER_STORAGE_BASE_URL",
    "NVM_NODEJS_ORG_MIRROR",
    "HOMEBREW_API_DOMAIN",
    "HOMEBREW_BOTTLE_DOMAIN",
    "HOMEBREW_BREW_GIT_REMOTE",
    "HOMEBREW_CORE_GIT_REMOTE"
  };

  for (size_t i = 0; i < xy_c_array_len (legacy_vars); i++)
    {
      if (xy_streql (name, legacy_vars[i]))
        return true;
    }
  return false;
}

static char *
env_build_unknown_shell_error (const EnvKV_t *kvs, size_t kv_count)
{
  const char *shell_env = getenv ("SHELL");
  const char *shown     = (shell_env && '\0' != shell_env[0]) ? shell_env : "(unset)";

  EnvBuf_t hint;
  env_buf_init (&hint);

  if (ENGLISH)
    {
      env_buf_append_str (&hint, "Unable to confirm current shell (SHELL=");
      env_buf_append_str (&hint, shown);
      env_buf_append_str (&hint, "; supported shells: bash, zsh, fish). Refusing to guess target rc file.");
      if (kvs && kv_count > 0)
        {
          env_buf_append_str (&hint, " Please configure the following variable(s) manually in your shell profile:");
          for (size_t i = 0; i < kv_count; i++)
            {
              env_buf_append_str (&hint, "\n  ");
              if (kvs[i].value)
                {
                  env_buf_append_str (&hint, kvs[i].name);
                  env_buf_append_str (&hint, "=\"");
                  env_buf_append_str (&hint, kvs[i].value);
                  env_buf_append_str (&hint, "\"");
                }
              else
                {
                  env_buf_append_str (&hint, "unset ");
                  env_buf_append_str (&hint, kvs[i].name);
                }
            }
        }
    }
  else
    {
      env_buf_append_str (&hint, "无法精确确认当前 Shell 类型 (SHELL=");
      env_buf_append_str (&hint, shown);
      env_buf_append_str (&hint, "，当前仅自动支持 bash、zsh、fish)，已拒绝猜测写入配置文件。");
      if (kvs && kv_count > 0)
        {
          env_buf_append_str (&hint, "请手工在您的 Shell 配置文件中设置以下环境变量:");
          for (size_t i = 0; i < kv_count; i++)
            {
              env_buf_append_str (&hint, "\n  ");
              if (kvs[i].value)
                {
                  env_buf_append_str (&hint, kvs[i].name);
                  env_buf_append_str (&hint, "=\"");
                  env_buf_append_str (&hint, kvs[i].value);
                  env_buf_append_str (&hint, "\"");
                }
              else
                {
                  env_buf_append_str (&hint, "unset ");
                  env_buf_append_str (&hint, kvs[i].name);
                }
            }
        }
    }

  return env_buf_take (&hint);
}

typedef struct PosixFileSpec_t
{
  const char  *display_path;
  EnvDialect_t dialect;
  bool         legacy_only; /* 只更新已有定义，不追加缺失变量 */
}
PosixFileSpec_t;

static char *
env_fish_path (const char *name)
{
  const char *root = getenv ("XDG_CONFIG_HOME");
  if (!root || !*root) root = "~/.config";
  char *dir = xy_path_join (root, "fish");
  char *path = xy_path_join (dir, name);
  free (dir);
  return path;
}

/* Read and write share shell startup paths. The caller owns each path. */
static size_t
env_user_file_specs (PosixShell_t shell, PosixFileSpec_t *specs)
{
  size_t n = 0;
  if (PosixShell_Bash == shell)
    {
      const char *login_paths[] = { "~/.bash_profile", "~/.bash_login", "~/.profile" };
      size_t active = 2;
      for (size_t i = 0; i < 3; i++)
        {
          char *path = xy_normalize_path (login_paths[i]);
          bool readable = xy_file_exist (path) && 0 == access (path, R_OK);
          free (path);
          if (readable) { active = i; break; }
        }
      specs[n++] = (PosixFileSpec_t) { xy_strdup ("~/.bashrc"), EnvDialect_PosixShell, false };
      specs[n++] = (PosixFileSpec_t) { xy_strdup (login_paths[active]), EnvDialect_PosixShell, false };
      for (size_t i = 0; i < 3; i++)
        if (i != active)
          specs[n++] = (PosixFileSpec_t) { xy_strdup (login_paths[i]), EnvDialect_PosixShell, true };
    }
  else if (PosixShell_Zsh == shell)
    {
      const char *root = getenv ("ZDOTDIR");
      if (!root) root = "~";
      if (!*root) root = ".";
      specs[n++] = (PosixFileSpec_t) { xy_path_join (root, ".zshrc"), EnvDialect_PosixShell, false };
      specs[n++] = (PosixFileSpec_t) { xy_path_join (root, ".zprofile"), EnvDialect_PosixShell, false };
    }
  else if (PosixShell_Fish == shell)
    {
      specs[n++] = (PosixFileSpec_t) { env_fish_path ("conf.d/chsrc.fish"), EnvDialect_Fish, false };
      specs[n++] = (PosixFileSpec_t) { env_fish_path ("config.fish"), EnvDialect_Fish, true };
    }
  return n;
}

static void
env_free_file_specs (PosixFileSpec_t *specs, size_t count)
{
  for (size_t i = 0; i < count; i++) free ((void *) specs[i].display_path);
}

/* 文件更新层不依赖 EnvOp_t；这里保留环境变量 API 的返回值约定。 */
static EnvOp_t
env_commit_file_updates (const FileUpdate_Plan_t *ops, size_t count, char **out_err)
{
  switch (chsrc_update_files_transactionally (ops, count, out_err))
    {
    case TxFilesUpdate_OK:        return Env_OK;
    case TxFilesUpdate_Unchanged: return Env_Unchanged;
    case TxFilesUpdate_Failed:    return Env_TargetUnwritable;
    default:                  xy_unreached (); return Env_TargetUnwritable;
    }
}

/* 可选配置只允许“普通文件”或“确实不存在”；查询失败和目录不能当作空配置。 */
static EnvOp_t
env_read_optional_file (const char *path, bool *existed, char **content, size_t *len,
                        char **out_err)
{
  *content = NULL;
  *len = 0;
  XyStatError error;
  *existed = xy_stat_is_file (path, &error);
  if (*existed && xy_file_read_bytes (path, content, len)) return Env_OK;
  if (!*existed && XY_Stat_Not_Found == error)
    {
      *content = xy_strdup ("");
      return Env_OK;
    }
  if (out_err)
    *out_err = xy_2strcat (ENGLISH ? "Unable to read configuration file: " : "无法读取配置文件: ", path);
  return Env_TargetUnwritable;
}

static bool
env_file_mentions_any_kv (const char *display_path, EnvDialect_t dialect,
                          const EnvKV_t *kvs, size_t kv_count)
{
  char *norm = xy_normalize_path (display_path);
  char  *content = NULL;
  size_t len     = 0;
  bool existed = false;
  if (Env_OK != env_read_optional_file (norm, &existed, &content, &len, NULL))
    {
      free (norm);
      return false;
    }
  free (norm);

  bool found = false;
  size_t pos = 0;
  while (pos < len && !found)
    {
      const char *nl = memchr (content + pos, '\n', len - pos);
      size_t raw_len = nl ? (size_t) (nl - (content + pos) + 1) : (len - pos);
      size_t body_len = raw_len;
      if (body_len > 0 && '\n' == content[pos + body_len - 1])
        {
          body_len--;
          if (body_len > 0 && '\r' == content[pos + body_len - 1])
            body_len--;
        }

      for (size_t k = 0; k < kv_count; k++)
        {
          if (EnvLine_NoMatch != env_classify_line (content + pos, body_len, kvs[k].name, dialect, NULL))
            {
              found = true;
              break;
            }
        }
      pos += raw_len;
    }

  free (content);
  return found;
}

/* 由各 shell 的启动文件列表决定检查路径，保持与 get/set 的路径解析一致。 */
static void
env_check_other_shells (PosixShell_t current, const EnvKV_t *kvs, size_t count)
{
  const PosixShell_t shells[] = { PosixShell_Bash, PosixShell_Zsh, PosixShell_Fish };
  for (size_t i = 0; i < xy_c_array_len (shells); i++)
    {
      if (shells[i] == current) continue;
      PosixFileSpec_t specs[4];
      size_t n = env_user_file_specs (shells[i], specs);
      for (size_t j = 0; j < n; j++)
        {
          const char *path = specs[j].display_path;
          if (!env_file_mentions_any_kv (path, specs[j].dialect, kvs, count)) continue;
          char *msg = ENGLISH
            ? xy_strcat (3, "Detected matching variable definition in ", path,
                         ". Switch to that shell to update it as well")
            : xy_strcat (3, "检测到 ", path, " 中也存在同名环境变量定义，若您同时使用该 Shell 可切换后同步更新");
          chsrc_note2 (msg);
          free (msg);
        }
      env_free_file_specs (specs, n);
    }
}

/* 仅准备快照和新内容。是否需要备份、写入由事务层统一判断。 */
static EnvOp_t
env_prepare_update (FileUpdate_Plan_t *op, const PosixFileSpec_t *spec,
                    const EnvKV_t *kvs, size_t count, char **out_err)
{
  op->display_path = spec->display_path;
  op->norm_path = xy_normalize_path (op->display_path);
  EnvOp_t rc = env_read_optional_file (op->norm_path, &op->existed, &op->old_content,
                                       &op->old_len, out_err);
  if (Env_OK != rc) return rc;

  return env_transform_content (op->old_content, op->old_len, spec->dialect,
                                kvs, count, op->display_path, &op->new_content,
                                &op->new_len, !spec->legacy_only, out_err);
}

static EnvOp_t
env_apply_posix (const EnvKV_t *kvs, size_t kv_count, PosixShell_t *out_shell, char **out_err)
{
  PosixShell_t shell = PosixShell_Unknown;
  EnvDialect_t dialect = EnvDialect_EtcEnv;
  if (!chsrc_in_system_scope_mode ())
    {
      shell = env_detect_posix_shell ();
      if (PosixShell_Unknown == shell)
        {
          if (out_err) *out_err = env_build_unknown_shell_error (kvs, kv_count);
          return Env_AmbiguousTarget;
        }
      dialect = PosixShell_Fish == shell ? EnvDialect_Fish : EnvDialect_PosixShell;
    }
  if (out_shell) *out_shell = shell;

  for (size_t k = 0; k < kv_count; k++)
    {
      if (env_validate_value (kvs[k].value, dialect, NULL)) continue;
      if (out_err)
        {
          const char *target = EnvDialect_EtcEnv == dialect ? "/etc/environment" : "Shell";
          *out_err = ENGLISH
            ? xy_strcat (4, "Value for `", kvs[k].name, "` contains unsafe characters for ", target)
            : xy_strcat (5, "变量 `", kvs[k].name, "` 的值含有 ", target, " 不安全字符");
        }
      return Env_BadValue;
    }

  PosixFileSpec_t specs[4];
  size_t count;
  if (EnvDialect_EtcEnv == dialect)
    {
      const char *path = Env_Test_Etc_Env_Path ? Env_Test_Etc_Env_Path : "/etc/environment";
      specs[0] = (PosixFileSpec_t) { xy_strdup (path), dialect, false };
      count = 1;
    }
  else
    count = env_user_file_specs (shell, specs);

  FileUpdate_Plan_t ops[xy_c_array_len (specs)] = {0};
  size_t prepared = 0;
  EnvOp_t rc = Env_OK;
  for (size_t i = 0; i < count; i++)
    {
      if (PosixShell_Fish == shell && specs[i].legacy_only)
        {
          /* 仅从 config.fish 移除已迁移的变量，新值写入 conf.d/chsrc.fish。 */
          EnvKV_t *cleanup = xy_malloc0 (kv_count * sizeof (*cleanup));
          size_t n = 0;
          for (size_t k = 0; k < kv_count; k++)
            {
              if (env_is_migrated_legacy_fish_var (kvs[k].name))
                cleanup[n++] = (EnvKV_t) { kvs[k].name, NULL };
              else if (env_file_mentions_any_kv (specs[i].display_path, dialect, &kvs[k], 1))
                chsrc_note2 (ENGLISH ? "Check config.fish for overrides of conf.d/chsrc.fish"
                                     : "请检查 config.fish 中的同名变量是否覆盖 conf.d/chsrc.fish");
            }
          if (n > 0) rc = env_prepare_update (&ops[prepared++], &specs[i], cleanup, n, out_err);
          free (cleanup);
        }
      else
        rc = env_prepare_update (&ops[prepared++], &specs[i], kvs, kv_count, out_err);
      if (Env_OK != rc) break;
    }

  if (Env_OK == rc) rc = env_commit_file_updates (ops, prepared, out_err);
  for (size_t i = 0; i < prepared; i++)
    {
      free (ops[i].norm_path);
      free (ops[i].old_content);
      free (ops[i].new_content);
    }
  env_free_file_specs (specs, count);
  if (Env_OK == rc && EnvDialect_EtcEnv != dialect)
    env_check_other_shells (shell, kvs, kv_count);
  return rc;
}

static EnvOp_t
env_query_single_posix_file (const char *display_path, EnvDialect_t dialect,
                             const char *name, bool *out_found, char **out_val,
                             char **out_err)
{
  *out_found = false;
  *out_val   = NULL;

  char *norm = xy_normalize_path (display_path);
  char *content = NULL;
  size_t len = 0;
  bool existed = false;
  EnvOp_t read_result = env_read_optional_file (norm, &existed, &content, &len, out_err);
  free (norm);
  if (Env_OK != read_result) return read_result;

  size_t pos    = 0;
  size_t lineno = 0;
  EnvShellContext_t context = {0};

  while (pos < len)
    {
      lineno++;
      const char *nl = memchr (content + pos, '\n', len - pos);
      size_t raw_len = nl ? (size_t) (nl - (content + pos) + 1) : (len - pos);
      size_t body_len = raw_len;
      if (body_len > 0 && '\n' == content[pos + body_len - 1])
        {
          body_len--;
          if (body_len > 0 && '\r' == content[pos + body_len - 1])
            body_len--;
        }

      char *parsed = NULL;
      bool top_level = env_shell_scan_line (&context, content + pos, body_len, dialect);
      if (!top_level && env_shell_mentions_name (content + pos, body_len, name))
        {
          free (content);
          free (*out_val);
          *out_val = NULL;
          *out_found = false;
          return env_shell_context_error (display_path, lineno, out_err);
        }
      EnvLineMatch_t m = env_classify_line (content + pos, body_len, name, dialect, &parsed);
      if (EnvLine_ComplexMatch == m)
        {
          char *line_str = xy_int2str ((int) lineno);
          if (out_err)
            {
              *out_err = ENGLISH
                ? xy_strcat (6, "Complex or dynamic syntax for `", name,
                             "` in ", display_path, ":", line_str)
                    : xy_strcat (7, "配置文件 ", display_path, ":", line_str,
                             " 处的变量 `", name, "` 含有动态展开或复杂语法，无法精确确认持久化值");
            }
          free (line_str);
          free (content);
          if (*out_val)
            {
              free (*out_val);
              *out_val   = NULL;
              *out_found = false;
            }
          return Env_AmbiguousTarget;
        }
      else if (EnvLine_SafeMatch == m)
        {
          if (*out_val) free (*out_val);
          *out_val   = parsed;
          *out_found = true;
        }

      pos += raw_len;
    }

  if (EnvDialect_EtcEnv != dialect && !env_shell_at_top_level (&context))
    {
      free (content);
      free (*out_val);
      *out_val = NULL;
      *out_found = false;
      return env_shell_context_error (display_path, lineno, out_err);
    }
  free (content);
  return Env_OK;
}

static EnvOp_t
env_query_persisted_posix (const char *name, bool *out_found, char **out_val, char **out_err)
{
  *out_found = false;
  *out_val   = NULL;

  if (chsrc_in_system_scope_mode ())
    {
      const char *etc_path = Env_Test_Etc_Env_Path ? Env_Test_Etc_Env_Path : "/etc/environment";
      return env_query_single_posix_file (etc_path, EnvDialect_EtcEnv, name, out_found, out_val, out_err);
    }

  PosixShell_t shell = env_detect_posix_shell ();
  if (PosixShell_Unknown == shell)
    {
      if (out_err)
        *out_err = env_build_unknown_shell_error (NULL, 0);
      return Env_AmbiguousTarget;
    }

  PosixFileSpec_t specs[4];
  size_t          spec_count = env_user_file_specs (shell, specs);


  const char *first_file = NULL;
  char       *agreed_val = NULL;
  bool        any_found  = false;

  for (size_t i = 0; i < spec_count; i++)
    {
      if (specs[i].legacy_only && PosixShell_Bash == shell) continue;
      bool  file_found = false;
      char *file_val   = NULL;

      EnvOp_t rc = env_query_single_posix_file (specs[i].display_path, specs[i].dialect,
                                                name, &file_found, &file_val, out_err);
      if (Env_OK != rc)
        {
          if (agreed_val) free (agreed_val);
          env_free_file_specs (specs, spec_count);
          return rc;
        }

      if (!file_found)
        continue;

      if (!any_found)
        {
          any_found  = true;
          agreed_val = file_val;
          first_file = specs[i].display_path;
        }
      else
        {
          if (!xy_streql (agreed_val, file_val))
            {
              if (out_err)
                {
                  *out_err = ENGLISH
                    ? xy_strcat (9, "Conflicting values for `", name, "` between ",
                                 first_file, " (`", agreed_val, "`) and ",
                                 specs[i].display_path, " — please resolve the conflict manually")
                    : xy_strcat (9, "变量 `", name, "` 在 ",
                                 first_file, " (`", agreed_val, "`) 与 ",
                                 specs[i].display_path, " 中存在不同值冲突，请先手工统一后再查看");
                }
              free (agreed_val);
              free (file_val);
              env_free_file_specs (specs, spec_count);
              return Env_AmbiguousTarget;
            }
          free (file_val);
        }
    }

  *out_found = any_found;
  *out_val   = agreed_val;
  env_free_file_specs (specs, spec_count);
  return Env_OK;
}

#endif /* !XY_Build_For_Windows */


/* Windows 字符串转换统一复用 xy.h；这里只处理 .reg 格式与注册表语义。 */
#ifdef XY_Build_For_Windows

typedef struct EnvRegSnapshot_t
{
  const char    *name;
  bool           existed;
  uint32_t       reg_type;     /* 1 = REG_SZ, 2 = REG_EXPAND_SZ 等 */
  char          *utf8_sz_val;  /* REG_SZ / REG_EXPAND_SZ 解码文本 */
  unsigned char *raw_bytes;    /* 原始字节快照 */
  size_t         raw_len;
}
EnvRegSnapshot_t;

static void
env_append_reg_escaped_str (EnvBuf_t *b, const char *s)
{
  if (!s)
    return;
  for (size_t i = 0; '\0' != s[i]; i++)
    {
      if ('\\' == s[i] || '"' == s[i])
        env_buf_append_char (b, '\\');
      env_buf_append_char (b, s[i]);
    }
}

/**
 * 生成带 UTF-16LE BOM (0xFF 0xFE) 的标准 Windows Registry Editor Version 5.00 备份字节流
 */
static unsigned char *
env_build_reg_backup_bytes (const char             *key_path,
                            const EnvRegSnapshot_t *snaps,
                            size_t                  snap_count,
                            size_t                 *out_byte_len)
{
  EnvBuf_t txt;
  env_buf_init (&txt);

  env_buf_append_str (&txt, "Windows Registry Editor Version 5.00\r\n\r\n[");
  env_buf_append_str (&txt, key_path);
  env_buf_append_str (&txt, "]\r\n");

  for (size_t i = 0; i < snap_count; i++)
    {
      env_buf_append_char (&txt, '"');
      env_append_reg_escaped_str (&txt, snaps[i].name);
      env_buf_append_str (&txt, "\"=");

      if (!snaps[i].existed)
        {
          env_buf_append_str (&txt, "-\r\n");
        }
      /* 实际快照优先按原始字节导出，保留非法编码、内嵌 NUL 和换行；
       * 只有没有字节快照的调用方才使用 .reg 字符串字面量。 */
      else if (1 == snaps[i].reg_type && NULL != snaps[i].utf8_sz_val && !snaps[i].raw_bytes)
        {
          env_buf_append_char (&txt, '"');
          env_append_reg_escaped_str (&txt, snaps[i].utf8_sz_val);
          env_buf_append_str (&txt, "\"\r\n");
        }
      else
        {
          char hdr[32];
          snprintf (hdr, sizeof (hdr), "hex(%x):", (unsigned int) snaps[i].reg_type);
          env_buf_append_str (&txt, hdr);
          for (size_t b = 0; b < snaps[i].raw_len; b++)
            {
              char hx[8];
              snprintf (hx, sizeof (hx), "%s%02x", (b > 0 ? "," : ""), snaps[i].raw_bytes[b]);
              env_buf_append_str (&txt, hx);
            }
          env_buf_append_str (&txt, "\r\n");
        }
    }

  env_buf_append_str (&txt, "\r\n");

  wchar_t *u16 = xy_utf8_to_wstr (txt.data);
  env_buf_free (&txt);
  if (!u16) { *out_byte_len = 0; return NULL; }
  size_t u16_len = wcslen (u16);

  size_t         total_bytes = 2 + u16_len * 2;
  unsigned char *bytes       = xy_malloc0 (total_bytes + 2);

  /* UTF-16LE BOM */
  bytes[0] = 0xFF;
  bytes[1] = 0xFE;

  for (size_t i = 0; i < u16_len; i++)
    {
      bytes[2 + i * 2]     = (unsigned char) (u16[i] & 0xFF);
      bytes[2 + i * 2 + 1] = (unsigned char) ((u16[i] >> 8) & 0xFF);
    }

  free (u16);
  *out_byte_len = total_bytes;
  return bytes;
}


/* ============================================================
 * Windows 注册表后端（Reg*W + .reg 备份与失败自动回滚 + WM_SETTINGCHANGE）
 * ============================================================ */

#define ENV_WIN_HKCU_SUBKEY   L"Environment"
#define ENV_WIN_HKLM_SUBKEY   L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment"
#define ENV_WIN_HKCU_REGPATH  "HKEY_CURRENT_USER\\Environment"
#define ENV_WIN_HKLM_REGPATH  "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment"

static unsigned int Env_Win_Backup_Seq       = 0;
static char        *Env_Win_Backup_Dir       = NULL;  /* 保留备份供用户恢复 */

static void
env_free_reg_snapshots (EnvRegSnapshot_t *snaps, size_t count)
{
  if (!snaps)
    return;
  for (size_t i = 0; i < count; i++)
    {
      if (snaps[i].utf8_sz_val) free (snaps[i].utf8_sz_val);
      if (snaps[i].raw_bytes)   free (snaps[i].raw_bytes);
    }
  free (snaps);
}

static EnvOp_t
env_read_win_snapshot_one (HKEY hkey, const char *name, EnvRegSnapshot_t *snap, char **out_err)
{
  snap->name        = name;
  snap->existed     = false;
  snap->reg_type    = 0;
  snap->utf8_sz_val = NULL;
  snap->raw_bytes   = NULL;
  snap->raw_len     = 0;

  if (!hkey)
    return Env_OK;

  wchar_t *wname = xy_utf8_to_wstr (name);
  if (!wname)
    {
      if (out_err) *out_err = xy_strdup (ENGLISH ? "Unable to encode Registry value name"
                                               : "无法转换注册表变量名");
      return Env_TargetUnwritable;
    }

  DWORD reg_type = 0;
  DWORD cb_data  = 0;
  LONG  st       = RegQueryValueExW (hkey, (LPCWSTR) wname, NULL, &reg_type, NULL, &cb_data);

  if (ERROR_FILE_NOT_FOUND == st)
    {
      free (wname);
      return Env_OK;
    }
  if (ERROR_SUCCESS != st)
    {
      free (wname);
      char *code_str = xy_int2str ((int) st);
      if (out_err)
        {
          *out_err = ENGLISH
            ? xy_strcat (4, "Failed to query Windows Registry value `", name, "` (error ", code_str)
            : xy_strcat (4, "读取 Windows 注册表变量 `", name, "` 失败，错误码: ", code_str);
        }
      free (code_str);
      return Env_TargetUnwritable;
    }

  unsigned char *raw = xy_malloc0 ((size_t) cb_data + sizeof (WCHAR));
  DWORD cb_read = cb_data;
  st = RegQueryValueExW (hkey, (LPCWSTR) wname, NULL, &reg_type, (LPBYTE) raw, &cb_read);
  free (wname);

  if (ERROR_SUCCESS != st)
    {
      free (raw);
      char *code_str = xy_int2str ((int) st);
      if (out_err)
        {
          *out_err = ENGLISH
            ? xy_strcat (4, "Failed to read Windows Registry value `", name, "` (error ", code_str)
            : xy_strcat (4, "读取 Windows 注册表变量 `", name, "` 内容失败，错误码: ", code_str);
        }
      free (code_str);
      return Env_TargetUnwritable;
    }

  snap->existed   = true;
  snap->reg_type  = (uint32_t) reg_type;
  snap->raw_bytes = raw;
  snap->raw_len   = (size_t) cb_read;

  if ((REG_SZ == reg_type || REG_EXPAND_SZ == reg_type) && 0 == cb_read % sizeof (WCHAR))
    {
      /* RegQueryValueExW 的字符串可能未以 NUL 结尾；raw 已额外分配一个
       * WCHAR。只接受单个字符串，异常内容保留原始字节供备份恢复。 */
      const wchar_t *wide = (const wchar_t *) raw;
      size_t units = cb_read / sizeof (WCHAR);
      size_t len = wcslen (wide);
      while (len < units && 0 == wide[len]) len++;
      if (len == units) snap->utf8_sz_val = xy_wstr_to_utf8 (wide);
    }

  return Env_OK;
}

/**
 * 将本批变量的原有值连同本次新增变量的删除标记 ("NAME"=-) 导出到 %TEMP%\chsrc-<随机名>\env-hkcu|hklm-<seq>.reg
 */
static bool
env_write_win_reg_backup (bool                    is_system,
                          const EnvRegSnapshot_t *snaps,
                          size_t                  snap_count,
                          char                  **out_reg_utf8_path,
                          char                  **out_err)
{
  *out_reg_utf8_path = NULL;

  /* 每批保存本批修改前的值；组合操作按序号倒序恢复，后续新增变量也有删除标记。 */
  if (NULL == Env_Win_Backup_Dir)
    {
      Env_Win_Backup_Dir = chsrc_create_temp_dir ("chsrc", out_err);
      if (NULL == Env_Win_Backup_Dir)
        return false;
    }

  Env_Win_Backup_Seq++;
  char file_name[64];
  snprintf (file_name, sizeof (file_name), "env-%s-%u.reg",
            is_system ? "hklm" : "hkcu", Env_Win_Backup_Seq);

  char *reg_utf8 = xy_path_join (Env_Win_Backup_Dir, file_name);
  size_t reg_byte_len = 0;
  unsigned char *reg_bytes = env_build_reg_backup_bytes (
    is_system ? ENV_WIN_HKLM_REGPATH : ENV_WIN_HKCU_REGPATH,
    snaps, snap_count, &reg_byte_len);
  if (!reg_bytes)
    {
      if (out_err) *out_err = xy_strdup (ENGLISH ? "Unable to encode Registry backup"
                                               : "无法编码注册表备份");
      free (reg_utf8);
      return false;
    }

  /* 二进制备份也使用统一暂存、刷盘和提交逻辑。此目录由本进程独占创建，
   * 目标必须是新文件；写入失败不开始修改注册表。 */
  FileUpdate_Plan_t op = {
    .display_path = reg_utf8, .norm_path = reg_utf8,
    .new_content = (char *) reg_bytes, .new_len = reg_byte_len
  };
  TxFilesUpdate_Result_t result = chsrc_update_files_transactionally (&op, 1, out_err);
  free (reg_bytes);
  if (TxFilesUpdate_OK != result)
    {
      free (reg_utf8);
      return false;
    }

  char *bk_msg = ENGLISH
    ? xy_2strcat ("Backed up Windows Registry environment to: ", reg_utf8)
    : xy_2strcat ("已备份 Windows 注册表环境变量至: ", reg_utf8);
  chsrc_log2 (bk_msg);
  free (bk_msg);

  *out_reg_utf8_path = reg_utf8;
  return true;
}

static bool
env_rollback_win_registry (HKEY hkey_write, const EnvRegSnapshot_t *snaps, size_t count)
{
  bool ok = true;
  for (size_t i = 0; i < count; i++)
    {
      wchar_t *wname = xy_utf8_to_wstr (snaps[i].name);
      if (!wname) { ok = false; continue; }

      LONG st;
      if (!snaps[i].existed)
        {
          st = RegDeleteValueW (hkey_write, (LPCWSTR) wname);
          if (ERROR_FILE_NOT_FOUND == st) st = ERROR_SUCCESS;
        }
      else
        {
          st = RegSetValueExW (hkey_write, (LPCWSTR) wname, 0,
                          (DWORD) snaps[i].reg_type,
                          (const BYTE *) snaps[i].raw_bytes,
                          (DWORD) snaps[i].raw_len);
        }
      free (wname);
      if (ERROR_SUCCESS != st) ok = false;
    }
  return ok;
}

static EnvOp_t
env_apply_windows (const EnvKV_t *kvs, size_t kv_count, char **out_err)
{
  bool is_system = chsrc_in_system_scope_mode ();

  for (size_t k = 0; k < kv_count; k++)
    {
      wchar_t *wide = kvs[k].value ? xy_utf8_to_wstr (kvs[k].value) : NULL;
      bool valid_encoding = !kvs[k].value || wide;
      free (wide);
      if (!valid_encoding || !env_validate_value (kvs[k].value, EnvDialect_WinRegistry, NULL))
        {
          if (out_err)
            {
              *out_err = ENGLISH
                ? xy_strcat (3, "Value for `", kvs[k].name,
                             "` contains invalid UTF-8, control characters or newlines for Windows Registry")
                : xy_strcat (3, "变量 `", kvs[k].name,
                             "` 的值含有非法 UTF-8、换行或控制字符，无法写入 Windows 注册表");
            }
          return Env_BadValue;
        }
    }

  HKEY    root_key = is_system ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
  LPCWSTR sub_key  = is_system ? ENV_WIN_HKLM_SUBKEY : ENV_WIN_HKCU_SUBKEY;

  HKEY hkey_read = NULL;
  LONG st = RegOpenKeyExW (root_key, sub_key, 0, KEY_QUERY_VALUE, &hkey_read);
  if (ERROR_FILE_NOT_FOUND == st)
    {
      hkey_read = NULL;
    }
  else if (ERROR_ACCESS_DENIED == st)
    {
      if (out_err)
        {
          *out_err = ENGLISH
            ? xy_strdup ("Access denied when opening Windows Registry Environment key")
            : xy_strdup ("打开 Windows 注册表环境变量键时权限不足");
        }
      return Env_NoPermission;
    }
  else if (ERROR_SUCCESS != st)
    {
      char *code_s = xy_int2str ((int) st);
      if (out_err)
        {
          *out_err = ENGLISH
            ? xy_2strcat ("Failed to open Windows Registry Environment key, error: ", code_s)
            : xy_2strcat ("打开 Windows 注册表环境变量键失败，错误码: ", code_s);
        }
      free (code_s);
      return Env_TargetUnwritable;
    }

  EnvRegSnapshot_t *snaps = xy_malloc0 (kv_count * sizeof (EnvRegSnapshot_t));
  for (size_t k = 0; k < kv_count; k++)
    {
      EnvOp_t qrc = env_read_win_snapshot_one (hkey_read, kvs[k].name, &snaps[k], out_err);
      if (Env_OK != qrc)
        {
          if (hkey_read) RegCloseKey (hkey_read);
          env_free_reg_snapshots (snaps, k);
          return qrc;
        }
    }

  /* 幂等判定：检查是否所有目标变量在注册表中已完全一致 */
  bool any_changed = false;
  for (size_t k = 0; k < kv_count; k++)
    {
      if (NULL == kvs[k].value)
        {
          if (snaps[k].existed)
            {
              any_changed = true;
              break;
            }
        }
      else
        {
          if (   !snaps[k].existed
              || REG_SZ != snaps[k].reg_type
              || NULL == snaps[k].utf8_sz_val
              || !xy_streql (snaps[k].utf8_sz_val, kvs[k].value))
            {
              any_changed = true;
              break;
            }
        }
    }

  if (!any_changed)
    {
      if (hkey_read) RegCloseKey (hkey_read);
      env_free_reg_snapshots (snaps, kv_count);
      return Env_Unchanged;
    }

  const char *reg_disp = is_system ? ENV_WIN_HKLM_REGPATH : ENV_WIN_HKCU_REGPATH;
  const char *reg_op = CHINESE ? "更新注册表" : "UPDATE REGISTRY";

  /* Dry-run 模式不创建 .reg 文件、不修改注册表、不发送广播 */
  if (chsrc_in_dry_run_mode ())
    {
      if (hkey_read) RegCloseKey (hkey_read);
      env_free_reg_snapshots (snaps, kv_count);
      log_for_os_operation (reg_op, reg_disp);
      return Env_OK;
    }

  char *backup_path = NULL;
  if (!env_write_win_reg_backup (is_system, snaps, kv_count, &backup_path, out_err))
    {
      if (hkey_read) RegCloseKey (hkey_read);
      env_free_reg_snapshots (snaps, kv_count);
      return Env_TargetUnwritable;
    }

  if (hkey_read)
    {
      RegCloseKey (hkey_read);
      hkey_read = NULL;
    }

  HKEY  hkey_write = NULL;
  DWORD disp       = 0;
  st = RegCreateKeyExW (root_key, sub_key, 0, NULL, REG_OPTION_NON_VOLATILE,
                        KEY_QUERY_VALUE | KEY_SET_VALUE, NULL, &hkey_write, &disp);
  if (ERROR_ACCESS_DENIED == st)
    {
      if (backup_path) free (backup_path);
      env_free_reg_snapshots (snaps, kv_count);
      if (out_err)
        {
          *out_err = ENGLISH
            ? xy_strdup ("Access denied when opening Windows Registry Environment key for writing")
            : xy_strdup ("以写入权限打开 Windows 注册表环境变量键被拒绝");
        }
      return Env_NoPermission;
    }
  if (ERROR_SUCCESS != st)
    {
      char *code_s = xy_int2str ((int) st);
      if (out_err)
        {
          *out_err = ENGLISH
            ? xy_2strcat ("Failed to open Windows Registry Environment key for writing, error: ", code_s)
            : xy_2strcat ("打开 Windows 注册表写入句柄失败，错误码: ", code_s);
        }
      free (code_s);
      if (backup_path) free (backup_path);
      env_free_reg_snapshots (snaps, kv_count);
      return Env_TargetUnwritable;
    }

  for (size_t k = 0; k < kv_count; k++)
    {
      wchar_t *wname = xy_utf8_to_wstr (kvs[k].name);
      LONG op_st = ERROR_SUCCESS;
      if (!wname)
        op_st = ERROR_NOT_ENOUGH_MEMORY;
      else if (NULL == kvs[k].value)
        {
          op_st = RegDeleteValueW (hkey_write, (LPCWSTR) wname);
          if (ERROR_FILE_NOT_FOUND == op_st)
            op_st = ERROR_SUCCESS;
        }
      else
        {
          wchar_t *wval = xy_utf8_to_wstr (kvs[k].value);
          if (!wval)
            op_st = ERROR_NOT_ENOUGH_MEMORY;
          else
            {
              DWORD cb = (DWORD) ((wcslen (wval) + 1) * sizeof (WCHAR));
              op_st = RegSetValueExW (hkey_write, wname, 0, REG_SZ, (const BYTE *) wval, cb);
              free (wval);
            }
        }
      free (wname);

      if (ERROR_SUCCESS != op_st)
        {
          /* 立即回滚已修改的前序键值 */
          bool restored = env_rollback_win_registry (hkey_write, snaps, k);
          RegCloseKey (hkey_write);

          char *code_s  = xy_int2str ((int) op_st);
          const char *b = backup_path;
          if (out_err)
            {
              *out_err = ENGLISH
                ? xy_strcat (6, "Failed to update Registry value `", kvs[k].name,
                             "` (error ", code_s,
                             restored ? "); rolled back previous changes. Backup saved at: "
                                      : "); rollback incomplete. Recover using: ", b)
                : xy_strcat (6, "更新注册表变量 `", kvs[k].name,
                             "` 失败（错误码 ", code_s,
                             restored ? "），已自动回滚前序修改。原始备份位于: "
                                      : "），回滚未完成，请使用备份恢复: ", b);
            }
          free (code_s);
          if (backup_path) free (backup_path);
          env_free_reg_snapshots (snaps, kv_count);
          return Env_TargetUnwritable;
        }
    }

  RegCloseKey (hkey_write);
  if (backup_path) free (backup_path);
  env_free_reg_snapshots (snaps, kv_count);

  log_for_os_operation (reg_op, reg_disp);

  /* 广播 WM_SETTINGCHANGE，通知 Explorer 与现代终端刷新环境块（超时或失败静默忽略） */
  DWORD_PTR bc_res = 0;
  SendMessageTimeoutW (HWND_BROADCAST, WM_SETTINGCHANGE, 0,
                       (LPARAM) L"Environment", SMTO_ABORTIFHUNG,
                       1500, &bc_res);

  return Env_OK;
}

static EnvOp_t
env_query_persisted_windows (const char *name, bool *out_found, char **out_val, char **out_err)
{
  *out_found = false;
  *out_val   = NULL;

  bool    is_system = chsrc_in_system_scope_mode ();
  HKEY    root_key  = is_system ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
  LPCWSTR sub_key   = is_system ? ENV_WIN_HKLM_SUBKEY : ENV_WIN_HKCU_SUBKEY;

  HKEY hkey = NULL;
  LONG st   = RegOpenKeyExW (root_key, sub_key, 0, KEY_QUERY_VALUE, &hkey);
  if (ERROR_FILE_NOT_FOUND == st)
    return Env_OK;
  if (ERROR_ACCESS_DENIED == st)
    {
      if (out_err)
        {
          *out_err = ENGLISH
            ? xy_strdup ("Access denied when reading Windows Registry Environment key")
            : xy_strdup ("读取 Windows 注册表环境变量键权限不足");
        }
      return Env_NoPermission;
    }
  if (ERROR_SUCCESS != st)
    {
      char *code_s = xy_int2str ((int) st);
      if (out_err)
        {
          *out_err = ENGLISH
            ? xy_2strcat ("Failed to open Windows Registry Environment key, error: ", code_s)
            : xy_2strcat ("打开 Windows 注册表环境变量键失败，错误码: ", code_s);
        }
      free (code_s);
      return Env_TargetUnwritable;
    }

  EnvRegSnapshot_t snap;
  EnvOp_t qrc = env_read_win_snapshot_one (hkey, name, &snap, out_err);
  RegCloseKey (hkey);
  if (Env_OK != qrc)
    return qrc;

  if (!snap.existed)
    return Env_OK;

  if ((REG_SZ != snap.reg_type && REG_EXPAND_SZ != snap.reg_type) || !snap.utf8_sz_val)
    {
      if (snap.raw_bytes) free (snap.raw_bytes);
      if (snap.utf8_sz_val) free (snap.utf8_sz_val);
      if (out_err)
        {
          *out_err = ENGLISH
            ? xy_strcat (3, "Windows Registry value `", name, "` has unsupported type or invalid string encoding")
            : xy_strcat (3, "Windows 注册表变量 `", name, "` 的类型或字符串编码无效，无法作为镜像地址解析");
        }
      return Env_AmbiguousTarget;
    }

  *out_found = true;
  *out_val   = snap.utf8_sz_val;
  if (snap.raw_bytes) free (snap.raw_bytes);
  return Env_OK;
}

#endif /* XY_Build_For_Windows */
