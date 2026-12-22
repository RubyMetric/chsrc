/** ------------------------------------------------------------
 * Copyright © 2023-2026 曾奥然, 郭恒
 * SPDX-License-Identifier: MIT
 * -------------------------------------------------------------
 * Lib Authors   :  曾奥然      <ccmywish@qq.com>
 *               |   郭恒       <2085471348@qq.com>
 *               | Mikachu2333  <linkchou@yandex.com>
 * Contributors  : juzeon       <skyjuzheng@gmail.com>
 *               | BingChunMoLi <bingchunmoli@bingchunmoli.com>
 *               | AnonTokio    <anontokio@163.com>
 *               |
 * Created On    : <2023-08-28>
 * Last Modified : <2026-12-22>
 *
 *
 *                     xy: 襄阳、咸阳
 *
 * 为跨平台命令行应用程序准备的 C11 实用函数和宏 (utilities)
 *
 * 该库的特点是混合多种编程语言风味 (绝大多数为 Ruby)，每个 API
 * 均使用 @flavor 标注其参考依据
 *
 *
 * API 约定：
 *   1. 私有函数使用 xyPriv_ 开头，公共函数使用 xy_ 开头；宏和结构体采取同样策略
 *   2. 平台特有函数使用 xy_Platform_ 开头
 *
 *
 * 关于内存管理的说明:
 *   1. 完全不考虑OOM等内存分配失败的情况
 *   2. 不追求完全的内存无泄漏。各个函数尽量使用 @memory SAFE|LEAK标注
 *       return caller-free:      调用者需要负责释放返回的内存
 *       return caller-dont-care: 调用者不需要负责释放返回的内存
 *       param[out] `abc` caller-free:      调用者需要负责释放回传给参数 `abc` 的内存
 *       param[out] `abc` caller-dont-care: 调用者不需要负责释放回传给参数 `abc` 的内存
 * ------------------------------------------------------------*/

#ifndef XY_H
#define XY_H

#define XY_Version       "v0.3.1-2026/12/22"
#define XY_Maintain_URL  "https://github.com/RubyMetric/chsrc/blob/dev/lib/xy.h"
#define XY_Maintain_URL2 "https://gitee.com/RubyMetric/chsrc/blob/dev/lib/xy.h"

#if defined(__STDC__) && __STDC_VERSION__ < 201112L
#   error "xy.h requires C11 or later, please use a new compiler which at least supports C11"
#endif

#if defined(__STDC__) && __STDC_VERSION__ < 201710L
#   warning "xy.h recommends a C17 or later compiler"
#endif

#include <assert.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdbool.h>
#include <ctype.h>
#include <stddef.h>
#include <wchar.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/**
 * 关于 Windows:
 *   xy.h 不支持在 MSVC 中编译，仅支持在 MinGW-w64 中编译，所以
 *   可以直接 #include 以下 POSIX 头文件
 */
#include <unistd.h> /* POSIX: access(), read(), write(), close() */
#include <dirent.h> /* POSIX: opendir() closedir() */
#include <sys/stat.h>


#if defined(__STDC__) && __STDC_VERSION__ >= 202311
  #define XY_Deprecate_This(msg) [[deprecated(msg)]]
#elif defined(__GNUC__) || defined(__clang__)
  #define XY_Deprecate_This(msg) __attribute__((deprecated(msg)))
#elif defined(_MSC_VER)
  #define XY_Deprecate_This(msg) __declspec(deprecated(msg))
#else
  #define XY_Deprecate_This(msg)
#endif



/* 全局变量 与 全局状态 */
struct
{
  bool enable_color;

  bool inited;

  bool on_windows;
  bool on_cygwin_like;
  bool on_msys;
  bool on_linux;
  bool on_macos;
  bool on_bsd;
  bool on_android;

  /* @flavor 同 just 中的 os_family()，只区分 windows, unix */
  char *os_family;
  char *os_devnull;
}
xy =
{
  .enable_color = true,

  /* 由 xy_init() 赋值 */

  .inited = false,

  .on_windows = false,
  .on_cygwin_like = false,
  .on_msys  = false,
  .on_linux = false,
  .on_macos = false,
  .on_bsd = false,
  .on_android = false,

  .os_family = NULL,
  .os_devnull = NULL
};



#if defined(_WIN32) || defined(_WIN64)
  #define XY_Build_For_Windows 1

  // #pragma message("Build for _WIN32")
  #include <windows.h>
  #include <shlobj.h>

#elif defined(__CYGWIN__) /* 与 _WIN32 互斥 */

  // #pragma message("Build for Cygwin")
  #define XY_Build_For_Cygwin_Like  1

  #if defined(__MSYS__)
    // #pragma message("Build for MSYS")
    #define XY_Build_For_MSYS 1
  #endif

#elif defined(__linux__) || defined(__linux)
  #define XY_Build_For_Linux 1
  #define XY_Build_For_Unix  1
  #define XY_Build_For_POSIX 1

#elif defined(__APPLE__)
  #define XY_Build_For_macOS 1
  #define XY_Build_For_Unix  1
  #define XY_Build_For_POSIX 1

#elif defined(__ANDROID__)
  #define XY_Build_For_Android 1

#elif defined(__OpenBSD__) || defined(__NetBSD__) || defined(__FreeBSD__)
  #define XY_Build_For_BSD  1
  #define XY_Build_For_Unix 1
  #define XY_Build_For_POSIX 1

#endif



#define xy_noop() ((void)0)
/**
 *  assert() 会被 NDEBUG 关闭，但我们也没有必要强制开启它，还是留给用户定义
 */
// #undef NDEBUG
#define assert_str(a, b) assert (xy_streql ((a), (b)))

static inline void
xyPriv_breakdown (const char *file, int line, const char *func, const char *reason)
{
  fprintf (stderr, "xy.h(BREAKDOWN): %s\n", reason);
  fprintf (stderr, "       LOCATION: %s:%d:%s()\n", file, line, func);
  exit (EXIT_FAILURE);
}

#define xy_breakdown(reason) xyPriv_breakdown(__FILE__, __LINE__, __func__, reason)
// 不再使用曾经的 assert 来实现
// assert(!reason)

/**
 * @depreacated 避免消极用语
 *
 * @flavor Perl, PHP, Raku
 */
// #define die xy_breakdown

/**
 * @depreacated 避免消极用语
 */
// #define xy_panic xy_breakdown

#define xy_unsupported()    xy_breakdown("Unsuppoted")
#define xy_unimplemented()  xy_breakdown("Unimplemented temporarily")
#define xy_unreached()      xy_breakdown("This code shouldn't be reached")
#define xy_cant_be_null(p)  do { if(!p) xy_breakdown("This pointer can't be null"); } while(0)


static inline void
xyPriv_warn (char *str)
{
  fprintf (stderr, "[xy.h] %s\n", str);
}

static void xyPriv_print_int    (int n) {printf ("%d", n);}
static void xyPriv_print_long   (long n) {printf ("%ld", n);}
static void xyPriv_print_long_long (long long n) {printf ("%lld", n);}
static void xyPriv_print_float  (float n) {printf ("%f", n);}
static void xyPriv_print_double (double n) {printf ("%f", n);}
static void xyPriv_print_bool   (bool b) {printf("%s", (b) ? "true" : "false");}
static void xyPriv_print_str    (char *str) {printf ("%s", str);}
static void xyPriv_print_const_str (const char *str) {printf ("%s", str);}

static void xyPriv_println__int    (int n) {printf ("%d\n", n);}
static void xyPriv_println__long   (long n) {printf ("%ld\n", n);}
static void xyPriv_println__long_long (long long n) {printf ("%lld\n", n);}
static void xyPriv_println__float  (float n) {printf ("%f\n", n);}
static void xyPriv_println__double (double n) {printf ("%f\n", n);}
static void xyPriv_println__bool   (bool b) {printf("%s\n", (b) ? "true" : "false");}
static void xyPriv_println__str    (char *str) {printf ("%s\n", str);}
static void xyPriv_println__const_str (const char *str) {printf ("%s\n", str);}

/**
 * @flavor Ruby, Python
 */
#define print(x) _Generic((x), \
  int:       xyPriv_print_int,  \
  long:      xyPriv_print_long, \
  long long: xyPriv_print_long_long, \
  float:     xyPriv_print_float,  \
  double:    xyPriv_print_double, \
  bool:      xyPriv_print_bool, \
  char *:    xyPriv_print_str,  \
  const char *:   xyPriv_print_const_str, \
  default:   xy_breakdown("Unsupported type for print()!") \
)(x)

/**
 * @flavor JVM family, Rust
 */
#define println(x) _Generic((x), \
  int:       xyPriv_println__int,  \
  long:      xyPriv_println__long, \
  long long: xyPriv_println__long_long, \
  float:     xyPriv_println__float,  \
  double:    xyPriv_println__double, \
  bool:      xyPriv_println__bool, \
  char *:    xyPriv_println__str,  \
  const char *:   xyPriv_println__const_str, \
  default:   xy_breakdown("Unsupported type for println()/say()!") \
)(x)
/* @flavor Raku, Perl */
#define say println
/* @flavor PHP */
#define echo println
/**
 * @flavor HTML
 */
void br ()                   { puts (""); }
void p (const char *s)       { printf ("%s\n", s); }


