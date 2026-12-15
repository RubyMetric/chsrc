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
