#!/usr/bin/env bash
# verify_full_fetch_isolation.sh —— full 线取指 fork 的**隔离护栏**
#
# 判据来源 = change `rv32i-full-fetch-bus-2026-11` 的 `design.md` §8（AC-2 / AC-3）
#   + ADR-079 D1（fork · 共享件一字不改）+ ADR-078 D14。
#
# 判什么（**机械**）：
#   R1 `portset-eq`：mini 层次化产物里 `module IfStage` 的端口表 MUST 等于
#      **内嵌手推期望序列**（有序 `(direction, width)`）—— MUST NOT 解析同一产物当基线，
#      MUST NOT 同批新写快照文件（design.md §8 判据 1 的明文禁止）。
#   R2 **白名单**：`rv32i_full_pipeline.h` 相对共享 `rv32i_pipeline.h` 的差异
#      MUST 只落在「文件头注释 / 类名与构造名 / **标记**附近」。
#      标记有两个类别（**同机制 · 不同语义**）：
#        · `[full-fetch]` —— **取指** fork 的差异（ADR-079 D1 · `FullIfStage`）
#        · `[full-stall]` —— **停顿 / 反压** 的**线上专属**差异（ADR-078 D14 的
#          「fork ⇒ 修复不自动惠及另一条线」· 2026-12-02 加：C-B4 C4 批的
#          「MEM 反压释放沿重执行」修复**只落 full 线**，共享件 MUST 零 diff
#          ⇒ mini 线行为逐字不变 ⇒ ⇒ 差异**有意**且 MUST 被标记）
#      非白名单差异 ⇒ 红（fork 漂移 = 缺陷）。
#   R3 **共享件零 diff**：`stages/if_stage.h` 与 `rv32i_pipeline.h` 的**内容**
#      MUST 等于基线 blob（AC-1）⇒ ⇒ **按内容哈希判，不按 commit 引用判**
#      （理由见下面 `SHARED_*_BLOB` 的注释：浅克隆下 commit 取不到）。
#
# 判别力自证（`--self-test`）：三份投毒 ⇒ **各自必红**；基线 MUST 绿。
#   ① 产物里改一个端口位宽 ⇒ R1 红
#   ② 在 full 顶层里加一行**无标记**的逻辑 ⇒ R2 红（两个标记类别都不算）
#   ③ 共享件副本多一行 ⇒ R3 红
#
# ⚠️ **发射入口**：默认 `build/examples/riscv-mini/tb_rv32i_soc --emit-rtl --hierarchical`；
#    可用 `RV32I_HIER_EMITTER` 覆盖。**缺二进制 ⇒ fail-closed**（打印构建命令），MUST NOT skip。
#
# 用法：
#   scripts/verify_full_fetch_isolation.sh [--self-test]
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SHARED_IF="$ROOT/include/cpu/pipeline/stages/if_stage.h"
SHARED_PIPE="$ROOT/include/cpu/pipeline/rv32i_pipeline.h"
FULL_PIPE="$ROOT/include/cpu/pipeline/rv32i_full_pipeline.h"