#define xy_c_array_len(arr) (sizeof (arr) / sizeof (arr[0]))


/**
 * @memory SAFE
 *   return caller-free
 */
static inline void *
xy_malloc0 (size_t size)
{
  void *ptr = malloc (size);
  if (!ptr)
    {
      /* xy 预设内存总是够的，不要让程序继续运行下去，否则会毫无意义 */
      xy_breakdown ("memory not enough");
    }
  memset (ptr, 0, size);
  return ptr;
}


/**
 * @brief 替换指针内容并自动释放旧内存
 *
 * @param pptr    指向要被替换内存区域的指针的指针
 *                *pptr 可为 NULL
 * @param new_mem 新的内存区域
 *
 * @memory SAFE
 */
static inline void
xy_ptr_replace (char **pptr, char *new_mem)
{
  xy_cant_be_null (pptr);

  if (*pptr)
    free (*pptr);

  *pptr = new_mem;
}


/******************************************************
 *                      String
 ******************************************************/

/**
 * @brief 将 str 中所有的 pat 字符串替换成 replace，返回一个全新的字符串
 *
 * @flavor Ruby: String#gsub
 *
 * @param str     原字符串
 * @param pat     要替换的字符串
 * @param replace 替换成的字符串
 *
 * @return 替换后的新字符串
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_str_gsub (const char *str, const char *pat, const char *replace)
{
  size_t replace_len = strlen (replace);
  size_t pat_len = strlen (pat);

  size_t unit = (replace_len > pat_len) ? (replace_len - pat_len) : 0;

  size_t len = strlen (str);

  const char *cur = str;
  size_t count = 0;

  while (cur < str + len)
    {
      char *fnd = strstr (cur, pat);
      if (fnd)
        {
          count++;
          cur = fnd + pat_len;
        }
      else
        break;
    }
  // print(count); /* DEBUG 匹配次数 */

  char *ret = malloc (unit * count + len + 1);
  char *retcur = ret;

  cur = str;
  while (cur < str + len)
    {
      char *fnd = strstr (cur, pat);
      if (fnd)
        {
          ptrdiff_t diff = fnd - cur;
          strncpy (retcur, cur, diff);
          cur = fnd + pat_len;

          retcur += diff;
          strcpy (retcur, replace);
          retcur += replace_len;
        }
      else
        break;
    }
  strcpy (retcur, cur);

  return ret;
}


/**
 * @flavor 见 xy_strcat()
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_2strcat (const char *str1, const char *str2)
{
  size_t len = strlen (str1);
  size_t size = len + strlen (str2) + 1;
  char *ret = malloc (size);
  strcpy (ret, str1);
  strcpy (ret + len, str2);
  return ret;
}


/**
 * @brief 将多个字符串连接成一个字符串
 *
 * @flavor C语言存在 strcat()，然而限制比较大，我们重新实现

 *   'concat' 这个API广泛应用于包括 Ruby、JavaScript、JVM family、C#
 *
 *   但由于 xy_str_concat() 显著长于 xy_strcat()，而这个 API 在 chsrc 中
 *   又大量使用，所以我们选择后者这个更简短的形式
 *
 * @param count 连接的字符串数量
 * @param ...   连接的字符串
 *
 * @return 拼接的新字符串
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_strcat (unsigned int count, ...)
{
  size_t al_fixed = 256;
  char *ret = calloc (1, al_fixed);
  // 已分配次数
  int al_times = 1;
  // 当前已分配量
  size_t al_cur = al_fixed;

  const char *str = NULL;
  // 需要分配的量
  size_t al_need = 0;
  // 用于 strcpy() 到 ret 的哪个位置
  char *cur = ret + 0;

  va_list args;
  va_start (args, count);

  for (int i = 0; i < count; i++)
    {
      bool need_realloc = false;

      str = va_arg (args, const char *);
      al_need += strlen (str) + 1;
      while (al_need > al_cur)
        {
          al_times += 1;
          al_cur = al_times * al_fixed;
          need_realloc = true;
        }
      // printf("al_times %d, al_need %zd, al_cur %zd\n", al_times, al_need,
      // al_cur);
      if (need_realloc)
        {
          ptrdiff_t diff = cur - ret;
          ret = realloc (ret, al_cur);
          cur = ret + diff;
        }
      strcpy (cur, str);
      // puts(ret);
      cur += strlen (str);
    }
  va_end (args);

  *cur = '\0';
  return ret;
}


/**
 * @brief 复制一个字符串，返回复制的新字符串
 *
 * @param str 要复制的字符串
 *
 * @return 复制的新字符串
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_strdup (const char *str)
{
  if (!str)
    {
      xyPriv_warn ("xy_strdup(): called with NULL!");
      return NULL;
    }

  size_t len = strlen (str);
  char *new = xy_malloc0 (len + 1);
  strcpy (new, str);
  return new;
}


/**
 * @brief 将整数转换为十进制字符串，返回新字符串
 *
 * @param value 要转换的整数
 *
 * @return 转换后的新字符串
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_int2str (int value)
{
  /**
   * sizeof (int) * CHAR_BIT
   *   计算整数的二进制位数，转换为十进制数所需要的最大字符数不会超过二进制数字符
   *
   * +2
   *   是为了容纳负号和终止符
   */
  char buffer[sizeof (int) * CHAR_BIT + 2];

  /**
   * 在这个位置 buffer 是数组，不是指针，所以此时 sizeof (buffer) 得到的是
   * 整个数组大小，而不是指针大小
   *
   * 只有在数组作为函数参数传递时，才会退化成指针：
   * void foo (char buffer[])
   * {
   *   sizeof (buffer); // 这里得到的是 char * 的大小
   * }
   *
   */
  snprintf (buffer, sizeof (buffer), "%d", value);
  return xy_strdup (buffer);
}


/**
 * @brief 将十进制字符串转换为整数
 *
 * @param str 可为NULL
 *
 * @return 转换后的整数；输入无效或超出 int 范围时返回 0
 */
static int
xy_str2int (const char *str)
{
  if (!str)
    return 0;

  /**
   * strtol() 位于 <stdlib.h> 其能判断转换是否成功，而 atoi() 不能：
   * atoi("abc") 返回 0，无法区分非法输入，而 atoi("123abc") 会静默返回 123。
   * 数值超出范围时，atoi() 的行为不适合做可靠校验。
   *
   * strtol() 可以通过 endptr 检查是否完整转换，并通过 errno == ERANGE 检查溢出。
   * strtol() 返回 long，所以额外检查 INT_MIN 和 INT_MAX，避免转换到 int 时溢出。
   * 因此 xy_str2int() 可以明确拒绝 "123abc"、超范围数字和空字符串，而不是静默接受错误结果。
   */

  char *end = NULL;
  errno = 0;
  long value = strtol (str, &end, 10);

  if (errno == ERANGE || end == str || *end != '\0'
      || value < INT_MIN || value > INT_MAX)
    return 0;

  return (int) value;
}


/**
 * @brief 将十进制字符串转换为浮点数
 *
 * @param str 可为NULL
 *
 * @return 转换后的浮点数；输入无效或转换溢出时返回 0.0f
 */
static float
xy_str2float (const char *str)
{
  if (!str)
    return 0.0f;

  char *end = NULL;
  errno = 0;
  float value = strtof (str, &end);

  if (errno == ERANGE || end == str || *end != '\0')
    return 0.0f;

  return value;
}



/**
 * @brief 类似 sprintf()，但自动分配足够大的内存存放结果
 *
 * @param format printf 风格的格式字符串，不可为 NULL
 * @param ...    与 format 对应的参数
 *
 * @return 格式化后的新字符串；format 为 NULL 或出错时返回 NULL
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_sprintf (const char *format, ...)
{
  if (!format)
    {
      xyPriv_warn ("xy_sprintf(): called with NULL format!");
      return NULL;
    }

  va_list args;
  va_list args_copy;
  va_start (args, format);

  /* va_copy 不会遍历或消费 va_list 中的可变参数 */
  va_copy (args_copy, args);

  /**
   * 第一次调用只计算所需长度，不写入任何内容； snprintf(), vsnprintf() 都可传NULL，而 sprintf() 不可
   * 第二次调用使用 args_copy，因为 va_list 只能被遍历一次
   */
  int len = vsnprintf (NULL, 0, format, args);
  va_end (args);

  if (len < 0)
    {
      va_end (args_copy);
      return NULL;
    }

  char *ret = xy_malloc0 ((size_t) len + 1);
  if (!ret)
    {
      va_end (args_copy);
      return NULL;
    }

  vsnprintf (ret, (size_t) len + 1, format, args_copy);
  va_end (args_copy);
  return ret;
}



#define XY_Str_Bold      1
#define XY_Str_Faint     2
#define XY_Str_Italic    3
#define XY_Str_Underline 4
#define XY_Str_Blink     5
#define XY_Str_Cross     9

#define xy_str2bold(str)      xyPriv_str_to_terminal_style (XY_Str_Bold, str)
#define xy_str2faint(str)     xyPriv_str_to_terminal_style (XY_Str_Faint, str)
#define xy_str2italic(str)    xyPriv_str_to_terminal_style (XY_Str_Italic, str)
#define xy_str2underline(str) xyPriv_str_to_terminal_style (XY_Str_Underline, str)
#define xy_str2blink(str)     xyPriv_str_to_terminal_style (XY_Str_Blink, str)
#define xy_str2cross(str)     xyPriv_str_to_terminal_style (XY_Str_Cross, str)

