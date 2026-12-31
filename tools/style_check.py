#!/usr/bin/env python3
"""AgileVision C++ 编码规范机械校验器（CODING_STANDARD.md §3/§5/§8）。

本文件是检查器与批量改写器（style_fix.py）共用的唯一判定逻辑来源，
两者必须使用同一套函数，避免「门禁 0 违规、改写器却把形态改回去」的静默失配。
仅做只读检查，返回非零表示存在违规。

用法:
    python tools/style_check.py [源码根目录，默认 source/agile_vision]
"""
import os
import re
import sys

# Windows 控制台默认代码页（如 GitHub Actions 的 cp1252）可能无法编码中文，
# 打印汇总时会抛 UnicodeEncodeError；统一按 UTF-8 输出，无法编码的字符替换掉。
for _stream in (sys.stdout, sys.stderr):
    try:
        _stream.reconfigure(encoding='utf-8', errors='replace')
    except (AttributeError, ValueError):
        pass

EXT = ('.h', '.hpp', '.cpp')
QML_EXT = '.qml'
MAX_COL = 160
PLATFORM_HEADERS = {'cross_platform.h', 'win_header.h', 'export_macro.h'}


# ---------------------------------------------------------------------------
# 通用工具
# ---------------------------------------------------------------------------
def wide_len(line: str) -> int:
    """§8.6 行宽：中文/全角字符按 2 列计。"""
    width = 0
    for ch in line.rstrip('\n\r'):
        cp = ord(ch)
        wide = (
            0x1100 <= cp <= 0x115F or
            0x2E80 <= cp <= 0xA4CF or
            0xAC00 <= cp <= 0xD7A3 or
            0xF900 <= cp <= 0xFAFF or
            0xFE30 <= cp <= 0xFE6F or
            0xFF00 <= cp <= 0xFF60 or
            0xFFE0 <= cp <= 0xFFE6
        )
        width += 2 if wide else 1
    return width


def indent_of(line: str) -> int:
    """行首空白字符数。"""
    return len(line) - len(line.lstrip(' \t'))


def strip_literals(line: str, state):
    """把注释与字符串/字符字面量内容替换为等长空格，避免括号匹配误判。

    state: dict 携带跨行的 block_comment / string / raw_string 状态。
    """
    out = list(line)
    n = len(line)
    i = 0
    while i < n:
        if state['block']:
            if line[i:i + 2] == '*/':
                out[i] = out[i + 1] = ' '
                state['block'] = False
                i += 2
            else:
                out[i] = ' '
                i += 1
            continue
        if state['str']:
            if line[i] == '\\':
                out[i] = ' '
                if i + 1 < n:
                    out[i + 1] = ' '
                i += 2
            elif line[i] == '"':
                out[i] = ' '
                state['str'] = False
                i += 1
            else:
                out[i] = ' '
                i += 1
            continue
        # normal
        if line[i:i + 2] == '//':
            for j in range(i, n):
                out[j] = ' '
            break
        if line[i:i + 2] == '/*':
            out[i] = out[i + 1] = ' '
            state['block'] = True
            i += 2
            continue
        if line[i] == '"':
            out[i] = ' '
            state['str'] = True
            i += 1
            continue
        if line[i] == "'":
            # 字符字面量：处理简单转义
            out[i] = ' '
            i += 1
            while i < n:
                out[i] = ' '
                if line[i] == '\\':
                    if i + 1 < n:
                        out[i + 1] = ' '
                    i += 2
                elif line[i] == "'":
                    i += 1
                    break
                else:
                    i += 1
            continue
        i += 1
    return ''.join(out)


