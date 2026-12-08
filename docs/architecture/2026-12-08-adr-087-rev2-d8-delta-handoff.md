# ADR-087 rev.3 · D8 交办件：第 4 + 5 条 MODIFIED delta 的**逐字文本**

- **性质**：**交办材料**（非决策文档）—— 决策在 `docs/adr/ADR-087-stream-bus-composition.md` §2.8（D8）
- **作者**：architect 角色（build agent）
- **日期**：2026-12-08（**rev.3** 同日扩充：用户裁决 ⑰ 提升为第 5 条 MODIFIED + ⑭ 提级）
- **对象**：`openspec/changes/stream-bus-composition-2026-12/specs/axi-interconnect-routing/spec.md`（**change A** · builder 写集）

> ⚠️ **为什么是交办件**：change A 的 delta 文件属 **builder 写集**（architect 的 `edit` 会被 role-gate 拒绝）
> ⇒ ⇒ 本文件给出**可直接粘贴**的逐字文本 + 校验命令，由 builder 落入 change A。

## 1. 交办内容（一句话）

change A 的 delta 由 **3 条 MODIFIED** 增至 **5 条**：
- **第 4 条** 针对主 spec Requirement `AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器`（`:136`）的
  **第 4 点读侧半句**（+ rev.3 追加：编号点 3 的「在途」粒度限定）；
- **第 5 条**（rev.3 新增）针对 `同一 slave MUST 串行（写与读各自一套）`（`:364`）——
  消解 `:136` 第 3 点与 `:369`「不同 slave 的并发事务 MUST NOT 被阻塞」的冲突。

## 2. 为什么必须改（事实摘要 · 完整论证见 ADR-087 §2.8.1）

| 事实 | 证据 |
|---|---|
| 该 Requirement 经 `## Purpose:12-16` **同时管辖 AXI4 Full** | `openspec/specs/axi-interconnect-routing/spec.md:12-16` |
| 字面「读侧 = `rvalid && rready`」是**电平** ⇒ 多拍下**每个响应握手拍**都成立 ⇒ 指针反复推进 ⇒ **仲裁顺序/公平性违反** | `spec.md:147-151`、`:152` |
| ⚠️ **同一 spec 内已存在正确的多拍完成判据**：`:492-493`「读方向的完成握手 = `r_valid & r_ready & r_last`」⇒ `:149` 与之冲突 | `spec.md:492-493` |
| ⚠️ **同一 Requirement 内自相矛盾**：**第 4 点**总则「事务真正完成」vs **同点**的字面展开式（多拍下每拍都成立） | `spec.md:147`、`:148-150`<br>⚠️ **rev.4 订正（critic SF-3）**：rev.3 此处并引了第 5 点（`:152`「在途事务的 master MUST 保持授权」）⇒ ⇒ `:152` 约束 **grant**、非指针 ⇒ 与字面展开式**不矛盾** ⇒ ⇒ 已移除该论据 |
| 既有 4×4 **早已按末拍实现** ⇒ 既有实现是对的、条款是错的（此前未登记的既有分叉） | `include/axi4/axi_interconnect_4x4.h:1005-1006` |
| ⚠️ **兄弟条款 `:353`**「指针只在握手后推进」不覆盖「每 beat 握手都推进」⇒ MUST 同批收紧 | `spec.md:350-362` |

⇒ ⇒ 故这是**条款缺陷**（不是可两解的措辞）⇒ ⇒ 只能走 MODIFIED（`openspec` 改既有条款的唯一通道）。
⚠️ **"中途换路由"不是必然后果**（`:99-100` 要求 W/B/R 用锁存路由 ⇒ 后续 beat 仍回到原 master）⇒ ⇒ 后果是
**指针反复推进 / 公平性违反**；错路由只在实现同时违反 `:99-100` 时出现。

## 3. 逐字文本（**追加到 change A 的 delta 文件末尾**）

> ⚠️ **本节是 ADR-087 §2.8.3 的实现载体**；两者不一致时**以 ADR §2.8.3 的授权范围为准**，且 MUST 先修本节。
> ⚠️ **本块 MUST 只含规范条款与 Scenario**（MODIFIED 是**整块替换** ⇒ 块内每一行都会逐字进入主 spec）
> ⇒ ⇒ **过程性说明 MUST NOT 写进本块**（放 change 的 proposal/design）。
> ⚠️ **本块 MUST 保留原 Requirement 的全部 2 个 Scenario + 编号点 1/2/3/5**（编号点漏失**无机械门** ⇒ 由 tasks 的 body-diff 断言兜）。