#define XY_Str_Red     31
#define XY_Str_Green   32
#define XY_Str_Yellow  33
#define XY_Str_Blue    34
#define XY_Str_Magenta 35
#define XY_Str_Cyan    36

#define xy_str2red(str)     xyPriv_str_to_terminal_style (XY_Str_Red, str)
#define xy_str2green(str)   xyPriv_str_to_terminal_style (XY_Str_Green, str)
#define xy_str2yellow(str)  xyPriv_str_to_terminal_style (XY_Str_Yellow, str)
#define xy_str2blue(str)    xyPriv_str_to_terminal_style (XY_Str_Blue, str)
#define xy_str2magenta(str) xyPriv_str_to_terminal_style (XY_Str_Magenta, str)
#define xy_str2purple        xy_str2magenta
#define xy_str2cyan(str)    xyPriv_str_to_terminal_style (XY_Str_Cyan, str)

/**
 * @memory SAFE
 *   return caller-free
 */
static char *
xyPriv_str_to_terminal_style (int style, const char *str)
{
  char *color_fmt_str = NULL;

  if (!xy.enable_color)
    {
      color_fmt_str = "%s";
      goto new_str;
    }

  switch (style)
    {
    case XY_Str_Red:
      color_fmt_str = "\e[31m%s\e[0m"; break;
    case XY_Str_Green:
      color_fmt_str = "\e[32m%s\e[0m"; break;
    case XY_Str_Yellow:
      color_fmt_str = "\e[33m%s\e[0m"; break;
    case XY_Str_Blue:
      color_fmt_str = "\e[34m%s\e[0m"; break;
    case XY_Str_Magenta:
      color_fmt_str = "\e[35m%s\e[0m"; break;
    case XY_Str_Cyan:
      color_fmt_str = "\e[36m%s\e[0m"; break;
    case XY_Str_Bold:
      color_fmt_str = "\e[1m%s\e[0m"; break;
    case XY_Str_Faint:
      color_fmt_str = "\e[2m%s\e[0m"; break;
    case XY_Str_Italic:
      color_fmt_str = "\e[3m%s\e[0m"; break;
    case XY_Str_Underline:
      color_fmt_str = "\e[4m%s\e[0m"; break;
    case XY_Str_Blink:
      color_fmt_str = "\e[5m%s\e[0m"; break;
    case XY_Str_Cross:
      color_fmt_str = "\e[9m%s\e[0m"; break;
    }

  // 标签后第一句必须为statement，否则会编译不通过
  size_t len;
new_str:
  // -2 把中间%s减掉
  len = strlen (color_fmt_str) - 2;
  char *buf = malloc (strlen (str) + len + 1);
  sprintf (buf, color_fmt_str, str);
  return buf;
}


static bool
xy_streql (const char *str1, const char *str2)
{
  if (NULL==str1 || NULL==str2)
    {
      return false;
    }
  return strcmp (str1, str2) == 0 ? true : false;
}

/**
 * @brief 将字符串转为小写，返回新字符串
 *
 * @param str 可为NULL
 *
 * @return 转换后的新字符串；输入为NULL时返回NULL
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_str2lower (const char *str)
{
  if (!str)
    return NULL;

  char *lower = xy_strdup (str);
  for (char *cur = lower; *cur; cur++)
    {
      *cur = (char) tolower ((unsigned char)*cur);
    }
  return lower;
}

static bool
xy_streql_ci (const char *str1, const char *str2)
{
  if (NULL == str1 || NULL == str2)
    {
      return false;
    }

  size_t len1 = strlen (str1);
  size_t len2 = strlen (str2);
  if (len1 != len2)
    {
      return false;
    }

  for (size_t i = 0; i < len1; i++)
    {
      if (tolower ((unsigned char)str1[i]) != tolower ((unsigned char)str2[i]))
        {
          return false;
        }
    }
  return true;
}


/**
 * @flavor Ruby: String#end_with?
 *
 * @memory SAFE
 */
static bool
xy_str_end_with (const char *str, const char *suffix)
{
  size_t len1 = strlen (str);
  size_t len2 = strlen (suffix);

  if (0 == len2)
    return true; // 空字符串直接返回
  if (len1 < len2)
    return false;

  const char *cur1 = str + len1 - 1;
  const char *cur2 = suffix + len2 - 1;

  for (int i = 0; i < len2; i++)
    {
      if (*cur1 != *cur2)
        return false;
      cur1--;
      cur2--;
    }
  return true;
}

/**
 * @flavor Ruby: String#start_with?
 *
 * @memory SAFE
 */
static bool
xy_str_start_with (const char *str, const char *prefix)
{
  if (NULL==str || NULL==prefix)
    {
      return false;
    }

  size_t len1 = strlen (str);
  size_t len2 = strlen (prefix);

  if (0 == len2)
    return true; // 空字符串直接返回
  if (len1 < len2)
    return false;

  const char *cur1 = str;
  const char *cur2 = prefix;

  for (int i = 0; i < len2; i++)
    {
      if (*cur1 != *cur2)
        return false;
      cur1++;
      cur2++;
    }
  return true;
}

/**
 * @flavor Ruby: String#delete_prefix
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_str_delete_prefix (const char *str, const char *prefix)
{
  bool yes = xy_str_start_with (str, prefix);
  if (!yes)
    {
      return xy_strdup (str);
    }
  else
    {
      size_t len = strlen (prefix);
      return xy_strdup (str + len);
    }
}

/**
 * @flavor Ruby: String#delete_suffix
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_str_delete_suffix (const char *str, const char *suffix)
{
  char *new = xy_strdup (str);
  bool yes = xy_str_end_with (str, suffix);
  if (!yes)
    return new;

  size_t len1 = strlen (str);
  size_t len2 = strlen (suffix);
  char *cur = new + len1 - len2;
  *cur = '\0';
  return new;
}

/**
 * @flavor Ruby: String#strip
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_str_strip (const char *str)
{
  xy_cant_be_null (str);

  const char *start = str;
  while (*start && strchr ("\n\r\v\t\f ", *start))
    start++;

  if ('\0' == *start)
    return xy_strdup ("");

  const char *end = start + strlen (start) - 1;
  while (end >= start && strchr ("\n\r\v\t\f ", *end))
    end--;

  size_t len = (size_t) (end - start + 1);
  char *ret = xy_malloc0 (len + 1);
  memcpy (ret, start, len);
  ret[len] = '\0';
  return ret;
}

typedef struct
{
  bool   found;
  size_t begin;
  size_t end;
}
XyStrFindResult;

/**
 * @brief 查找子串，返回是否命中以及子串在原串中的起止位置（0 基，end 为闭区间）
 *
 * @memory SAFE
 */
static XyStrFindResult
xy_str_find (const char *str, const char *substr)
{
  XyStrFindResult result = { .found = false, .begin = 0, .end = 0 };

  if (!str || !substr)
    return result;

  if ('\0' == substr[0])
    {
      result.found = true;
      return result;
    }

  const char *pos = strstr (str, substr);
  if (!pos)
    return result;

  result.found = true;
  result.begin = (size_t) (pos - str);
  result.end = result.begin + strlen (substr) - 1;
  return result;
}

/**
 * @brief 获取字符串下一行的内容
 *
 * @note 将忽略开头的换行，截取至下一个换行前（不含换行符）
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_str_next_nonempty_line (const char *str)
{
  if (!str)
    return xy_strdup ("");

  const char *cur = str;
  while (*cur == '\n')
    cur++;

  if ('\0' == *cur)
    return xy_strdup ("");

  const char *newline = strchr (cur, '\n');
  size_t len = newline ? (size_t) (newline - cur) : strlen (cur);

  char *ret = xy_malloc0 (len + 1);
  strncpy (ret, cur, len);
  ret[len] = '\0';
  return ret;
}



/******************************************************
 *              UTF-8 / UTF-16 与系统调用封装
 *
 *  xy 内部统一使用 UTF-8。Windows 上 CRT 的文件、命令与
 *  环境变量接口都按 ANSI 代码页解释 char*，非 ASCII 路径会
 *  失败或乱码，因此字符串在跨出 C 运行时的每一处都先转为宽字符。
 ******************************************************/
#ifdef XY_Build_For_Windows
/**
 * @brief UTF-8 -> Windows 宽字符
 *
 * @memory SAFE
 *   return caller-free
 */
static wchar_t *
xy_utf8_to_wstr (const char *utf8)
{
  if (!utf8)
    return NULL;

  int wlen = MultiByteToWideChar (CP_UTF8, 0, utf8, -1, NULL, 0);
  if (wlen <= 0)
    return NULL;

  wchar_t *wstr = xy_malloc0 ((size_t) wlen * sizeof (wchar_t));
  if (0 == MultiByteToWideChar (CP_UTF8, 0, utf8, -1, wstr, wlen))
    {
      free (wstr);
      return NULL;
    }
  return wstr;
}