def chinese_string_literals(lines):
    """返回 {行号(1-based): [含中文的字符串字面量]}，忽略注释内容。

    §1 禁止代码中出现中文字符串（注释解释性文字允许中文，见 §16）。
    逐字符扫描并维护块注释 / 字符串 / 字符字面量状态，只对双引号字符串取值。
    与 strip_literals 共用同一套状态机口径，避免检查与改写判定不一致。
    """
    found = {}
    state = {'block': False, 'str': False}
    for n, raw in enumerate(lines, 1):
        line = raw.rstrip('\n\r')
        i = 0
        size = len(line)
        while i < size:
            if state['block']:
                if line[i:i + 2] == '*/':
                    state['block'] = False
                    i += 2
                else:
                    i += 1
                continue
            if state['str']:
                if line[i] == '\\':
                    i += 2
                elif line[i] == '"':
                    state['str'] = False
                    i += 1
                else:
                    i += 1
                continue
            if line[i:i + 2] == '//':
                break
            if line[i:i + 2] == '/*':
                state['block'] = True
                i += 2
                continue
            if line[i] == '"':
                start = i + 1
                j = start
                buf = []
                while j < size:
                    if line[j] == '\\':
                        buf.append(line[j:j + 2])
                        j += 2
                    elif line[j] == '"':
                        break
                    else:
                        buf.append(line[j])
                        j += 1
                literal = ''.join(buf)
                if re.search(r'[\u4e00-\u9fff]', literal):
                    found.setdefault(n, []).append(literal)
                # j 停在闭合引号处（j < size）表示本行已闭合；j == size 表示跨行继续
                state['str'] = j >= size
                i = j + 1
                continue
            if line[i] == "'":
                i += 1
                while i < size:
                    if line[i] == '\\':
                        i += 2
                    elif line[i] == "'":
                        i += 1
                        break
                    else:
                        i += 1
                continue
            i += 1
    return found


def namespace_blocks(lines):
    """返回所有 namespace 块 [(open_idx, close_idx)]（0-based 行号）。

    通过括号栈识别，能正确区分 namespace 的 '}' 与 class/函数/初始化列表的 '}'。
    """
    state = {'block': False, 'str': False}
    stack = []  # (is_ns, open_idx)
    blocks = []
    for i, line in enumerate(lines):
        clean = strip_literals(line, state)
        for pos, ch in enumerate(clean):
            if ch == '{':
                before = clean[:pos]
                is_ns = bool(re.search(r'\bnamespace\s*(?:[A-Za-z_]\w*(?:::\w+)*\s*)?$', before))
                stack.append((is_ns, i, pos))
            elif ch == '}':
                if stack:
                    is_ns, open_idx, _ = stack.pop()
                    if is_ns:
                        blocks.append((open_idx, i))
    return blocks


def needs_namespace_indent(lines, block):
    """判定一个 namespace 块是否未按 §5 缩进。

    规范：体内每一行相对 namespace 声明行缩进 4 空格，内部层级再累加。
    判定口径：体内第一个非空行的缩进若与 namespace 声明行相同（顶格平齐），
    说明整个块尚未缩进，需要块内所有行统一 +4。
    """
    open_idx, close_idx = block
    ns_indent = indent_of(lines[open_idx])
    for i in range(open_idx + 1, close_idx):
        if lines[i].strip():
            return indent_of(lines[i]) == ns_indent
    return False


def namespace_violation_lines(lines):
    """返回未按 §5 缩进的 namespace 块的体内行号集合（0-based）。"""
    violating = set()
    for block in namespace_blocks(lines):
        if needs_namespace_indent(lines, block):
            o, c = block
            for i in range(o + 1, c):
                if lines[i].strip():
                    violating.add(i)
    return violating


# ---------------------------------------------------------------------------
# §8.2 控制流语句块判定（检查器与批量改写器共用）
# ---------------------------------------------------------------------------
def clean_code_lines(lines):
    """逐行剥离注释与字面量内容，返回等长的可匹配代码文本。"""
    state = {'block': False, 'str': False}
    return [strip_literals(raw, state) for raw in lines]


