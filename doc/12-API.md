<!-- -----------------------------------------------------------
 ! SPDX-License-Identifier: GFDL-1.3-or-later
 ! -------------------------------------------------------------
 ! Doc Type      : Markdown
 ! Doc Name      : 12-API.md
 ! Doc Authors   : @ccmywish
 ! Contributors  : @Mikachu2333
 !               |
 ! Created On    : <2026-12-06>
 ! Last Modified : <2026-12-06>
 ! ---------------------------------------------------------- -->

## chsrc API

`recipe` 作者可以使用以下这些函数：

1. `framework/*.c` 中以 `chsrc_`, `chef_`, `hp_` 开头的所有函数或宏

2. `xy.h` 中以 `xy_` 开头的所有函数或宏

一个简单的方法是，在 VS Code 中按快捷键 `Ctrl-T` 搜索上述三种前缀

<br>



## IO

文件写入可使用:
- `chsrc_MUST_append_to_file()`
- `chsrc_MUST_prepend_to_file()`
- `chsrc_MUST_overwrite_file()`

创建目录使用:
- `chsrc_MUST_ensure_dir()`

删除文件使用:
- `chsrc_MUST_delete_file()`

`chsrc_MUST_` 接口在失败时报告错误并以 `Exit_UserCause` 退出，调用后可直接继续换源流程，也支持 Dry Run。

读取必须存在的配置文件使用 `chsrc_MUST_read_file()`，失败时同样退出。需要自行处理读取失败时使用 `xy_file_read()`：失败返回 `NULL`，空文件返回空字符串。允许首次创建配置的 recipe 应单独处理文件不存在的情况。