```markdown

### Requirement: AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器

1. AW 通道与 AR 通道 MUST 各有一套独立的 round-robin 仲裁器。
2. 仲裁请求 MUST 取自**该通道自己的 valid 信号**
   （写仲裁用 `awvalid`，读仲裁用 `arvalid`），
   MUST NOT 用写请求驱动读授权。
3. **仲裁 MUST NOT 出现「所有 grant 恒为 0」的饿死状态**：
   当至少一个 master 有请求且**无在途事务**时，MUST 至少有一个 grant 为 1
   （指针指向无请求的 master 时，MUST 让位给有请求的 master）。
   ⚠️ 「无在途事务」限定词是契约的一部分：在途期间 grant MUST 保持给在途 master，
   此时其他 master 的 grant 为 0 是**正确**行为，不构成饿死。
   ⚠️ **「在途」的粒度 MUST 是 `(master, slave, 方向)`** —— MUST NOT 把「某 slave 有在途」
   扩大为「互连层有在途」⇒ **不同 slave 的在途事务 MUST NOT 使其它 master 对其它 slave 的 grant 为 0**
   （与「同一 slave MUST 串行（写与读各自一套）」同口径）。
4. 轮转指针 MUST 在**事务真正完成**时轮转：
   写侧 = **当前 grant 指向的**那个 slave 的 `bvalid && bready`；
   读侧 = **当前获授权 master** 的读事务在响应通道上的**事务完成拍**握手
   （其锁存路由目标 slave 的最后一个响应 beat；
   **AXI4 Full** = 末拍；**AXI4-Lite** = 唯一响应拍；
   **其它协议 MUST 提供等价的事务结束判据（否则本点对其不适用）并在本 capability 另行登记其完成判据**）。
   MUST NOT 用「某个 slave 的 `awready` 为 1」这类与事务完成无关的条件，
   MUST NOT 用「任一 slave 的 `bvalid && bready`」（后者是原缺陷的换皮）。
5. **在途事务的 master MUST 保持授权**，直到其事务完成。

#### Scenario: 在途写事务期间授权不切换

- **WHEN** m0 完成 AW 握手，W 数据尚未到达
- **AND** 此时 m1 也在请求
- **THEN** m0 的 W 数据 MUST 仍被转发到 m0 的目标 slave
- **AND** m0 的 B 响应 MUST 回到 m0

#### Scenario: 读事务不被写请求阻塞

- **WHEN** m0 只有读请求（`arvalid = 1`，`awvalid = 0`），m1 只有写请求
- **THEN** m0 的读事务 MUST 能被接受
- **AND** m1 的写事务 MUST 能被接受

#### Scenario: 多拍读的指针 MUST 只在事务完成拍推进

- **WHEN** m0 完成一笔含多个 beat 的读事务
- **AND** 其余**全部** master 在该事务**完成前**即同时提出请求，且**均指向 m0 本次读的同一 slave**
- **AND** m0 在该事务完成后 MUST 亦对同一 slave 重新提出请求
- **THEN** 该读事务**完成拍**之后的那一笔授权 MUST 是 round-robin 中**紧随 m0 的 master**
- **AND** MUST NOT 是跳过 m0 之后的下一个 master
```

> ⚠️ **措辞按 master 数参数化**（critic SF3）：「其余全部 master」在 2-master（`AxiLiteMatrix2x2` 2×2 / `AxiLiteCrossbar` 2×7）
> 与 4-master（`AxiInterconnect4x4`）形态下均可例化 ⇒ 该 Scenario 对**全部**受管组件的合规方向有判据承重。