# ── R3 的基线 = **内容 blob SHA**（不是 commit 引用）──────────────────────────
# ⚠️ 为什么不用 `git show <commit>:<path> | diff`：CI 的 `actions/checkout`
#    默认 `fetch-depth: 1`（浅克隆）⇒ ⇒ 基线 commit `d77c560`（**112 个提交之前**）
#    **取不到** ⇒ ⇒ `git show … 2>/dev/null` 左岸变成**空** ⇒ ⇒ `diff` 判「有差异」
#    ⇒ ⇒ 该护栏在 CI **恒红**、在本地（完整历史）**恒绿**
#    （2026-12-03 实测：CI run `47122014773` 的两个 matrix leg 都红在这一条，
#      而 `git log d77c560..HEAD -- <两文件>` 为**空** ⇒ 内容其实一字未改）。
# ⇒ ⇒ 基线改成**内容哈希**：`git hash-object --stdin < file` 不需要任何历史
#    ⇒ ⇒ 浅克隆下同样可判；且「内容相等」本来就是 R3 的语义（commit 只是载体）。
# 期望值来源 = 基线 commit `d77c560`（change `rv32i-full-fetch-bus-2026-11` 的起点父）
#   里的同名 blob ⇒ ⇒ 重算： `git rev-parse d77c560:include/cpu/pipeline/stages/if_stage.h`
# ⚠️ 共享件被**合法修改**时（共享改进 ⇒ 两条线同时受益）⇒ MUST 显式**抬基线**：
#    重跑 `git hash-object --stdin < path` 替换下面的值 + 记一行 dated 注释。
#    与 perf 基线 / `port-naming-exempt.tsv` 同族的「基线 + 显式重生成」纪律。
SHARED_IF_BLOB="843e10aebc039c0e8820a50b13457f4a768d20fc"     # stages/if_stage.h
SHARED_PIPE_BLOB="3c018d0f3fce90db4cf236608a9cb505edacb1d0"  # rv32i_pipeline.h
EMITTER="${RV32I_HIER_EMITTER:-$ROOT/build/examples/riscv-mini/tb_rv32i_soc}"

green() { printf '\033[0;32m%s\033[0m\n' "$*"; }
red()   { printf '\033[1;31m%s\033[0m\n' "$*"; }

# ── R1：IfStage 端口表 == 内嵌手推期望序列 ───────────────────────────────────
# 期望（手推自 `design.md` §8 的「端口集合相等」判据 + 共享 IfStage 的 `__io`）：
#   2 基础设施（clock/reset）+ 9 输入 + 4 输出 = 15
r1_portset() {
    local topv="$1"
    python3 - "$topv" <<'PY'
import re, sys

want = ([("input", 1), ("input", 1)]                       # default_clock / default_reset
        + [("input", 1), ("input", 1), ("input", 1), ("input", 32),
           ("input", 1), ("input", 32),
           ("input", 1), ("input", 32), ("input", 1)]      # 9 个用户输入（`__io` 注册序）
        + [("output", 32), ("output", 32), ("output", 1), ("output", 32)])

src = open(sys.argv[1], encoding="utf-8").read()
m = re.search(r"^module IfStage\s*\((.*?)^\);", src, re.S | re.M)
if not m:
    print("❌ R1：产物里找不到 `module IfStage`（层次化成层声明丢失？）")
    sys.exit(1)

got = []
for line in m.group(1).splitlines():
    line = line.strip().rstrip(",")
    mm = re.match(r"(input|output)\s*(?:\[(\d+):(\d+)\])?\s+(\w+)$", line)
    if not mm:
        continue
    d = mm.group(1)
    w = (int(mm.group(2)) - int(mm.group(3)) + 1) if mm.group(2) else 1
    got.append((d, w))

if got != want:
    print(f"❌ R1：`module IfStage` 端口表 ≠ 手推期望（共 {len(got)} vs {len(want)}）")
    for i in range(max(len(got), len(want))):
        g = got[i] if i < len(got) else None
        w = want[i] if i < len(want) else None
        if g != w:
            print(f"     [{i}] got={g} want={w}")
    sys.exit(1)
print(f"  ✅ R1 端口表相等（{len(got)} 个端口，有序 (direction,width)）")
PY
}

