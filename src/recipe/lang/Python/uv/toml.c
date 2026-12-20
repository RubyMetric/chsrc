/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Authors  : @Mikachu2333
 * Contributors  : @ccmywish
 * Created On    : <2026-08-02>
 * Last Modified : <2026-12-20>
 *
 * uv 配置 (uv.toml / pyproject.toml) 改写工具。
 *
 * TOML 通用的行定位、字符串处理与文本改写函数位于 lib/mikachu-toml.h;
 * 本文件只保留 uv 配置语义。
 * ------------------------------------------------------------*/

/**
 * @brief 查找要管理的 index 段。
 *
 * 多个 index 中优先选择 default = true 的段, 不存在 default 时回退到第一个。
 */
static const char *
pl_uv_toml_find_managed_index (const char *content, const char *index_header)
{
  const char *first = NULL;
  for (const char *s = content; *s; s = mktoml_next_line (s))
    {
      if (!mktoml_header_match (s, index_header)) continue;
      if (!first) first = s;

      const char *body = mktoml_next_line (s);
      const char *end = mktoml_find_section_end (body);
      const char *default_line = mktoml_find_key_in_section (body, end, "default");
      if (default_line && mktoml_value_is_true (default_line)) return s;
    }
  return first;
}

/**
 * @brief 获取所管理 index 段的 url。
 */
static char *
pl_uv_toml_get_index_url (const char *content, const char *index_header)
{
  const char *index = pl_uv_toml_find_managed_index (content, index_header);
  if (!index) return NULL;

  const char *first = mktoml_next_line (index);
  const char *end = mktoml_find_section_end (first);
  const char *url_line = mktoml_find_key_in_section (first, end, "url");
  if (!url_line) return NULL;

  return mktoml_extract_string_value (url_line);
}

/**
 * @brief 替换/创建 index 数组表的 url 值。
 */
static char *
pl_uv_toml_replace_index_url (const char *content, const char *url, const char *index_header, const char *parent_table)
{
  const char *ih = pl_uv_toml_find_managed_index (content, index_header);
  const char *boundary = content + strlen (content);
  if (!ih && parent_table)
    {
      const char *table = mktoml_find_table (content, parent_table);
      if (!table)
        {
          char *escaped_url = mktoml_escape_basic_string (url);
          size_t seg_len = strlen (parent_table) + strlen (index_header) + strlen (escaped_url) + 48;
          char *seg = calloc (seg_len, 1);
          snprintf (seg, seg_len, "%s\n%s\nurl = \"%s\"\ndefault = true\n",
                    parent_table, index_header, escaped_url);
          free (escaped_url);
          char *ret = mktoml_append_segment (content, seg);
          free (seg);
          return ret;
        }
    }

  if (!ih)
    {
      char *escaped_url = mktoml_escape_basic_string (url);
      size_t seglen = strlen (index_header) + strlen (escaped_url) + 48;
      char *seg = malloc (seglen);
      snprintf (seg, seglen, "%s\nurl = \"%s\"\ndefault = true\n", index_header, escaped_url);
      free (escaped_url);
      char *ret = mktoml_insert_before (content, boundary, seg);
      free (seg);
      return ret;
    }

  const char *first = mktoml_next_line (ih);
  const char *end = mktoml_find_section_end (first);
  const char *url_line = mktoml_find_key_in_section (first, end, "url");

  if (!url_line)
    {
      bool has_default = mktoml_find_key_in_section (first, end, "default") != NULL;
      char *escaped_url = mktoml_escape_basic_string (url);
      size_t seglen = strlen (escaped_url) + (has_default ? 24 : 48);
      char *seg = malloc (seglen);
      size_t spos = 0;
      spos += snprintf (seg + spos, seglen - spos, "url = \"%s\"\n", escaped_url);
      if (!has_default)
        spos += snprintf (seg + spos, seglen - spos, "default = true\n");
      char *ret = mktoml_insert_before (content, first, seg);
      free (seg);
      free (escaped_url);
      return ret;
    }

  char *escaped_url = mktoml_escape_basic_string (url);
  size_t newlen = strlen (escaped_url) + 32;
  char *new_line = malloc (newlen);
  snprintf (new_line, newlen, "url = \"%s\"", escaped_url);
  char *ret = mktoml_replace_line (content, url_line, new_line);
  free (new_line);
  free (escaped_url);
  return ret;
}