> ⚠️ **rev.3 补两条前提（oracle H3 · 已实测验算）**：① **其余全部 master 的请求 MUST 均指向 m0 本次读的同一 slave**
> —— 否则 per-slave 并发引擎会在在途期间即授权它们 ⇒ 「下一笔授权」**无定义**（Scenario 的 THEN 不可求值）；
> ② **m0 在完成后 MUST 亦对同一 slave 重新提出请求** —— 否则 `M = 2` 形态下「其余全部 master」只剩 m1，
> 合规（指针 = 1）与每拍推进（指针 = 2 ≡ 0）在 m0 无请求时**都授权 m1** ⇒ **恒绿**（已用模拟实测复现）。
> ⚠️ **rev.3 删掉最后一条 AND**（原「MUST NOT 在该读事务的非完成拍上推进轮转指针」）——
> 指针**不是端口** ⇒ 该子句**不可证伪** ⇒ 是零判别力 THEN ⇒ 保留前两条已足够判别。

> ⚠️ **为什么第 3 个 Scenario 这样写**（oracle B4）：轮转指针**不是端口** ⇒ **MUST NOT** 用「中途路由」观测
> （路由由 `:99-100` 的锁存路由保证，与指针无关 ⇒ 该写法**恒绿**、零判别力）
> ⇒ ⇒ 唯一可观测面 = **完成后的下一笔授权顺序**。

## 3b. 第 5 条 MODIFIED delta 的逐字文本（**rev.3 新增 · 追加到 delta 末尾**）

> ⚠️ **来源**：ADR-087 **rev.3** §2.8.3 的「⚠️ 第 5 条 MODIFIED delta」条（选项 (iv) · 用户裁决 2026-12-08）。
> ⚠️ **载体约束（实测）**：`:136` 与 `:364` 是**两条不同 Requirement** ⇒ MUST 落在**两个不同的 MODIFIED 块**；
> `:136` 的第 3 点粒度限定**并入 §3 的第 4 条块** ⇒ ⇒ **MUST NOT** 让同一 Requirement 出现两条 MODIFIED
> （实测 `openspec validate --strict` 直接报 `Duplicate requirement in MODIFIED`）。

```markdown

### Requirement: 同一 slave MUST 串行（写与读各自一套）

- 某个 slave 已有在途写时，同方向的**另一笔**请求 MUST 不被接受：
  master 侧 `ready` MUST 为 0，**且**该 slave MUST NOT 看到第二次 `valid`。
- 读方向同型，且读写各自独立（一读一写到同一 slave 可并存）。
- 该限制 MUST 只影响**同一 slave**；不同 slave 的并发事务 MUST NOT 被阻塞。
- **该限制的粒度 MUST 是 `(master, slave, 方向)`**：MUST NOT 把「某 slave 有在途」
  扩大为「互连层有在途」⇒ **不同 slave 的在途事务 MUST NOT 阻塞其它 master 对其它 slave 的授权**
  （与「AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器」第 3 点同口径）。

#### Scenario: 两 master 同时写同一 slave

- **WHEN** master 0 与 master 1 同拍向同一 slave 发出 AW
- **THEN** 第一笔被接受后，第二笔的 `awready` MUST 为 0
- **AND** 该 slave MUST NOT 看到第二笔的 `awvalid`（`valid ∧ ready` 就是握手）
- **AND** 第一笔的 B 完成后，第二笔 MUST 被接受

#### Scenario: 指向不同 slave 的并发事务 MUST NOT 互相阻塞

- **WHEN** master 0 指向 slave 0 且 master 1 指向 slave 1，两笔请求同时提出
- **THEN** 两笔 MUST 都能被接受（各自的目标 slave MUST 看到对应的 `valid`）
- **AND** 任一笔的在途 MUST NOT 使另一笔的 `ready` 为 0
```

> ⚠️ **它消解什么**（ADR rev.3 §2.8.1 事实⑩）：`:136` 第 3 点的「无在途事务」限定**未限定粒度**（字面读作**全局**在途）
> ⇒ ⇒ 与 `:369`「不同 slave 的并发事务 MUST NOT 被阻塞」**冲突** ⇒ ⇒ 按 `:136` 第 3 点实现即得**全局串行化**
> （= `AxiInterconnect4x4` 的 `any_act` 行为）⇒ ⇒ 第 5 条 + 第 4 条块内的第 3 点粒度限定**共同**消解该冲突。
> ⚠️ **`:369` 的既有文字逐字保留**（它**是对的**）⇒ ⇒ 冲突方在 `:136` 第 3 点，不在 `:369`。

## 4. 落盘后 MUST 跑的校验（builder 执行）