# ── R2：full 顶层相对共享顶层的差异只允许白名单 ─────────────────────────────
r2_whitelist() {
    local full="$1" shared="$2"
    python3 - "$full" "$shared" <<'PY'
import difflib, sys

full = open(sys.argv[1], encoding="utf-8").read().splitlines()
shared = open(sys.argv[2], encoding="utf-8").read().splitlines()

sm = difflib.SequenceMatcher(None, shared, full, autojunk=False)
bad = []
for tag, i1, i2, j1, j2 in sm.get_opcodes():
    if tag == "equal":
        continue
    # 白名单 ①：共享件的**文件头注释区**（前 60 行）
    if i1 < 60 and i2 <= 60 and j1 < 60:
        continue
    changed = full[j1:j2] + shared[i1:i2]
    # 白名单 ②：类名 / 构造名 / include 的机械替换
    if all(("Rv32iFullPipeline" in ln) or ("Rv32iPipeline" in ln)
           or ("rv32i_full_pipeline" in ln) or ("full_if_stage.h" in ln)
           or ("rv32i_pipeline.h" in ln) or ln.strip() == "" for ln in changed):
        continue
    # 白名单 ③：`[full-fetch]` 标记（差异块**自身或其紧邻 3 行**带标记）
    lo = max(0, j1 - 3)
    hi = min(len(full), j2 + 3)
    window = full[lo:hi] + shared[max(0, i1 - 3):min(len(shared), i2 + 3)]
    if any(("[full-fetch]" in ln) or ("[full-stall]" in ln) for ln in window):
        continue
    bad.append((tag, i1, i2, j1, j2, changed[:3]))

if bad:
    print(f"❌ R2：full 顶层有 {len(bad)} 处**白名单外**差异（fork 漂移 = 缺陷）")
    for tag, i1, i2, j1, j2, sample in bad[:5]:
        print(f"     {tag} shared[{i1}:{i2}] full[{j1}:{j2}]")
        for ln in sample:
            print(f"        {ln[:100]}")
    sys.exit(1)
print("  ✅ R2 差异全部落在白名单（文件头 / 类名 / `[full-fetch]` 标记）")
PY
}

# ── R3：共享件内容 == 基线 blob（**不依赖 git 历史** ⇒ 浅克隆可判）──────────
# 单文件比对：`git hash-object --stdin` 对**任意路径**的文件都能算内容哈希
# （不需要文件在仓内 ⇒ ⇒ self-test 的注入副本走**同一条**判据）。
_r3_one() {
    local f="$1" want="$2" label="$3" got
    got="$(git -C "$ROOT" hash-object --stdin < "$f" 2>/dev/null)"
    if [ "$got" != "$want" ]; then
        red "❌ R3：共享件内容 != 基线（AC-1 要求零 diff）：${label}"
        printf '       基线 blob = %s\n       实际 blob = %s\n' "$want" \
            "${got:-<取不到：文件不存在>}"
        printf '       ⇒ ⇒ 若是**有意的**共享改进 ⇒ 抬基线（git hash-object --stdin < %s）并记 dated 注释\n' "${label}"
        return 1
    fi
    return 0
}

r3_shared_untouched() {
    local bad=0
    _r3_one "$SHARED_IF" "$SHARED_IF_BLOB" "include/cpu/pipeline/stages/if_stage.h" || bad=1
    _r3_one "$SHARED_PIPE" "$SHARED_PIPE_BLOB" "include/cpu/pipeline/rv32i_pipeline.h" || bad=1
    [ "$bad" -eq 0 ] && printf '  ✅ R3 共享件 == 基线内容（`stages/if_stage.h` + `rv32i_pipeline.h`）\n'
    return $bad
}

emit_and_check() {
    local tmp out rc=0
    tmp="${1:-$(mktemp -d "${TMPDIR:-/tmp}/fullfetch.XXXXXX")}"
    if [ -n "${1:-}" ]; then
        out="$1"
    else
        out="$tmp/out"
    fi
    mkdir -p "$out"

    if [ ! -x "$EMITTER" ]; then
        red "❌ fail-closed：发射器不存在/不可执行：$EMITTER"
        printf '     构建命令： cmake --build build --target tb_rv32i_soc\n'
        return 2
    fi
    if ! "$EMITTER" --emit-rtl --hierarchical --out "$out" >/dev/null 2>&1; then
        red "❌ fail-closed：层次化发射失败（$EMITTER --emit-rtl --hierarchical）"
        return 2
    fi
    if [ ! -f "$out/top.v" ]; then
        red "❌ fail-closed：产物缺 top.v"
        return 2
    fi

    r1_portset "$out/top.v" || rc=1
    r2_whitelist "$FULL_PIPE" "$SHARED_PIPE" || rc=1
    r3_shared_untouched || rc=1

    [ -z "${1:-}" ] && rm -rf "$tmp"
    return $rc
}

