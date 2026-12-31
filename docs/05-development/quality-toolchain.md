# 质量工具链

`tools/` 目录包含三个 Python 脚本，服务于编码规范的机械校验与批量修复。三者共享同一套判定逻辑（改写器 `import style_check`），确保检查门禁与批量改写的口径一致。

## 检查器：style_check.py

只读机械校验，返回非零表示有违规。

```bash
python tools/style_check.py [源码根目录，默认 source/agile_vision]
```

输出逐条 `相对路径:行号: [规则ID] 说明`，末尾按规则统计。退出码：0（无违规）/ 1（有违规）/ 2（目录不存在）。

### 规则 ID

| 规则 | 规范条款 | 检查内容 |
| --- | --- | --- |
| `TAB` | §5/§8.1 | 真实 tab 字符 |
| `LONG` | §8.6 | 行宽 > 160（全角按 2 列） |
| `PRAGMA_ONCE` | §3.1 | 使用 `#pragma once` |
| `HEADER_USING_NS` | §5 | 头文件顶层 `using namespace` |
| `NS_INDENT` | §5 | 命名空间体内未缩进 4 空格 |
| `SPACE_KW` | §8.1 | `if (` 等关键字后加空格 |
| `NO_BRACE` / `BRACE_NEXT_LINE` | §8.2 | 控制流缺大括号 / 大括号换行 |
| `MULTI_STMT` | §8.2 | 一行多语句 |
| `COMMA_FIRST` | §8.4 | 初始化列表逗号写在行首 |
| `OP_EOL` | §8.7 | 二元操作符留在行尾（表达式应改写为具名中间量，不靠断行） |
| `TERNARY_BREAK` | §8.7 | 三元 `?`/`:` 断行（排除构造初始化列表的 `: member_(`） |
| `LOG_CHINESE` | §1/§12 | 日志消息含中文（必须为英文） |
| `PLATFORM_MACRO` | §1/§10.2 | 业务代码散落 `_WIN32` 等原生平台宏（平台头豁免） |
| `TYPEDEF` | §6.2 | 使用 `typedef`（应用 `using`） |
| `ENUM_MEMBER` | §7 | `enum class` 成员缺少 `k` 前缀 |
| `CONSTEXPR_NAME` | §6.1 | 编译期常量未以 `k` 开头 |
| `ELSE_SEPARATE` | §8.2 | `else` 独占一行（应与 `}` 同行） |
| `UI_CORE_COUPLING` | MVVM 约定 | `agv_uikit/`、任意 `.qml`、`agv_toolbox/interfaces/`、`agv_toolbox/tools/*/gui/`（UI 层）引用 `agile_vision/core` / `agv::core`（见 `docs/02-architecture/ui-mvvm-convention.md`） |

### 关键机制

- `wide_len()`：按全角字符 2 列计算行宽。
- `strip_literals()`：把注释与字符串/字符字面量替换为等长空格，避免括号误判。
- `namespace_blocks()` / `needs_namespace_indent()`：用括号栈识别 namespace 块并判断缩进。

## 改写器：style_fix.py

批量修复 §5 命名空间整块缩进。

```bash
python tools/style_fix.py [源码根目录，默认 source/agile_vision]
```

机制：对需修复的 namespace 块，从最内层向外（`open_idx` 降序）给块内非空行加 4 空格，保证嵌套累加正确；仅增删空白。

## 改写器：style_fix_braces.py

批量修复 §8.2 控制流大括号缺失。

```bash
python tools/style_fix_braces.py [源码根目录，默认 source/agile_vision]
```

机制：找到 `if/for/while(...)` 后紧跟单条 `;` 结尾语句且无 `{`/非 `else` 的情况，**从后往前**处理避免行号错位，插入 `{`、`}` 并给 body 增加一级缩进；仅增删大括号与缩进，不改语义。

## 使用建议

1. 提交前先跑 `style_check.py`，确认零违规。
2. 批量整改时用改写器，整改后**再跑一次检查器**复核。
3. 改写器只处理机械项，语义类条目（命名、所有权、日志内容、序列化约定）需人工审查。
4. 检查器与改写器共用判定逻辑，若发现门禁通过但形态异常，应优先排查判定函数是否失配。

## 编译警告门禁

- 项目自身源码在 MSVC 下统一 `/W4` 且警告即错误（`/WX`），见根 `CMakeLists.txt` 的 `add_compile_options`；这些选项只在项目目录作用域生效，不随导出的 `agv_build_config` 传给外部消费者。
- 第三方头（Qt/vcpkg）按外部头处理（`/external:anglebrackets /external:W0`）；Qt 6.8 头在 `/W4` 下的 C4702 只在 `agv_studio` 目标内抑制（`/wd4702`），不扩散到框架模块。
- 提交前须保证 Release 与 Debug 构建零警告（`/WX` 会在出现新警告时直接失败）。

## 整改历史

项目曾对 `source/` 下 98 个 `.h/.hpp/.cpp` 执行全量整改：66 文件 68 个 namespace 块统一缩进、10 文件 41 处控制流补大括号、13 文件 67 处日志调用改为 `LOG_*`、头文件 `using namespace` 清理、`#pragma once` 改 guard 等。整改后检查器零违规，且 configure/build/install 全通过。整改前源码备份在 `C:/Users/cheng/WorkBuddy/spaces/2026_11_21_16-38-59/style_backup_20261121`。

注：以上为当时整改结果；日志门面现已统一为 `basic/log_service.h` 的 `AGV_LOG_*`（见 §12 与 `03-modules/basic.md`）。

2026-11-24 追加：按 CODING_STANDARD.md 全量复核，检查器新增 §6.1/§6.2/§7/§8.7/§10.2/§12 共 8 条机械规则（见上表），覆盖此前仅靠人工审查的条项。同步修正 `string_branch_tool.cpp` 中 `&&` 行尾断行（提具名中间量改写）、`test_solution.cpp` 中 `Solution` 裸 `new` 改为栈对象（消除泄漏）。`DefaultCreator<T*>` 工厂中的 `new` 配合 `shared_ptr` 自定义删除器（§9 允许），`DirectedGraph` 的 `ArcNode` 属双向链表内部节点管理，二者均保留。自检零违规，Debug/Release 构建通过。
