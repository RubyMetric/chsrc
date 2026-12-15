<!-- -----------------------------------------------------------
 ! SPDX-License-Identifier: GFDL-1.3-or-later
 ! -------------------------------------------------------------
 ! Doc Type      : Markdown
 ! Doc Name      : 12-API.md
 ! Doc Authors   : @ccmywish
 ! Contributors  : @Mikachu2333
 !               |
 ! Created On    : <2026-12-06>
 ! Last Modified : <2026-12-08>
 ! ---------------------------------------------------------- -->

## chsrc API

`recipe` 作者可以使用以下这些函数：

1. `src/framework/` 中以 `chsrc_`、`recipe_`、 `chef_`、`hp_` 开头的所有函数或宏

2. `lib/xy.h` 中以 `xy_` 开头的所有函数或宏

一个简单的方法是，在 VS Code 中按快捷键 `Ctrl-T` 搜索上述四种前缀

<br>



## IO

写文件可使用：
- `chsrc_MUST_append_to_file()`
- `chsrc_MUST_prepend_to_file()`
- `chsrc_MUST_overwrite_file()`

创建目录使用：
- `chsrc_MUST_ensure_dir()`

删除文件使用：
- `chsrc_MUST_delete_file()`

上面这几个 `chsrc_MUST_` 函数都支持 Dry Run；如果执行失败，会自动打印错误并以 `Exit_UserCause` 退出，调用后不用自己再判断返回值。

读取必须存在的配置文件可用 `chsrc_MUST_read_file()`，读取失败同样会直接报错退出。如果配置文件允许不存在（比如首次换源时才新建），或需要自行处理读取错误，可以用 `xy_stat_is_file()` 先判断文件状态，再用 `xy_file_read()` 读取——后者读取失败返回 `NULL`，空文件返回空字符串。

## 持久化环境变量

- `chsrc_get_env ("NAME", NULL)` 显示持久化值。缺失时回退到当前进程的值，两者不一致时会提示。
- `chsrc_set_env ("NAME", value)` 设置一个变量。传入 `NULL` 会删除该变量，传入 `""` 会保留变量并清空值。
- `chsrc_set_env_block ("A", value_a, "B", value_b, NULL)` 一次提交多个变量。最后一个变量的值为 `NULL` 时仍需追加结束标记。

写入接口支持用户级和系统级作用域。Dry Run 只显示计划，内容相同时跳过备份和写入。平台差异及恢复方式见 [配置文件更新](./12-配置文件更新.md)。