/**
 * @brief Windows 宽字符 -> UTF-8
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_wstr_to_utf8 (const wchar_t *wstr)
{
  if (!wstr)
    return NULL;

  int len = WideCharToMultiByte (CP_UTF8, 0, wstr, -1, NULL, 0, NULL, NULL);
  if (len <= 0)
    return NULL;

  char *utf8 = xy_malloc0 ((size_t) len);
  if (0 == WideCharToMultiByte (CP_UTF8, 0, wstr, -1, utf8, len, NULL, NULL))
    {
      free (utf8);
      return NULL;
    }
  return utf8;
}
#endif


/**
 * @brief 以 UTF-8 路径打开文件
 *
 * @memory SAFE
 *   return caller-free
 */
static FILE *
xy_fopen (const char *path, const char *mode)
{
#ifdef XY_Build_For_Windows
  wchar_t *wpath = xy_utf8_to_wstr (path);
  wchar_t *wmode = xy_utf8_to_wstr (mode);
  FILE    *f     = (wpath && wmode) ? _wfopen (wpath, wmode) : NULL;
  free (wmode);
  free (wpath);
  return f;
#else
  return fopen (path, mode);
#endif
}


/**
 * @brief 删除文件
 *
 * @return 同 remove()
 */
static int
xy_file_remove (const char *path)
{
#ifdef XY_Build_For_Windows
  wchar_t *wpath = xy_utf8_to_wstr (path);
  int ret = wpath ? _wremove (wpath) : -1;
  free (wpath);
  return ret;
#else
  return remove (path);
#endif
}


/**
 * @brief 执行命令
 *
 * @return 同 system()
 */
static int
xy_system (const char *cmd)
{
#ifdef XY_Build_For_Windows
  wchar_t *wcmd = xy_utf8_to_wstr (cmd);
  int status = wcmd ? _wsystem (wcmd) : -1;
  free (wcmd);
  return status;
#else
  return system (cmd);
#endif
}


/**
 * @brief 以管道执行命令
 *
 * @return 同 popen()，需要以 xy_pclose() 关闭
 */
static FILE *
xy_popen (const char *cmd, const char *mode)
{
#ifdef XY_Build_For_Windows
  wchar_t *wcmd  = xy_utf8_to_wstr (cmd);
  wchar_t *wmode = xy_utf8_to_wstr (mode);
  FILE    *f     = (wcmd && wmode) ? _wpopen (wcmd, wmode) : NULL;
  free (wmode);
  free (wcmd);
  return f;
#else
  return popen (cmd, mode);
#endif
}


static int
xy_pclose (FILE *stream)
{
#ifdef XY_Build_For_Windows
  return _pclose (stream);
#else
  return pclose (stream);
#endif
}


/**
 * @brief 读取环境变量
 *
 * @note Windows 上 getenv() 把环境块按 ANSI 代码页转换，非 ASCII 值会乱码，
 *       这里改用 _wgetenv() 再转为 UTF-8
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_env_get (const char *name)
{
#ifdef XY_Build_For_Windows
  wchar_t *wname = xy_utf8_to_wstr (name);
  if (!wname)
    return NULL;

  wchar_t *wval = _wgetenv (wname);
  free (wname);
  return wval ? xy_wstr_to_utf8 (wval) : NULL;
#else
  const char *val = getenv (name);
  return val ? xy_strdup (val) : NULL;
#endif
}


static bool
xy_file_exist (const char *path);


/**
 * @brief 以二进制读取整个文件，并在末尾补一个 NUL
 *
 * @note 不做换行转换，按原始字节返回，适合配置文件的比较与回写
 *
 * @param[in]  path    目标文件路径
 * @param[out] out_buf 文件内容；成功时由调用方释放，失败时置为 NULL
 * @param[out] out_len 文件字节数，不含末尾补充的 NUL
 *
 * @return 是否读取成功；失败时保留 errno
 *
 * @memory SAFE
 *   param[out] `out_buf` caller-free
 */
static bool
xy_file_read_bytes (const char *path, char **out_buf, size_t *out_len)
{
  *out_buf = NULL;
  *out_len = 0;
  FILE *fp = xy_fopen (path, "rb");
  if (!fp)
    return false;

  size_t cap = 4096;
  size_t len = 0;
  char *buf = xy_malloc0 (cap);
  bool ok = true;
  int err = 0;
  for (;;)
    {
      if (len == cap - 1)
        {
          if (cap > SIZE_MAX / 2) { ok = false; err = EOVERFLOW; break; }
          size_t next_cap = cap * 2;
          char *grown = realloc (buf, next_cap);
          if (!grown) { ok = false; err = ENOMEM; break; }
          buf = grown;
          cap = next_cap;
        }
      size_t n = fread (buf + len, 1, cap - len - 1, fp);
      len += n;
      /* fread 失败时不一定设置 errno，补一个 EIO 兜底以免上层误报 "Success" */
      if (ferror (fp)) { ok = false; err = errno; if (0 == err) err = EIO; break; }
      if (feof (fp)) break;
    }
  if (0 != fclose (fp)) { ok = false; err = errno; if (0 == err) err = EIO; }
  if (!ok)
    {
      free (buf);
      errno = err;
      return false;
    }
  buf[len] = '\0';
  *out_buf = buf;
  *out_len = len;
  return true;
}


/**
 * @brief 读取普通文件内容并返回字符串，失败时返回 NULL
 *
 * @note
 *   已处理 `\r\n` 和 `\r`，返回的字符串均为 `\n` 换行
 *
 *   Windows 文本模式下 `fread()` 会把 `\r\n` 转成 `\n`，POSIX 下文本模式和二进制模式没区别；
 *   因此统一用 `xy_file_read_bytes()` 读原始字节，再把 `\r\n` 和单独的 `\r` 转为 `\n`
 *
 * @flavor Ruby: IO::read
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_file_read (const char *path)
{
  /* 只读普通文件，拒绝目录和特殊设备 */
  if (!xy_file_exist (path))
    return NULL;

  char *buf = NULL;
  size_t len = 0;
  if (!xy_file_read_bytes (path, &buf, &len))
    return NULL;

  char *formatted_str = xy_str_gsub (buf, "\r\n", "\n");
  xy_ptr_replace (&formatted_str, xy_str_gsub (formatted_str, "\r", "\n"));

  free (buf);

  return formatted_str;
}


/******************************************************
 *                      Logging
 ******************************************************/

#define XY_Log_Plain   000000001
#define XY_Log_Success 000000001 << 1
#define XY_Log_Info    000000001 << 2
#define XY_Log_Warn    000000001 << 3
#define XY_Log_Error   000000001 << 4

#define xy_log(prompt, str)  xyPriv_log (XY_Log_Plain,   prompt, str)
#define xy_succ(prompt,str)  xyPriv_log (XY_Log_Success, prompt, str)
#define xy_info(prompt,str)  xyPriv_log (XY_Log_Info,    prompt, str)
#define xy_warn(prompt,str)  xyPriv_log (XY_Log_Warn,    prompt, str)
#define xy_error(prompt,str) xyPriv_log (XY_Log_Error,   prompt, str)

/**
 * @memory LEAK
 *   xy_str_to_*() 返回的中间色彩字符串传入xy_strcat() 后没有被释放；
 *   最终的 str 本身已 free
 */
static void
xyPriv_log (int level, const char *prompt, const char *content)
{
  char *str = NULL;

  bool to_stderr = false;

  /**
   * 'app: content'
   */
  if (level & XY_Log_Plain)
    {
      str = xy_strcat (3, prompt,  ": ", content);
    }
  else if (level & XY_Log_Success)
    {
      str = xy_strcat (3, prompt,  ": ", xy_str2green (content));
    }
  else if (level & XY_Log_Info)
    {
      str = xy_strcat (3, prompt,  ": ", xy_str2blue (content));
    }
  else if (level & XY_Log_Warn)
    {
      str = xy_strcat (3, prompt,  ": ", xy_str2yellow (content));
      to_stderr = true;
    }
  else if (level & XY_Log_Error)
    {
      str = xy_strcat (3, prompt,  ": ", xy_str2red (content));
      to_stderr = true;
    }
  else
    {
      xy_unreached();
    }

  if (to_stderr)
    {
      fprintf (stderr, "%s\n", str);
    }
  else
    {
      puts (str);
    }
  free (str);
}


/**
 * @flavor brkt 系列输出受 Python 的 pip 启发，为了输出方便，使用 xy.h 的程序应该
 *
 *  1.若想完全自定义颜色和输出位置：
 *
 *    应基于下述 xy_log_brkt_to 定义自己的输出函数
 *
 *  2.若想自定义颜色，而保持输出到stdout：
 *
 *    应基于下述 xy_log_brkt 定义
 *
 *  3.若对log无细致要求，想要快速使用log功能：
 *
 *    应基于下述 xy_<level>_brkt 定义自己的 app_<level>_brkt()，或直接使用 xy_<level>_brkt
 */

/**
 * @memory SAFE
 */
static void
xy_log_brkt_to (const char *prompt, const char *content, FILE *stream)
{
  char *str = xy_strcat (4, "[", prompt, "] ", content);
  fprintf (stream, "%s\n", str);
  free (str);
}