self_test() {
    local tmp rc=0 out
    tmp="$(mktemp -d "${TMPDIR:-/tmp}/fullfetch-st.XXXXXX")" || { red "❌ mktemp 失败"; return 2; }
    out="$tmp/out"

    # 基线 MUST 绿
    emit_and_check "$out" || { red "❌ self-test 基线红（真实树本身已违规）"; rc=1; }

    # 投毒 ①：产物里改一个端口位宽 ⇒ R1 红
    cp "$out/top.v" "$tmp/p1.v"
    python3 - "$tmp/p1.v" <<'PY'
import re, sys
p = sys.argv[1]; s = open(p, encoding="utf-8").read()
m = re.search(r"^module IfStage\s*\(.*?^\);", s, re.S | re.M)
body = m.group(0)
body2 = body.replace("[31:0]", "[15:0]", 1)
s = s.replace(body, body2, 1)
open(p, "w", encoding="utf-8").write(s)
PY
    if r1_portset "$tmp/p1.v" >/dev/null 2>&1; then red "❌ self-test 投毒 ①（端口位宽）未转红"; rc=1; fi

    # 投毒 ②：full 顶层加一行**无标记**的逻辑 ⇒ R2 红
    cp "$FULL_PIPE" "$tmp/p2.h"
    python3 - "$tmp/p2.h" <<'PY'
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
# 放在**远离任何 `[full-fetch]` 标记**的位置（否则会被「窗口 ±3 行」白名单吞掉）
anchor = "    void create_ports() override {"
assert anchor in s
s = s.replace(anchor, anchor + "\n        int rogue_state = 42;   // drift without the whitelist marker", 1)
open(p, "w", encoding="utf-8").write(s)
PY
    if r2_whitelist "$tmp/p2.h" "$SHARED_PIPE" >/dev/null 2>&1; then red "❌ self-test 投毒 ②（白名单外逻辑）未转红"; rc=1; fi

    # 投毒 ③：共享件副本多一行 ⇒ R3 红
    cp "$SHARED_IF" "$tmp/p3.h"
    printf '\n// tampered\n' >> "$tmp/p3.h"
    if r3_shared_untouched_with "$tmp/p3.h" "$SHARED_PIPE"; then
        red "❌ self-test 投毒 ③（共享件改写）未转红"; rc=1
    fi

    rm -rf "$tmp"
    [ "$rc" -eq 0 ] && green "✅ self-test: R1/R2/R3 各自有判别力（三份投毒全部转红 · 基线绿）"
    return $rc
}

# R3 的可注入版本（self-test 用）：与真实判据**共用** `_r3_one`（同一套判定）
r3_shared_untouched_with() {
    local bad=0
    _r3_one "$1" "$SHARED_IF_BLOB" "self-test 注入副本(if_stage)" >/dev/null 2>&1 || bad=1
    _r3_one "$2" "$SHARED_PIPE_BLOB" "self-test 注入副本(rv32i_pipeline)" >/dev/null 2>&1 || bad=1
    return $bad
}

case "${1:-}" in
    "")          emit_and_check && { green "✅ verify_full_fetch_isolation: PASS（R1 portset-eq · R2 白名单 · R3 共享件 == 基线内容）"; exit 0; } || { red "❌ verify_full_fetch_isolation: FAIL"; exit 1; } ;;
    --self-test) self_test; exit $? ;;
    *)           red "未知参数：$1（允许：--self-test）"; exit 2 ;;
esac