```bash
bash scripts/verify_openspec_delta.sh          # R3 = MODIFIED 标题与主 spec 逐字一致（5 条）
openspec validate stream-bus-composition-2026-12 --strict
```

⚠️ **已知失败形态**（实测过一次）：MODIFIED 是**整块替换** ⇒ **漏掉原 Requirement 的任一 Scenario
⇒ `openspec validate --strict` 直接拒**（报「omits scenario(s) the current spec still has」）。
⇒ ⇒ 本文本已把原 2 个 Scenario 逐字保留 + 新增 1 个 ⇒ 合入后**第 4 条**应有 3 个 Scenario。
⚠️ **rev.3**：另加第 5 条 MODIFIED（`:364`，见 §3b）⇒ ⇒ 合入后 delta 共 **5 条** `### Requirement:` 标题。
⚠️ **但 Scenario 不是唯一风险（oracle M1）**：`validate --strict` **只保护 Scenario**；**编号点 1/2/3/5 漏失不会被拒**
⇒ ⇒ 编号点由 §4b 的 **body-diff 断言**兜。

## 4b. 兄弟条款 `:350-362` 的**同批收紧**（oracle H1 · 事实⑨）

> ⚠️ `:136` 第 4 点若单独改，`:350-362` 的 `:353`「指针 MUST **只在握手后**推进（MUST NOT 每拍自转）」
> 仍可被字面满足而行为错（"每 beat 握手都推进"既不是"每拍自转"、也不违反"只在握手后"）
> ⇒ ⇒ **同一 change A 内** MUST 一并把该 bullet 收紧。

**change A 里 `:350-362` 那条 MODIFIED 的第 2 个 bullet**，MUST 由：

```
- 指针 MUST **只在握手后**推进（MUST NOT 每拍自转）。
```

改为：

```
- 指针 MUST 只在该方向**事务完成**后推进（完成判据见「AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器」第 4 点）；
  MUST NOT 每拍自转，MUST NOT 在每个响应握手拍都推进。
```

⇒ ⇒ 合入后 change A 的 delta 文件 MUST 含 **5 条** `### Requirement:` 标题
（`:83-100` / `:350-362` / `:305` / `:136` / `:364`），且 `:350-362` 那条的 bullet 已按上式改写。

## 4c. 机械门断言（oracle H6 · MUST 落进 change A 的 `tasks.md`）

⚠️ **R3 只比标题存在性** ⇒ **3 条也能全绿** ⇒ ⇒ 第 4/5 条缺失**不会被任何现有护栏抓到** ⇒ MUST 补断言。

⚠️ **rev.3 订正（oracle H1）**：rev.2 此处的 `diff` **不是断言** —— 两侧必然不同 ⇒ **退出码恒 1** ⇒
"期望输出 = 仅读侧半句"只能靠**人眼**判读 ⇒ ⇒ rev.3 改为**退出码驱动**（删除行数 + 逐字匹配）：