#define xy_log_brkt(prompt1,prompt2,content)   xyPriv_log_brkt(XY_Log_Plain,  prompt1,prompt2,content)
#define xy_succ_brkt(prompt1,prompt2,content)  xyPriv_log_brkt(XY_Log_Success,prompt1,prompt2,content)
#define xy_info_brkt(prompt1,prompt2,content)  xyPriv_log_brkt(XY_Log_Info,   prompt1,prompt2,content)
#define xy_warn_brkt(prompt1,prompt2,content)  xyPriv_log_brkt(XY_Log_Warn,   prompt1,prompt2,content)
#define xy_error_brkt(prompt1,prompt2,content) xyPriv_log_brkt(XY_Log_Error,  prompt1,prompt2,content)

/**
 * @memory LEAK
 *   同 xy_log，xy_str_to_*() 嵌套调用产生的中间字符串没有被释放
 */
static void
xyPriv_log_brkt (int level, const char *prompt1, const char *prompt2, const char *content)
{
  char *str = NULL;

  bool to_stderr = false;

  if (level & XY_Log_Plain)
    {
      str = xy_strcat (6, "[", prompt1, " ", prompt2, "] ", content);
    }
  else if (level & XY_Log_Success)
    {
      /* [app 成功]  [app success] */
      str = xy_strcat (6,
        "[", xy_str2green (prompt1), " ", xy_str2bold (xy_str2green (prompt2)), "] ", xy_str2green (content));
    }
  else if (level & XY_Log_Info)
    {
      /* [app 信息]  [app info]
         [app 提示]  [app notice]
      */
      str = xy_strcat (6,
        "[", xy_str2blue (prompt1), " ", xy_str2bold (xy_str2blue (prompt2)), "] ", xy_str2blue (content));
    }
  else if (level & XY_Log_Warn)
    {
      /* [app 警告]  [app warn] */
      str = xy_strcat (6,
        "[", xy_str2yellow (prompt1), " ", xy_str2bold (xy_str2yellow (prompt2)), "] ", xy_str2yellow (content));
      to_stderr = true;
    }
  else if (level & XY_Log_Error)
    {
      /* [app 错误]  [app error] */
      str = xy_strcat (6,
        "[", xy_str2red (prompt1), " ", xy_str2bold (xy_str2red (prompt2)), "] ", xy_str2red (content));
      to_stderr = true;
    }
  else
    {
      xy_unreached();
    }

  if (to_stderr)
    {
      fprintf (stderr, "%s\n", str);
    }
  else
    {
      puts (str);
    }
  free (str);
}



/******************************************************
 *                      cross OS
 ******************************************************/

/**
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_quiet_cmd (const char *cmd)
{
  char *ret = NULL;

  if (xy.on_windows)
    ret = xy_2strcat (cmd, " >nul 2>nul ");
  else
    ret = xy_2strcat (cmd, " 1>/dev/null 2>&1 ");

  return ret;
}


/**
 * @brief 执行 `cmd`，返回其输出到 stdout 的内容中的第 `n` 行，并对已经遍历过的行执行 `func`
 *
 * @param  cmd   要执行的命令
 * @param   n    指定命令执行输出到 stdout 内容中的某一行，0 表示最后一行，n (n>0) 表示第n行
 * @param  func  对遍历时经过的行的内容，进行函数调用，如果返回 true，则提前停止遍历
 *
 * @return
 *   1. 第 `n` 行的内容
 *   或
 *   2. `func` 调用后返回为 true 的行
 *
 * @note
 *   1. 由于目标行第 `n` 行会被返回出来，所以 `func` 并不执行目标行，只会执行遍历过的行
 *   或
 *   2. 由于 `func` 调用后返回为 true 的行会被返回出来，所以该返回出的行也被 `func` 执行过了
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_run_iter_lines (const char *cmd,  unsigned long n,  bool (*func) (const char *))
{
  const int size = 512;
  char *buf = (char *) malloc (size);

  FILE *stream = xy_popen (cmd, "r");
  if (stream == NULL)
    {
      xyPriv_warn ("xy_run_iter_lines(): popen() failed");
      free (buf);
      return NULL;
    }

  char *ret = NULL;
  unsigned long count = 0;

  while (true)
    {
      if (NULL == fgets (buf, size, stream))
        break;
      /* 存在换行的总是会把换行符读出来，删掉 */
      if (ret) free (ret); /* 上次读到的需要释放 */
      ret = xy_str_delete_suffix (buf, "\n");
      count += 1;
      if (n == count)
        break;
      if (func)
        {
          if (func (ret))
            break;
        }
    }

  free (buf);
  xy_pclose (stream);
  return ret;
}

/**
 * @brief 执行命令 `cmd`，返回第 `n` 行输出到 stdout 的内容
 *
 * @return 返回第 `n` 行输出到 stdout 的内容
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_run (const char *cmd, unsigned long n)
{
  return xy_run_iter_lines (cmd, n, NULL);
}


/**
 * @brief 执行命令 `cmd`，仅返回其 Exit Code，stdout 与 stderr 均不输出到终端
 *
 * @return 返回 `cmd` 的 Exit Code
 *
 * @memory SAFE
 */
int
xy_run_get_status (char *cmd)
{
  char * command = xy_quiet_cmd (cmd);

  int status = xy_system (command);
  free (command);
  return status;
}


/**
 * @brief 获得执行命令 `cmd` 输出到 stdout 的内容，而 stderr 依然输出到终端
 *
 * @param[in]  cmd    要执行的命令
 * @param[out] output 捕获的标准输出，
 *                    为NULL时表示不关心stdout输出，但依然允许stderr输出
 *
 * @return 返回命令的执行状态
 *
 * @memory SAFE
 *   param[out] `output` caller-free
 */
static int
xy_run_get_stdout (const char *cmd, char **output)
{
  int cap  = 8192; /* 假如1行100个字符，大约支持80行输出 */
  char *buf = (char *) xy_malloc0 (cap);

  FILE *stream = xy_popen (cmd, "r");
  if (stream == NULL)
    {
      xyPriv_warn ("xy_run_get_stdout(): popen() failed");
      free (buf);
      return -1;
    }

  int size = 0;
  size_t n;
  while ((n = fread (buf + size, 1, cap - size, stream)) > 0) {
    size += n;
    if (size == cap)
      {
        cap *= 2;
        char *new_buf = realloc (buf, cap);
        buf = new_buf;
      }
    }
  buf[size] = '\0';

  int status = xy_pclose (stream);

  if (output)
    *output = buf;
  else
    free (buf);

    return status;
}



/**
 * @brief 该函数返回所在 os family 的对应字符串
 *
 * @memory SAFE
 *   return caller-dont-care
 */
static const char *
xy_os_depend_str (const char *str_for_win, const char *str_for_unix)
{
  if (xy.on_windows)
    return str_for_win;
  else
    return str_for_unix;
}


/**
 * @brief 返回当前操作系统的 HOME 目录
 *
 * @note  Windows 上返回 %USERPROFILE%，Linux 等返回 $HOME
 * @warning Windows 上要警惕 Documents 等目录被移动位置的情况，避免使用本函数的 HOME 路径直接拼接 Documents，应参考 xy_Windows_get_user_documents_dir() 的实现
 *
 * @memory SAFE
 *   return caller-dont-care
 */
#define xy_user_home xy_get_user_home ()
static char *
xy_get_user_home ()
{
  /* 进程级缓存：返回值生命周期与进程相同，调用者无需释放 */
  static char *home = NULL;
  if (home)
    return home;

  home = xy_env_get (xy.on_windows ? "USERPROFILE" : "HOME");
  return home;
}


/**
 * @brief 返回 Windows 上的 Documents 目录
 *
 * @note 警告，不可使用 HOME 目录直接拼接，若用户移动了 Documents，将导致错误
 * @warning 非 Windows 返回 NULL
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_Windows_get_user_documents_dir ()
{
#ifdef XY_Build_For_Windows
  wchar_t documents_path[MAX_PATH];
  HRESULT result = SHGetFolderPathW (NULL, CSIDL_MYDOCUMENTS, NULL,
                                     SHGFP_TYPE_CURRENT, documents_path);

  if (SUCCEEDED (result))
    return xy_wstr_to_utf8 (documents_path);

  return xy_2strcat (xy_user_home, "\\Documents");
#else
  return NULL;
#endif
}

#define xy_Windows_powershell_profile xy_Windows_get_powershell_profile ()
#define xy_Windows_powershellv5_profile xy_Windows_get_powershellv5_profile ()

/**
 * @brief 返回 Windows 上 pwsh (>=v5) 的配置文件路径
 *
 * @warning 非 Windows 返回 NULL
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_Windows_get_powershell_profile ()
{
  if (xy.on_windows)
    {
      char *documents_dir = xy_Windows_get_user_documents_dir ();
      char *profile_path = xy_2strcat (documents_dir, "\\PowerShell\\Microsoft.PowerShell_profile.ps1");
      free (documents_dir);
      return profile_path;
    }
  else
    return NULL;
}


/**
 * @brief 返回 Windows 上自带的 powershell (v5) 的配置文件路径
 *
 * @warning 非 Windows 返回 NULL
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_Windows_get_powershellv5_profile ()
{
  if (xy.on_windows)
    {
      char *documents_dir = xy_Windows_get_user_documents_dir ();
      char *profile_path = xy_2strcat (documents_dir, "\\WindowsPowerShell\\Microsoft.PowerShell_profile.ps1");
      free (documents_dir);
      return profile_path;
    }
  else
    return NULL;
}

#define xy_zshrc  "~/.zshrc"
#define xy_bashrc "~/.bashrc"
#define xy_fishrc "~/.config/fish/config.fish"

static char *
xy_normalize_path (const char *path);


typedef enum
{
  XY_Path_Error,
  XY_Path_Missing,
  XY_Path_File,
  XY_Path_Dir,
  XY_Path_Other
} XyStat;


typedef enum
{
  XY_Stat_Ok,
  XY_Stat_Not_Found,
  XY_Stat_Not_Directory,
  XY_Stat_Not_File,
  XY_Stat_Invalid_Path,
  XY_Stat_Access_Denied,
  XY_Stat_Link_Loop,
  XY_Stat_Name_Too_Long,
  XY_Stat_IO_Error,
  XY_Stat_Busy,
  XY_Stat_Resource_Limit,
  XY_Stat_Query_Error
} XyStatError;


/**
 * @brief 将 XyStatError 转为对应的 errno
 *
 * @param[in] err 文件状态查询错误码
 * @return 对应的 errno 值；未归类错误返回 EIO
 */