def control_headers(lines):
    """定位所有控制流语句头结束的位置。

    返回 {行索引: (关键词, 右括号位置)}，覆盖跨行条件；'else' 的右括号位置取关键词末尾。
    判定逻辑供 style_fix_braces.py 复用。
    """
    clean = clean_code_lines(lines)
    headers = {}
    pending = None
    for idx, code in enumerate(clean):
        if pending is None:
            # 允许行首为 '}'（§8.2 正例形态 `}else if(...) {`）：此前用纯行首匹配，
            # 导致 `}else` 同行的控制头完全漏检。
            m = re.match(r'\s*\}?\s*else\s+if\b', code)
            if m:
                kind = 'else if'
                start = m.end()
            else:
                m = re.match(r'\s*\}?\s*(if|for|while|switch)\b', code)
                if m:
                    kind = m.group(1)
                    start = m.end()
                else:
                    m = re.match(r'\s*\}?\s*else\b', code)
                    if m:
                        headers[idx] = ('else', m.end() - 1)
                    continue
            pos = code.find('(', start)
            if pos < 0:
                continue
            depth = 0
            closed = None
            for p in range(pos, len(code)):
                if code[p] == '(':
                    depth += 1
                elif code[p] == ')':
                    depth -= 1
                    if depth == 0:
                        closed = p
                        break
            if closed is None:
                pending = (kind, depth, idx)
            else:
                headers[idx] = (kind, closed)
        else:
            kind, depth, _ = pending
            for p, ch in enumerate(code):
                if ch == '(':
                    depth += 1
                elif ch == ')':
                    depth -= 1
                    if depth == 0:
                        headers[idx] = (kind, p)
                        pending = None
                        break
    return headers, clean


def next_content_line(lines, idx):
    """返回 idx 之后第一条非空行的索引，没有则返回 None。"""
    for j in range(idx + 1, len(lines)):
        if lines[j].strip():
            return j
    return None


def statement_count(code):
    """统计一行内分号分隔的语句数（忽略括号内的 for 头与 lambda 捕获）。"""
    depth = 0
    count = 0
    for ch in code:
        if ch == '(':
            depth += 1
        elif ch == ')':
            depth = max(0, depth - 1)
        elif ch == ';' and depth == 0:
            count += 1
    return count


# ---------------------------------------------------------------------------
# §6.1 自由函数命名判定（供检查器与改写器共用）
# ---------------------------------------------------------------------------
_FUNC_DEF_RE = re.compile(
    r'^(?:(?:inline|static|constexpr|extern)\s+|template\s*<[^>]*>\s+)*'
    r'(?:const\s+)?[\w:<>,\s\*&]+?\s+([a-zA-Z_]\w*)\s*\([^;]*\)\s*'
    r'(?:const\s*)?(?:noexcept\s*)?(?:\{|\s*$)'
)
_CLASS_DEF_RE = re.compile(r'^\s*(?:template\s*<[^>]*>\s*)?(?:class|struct)\s+(?:AGV_\w+\s+)?(\w+)\b')
_FUNC_SKIP_NAMES = {
    'if', 'for', 'while', 'switch', 'return', 'catch', 'sizeof', 'decltype',
    'main', 'else', 'do', 'constexpr', 'noexcept', 'static_assert', 'using',
}


