# chsrc — Change Source Everywhere

跨平台换源 CLI 工具与框架。使用 **C11**（推荐 C17 或更高版本），从
`src/chsrc-main.c` 汇总所有框架与 recipe 源码编译，无中间目标文件。
支持 Linux、Windows（原生/MSYS2/Cygwin）、macOS、BSD 和 Android。
主程序采用 GPL-3.0-or-later，`lib/xy.h` 采用 MIT。

遇到构建、recipe 编写、代码风格或文件更新问题时，优先阅读 `doc/`：

| 主题 | 文档 |
| --- | --- |
| 开发环境、构建、Debug、测试 | `doc/01-开发与构建.md` |
| 分支策略、提交与贡献流程 | `doc/02-提交与贡献.md` |
| 为什么拒绝代码格式化工具 | `doc/03-为什么拒绝使用代码格式化工具.md` |
| 编写新 recipe | `doc/10-如何编写recipe.md` |
| 设置换源与测速链接 | `doc/11-如何设置换源链接与测速链接.md` |
| 框架与 recipe 可用 API | `doc/12-API.md` |
| 事务性文件批量更新 | `doc/13-事务性文件批量更新.md` |
| 协作者与维护者 | `doc/50-协作者与维护者.md` |

## 快速命令

```sh
just build / bd / br       # DEV / DEBUG / RELEASE
make build / bd / br       # 同上；Linux、macOS、MSYS2 可用

just test                  # xy.h、framework、事务性文件更新测试
make test

just test-cli              # 命令行测试
just fastcheck             # 快速 CLI 检查
```

开发、PR 和提交应使用 `dev` 分支。具体依赖和调试方式见
`doc/01-开发与构建.md`。

## 架构速览

- `src/chsrc-main.c`：入口、CLI 解析、输出及贡献者注册入口。
- `src/framework/`：base、target、recipe、source、mirror、waiter、helper、
  OS 文件操作及事务性文件更新框架。
- `src/recipe/{lang,os,ware}/`：对应 `pl`、`os`、`wr` 三类 recipe。
  新 target 须在 `src/recipe/menu.c` 中登记 `#include` 和 `add()`。
- `lib/xy.h`：独立 C11 工具库；标注 `return caller-free` 的函数由调用方释放。
- 执行流程：`main()` → `chsrc_init_framework()` → CLI 解析 →
  菜单匹配 target → `_prepare()` → 分派 `_getsrc()`、`_setsrc()`、
  `_resetsrc()`。

核心概念与编写步骤详见 `doc/10-如何编写recipe.md`；
换源和测速链接规则详见 `doc/11-如何设置换源链接与测速链接.md`。

## 代码风格

- 不使用代码格式化工具，采用手动排版；原因见
  `doc/03-为什么拒绝使用代码格式化工具.md`。
- 保留已有注释；函数名与 `()` 之间保留空格，如 `foo ()`。
- `pl*`、`os*`、`wr*` 前缀分别对应 `lang`、`os`、`ware`。
- 类型名使用 `PascalCase_t`。
- 遵循 Convention over Configuration 和 NO UFO：
  不向用户目录写配置或数据文件；主程序和 recipe 均应保持干净。

## 文件与内存操作

- 文件写入优先使用带 `chsrc_MUST_` 前缀的函数：
  `append_to_file`、`prepend_to_file`、`overwrite_file`、
  `ensure_dir`、`read_file`。
- 修改多个配置文件时，优先使用
  `chsrc_update_files_transactionally()`；实现及限制见
  `doc/13-事务性文件批量更新.md`。
- 单次 CLI 运行通常不应主动调用 `free()`；仅释放明确来自 xy.h
  `caller-free` API 或其他明确规定的调用方管理内存。
- 不得假定事务性更新失败后已经回滚成功；错误和回滚残留应由调用方明确处理。

## 修改与验证

- 优先复用现有 helper、recipe DSL 和 platform 分支，不重复实现相同逻辑。
- 修改 `*.{c,h}` 后至少执行：
  `just bd && ./chsrc-debug get <受影响target>`。
- 修改后执行 `just test && just test-cli`。
- Lefthook 在提交或推送时可能自动执行额外构建和测试。
- 检查空指针、缓冲区边界、整数溢出、use-after-free、权限、
  POSIX API 守卫、跨平台兼容性及事务性更新的回滚语义。