static int
xy_stat_error_to_errno (XyStatError err)
{
  switch (err)
    {
    case XY_Stat_Not_Found:      return ENOENT;
    case XY_Stat_Not_Directory:  return ENOTDIR;
    case XY_Stat_Invalid_Path:   return EINVAL;
    case XY_Stat_Access_Denied:  return EACCES;
    case XY_Stat_Link_Loop:      return ELOOP;
    case XY_Stat_Name_Too_Long:  return ENAMETOOLONG;
    case XY_Stat_Busy:           return EBUSY;
    case XY_Stat_Resource_Limit: return EMFILE;
    default:                     return EIO;
    }
}


static XyStatError
xy_stat_error (unsigned long code)
{
  switch (code)
    {
#ifdef XY_Build_For_Windows
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:       return XY_Stat_Not_Found;
    case ERROR_DIRECTORY:           return XY_Stat_Not_Directory;
    case ERROR_INVALID_NAME:
    case ERROR_BAD_PATHNAME:
    case ERROR_INVALID_PARAMETER:
    case ERROR_NO_UNICODE_TRANSLATION: return XY_Stat_Invalid_Path;
    case ERROR_ACCESS_DENIED:
    case ERROR_PRIVILEGE_NOT_HELD:   return XY_Stat_Access_Denied;
    case ERROR_CANT_RESOLVE_FILENAME: return XY_Stat_Link_Loop;
    case ERROR_FILENAME_EXCED_RANGE: return XY_Stat_Name_Too_Long;
    case ERROR_IO_DEVICE:
    case ERROR_READ_FAULT:
    case ERROR_GEN_FAILURE:         return XY_Stat_IO_Error;
    case ERROR_SHARING_VIOLATION:
    case ERROR_LOCK_VIOLATION:       return XY_Stat_Busy;
    case ERROR_NOT_ENOUGH_MEMORY:
    case ERROR_OUTOFMEMORY:
    case ERROR_TOO_MANY_OPEN_FILES:  return XY_Stat_Resource_Limit;
#else
    case ENOENT:                    return XY_Stat_Not_Found;
    case ENOTDIR:                   return XY_Stat_Not_Directory;
    case EINVAL:                    return XY_Stat_Invalid_Path;
    case EACCES:
    case EPERM:                     return XY_Stat_Access_Denied;
    case ELOOP:                     return XY_Stat_Link_Loop;
    case ENAMETOOLONG:               return XY_Stat_Name_Too_Long;
    case EIO:                       return XY_Stat_IO_Error;
    case EBUSY:                     return XY_Stat_Busy;
    case ENOMEM:
    case EMFILE:
    case ENFILE:                    return XY_Stat_Resource_Limit;
#endif
    default:                        return XY_Stat_Query_Error;
    }
}


/**
 * @internal 规范化路径后跟随链接查询目标类型，区分不存在与查询错误
 *
 * @memory SAFE
 */
