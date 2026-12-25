/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Name     : helper.c
 * File Authors  : @ccmywish
 * Contributors  : @peteti-avinash
 * Created On    : <2025-07-14>
 * Last Modified : <2026-12-24>
 *
 * For recipe makers and sometimes framewoker
 * to do some work not releated to OS operations
 * ------------------------------------------------------------*/

bool
helper_is_url (const char *str)
{
  if (!str)
    return false;
  return (xy_str_start_with (str, "http://") || xy_str_start_with (str, "https://"));
}

/**
 * @brief 检查 URL 是否只含有能安全地写进 shell 命令的字符
 *
 * recipe 会把换源 URL 直接拼接到 shell 命令和 `~/.bashrc` 等文件中，所以不能含有空白字符、
 * 引号以及 `;` `&` `|` `$` 等 shell 特殊字符，确实需要时可以用百分号编码代替，如 `%26`
 */
bool
helper_is_shell_safe_url (const char *str)
{
  if (!helper_is_url (str))
    return false;

  const char *allowed = "abcdefghijklmnopqrstuvwxyz"
                        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                        "0123456789" "-._~:/@%+,=[]";
  return strspn (str, allowed) == strlen (str);
}

/**
 * @return 一律返回新字符串
 */
char *
helper_remove_trailing_slash (char *str)
{
  char *newstr = xy_strdup (str);
  size_t len = strlen (newstr);
  if (len > 0 && newstr[len - 1] == '/')
    newstr[len - 1] = '\0';
  return newstr;
}

/**
 * @return 一律返回新字符串
 */
char *
helper_ensure_trailing_slash (char *str)
{
  size_t len = strlen (str);
  if (len == 0 || str[len - 1] == '/')
    return xy_strdup (str);

  return xy_2strcat (str, "/");
}