def free_function_names(lines):
    """返回 {行号(1-based): 函数名}，仅含命名空间/全局作用域的自由函数定义。

    通过追踪 class/struct 体深度排除成员函数（成员函数遵循 camelCase，不是本规则对象）。
    lambda / 构造函数初始化列表 / 控制关键字行一并排除。
    """
    result = {}
    depth = 0
    class_stack = []
    pending_class = None
    for i, raw in enumerate(lines):
        # 去掉行尾注释，避免注释文本干扰括号计数
        code = raw.split('//')[0].rstrip('\n\r')
        s = code.strip()
        if not s.startswith('#'):
            cm = _CLASS_DEF_RE.match(s)
            if cm and not s.endswith(';'):
                pending_class = cm.group(1)
            if not class_stack:
                fm = _FUNC_DEF_RE.match(s)
                if (fm and fm.group(1) not in _FUNC_SKIP_NAMES
                        and '[' not in s and not s.startswith(':')):
                    # 只排除「类名::方法名(...)」的类外成员定义：'::' 必须紧邻函数名之前。
                    # 旧判定 `':' not in 前缀` 会误伤返回类型含 std:: 的自由函数（如
                    # `std::string foo()`），导致这类 camelCase 自由函数全部漏检。
                    # s 以 ':' 开头的是构造函数初始化列表续行（如 `: iid_(iid)`），非函数定义。
                    name = fm.group(1)
                    prefix = s.split('(')[0]
                    before_name = prefix[:prefix.rfind(name)].rstrip()
                    if not before_name.endswith('::'):
                        result[i + 1] = name
        for ch in code:
            if ch == '{':
                depth += 1
                if pending_class:
                    class_stack.append(depth)
                    pending_class = None
            elif ch == '}':
                if class_stack and class_stack[-1] == depth:
                    class_stack.pop()
                depth -= 1
    return result


# ---------------------------------------------------------------------------
# §6.2 全局 / 静态变量命名判定（检查器与改写器共用）
# ---------------------------------------------------------------------------
_DECL_SKIP_PREFIX = (
    'using ', 'typedef ', 'namespace ', 'template ', 'class ', 'struct ',
    'concept ', 'enum ', 'return ', 'if', 'for ', 'while ', 'switch ', 'case ', 'default:',
    'break;', 'continue;', 'goto ', 'throw ', 'static_assert', 'friend ',
    'public:', 'protected:', 'private:',
)
_VAR_KEYWORDS = {
    'if', 'for', 'while', 'switch', 'return', 'case', 'default', 'else',
    'do', 'try', 'catch', 'sizeof', 'decltype', 'alignof', 'noexcept',
}


def _block_kind(before: str, prev_code: str = ''):
    """根据 '{' 之前的文本判断代码块类型；'{' 独占一行时回看上一非空行。"""
    context = before if before.strip() else prev_code
    if re.search(r'\bnamespace\b', context):
        if re.search(r'\bnamespace\s*$', context):
            return 'anon_namespace'
        return 'namespace'
    if re.search(r'\b(class|struct|union)\s+\w+', context):
        return 'class'
    return 'function'


def _is_const_object(head: str) -> bool:
    """判断变量本身是否 const，而非仅 pointee const（如 `const char* key`）。"""
    const_pos = [m.start() for m in re.finditer(r'\bconst\b', head)]
    if not const_pos:
        return False
    star_pos = head.rfind('*')
    return star_pos < 0 or const_pos[-1] > star_pos


def _declared_variable(s: str):
    """从声明行提取 (变量名, 是否 static, 是否 constexpr, 是否 const)，非声明则返回 None。

    同时覆盖跨行初始化（如 `const Meta kPins[] = {`），避免只认 `;` 结尾造成的漏检。
    """
    is_statement = s.endswith(';')
    if not is_statement and not re.search(r'(=\s*\{?|\{)\s*$', s):
        return None
    if s.startswith(_DECL_SKIP_PREFIX):
        return None
    head = s.rstrip(';').split('=', 1)[0].split('{', 1)[0].strip()
    head = re.sub(r'\[\s*\]\s*$', '', head).strip()
    if not head or '(' in head or ')' in head or head.startswith(':'):
        return None
    m = re.search(r'([A-Za-z_]\w*)\s*$', head)
    if not m:
        return None
    name = m.group(1)
    prefix = head[:m.start()].strip()
    if not prefix or prefix.endswith(('::', ',')) or name in _VAR_KEYWORDS:
        return None
    return (name, bool(re.search(r'\bstatic\b', head)),
            bool(re.search(r'\bconstexpr\b', head)), _is_const_object(head))