static XyStat
xy_stat (const char *path, XyStatError *error)
{
  if (error)
    *error = XY_Stat_Invalid_Path;
  if (!path)
    return XY_Path_Error;

  char *normalized_path = xy_normalize_path (path);
  XyStat result = XY_Path_Error;
  if (!normalized_path[0])
    {
      free (normalized_path);
      return result;
    }

  XyStatError status = XY_Stat_Ok;
#ifdef XY_Build_For_Windows
  wchar_t *wpath = xy_utf8_to_wstr (normalized_path);
  if (wpath)
    {
      /* 不请求读写权限；允许目录，且不使用 OPEN_REPARSE_POINT，以跟随链接和 junction。 */
      HANDLE handle = CreateFileW (wpath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                   NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
      if (INVALID_HANDLE_VALUE == handle)
        status = xy_stat_error (GetLastError ());
      else
        {
          BY_HANDLE_FILE_INFORMATION info;
          if (GetFileInformationByHandle (handle, &info))
            result = (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? XY_Path_Dir : XY_Path_File;
          else
            {
              status = xy_stat_error (GetLastError ());
              SetLastError (ERROR_SUCCESS);
              DWORD type = GetFileType (handle);
              /* 磁盘元数据查询失败不能被后续成功的类型查询掩盖。 */
              if (FILE_TYPE_DISK != type && (FILE_TYPE_UNKNOWN != type || ERROR_SUCCESS == GetLastError ()))
                {
                  result = XY_Path_Other;
                  status = XY_Stat_Ok;
                }
            }
          CloseHandle (handle);
        }
      free (wpath);
    }
  else
    status = XY_Stat_Invalid_Path;
#else
  struct stat info;
  if (0 == stat (normalized_path, &info))
    {
      if (S_ISDIR (info.st_mode))
        result = XY_Path_Dir;
      else if (S_ISREG (info.st_mode))
        result = XY_Path_File;
      else
        result = XY_Path_Other;
    }
  else
    status = xy_stat_error (errno);
#endif

  if (XY_Stat_Not_Found == status || XY_Stat_Not_Directory == status)
    result = XY_Path_Missing;
  if (error)
    *error = status;
  free (normalized_path);
  return result;
}


/**
 * @brief 路径指向的对象是否存在，包括目录、普通文件及 socket 等特殊文件
 *
 * @note 先调用 xy_normalize_path()，再跟随符号链接（Windows 上包括 junction）查询目标。
 *       断链、NULL 或规范化后的空路径返回 false。
 *       权限不足等查询错误也可能返回 false；需要区分时可直接调用 xy_stat()。
 *       本函数不保证目标可读、可写或可执行。
 *
 * @memory SAFE
 */
static bool
xy_path_exist (const char *path)
{
  XyStat type = xy_stat (path, NULL);
  return XY_Path_Error != type && XY_Path_Missing != type;
}


/**
 * @brief 路径指向的对象是否为目录，仅判断类型，不检查目录能否读取或写入
 *
 * @param[out] error 可传 NULL；返回 true 时置为 XY_Stat_Ok，否则返回具体的 XyStatError。
 *
 * @note 先调用 xy_normalize_path()，再跟随符号链接（Windows 上包括 junction）查询目标。
 *       不存在、类型不符或查询出错时返回 false；类型和错误信息来自同一次查询。
 *
 * @memory SAFE
 */
static bool
xy_stat_is_dir (const char *path, XyStatError *error)
{
  XyStat type = xy_stat (path, error);
  if (error && (XY_Path_File == type || XY_Path_Other == type))
    *error = XY_Stat_Not_Directory;
  return XY_Path_Dir == type;
}


/**
 * @brief 路径指向的对象是否为普通文件，仅判断类型，不检查文件能否读取、写入或执行
 *
 * @param[out] error 可传 NULL；错误语义同 xy_stat_is_dir()。
 *
 * @note 先调用 xy_normalize_path()，再跟随符号链接查询目标。
 *       目录、socket、FIFO、设备等均不是普通文件。
 *       不存在、类型不符或查询出错时返回 false；类型和错误信息来自同一次查询。
 *
 * @memory SAFE
 */
static bool
xy_stat_is_file (const char *path, XyStatError *error)
{
  XyStat type = xy_stat (path, error);
  if (error && (XY_Path_Dir == type || XY_Path_Other == type))
    *error = XY_Stat_Not_File;
  return XY_Path_File == type;
}


/**
 * @brief xy_stat_is_file() 的语法糖，判断普通文件是否存在
 *
 * @note 一次查询同时确认存在性和类型，先规范化路径并跟随链接；目录和特殊文件返回 false。
 *       权限不足等查询错误也可能返回 false；需要区分时可使用 xy_stat_is_file() 的 error 参数。
 *
 * @memory SAFE
 */
static bool
xy_file_exist (const char *path)
{
  return xy_stat_is_file (path, NULL);
}


/**
 * @brief xy_stat_is_dir() 的语法糖，先规范化路径并跟随链接，仅判断目标是否为目录
 *
 * @note 权限不足等查询错误也可能返回 false；需要区分时可使用 xy_stat_is_dir() 的 error 参数。
 *
 * @memory SAFE
 */
static bool
xy_dir_exist (const char *path)
{
  return xy_stat_is_dir (path, NULL);
}

#ifdef XY_Build_For_Windows
/**
 * @brief 将 Win32 错误码转为对应的 errno
 *
 * @param[in] error 失败的系统调用产生的 GetLastError() 值
 * @return 对应的 errno 值；未归类错误返回 EIO
 */
static int
xy_win_error_to_errno (DWORD error)
{
  switch (error)
    {
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
    case ERROR_INVALID_DRIVE:        return ENOENT;
    case ERROR_ACCESS_DENIED:
    case ERROR_PRIVILEGE_NOT_HELD:
    case ERROR_CANT_ACCESS_FILE:     return EACCES;
    case ERROR_ALREADY_EXISTS:
    case ERROR_FILE_EXISTS:          return EEXIST;
    case ERROR_SHARING_VIOLATION:
    case ERROR_LOCK_VIOLATION:       return EBUSY;
    case ERROR_DISK_FULL:
    case ERROR_HANDLE_DISK_FULL:     return ENOSPC;
    case ERROR_WRITE_PROTECT:        return EROFS;
    case ERROR_NOT_SAME_DEVICE:      return EXDEV;
    case ERROR_INVALID_NAME:
    case ERROR_INVALID_PARAMETER:    return EINVAL;
    case ERROR_DIRECTORY:            return ENOTDIR;
    case ERROR_OUTOFMEMORY:
    case ERROR_NOT_ENOUGH_MEMORY:    return ENOMEM;
    case ERROR_TOO_MANY_OPEN_FILES:  return EMFILE;
    case ERROR_FILENAME_EXCED_RANGE:
    case ERROR_BUFFER_OVERFLOW:      return ENAMETOOLONG;
    default:                         return EIO;
    }
}


/**
 * @brief 将宽字符路径展开为绝对路径（封装 GetFullPathNameW）
 *
 * @param[in] path 待展开的宽字符路径
 * @return 展开后的绝对路径（调用方负责 free）；失败返回 NULL 并保留 GetLastError()
 *
 * @cite 函数名不叫 `to_absolute_path()` 是因为遵循 Windows 自己的命名。这个函数是只给 Windows 实现调用的，所以维护者必定对 Windows API 比较熟悉，改名反而不容易知道对应函数是什么。
 *
 * @memory SAFE
 *   return caller-free
 */
static wchar_t *
xy_win_to_full_path (const wchar_t *path)
{
  DWORD need = GetFullPathNameW (path, 0, NULL, NULL);
  if (0 == need)
    return NULL;

  wchar_t *buf = xy_malloc0 ((size_t) need * sizeof (wchar_t));
  DWORD len = GetFullPathNameW (path, need, buf, NULL);
  if (0 == len || len >= need)
    {
      DWORD error = GetLastError ();
      free (buf);
      SetLastError (error);
      return NULL;
    }
  return buf;
}


#endif


/**
 * @brief 规范化路径
 *
 * @details
 *   1. 删除路径左右两边多出来的空白符
 *      - 防止通过间接方式得到的路径包含了空白字符 (如 grep 出来的结果)
 *      - 防止维护者多写了空白字符
 *   2. 将开头的 ~ 转换为当前用户的 HOME/USERPROFILE
 *   3. Windows 上展开 %NAME% 环境变量
 *   4. 在Windows上，使用标准的 \ 作为路径分隔符
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_normalize_path (const char *path)
{
  char *new = xy_str_strip (path);

  if ('~' == new[0] && ('\0' == new[1] || '/' == new[1] || '\\' == new[1]))
    {
      const char *home = xy_user_home;
      if (home)
        xy_ptr_replace (&new, xy_2strcat (home, new + 1));
    }

#ifdef XY_Build_For_Windows
  /* '%' 是 ASCII 字符，可直接在 UTF-8 中检查；普通路径无需进行编码转换。 */
  if (strchr (new, '%'))
    {
      wchar_t *wpath = xy_utf8_to_wstr (new);
      if (wpath)
        {
          DWORD needed = ExpandEnvironmentStringsW (wpath, NULL, 0);
          if (needed > 0)
            {
              wchar_t *wexpanded = xy_malloc0 ((size_t) needed * sizeof (wchar_t));
              DWORD written = ExpandEnvironmentStringsW (wpath, wexpanded, needed);
              if (written > 0 && written <= needed)
                {
                  char *utf8 = xy_wstr_to_utf8 (wexpanded);
                  if (utf8)
                    xy_ptr_replace (&new, utf8);
                }
              free (wexpanded);
            }
          free (wpath);
        }
    }
#endif

  if (xy.on_windows)
    {
      /* 分隔符替换不改变长度，直接复用规范化过程分配的缓冲区。 */
      for (char *p = new; *p; p++)
        if ('/' == *p)
          *p = '\\';
    }
  return new;
}

/**
 * @flavor Ruby: Pathname#join
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_path_join (const char *path1, const char *path2)
{
  char *sep = xy.on_windows ? "\\" : "/";
  char *path1_norm = xy_normalize_path (path1);
  char *path2_norm = xy_normalize_path (path2);
  if (!xy_str_end_with (path1_norm, sep))
    {
      char *tmp = xy_2strcat (path1_norm, sep);
      free (path1_norm);
      path1_norm = tmp;
    }
  char *path_joined = xy_2strcat (path1_norm, path2_norm);
  free (path1_norm);
  free (path2_norm);
  return path_joined;
}


/**
 * @brief 返回一个路径的父目录名
 *
 * @note
 *   - 除根目录 (`/` 或 Windows `X:\`) 外，返回结果不含末尾斜杠
 *   - 在Windows上，使用标准的 \ 作为路径分隔符
 *
 * @memory SAFE
 *   return caller-free
 */
static char *
xy_parent_dir (const char *path)
{
  char *dir = xy_normalize_path (path);

  /* 不管是否为Windows，全部统一使用 / 作为路径分隔符，方便后续处理 */
  xy_ptr_replace (&dir, xy_str_gsub (dir, "\\", "/"));

  if (xy_streql (dir, "/")
      || (xy.on_windows && 3 == strlen (dir) && ':' == dir[1] && '/' == dir[2]))
    {
      if (xy.on_windows)
        xy_ptr_replace (&dir, xy_str_gsub (dir, "/", "\\"));
      return dir;
    }

  if (xy_str_end_with (dir, "/"))
    xy_ptr_replace (&dir, xy_str_delete_suffix (dir, "/"));

  char *last = strrchr (dir, '/');
  if (!last)
    {
      /* 盘符相对路径（如 C:a）的父目录是该盘当前目录，必须保留盘符。 */
      if (xy.on_windows && strlen (dir) >= 2 && ':' == dir[1])
        {
          dir[2] = '\0';
          return dir;
        }
      /* 普通相对文件名的父目录为当前目录。 */
      free (dir);
      return xy_strdup (".");
    }
  /* 根目录下一级路径要特殊处理，不能把根目录斜杠裁掉 */
  if (last == dir)
    {
      /* POSIX 下 /foo 的父目录是 /，不能截成空串 */
      last[1] = '\0';
    }
  else if (xy.on_windows && last == dir + 2 && ':' == dir[1])
    {
      /* Windows 下 C:\foo 的父目录是 C:\，不能截成 C: */
      last[1] = '\0';
    }
  else
    {
      *last = '\0';
    }

  /* Windows上重新使用 \ 作为路径分隔符 */
  if (xy.on_windows)
    {
      xy_ptr_replace (&dir, xy_str_gsub (dir, "/", "\\"));
    }
  return dir;
}


/**
 * @internal 仅由 xy_init () 调用
 *
 * @memory SAFE
 */
void
xyPriv_detect_os ()
{
  /**
   * 首先要判断是否在 MSYS 环境 (原始 Cygwin 环境暂不支持)
   *
   * 这里的困难就在于：为 Windows 编译的程序，可能被放在 MSYS 环境中运行
   *
   * 因为 MSYSTEM 为 UCRT64 时，也会通过下面的 Windows 测试，
   * 而 MSYSTEM 为其他时，则不会通过下面的 Windows 测试，固
   * 需要放置到 Windows 之前测试
   */
  const char *msystem = getenv ("MSYSTEM");
  if (msystem) /* MINGW64 MINGW32 MSYS2 等 */
    {
      xy.on_cygwin_like = true;
      xy.on_msys = true;
      xy.os_family = "unix";
      return;
    }

  /**
   * 其次判断是否为 Windows
   *
   * SystemDrive 为 C:
   */
  const char *system_drive = getenv ("SystemDrive");
  if (system_drive)
    {
      char path[256];
      /**
       * C:\Users 目录都可能不存在！
       * https://github.com/RubyMetric/chsrc/issues/361
       */
      snprintf (path, sizeof (path), "%s\\Windows", system_drive);
      DIR *d = opendir (path);
      if (d)
        {
          xy.on_windows = true;
          xy.os_family = "windows";
          closedir (d);
          return;
        }
    }

  /* 判断 Linux */
  FILE *fp = fopen ("/proc/version", "r");
  if (fp)
    {
      char buf[256] = {0};
      fread (buf, 1, sizeof (buf) - 1, fp);
      fclose (fp);
      if (strstr (buf, "Linux"))
        {
          xy.on_linux = true;
          xy.os_family = "unix";
          return;
        }
    }

  /**
   * 判断 Android
   *
   * @consult https://android.googlesource.com/platform/system/core/+/refs/heads/main/rootdir/init.environ.rc.in
   */
  char *android_env = getenv ("ANDROID_ROOT");
  if (android_env)
    {
      if (xy_str_find (android_env, "/system").found)
        {
          xy.on_android = true;
          xy.os_family = "unix";
          return;
        }
    }

  /* 判断 macOS */
  DIR *d = opendir ("/System/Applications");
  if (d)
    {
      closedir (d);
      d = opendir ("/Library/Apple");
      if (d)
        {
          xy.on_macos = true;
          xy.os_family = "unix";
          closedir (d);
          return;
        }
    }

  /* 最后判断 BSD */
  fp = xy_popen ("uname -s", "r");
  if (fp)
    {
      char buf[256];
      fgets (buf, sizeof (buf), fp);
      xy_pclose (fp);
      if (strstr (buf, "BSD") != NULL)
        {
          xy.on_bsd = true;
          xy.os_family = "unix";
          return;
        }
    }
  else
    {
      DIR *bsd_dir = opendir ("/etc/rc.d");
      if (bsd_dir)
        {
          closedir (bsd_dir);
          xy.on_bsd = true;
          xy.os_family = "unix";
          return;
        }
    }

  if (!(xy.on_msys || xy.on_cygwin_like || xy.on_windows || xy.on_linux || xy.on_android || xy.on_macos || xy.on_bsd))
    xy_breakdown ("Unknown operating system");
}


/**
 * @memory SAFE
 */
void
xy_console_use_utf8 ()
{
#ifdef XY_Build_For_Windows
  SetConsoleOutputCP (CP_UTF8); /* 即著名的 65001 */
#endif
}


/**
 * @note 该函数必须被首先调用，方能使用各个跨操作系统的函数
 *
 * @memory SAFE
 */
void
xy_init ()
{
  xyPriv_detect_os ();

  if (xy.on_windows)
    xy.os_devnull = "nul";
  else
    xy.os_devnull = "/dev/null";

  xy_console_use_utf8 ();

  xy.inited = true;
}


/******************************************************
 *                      Container
 ******************************************************/
typedef struct XySeqItem
{
  struct XySeqItem *prev;
  struct XySeqItem *next;

  void *data;
}
XySeqItem;

typedef struct
{
  XySeqItem *first_item;
  XySeqItem *last_item;

  uint32_t length;
}
XySeq;


/**
 * @memory SAFE
 *   return caller-free
 */
XySeq *
xy_seq_new (void)
{
  XySeq *seq = xy_malloc0 (sizeof (XySeq));

  seq->first_item = NULL;
  seq->last_item = NULL;
  seq->length = 0;

  return seq;
}

/**
 * @flavor Python: len()
 *
 * @memory SAFE
 */
uint32_t
xy_seq_len (XySeq *seq)
{
  xy_cant_be_null (seq);
  return seq->length;
}

/**
 * @flavor Ruby: Enumerable#first
 *
 * @memory SAFE
 *   return caller-dont-care
 */
void *
xy_seq_first (XySeq *seq)
{
  xy_cant_be_null (seq);
  return seq->first_item ? seq->first_item->data : NULL;
}

/**
 * @flavor Ruby: Enumerable#last
 *
 * @memory SAFE
 *   return caller-dont-care
 */
void *
xy_seq_last (XySeq *seq)
{
  xy_cant_be_null (seq);
  return seq->last_item ? seq->last_item->data : NULL;
}

/**
 * @flavor Ruby: Array#at
 *
 * @note 序号从0开始 (为了保持C语言的惯性)
 *
 * @return 如果seq中并没有第n个数据，则返回NULL
 *
 * @memory SAFE
 *   return caller-dont-care
 */
void *
xy_seq_at (XySeq *seq, int n)
{
  xy_cant_be_null (seq);

  if (n < 0) xy_breakdown ("The XySeq index must be non-negative");
  if (n >= seq->length) xy_breakdown ("The XySeq index is out of range");

  if (0 == n) return seq->first_item ? seq->first_item->data : NULL;

  XySeqItem *it = seq->first_item;
  for (size_t i = 0; i < n && it; i++)
    {
      it = it->next;
    }
  return it ? it->data : NULL;
}


/**
 * @flavor Perl: push
 *
 * @memory SAFE
 */
void
xy_seq_push (XySeq *seq, void *data)
{
  xy_cant_be_null (seq);

  XySeqItem *it = xy_malloc0 (sizeof (XySeqItem));;

  it->data = data;
  it->prev = NULL;
  it->next = NULL;

  // 更新 item 间关系
  XySeqItem *l = seq->last_item;
  if (l)
    {
      it->prev = l;
      l->next = it;
    }

  // 更新 seq 信息
  seq->last_item = it;
  if (0==seq->length)
    seq->first_item = it;

  seq->length++;
}


/**
 * @flavor Perl: pop
 *
 * @memory SAFE
 *   return caller-free
 */
void *
xy_seq_pop (XySeq *seq)
{
  xy_cant_be_null (seq);

  if (0==seq->length) return NULL;

  // 更新 item 间关系
  XySeqItem *l = seq->last_item;
  XySeqItem *p = l->prev;
  // 考虑 seq 当前只有1项的情况
  if (p) p->next = NULL;
  l->prev = NULL;

  // 更新 seq 信息
  seq->last_item = p;
  // 考虑 seq 当前只有1项的情况
  if (!p) seq->first_item = NULL;
  seq->length--;

  void *data = l->data;
  free (l);
  return data;
}


/**
 * @flavor Ruby: Array#each
 *
 * @memory SAFE
 */
void
xy_seq_each (XySeq *seq, void (*func) (void *, void *), void *user_data)
{
  xy_cant_be_null (seq);
  xy_cant_be_null (func);

  for (XySeqItem *it = seq->first_item; it; it = it->next)
    {
      func (it->data, user_data);
    }
}

/**
 * @flavor Ruby: Enumerable#find
 *
 * @memory SAFE
 *   return caller-dont-care
 */
void *
xy_seq_find (XySeq *seq, bool (*func) (void *, void *), void *user_data)
{
  xy_cant_be_null (seq);
  xy_cant_be_null (func);

  for (XySeqItem *it = seq->first_item; it; it = it->next)
    {
      if (func (it->data, user_data))
        {
          return it->data;
        }
    }
  return NULL;
}



#define XYPriv_Map_Buckets_Count 97

struct XyPrivHashBucket
{
  struct XyPrivHashBucket *next;
  char *key;
  void *value;
};

typedef struct
{
  struct XyPrivHashBucket **buckets;

  uint32_t length;
}
XyMap;


/**
 * @memory SAFE
 *   return caller-free
 */
XyMap *
xy_map_new ()
{
  XyMap *map = xy_malloc0 (sizeof (XyMap));
  map->buckets = xy_malloc0 (sizeof (struct XyPrivHashBucket *) * XYPriv_Map_Buckets_Count);

  map->length = 0;

  return map;
}


/**
 * @memory SAFE
 */
uint32_t
xy_map_len (XyMap *map)
{
  xy_cant_be_null (map);
  return map->length;
}


/**
 * @memory SAFE
 */
unsigned long
xy_hash (const char* str)
{
  unsigned long h = 5381;
  int c;
  while ((c = *str++))
    h = ((h << 5) + h) + c; /* h * 33 + c */
  return h;
}


/**
 * @flavor JavaScript: map.set
 *
 * @memory SAFE
 */
void
xy_map_set (XyMap *map, const char *key, void *value)
{
  xy_cant_be_null (map);
  xy_cant_be_null (key);

  unsigned long hash = xy_hash (key);
  uint32_t index = hash % XYPriv_Map_Buckets_Count;

  // 若 key 已经存在
  struct XyPrivHashBucket *maybe = map->buckets[index];
  while (maybe)
    {
      if (xy_streql (maybe->key, key))
        {
          maybe->value = value;
          return;
        }
      maybe = maybe->next;
    }

  // 若 key 不存在
  struct XyPrivHashBucket *bucket = xy_malloc0 (sizeof (struct XyPrivHashBucket));

  bucket->key = xy_strdup (key);
  bucket->value = value;
  bucket->next = map->buckets[index];
  map->buckets[index] = bucket;

  map->length++;
}


/**
 * @flavor JavaScript: map.get
 *
 * @memory SAFE
 *   return caller-dont-care
 */
void *
xy_map_get (XyMap *map, const char *key)
{
  xy_cant_be_null (map);
  xy_cant_be_null (key);

  unsigned long hash = xy_hash (key);
  uint32_t index = hash % XYPriv_Map_Buckets_Count;

  struct XyPrivHashBucket *maybe = map->buckets[index];
  while (maybe)
    {
      if (xy_streql (maybe->key, key))
        {
          return maybe->value;
        }
      maybe = maybe->next;
    }

  return NULL;
}

/**
 * @flavor Ruby: Hash#each
 *
 * @memory SAFE
 */
void
xy_map_each (
  XyMap *map,
  void (*func) (const char *key, void *value, void *user_data),
  void *user_data)
{
  xy_cant_be_null (map);
  xy_cant_be_null (func);

  for (uint32_t i = 0; i < XYPriv_Map_Buckets_Count; i++)
    {
      struct XyPrivHashBucket *bucket = map->buckets[i];
      while (bucket)
        {
          func (bucket->key, bucket->value, user_data);
          bucket = bucket->next;
        }
    }
}


#endif
