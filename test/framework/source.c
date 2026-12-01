/** ------------------------------------------------------------
 * SPDX-License-Identifier: GPL-3.0-or-later
 * -------------------------------------------------------------
 * File Authors  : @lilyco-42
 * Created On    : <2026-12-01>
 * Last Modified : <2026-12-01>
 *
 * 该文件测试 framework/source.c 中的测速输出解析逻辑
 * ------------------------------------------------------------*/

#define Chsrc_Version "chsrc-source-tester"

#include "../src/framework/base.c"
#include "../src/framework/OS.c"
#include "../src/framework/dish.c"
#include "../src/framework/chef.c"
#include "../src/framework/source.c"

int
main (int argc, char const *argv[])
{
  xy_init ();

  /* curl 无输出 / 输出为空：应软处理，返回 -1 */
  assert (parse_and_say_curl_result (NULL) == -1);

  char empty[] = "";
  assert (parse_and_say_curl_result (empty) == -1);

  /* 输出不含空格（缺少速度字段）：格式异常，返回 -1 */
  char malformed[] = "000";
  assert (parse_and_say_curl_result (malformed) == -1);

  /* 正常失败输出：HTTP 码 000，速度 0，返回 0 */
  char failed[] = "000 0";
  assert (parse_and_say_curl_result (failed) == 0);

  /* 正常输出：HTTP 码 200，速度 1024，返回 1024 */
  char normal[] = "200 1024";
  assert (parse_and_say_curl_result (normal) == 1024);

  return 0;
}