def variable_declarations(lines):
    """返回 {行号(1-based): (变量名, 期望前缀)}，只覆盖命名空间/类直接作用域。

    函数体内部的局部变量不检查；静态常量（const / constexpr）按 §6.1 用 k 前缀，
    其余全局变量用 g、静态变量用 st（§6.2），前缀后均要求 PascalCase 主体。
    """
    clean = clean_code_lines(lines)
    result = {}
    stack = []
    prev_code = ''
    for i, code in enumerate(clean):
        decl = _declared_variable(code.strip())
        kind = stack[-1] if stack else ''
        if decl and kind in ('namespace', 'anon_namespace', 'class'):
            name, has_static, has_constexpr, has_const = decl
            expected = None
            if has_constexpr or has_const:
                # §6.1：静态常量（含 const / constexpr）统一 k 前缀。
                expected = 'k'
            elif kind == 'anon_namespace':
                expected = 'st'
            elif kind == 'namespace':
                expected = 'st' if has_static else 'g'
            elif has_static:
                expected = 'st'
            if expected:
                result[i + 1] = (name, expected)
        # 声明判定后再扫描本行括号，避免初始化式的 '{' 干扰声明行作用域。
        for pos, ch in enumerate(code):
            if ch == '{':
                stack.append(_block_kind(code[:pos], prev_code))
            elif ch == '}':
                if stack:
                    stack.pop()
        if code.strip():
            prev_code = code.strip()
    return result


# ---------------------------------------------------------------------------
# UI 展示层依赖门禁：agv_uikit 与 QML 禁止引用领域层（见 docs/02-architecture/ui-mvvm-convention.md）
# ---------------------------------------------------------------------------
_CORE_COUPLING_RE = re.compile(r'\bagile_vision/core\b|\bagv::core\b')
_CORE_INCLUDE_RE = re.compile(r'#\s*include\s*[<"]agile_vision/core[/>"]')


def is_ui_only_layer_path(path: str) -> bool:
    """判断文件是否属于只允许依赖 Qt 的 UI 层。

    覆盖范围：
      - 所有 QML 文件；
      - agv_uikit 子树（共享控件与纯 UI 展示模型）；
      - agv_toolbox/interfaces 与 agv_toolbox/tools/*/gui（GUI 插件、面板与面板 ViewModel）；
      - agv_studio/qml。
    领域适配器允许放在 agv_toolbox/viewmodel/，不在此限制内。
    """
    if not path:
        return False
    normalized = '/' + path.replace('\\', '/').lower().lstrip('/')
    if normalized.endswith('.qml') or '/agv_uikit/' in normalized:
        return True
    if '/agv_toolbox/interfaces/' in normalized:
        return True
    if '/agv_toolbox/tools/' in normalized and '/gui/' in normalized:
        return True
    return False


def ui_core_coupling_issues(lines, path):
    """返回 UI 展示层中出现的领域层引用 [(line_no, rule, detail)]。"""
    if not is_ui_only_layer_path(path):
        return []
    issues = []
    for n, raw in enumerate(lines, 1):
        line = raw.rstrip('\n\r')
        stripped = line.lstrip()
        if stripped.startswith(('//', '*', '/*')):
            continue
        code = line.split('//')[0]
        if _CORE_INCLUDE_RE.search(code) or _CORE_COUPLING_RE.search(code):
            issues.append((n, 'UI_CORE_COUPLING',
                           'UI 展示层禁止依赖 agile_vision/core 或 agv::core（见 docs/02-architecture/ui-mvvm-convention.md）'))
    return issues