```bash
D=openspec/changes/stream-bus-composition-2026-12/specs/axi-interconnect-routing/spec.md
M=openspec/specs/axi-interconnect-routing/spec.md
block_of() { awk -v h="$2" 'index($0,h)==1{f=1} f' "$1" \
             | awk 'NR>1 && /^### Requirement: /{exit} {print}'; }
H_ARB='### Requirement: AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器'
H_SER='### Requirement: 同一 slave MUST 串行（写与读各自一套）'
H_ROT='### Requirement: 仲裁 MUST 每方向独立轮转且未获授权的请求 MUST 保持'
fail() { echo "FAIL: $*" >&2; exit 1; }

# ① 段结构：MUST 只有 MODIFIED 段（禁 ADDED）；MUST 5 条 Requirement
grep -q '^## ADDED Requirements' "$D" && fail "出现 ## ADDED Requirements"
test "$(grep -c '^### Requirement:' "$D")" = 5 || fail "Requirement 条数 != 5"
for t in "$H_ARB" "$H_SER" "$H_ROT" \
         '### Requirement: AXI 互连层 MUST 锁存路由目标' \
         '### Requirement: AXI4-Lite 互联的端口面 MUST 是 19 根 Lite 通道'; do
  grep -qxF -e "$t" "$D" || fail "缺少标题: $t"
done

# ② 第 4 条：删除行 MUST 恰好 1 行，且逐字 == 原读侧半句
d=$(diff <(block_of "$M" "$H_ARB") <(block_of "$D" "$H_ARB") || true)
test "$(printf '%s\n' "$d" | grep -c '^<')" = 1 || fail "第4条：删除行数 != 1"
printf '%s\n' "$d" | grep '^<' | grep -qxF -e '<    读侧 = **当前 grant 指向的**那个 slave 的 `rvalid && rready`。' \
  || fail "第4条：被删除的行不是原读侧半句"

# ③ 第 4 条：写侧半句 + 编号点 1/2/3/5 MUST 逐字在块内（编号点压缩 / 写侧被改 ⇒ 必红）
grep -qxF -e '   写侧 = **当前 grant 指向的**那个 slave 的 `bvalid && bready`；' "$D" || fail "第4条：写侧半句缺失或被改"
grep -qxF -e '1. AW 通道与 AR 通道 MUST 各有一套独立的 round-robin 仲裁器。' "$D" || fail "第4条：编号点1 缺失"
grep -qxF -e '2. 仲裁请求 MUST 取自**该通道自己的 valid 信号**' "$D" || fail "第4条：编号点2 缺失"
grep -qxF -e '3. **仲裁 MUST NOT 出现「所有 grant 恒为 0」的饿死状态**：' "$D" || fail "第4条：编号点3 缺失"
grep -qxF -e '5. **在途事务的 master MUST 保持授权**，直到其事务完成。' "$D" || fail "第4条：编号点5 缺失"

# ③b 第 4 条：**实质新增内容** MUST 逐字存在（rev.4 · critic SF-4：删除计数只钉 `<`，
#     delta 独有行的删除不产生 `<` ⇒ 增补内容原本无护栏 ⇒ 此处逐字钉住）
#     ⚠️ 钉「逐字存在」而非「新增行数」⇒ 未来的**合法增补**不会误红（行数钉死会）。
grep -qxF -e '   ⚠️ **「在途」的粒度 MUST 是 `(master, slave, 方向)`** —— MUST NOT 把「某 slave 有在途」' "$D" || fail "第4条：点3 粒度限定首行缺失"
grep -qxF -e '   扩大为「互连层有在途」⇒ **不同 slave 的在途事务 MUST NOT 使其它 master 对其它 slave 的 grant 为 0**' "$D" || fail "第4条：点3 粒度限定续行缺失"
grep -qxF -e '   （与「同一 slave MUST 串行（写与读各自一套）」同口径）。' "$D" || fail "第4条：点3 粒度限定末行缺失"
grep -qxF -e '   读侧 = **当前获授权 master** 的读事务在响应通道上的**事务完成拍**握手' "$D" || fail "第4条：读侧改写首行缺失"
grep -qxF -e '   （其锁存路由目标 slave 的最后一个响应 beat；' "$D" || fail "第4条：读侧改写续行1缺失"
grep -qxF -e '   **AXI4 Full** = 末拍；**AXI4-Lite** = 唯一响应拍；' "$D" || fail "第4条：读侧改写续行2缺失"
grep -qxF -e '   **其它协议 MUST 提供等价的事务结束判据（否则本点对其不适用）并在本 capability 另行登记其完成判据**）。' "$D" || fail "第4条：读侧改写续行3缺失"
grep -qxF -e '#### Scenario: 多拍读的指针 MUST 只在事务完成拍推进' "$D" || fail "第4条：读侧 Scenario 标题缺失"
grep -qxF -e '- **AND** 其余**全部** master 在该事务**完成前**即同时提出请求，且**均指向 m0 本次读的同一 slave**' "$D" || fail "第4条：Scenario 前提1缺失"
grep -qxF -e '- **AND** m0 在该事务完成后 MUST 亦对同一 slave 重新提出请求' "$D" || fail "第4条：Scenario 前提2缺失"
grep -qxF -e '- **THEN** 该读事务**完成拍**之后的那一笔授权 MUST 是 round-robin 中**紧随 m0 的 master**' "$D" || fail "第4条：Scenario THEN 缺失"
grep -qxF -e '- **AND** MUST NOT 是跳过 m0 之后的下一个 master' "$D" || fail "第4条：Scenario AND 缺失"

# ③c 第 4 条：块内 MUST NOT 含**非规范内容**（rev.4 · critic SF-4 缺口②）
#     MODIFIED 是整块替换 ⇒ 块内每一行都会逐字进主 spec ⇒ HTML 注释 / **MODIFIED** 标记 /
#     TODO 等过程性文字 MUST NOT 出现（ADR-087 §2.8.3 的授权边界明文禁止）。
if block_of "$D" "$H_ARB" | grep -qE '^[[:space:]]*(<!--|\*\*MODIFIED\*\*|TODO|FIXME|XXX)'; then
  fail "第4条：块内含非规范内容（HTML 注释 / MODIFIED 标记 / TODO）"
fi

# ④ 兄弟条款：删除行 MUST 恰好 1 行，且逐字 == 被替换的那条 bullet
ds=$(diff <(block_of "$M" "$H_ROT") <(block_of "$D" "$H_ROT") || true)
test "$(printf '%s\n' "$ds" | grep -c '^<')" = 1 || fail "兄弟条款：删除行数 != 1"
printf '%s\n' "$ds" | grep '^<' | grep -qxF -e '< - 指针 MUST **只在握手后**推进（MUST NOT 每拍自转）。' \
  || fail "兄弟条款：被删除的行不是那条待收紧 bullet"
grep -qxF -e '- 指针 MUST 只在该方向**事务完成**后推进（完成判据见「AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器」第 4 点）；' "$D" \
  || fail "兄弟条款：收紧后的 bullet 缺失"

# ⑤ 第 5 条：原 3 bullet MUST 逐字保留（删除行 MUST 为 0）
d5=$(diff <(block_of "$M" "$H_SER") <(block_of "$D" "$H_SER") || true)
test "$(printf '%s\n' "$d5" | grep -c '^<')" = 0 || fail "第5条：原内容被删"
grep -qxF -e '- 某个 slave 已有在途写时，同方向的**另一笔**请求 MUST 不被接受：' "$D" || fail "第5条：原 bullet1 缺失"
grep -qxF -e '- 读方向同型，且读写各自独立（一读一写到同一 slave 可并存）。' "$D" || fail "第5条：原 bullet2 缺失"
grep -qxF -e '- 该限制 MUST 只影响**同一 slave**；不同 slave 的并发事务 MUST NOT 被阻塞。' "$D" || fail "第5条：原 bullet3 缺失"

# ⑤b 第 5 条：**实质新增内容** MUST 逐字存在（rev.4 · critic SF-4）
grep -qxF -e '- **该限制的粒度 MUST 是 `(master, slave, 方向)`**：MUST NOT 把「某 slave 有在途」' "$D" || fail "第5条：粒度 bullet 首行缺失"
grep -qxF -e '  扩大为「互连层有在途」⇒ **不同 slave 的在途事务 MUST NOT 阻塞其它 master 对其它 slave 的授权**' "$D" || fail "第5条：粒度 bullet 续行缺失"
grep -qxF -e '  （与「AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器」第 3 点同口径）。' "$D" || fail "第5条：粒度 bullet 末行缺失"
grep -qxF -e '#### Scenario: 指向不同 slave 的并发事务 MUST NOT 互相阻塞' "$D" || fail "第5条：新 Scenario 标题缺失"
grep -qxF -e '- **WHEN** master 0 指向 slave 0 且 master 1 指向 slave 1，两笔请求同时提出' "$D" || fail "第5条：新 Scenario WHEN 缺失"
grep -qxF -e '- **THEN** 两笔 MUST 都能被接受（各自的目标 slave MUST 看到对应的 `valid`）' "$D" || fail "第5条：新 Scenario THEN 缺失"
grep -qxF -e '- **AND** 任一笔的在途 MUST NOT 使另一笔的 `ready` 为 0' "$D" || fail "第5条：新 Scenario AND 缺失"

# ⑤c 第 5 条：块内 MUST NOT 含非规范内容（rev.4 · critic SF-4 缺口②）
if block_of "$D" "$H_SER" | grep -qE '^[[:space:]]*(<!--|\*\*MODIFIED\*\*|TODO|FIXME|XXX)'; then
  fail "第5条：块内含非规范内容"
fi

echo "PASS: 5 条 MODIFIED 结构 + 第4条/兄弟条款/第5条 的 diff 断言全绿"
```

⚠️ **`grep -qxF -e` 的 `-e` 不可省**：模式以 `-` 开头（如 `- 指针 MUST ...`）时，
`grep` 会把它当**选项**解析 ⇒ 直接报 `invalid option` ⇒ 断言**假失败**。

✅ **断言的判别力已实测**（2026-12-08 · rev.3 自验）：对 4 类变异**全部报红** ⇒ 还原后复绿 ——
① 编号点 3 被压缩 ② 写侧半句被改写 ③ 兄弟条款的收紧 bullet 漏改 ④ 第 5 条的原 bullet 被删。
⚠️ **rev.2 的"实测有效"结论只对"输出有差异行"成立**，对**退出码**不成立 ⇒ rev.2 的"断言"实为**打印给人看**。
⇒ ⇒ 这两条断言**不是纸面**，可直接落进 `tasks.md` T0.3。

## 5. 同批需要 builder 同步的其它面（D8 的连带义务）

| # | 文件 | 改动 |
|---|---|---|
| 1 | `openspec/changes/stream-bus-composition-2026-12/proposal.md` | 「3 条 MODIFIED delta」段 → **5 条**，并补第 4/5 条的裁定摘要 |
| 2 | 同上 · `.openspec.yaml` | 注释里的「3 条 MODIFIED」→ **5 条**（**MUST NOT** 加 `skip_specs`） |
| 3 | 同上 · `tasks.md` | T0.3「核 3 条 MODIFIED 标题」→ **5 条** + 落 §4c 的**真断言**（rev.3：退出码驱动，非打印）；T4.4「3 条 MODIFIED delta 合入」→ **5 条** |
| 4 | 同上 · `design.md` §6 | 「悬案（交 architect）」段 → 改为「**已裁定**（ADR-087 rev.2/rev.3 D8）：第 4 条 MODIFIED」，并把选项 (i)/(ii)/(iii)/(iv) 的取舍写进去 |
| 5 | 同上 · `design.md` **§6**（悬案段，`design.md:62-67`；⚠️ **非 §5** —— §5 是「端口面形态与已知代价」，不含 V13） | V13 的「读侧口径」按 ADR-087 rev.2 订正（**删掉「收紧为 `&& rlast`」的措辞**，改为「条款缺陷 ⇒ D8 的第 4 条 MODIFIED」）+ 补读侧变异与模数盲区；**rev.3 再补**：指针表示前提（one-hot 形态恒绿）+ Scenario 两条前提 |
| 6 | `.rddf/improvements/stream-bus-composition-2026-12.md` §4 | 「悬案（交 architect）」→ 已裁定；§6 metis 处置表 #20 补"已由 ADR-087 rev.2 D8 裁定" |
| 7 | `.rddf/improvements/stream-bus-composition-2026-12.md` §3 | V13 条目按新措辞改写（读侧 = 事务完成拍）+ 补读侧变异/模数盲区 + **rev.3** 的指针表示前提与 Scenario 前提 |
| 8 | `.rddf/state/.planner-handoff.json` | `stream_bus_composition_2026_12.open_for_architect` 段改为「**已裁定**（rev.2/rev.3 D8）」 |
| 9 | `.rddf/checks/`（新登记 · oracle H4） | 残留⑪ 的闭环载体：(a) backlog 登记（component / requirement / 当前行为 / 为何本 change 不修 / 建议修法 / trigger / owner）或 (b) follow-up change。⚠️ MUST NOT 再用「契约解释」含糊带过。**rev.3 追加**：残留⑭（提级）与残留⑯ 的同口径登记 |

## 6. ⚠️ 本交办件**不**包含的（边界）

- **不动**既有 3 个互连组件的实现（`AxiInterconnect4x4` / `AxiLiteMatrix2x2` / `AxiLiteCrossbar`）——
  D8 对它们**行为零影响**（逐条见 ADR-087 §2.8.3；⚠️ crossbar 的**合规状态不变，仍违规**）。
- **不豁免**残留⑪（`AxiLiteCrossbar` 读侧在 `ar_fire` 推进的偏差）⇒ 闭环条件见 §5 第 9 项。
- **不**手改主 spec `openspec/specs/axi-interconnect-routing/spec.md`（openspec 直改主 spec 被禁；
  只能经 change + archive 合并）。