# ---------------------------------------------------------------------------
# 检查规则（规则 ID 保持稳定，供改写器复用）
# ---------------------------------------------------------------------------
def check_lines(lines, path=''):
    """返回 [(line_no, rule, detail)]。line_no 为 1-based。供检查器与改写器共用。"""
    issues = ui_core_coupling_issues(lines, path)
    is_qml = path.endswith(QML_EXT)
    if is_qml:
        # QML 只跑通用规则 + §1 中文字符串；C++ 专属规则不适用
        for n, raw in enumerate(lines, 1):
            line = raw.rstrip('\n\r')
            if '\t' in line:
                issues.append((n, 'TAB', '出现真实 tab，应使用 4 空格'))
            if wide_len(line) > MAX_COL:
                issues.append((n, 'LONG', f'行宽 {wide_len(line)} > {MAX_COL}'))
        for n, lits in chinese_string_literals(lines).items():
            line = lines[n - 1]
            for lit in lits:
                if f'qsTr("{lit}")' not in line and f'QT_TRANSLATE_NOOP' not in line:
                    issues.append((n, 'STRING_CHINESE', f'UI 字符串须用英文源文 + qsTr()（§1）: {lit}'))
        return issues

    ns_violations = namespace_violation_lines(lines)
    cn_literals_map = chinese_string_literals(lines)
    headers, clean_lines = control_headers(lines)
    free_funcs = free_function_names(lines)
    variables = variable_declarations(lines)
    is_header = path.endswith(('.h', '.hpp'))

    in_block_comment = False
    for n, raw in enumerate(lines, 1):
        line = raw.rstrip('\n\r')
        idx = n - 1
        stripped = line.strip()

        # §5/§8.1 禁止真实 tab
        if '\t' in line:
            issues.append((n, 'TAB', '出现真实 tab，应使用 4 空格'))

        # §8.6 行宽
        if wide_len(line) > MAX_COL:
            issues.append((n, 'LONG', f'行宽 {wide_len(line)} > {MAX_COL}'))

        # §3.1 禁止 #pragma once
        if stripped == '#pragma once':
            issues.append((n, 'PRAGMA_ONCE', '§3.1 应使用 #ifndef include guard'))

        # §5 头文件禁止 using namespace
        if is_header and re.match(r'\s*using\s+namespace\b', line):
            issues.append((n, 'HEADER_USING_NS', '§5 头文件禁止 using namespace'))

        # §5 命名空间体内缩进：整块相对 namespace 声明行 +4
        if idx in ns_violations:
            issues.append((n, 'NS_INDENT', '命名空间体内未统一缩进 4 空格'))

        # 块注释状态跟踪（授权模板等，避免误报代码规则）
        if in_block_comment:
            if '*/' in stripped:
                in_block_comment = False
            continue
        if stripped.startswith('/*') and '*/' not in stripped:
            in_block_comment = True
            continue
        if stripped.startswith('/*') or stripped.startswith('*') or stripped.startswith('//'):
            continue

        # §8.1 关键字后加空格：if ( / for ( / while ( / switch (
        for kw in ('if', 'for', 'while', 'switch'):
            if re.search(r'\b' + kw + r'\s+\(', line):
                issues.append((n, 'SPACE_KW', f'{kw} 后不应有空格（§8.1）'))
                break

        # §8.1 大括号与后接关键字之间不应有空格：'} else{' / '} else if('
        if re.search(r'\}\s+else\b', line):
            issues.append((n, 'SPACE_BRACE_ELSE', '} 与 else 之间不应有空格（§8.1）'))

        # §8.5 参数续行应对齐「语句缩进 +4」，不得对齐左括号：
        # 本行以逗号结尾且行内有未配对的 '('，下一非空行缩进明显大于本行缩进+4
        # 且贴近左括号列时，判为对齐左括号的违规续行。
        if (not stripped.startswith('#') and stripped.endswith(',') and
                '(' in line and line.count('(') > line.count(')')):
            indent = len(line) - len(line.lstrip())
            paren_col = line.find('(')
            for j in range(idx + 1, min(idx + 3, len(lines))):
                nxt_line = lines[j]
                if not nxt_line.strip():
                    continue
                nxt_indent = len(nxt_line) - len(nxt_line.lstrip())
                if nxt_indent > indent + 4 and abs(nxt_indent - (paren_col + 1)) <= 2:
                    issues.append((n, 'ALIGN_CONTINUATION',
                                   '参数续行应缩进语句缩进+4，不得对齐左括号（§8.5）'))
                break

        # §8.2 控制流语句块四条子规则（判定逻辑见 control_headers）
        if idx in headers:
            kind, close_pos = headers[idx]
            rest = clean_lines[idx][close_pos + 1:].strip()
            if not rest:
                nxt = next_content_line(clean_lines, idx)
                if nxt is not None and clean_lines[nxt].strip() == '{':
                    issues.append((n, 'BRACE_SAME_LINE', f'{kind} 的左大括号应写在关键词同一行（§8.2）'))
                elif nxt is None or not clean_lines[nxt].strip().startswith('{'):
                    issues.append((n, 'BRACE_NEXT_LINE', f'{kind} 语句体应加大括号（§8.2）'))
            elif not rest.startswith('{'):
                issues.append((n, 'INLINE_NO_BRACE', f'{kind} 语句体未用 {{}} 包裹（§8.2）'))

        # §8.2 } 与 else / else if 必须同一行
        if re.match(r'^\s*else\s+if\b', line):
            prev = None
            for j in range(idx - 1, -1, -1):
                if clean_lines[j].strip():
                    prev = clean_lines[j].strip()
                    break
            if prev == '}':
                issues.append((n, 'ELSE_IF_SEPARATE', '} 与 else if 应写在同一行（§8.2）'))
        # else 独占一行由下方 ELSE_SEPARATE 规则处理

        # §8.2 一行多条语句：忽略括号内的 for 头与分号拼接的 lambda 捕获
        if not stripped.startswith('#') and statement_count(clean_lines[idx]) > 1:
            issues.append((n, 'MULTI_STMT', '一行多条语句（§8.2）'))

        # §8.4 初始化列表逗号行首
        if re.match(r'^\s*,\s*\S', line):
            issues.append((n, 'COMMA_FIRST', '初始化列表逗号应置于上一项行尾（§8.4）'))

        # §8.7 二元操作符断行：行尾留操作符（排除预处理续行）
        if (not stripped.startswith('#') and
                re.search(r'(\&\&|\|\||==|!=|<=|>=|<<|>>|\+=|-=|\*=|/=|[\+\*/%])\s*$', line)):
            issues.append((n, 'OP_EOL', '二元操作符不得留在行尾（§8.7）'))

        # §8.7 三元断行：'?' 独占行尾，或 '?/:' 独占续行
        # 排除构造初始化列表 ': member_(' 形态（§8.4 逗号后置场景）
        if re.search(r'\?\s*$', line):
            issues.append((n, 'TERNARY_BREAK', '三元 ? 不得断行（§8.7）'))
        if re.match(r'^\s*\?', line):
            issues.append((n, 'TERNARY_BREAK', '三元 ? 不得独占续行（§8.7）'))
        if (re.match(r'^\s*:\s', line) and
                not re.match(r'^\s*:\s*\w+\s*[(\{]', line) and
                idx > 0 and re.search(r'\?\s*$', lines[idx - 1])):
            issues.append((n, 'TERNARY_BREAK', '三元 : 不得独占续行（§8.7）'))

        # §1/§12 日志消息中文
        ml = re.search(r'AGV_LOG_\w+\s*\(\s*"([^"]*)"', line)
        if ml and re.search(r'[\u4e00-\u9fff]', ml.group(1)):
            issues.append((n, 'LOG_CHINESE', '日志消息必须使用英文（§12）'))

        # §1 代码中禁止中文字符串（注释已由状态机排除）
        for lit in cn_literals_map.get(n, []):
            # 数据字段名（持久化键/默认值）同样禁止中文，无豁免
            issues.append((n, 'STRING_CHINESE',
                           f'禁止代码中出现中文字符串，应改英文源文 + tr()（§1）: {lit}'))

        # §1/§10.2 业务代码散落原生平台宏（平台头豁免）
        if os.path.basename(path) not in PLATFORM_HEADERS and re.search(
                r'\b(_WIN32|_WIN64|_MSC_VER|__GNUC__|__linux__|__APPLE__)\b', line):
            issues.append((n, 'PLATFORM_MACRO', '平台宏应复用平台头（§10.2）'))

        # §6.2 typedef
        if re.search(r'\btypedef\b', line):
            issues.append((n, 'TYPEDEF', '类型别名应使用 using（§6.2）'))

        # §7 enum class 成员 k 前缀
        me = re.search(r'enum\s+class\s+\w+\s*\{([^}]*)\}', line)
        if me:
            bad_members = [m.strip().split('=')[0].strip() for m in me.group(1).split(',')
                           if m.strip() and not m.strip().startswith('k')]
            if bad_members:
                issues.append((n, 'ENUM_MEMBER', 'enum class 成员应加 k 前缀（§7）'))

        # §6.1 常量 k 前缀
        mc = re.search(r'\bconstexpr\s+(?:auto|int|size_t|std::size_t|unsigned|long|float|double)\s+(\w+)', line)
        if mc and not mc.group(1).startswith('k') and n not in variables:
            issues.append((n, 'CONSTEXPR_NAME', '编译期常量应以 k 开头（§6.1）'))

        # §6.1/§6.2 静态常量 k、全局变量 g、静态变量 st 前缀，主体 PascalCase
        if n in variables:
            var_name, expected = variables[n]
            clause = '§6.1' if expected == 'k' else '§6.2'
            if not var_name.startswith(expected):
                issues.append((n, 'GLOBAL_STATIC_VAR_PREFIX',
                               f'{var_name} 应使用 {expected} 前缀（{clause}）'))
            elif not var_name[len(expected):len(expected) + 1].isupper():
                issues.append((n, 'GLOBAL_STATIC_VAR_CASE',
                               f'{var_name} 的 {expected} 后主体应 PascalCase（{clause} 示例）'))

        # §6.1 普通函数 PascalCase（成员函数为 camelCase，由 free_function_names 排除）
        if n in free_funcs:
            fname = free_funcs[n]
            if not fname[0].isupper():
                issues.append((n, 'FREE_FUNC_NAME',
                               f'普通函数 {fname} 应使用 PascalCase（§6.1）'))

        # §8.1 else 独占一行
        if re.match(r'^\s*else\s*$', line):
            issues.append((n, 'ELSE_SEPARATE', '} 与 else 应写在同一行（§8.2）'))
    return issues


def check_file(path: str):
    """从文件读取内容后委托 check_lines，保证检查与改写使用同一判定。"""
    with open(path, 'r', encoding='utf-8', errors='surrogateescape') as fh:
        lines = fh.readlines()
    return check_lines(lines, path)


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else 'source/agile_vision'
    if not os.path.isdir(root):
        print(f'目录不存在: {root}')
        return 2
    total = 0
    by_rule = {}
    for dp, _, fs in os.walk(root):
        for f in sorted(fs):
            if not (f.endswith(EXT) or f.endswith(QML_EXT)):
                continue
            p = os.path.join(dp, f)
            issues = check_file(p)
            if issues:
                rel = os.path.relpath(p, root).replace('\\', '/')
                for n, rule, detail in issues:
                    print(f'{rel}:{n}: [{rule}] {detail}')
                    by_rule[rule] = by_rule.get(rule, 0) + 1
                total += len(issues)
    print(f'\n总计 {total} 处违规')
    for rule in sorted(by_rule):
        print(f'  {rule}: {by_rule[rule]}')
    return 1 if total else 0


if __name__ == '__main__':
    sys.exit(main())
