# ADR-087 rev.2 · D8 交办件：第 4 条 MODIFIED delta 的**逐字文本**

- **性质**：**交办材料**（非决策文档）—— 决策在 `docs/adr/ADR-087-stream-bus-composition.md` §2.8（D8）
- **作者**：architect 角色（build agent）
- **日期**：2026-12-08
- **对象**：`openspec/changes/stream-bus-composition-2026-12/specs/axi-interconnect-routing/spec.md`（**change A** · builder 写集）

> ⚠️ **为什么是交办件**：change A 的 delta 文件属 **builder 写集**（architect 的 `edit` 会被 role-gate 拒绝）
> ⇒ ⇒ 本文件给出**可直接粘贴**的逐字文本 + 校验命令，由 builder 落入 change A。

## 1. 交办内容（一句话）

change A 的 delta 由 **3 条 MODIFIED** 增至 **4 条**，新增的这条针对主 spec Requirement
`AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器`（`:136`）的**第 4 点读侧半句**。

## 2. 为什么必须改（事实摘要 · 完整论证见 ADR-087 §2.8.1）

| 事实 | 证据 |
|---|---|
| 该 Requirement 经 `## Purpose:12-16` **同时管辖 AXI4 Full** | `openspec/specs/axi-interconnect-routing/spec.md:12-16` |
| 字面「读侧 = `rvalid && rready`」是**电平** ⇒ 多拍下**每个响应握手拍**都成立 ⇒ 指针反复推进 ⇒ **仲裁顺序/公平性违反** | `spec.md:147-151`、`:153` |
| ⚠️ **同一 spec 内已存在正确的多拍完成判据**：`:492-493`「读方向的完成握手 = `r_valid & r_ready & r_last`」⇒ `:149` 与之冲突 | `spec.md:492-493` |
| ⚠️ **同一 Requirement 内自相矛盾**：第 4 点总则「事务真正完成」+ 第 5 点「直到其事务完成」vs 字面展开式 | `spec.md:147`、`:153` |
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
- **AND** 其余**全部** master 在该事务**完成前**即同时提出请求
- **THEN** 该读事务**完成拍**之后的那一笔授权 MUST 是 round-robin 中**紧随 m0 的 master**
- **AND** MUST NOT 是跳过 m0 之后的下一个 master
- **AND** MUST NOT 在该读事务的**非完成拍**上推进轮转指针
```

> ⚠️ **措辞按 master 数参数化**（critic SF3）：「其余全部 master」在 2-master（`AxiLiteMatrix2x2` 2×2 / `AxiLiteCrossbar` 2×7）
> 与 4-master（`AxiInterconnect4x4`）形态下均可例化 ⇒ 该 Scenario 对**全部**受管组件的合规方向有判据承重。

> ⚠️ **为什么第 3 个 Scenario 这样写**（oracle B4）：轮转指针**不是端口** ⇒ **MUST NOT** 用「中途路由」观测
> （路由由 `:99-100` 的锁存路由保证，与指针无关 ⇒ 该写法**恒绿**、零判别力）
> ⇒ ⇒ 唯一可观测面 = **完成后的下一笔授权顺序**。

## 4. 落盘后 MUST 跑的校验（builder 执行）

```bash
bash scripts/verify_openspec_delta.sh          # R3 = MODIFIED 标题与主 spec 逐字一致（4 条）
openspec validate stream-bus-composition-2026-12 --strict
```

⚠️ **已知失败形态**（实测过一次）：MODIFIED 是**整块替换** ⇒ **漏掉原 Requirement 的任一 Scenario
⇒ `openspec validate --strict` 直接拒**（报「omits scenario(s) the current spec still has」）。
⇒ ⇒ 本文本已把原 2 个 Scenario 逐字保留 + 新增 1 个 ⇒ 合入后应为 4 条 MODIFIED 标题。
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

⇒ ⇒ 合入后 change A 的 delta 文件 MUST 含 **4 条** `### Requirement:` 标题
（`:83-100` / `:350-362` / `:305` / `:136`），且 `:350-362` 那条的 bullet 已按上式改写。

## 4c. 机械门断言（oracle H6 · MUST 落进 change A 的 `tasks.md`）

⚠️ **R3 只比标题存在性** ⇒ **3 条也能全绿** ⇒ ⇒ 第 4 条缺失**不会被任何现有护栏抓到** ⇒ MUST 补断言：

```bash
# T0.3 的机械断言（落 change A 的 tasks.md）
D=openspec/changes/stream-bus-composition-2026-12/specs/axi-interconnect-routing/spec.md
test "$(grep -c '^### Requirement:' "$D")" = 4
grep -qxF '### Requirement: AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器' "$D"
grep -qxF '### Requirement: AXI 互连层 MUST 锁存路由目标' "$D"
grep -qxF '### Requirement: 仲裁 MUST 每方向独立轮转且未获授权的请求 MUST 保持' "$D"
grep -qxF '### Requirement: AXI4-Lite 互联的端口面 MUST 是 19 根 Lite 通道' "$D"
# body-diff 断言：抽出「:136 那条 Requirement 的整块」（**到下一个 ### Requirement 之前为止**，不含该标题行）
# ⚠️ MUST 用下面的 block_of()（首行=标题，遇下一条 ### Requirement 即停）——
#    `sed -n '1,/^### Requirement:/p'` 会**把下一条标题行也带进来**，而 delta 侧该块在文末 ⇒ 打不到下一条
#    ⇒ 两侧抽取不对称 ⇒ diff 恒有多余行（critic SF1）
block_of() { awk '/^### Requirement: AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器/{f=1} f' "$1" \
             | awk 'NR>1 && /^### Requirement: /{exit} {print}'; }
diff <(block_of openspec/specs/axi-interconnect-routing/spec.md) <(block_of "$D")
```

⚠️ 上述 `diff` 的**期望输出** = 仅读侧那半句的改写（+ 新增的 Scenario）⇒ **其它行 MUST 无差异**
⇒ ⇒ 编号点 1/2/3/5 与原 2 个 Scenario 的漏失会被它抓到（`validate` 抓不到的那些）。

✅ **断言已实测有效**（2026-12-08 · architect 自验）：
① 在「当前 3 条」的 delta 上 ⇒ `grep -c` 与标题断言**正确报红**（⇒ 堵住 H6 的静默缺口）；
② 在「标题在但编号点 2/3/4 内容被压缩」的伪造块上 ⇒ `body-diff` **输出差异行**（⇒ 堵住 M1 的编号点漏失盲区）。
⇒ ⇒ 这两条断言**不是纸面**，可直接落进 `tasks.md` T0.3。

## 5. 同批需要 builder 同步的其它面（D8 的连带义务）

| # | 文件 | 改动 |
|---|---|---|
| 1 | `openspec/changes/stream-bus-composition-2026-12/proposal.md` | 「3 条 MODIFIED delta」段 → **4 条**，并补第 4 条的裁定摘要 |
| 2 | 同上 · `.openspec.yaml` | 注释里的「3 条 MODIFIED」→ **4 条**（**MUST NOT** 加 `skip_specs`） |
| 3 | 同上 · `tasks.md` | T0.3「核 3 条 MODIFIED 标题」→ **4 条** + 落 §4c 的机械断言；T4.4「3 条 MODIFIED delta 合入」→ **4 条** |
| 4 | 同上 · `design.md` §6 | 「悬案（交 architect）」段 → 改为「**已裁定**（ADR-087 rev.2 D8）：第 4 条 MODIFIED」，并把选项 (i)/(ii) 的取舍写进去 |
| 5 | 同上 · `design.md` **§6**（悬案段，`design.md:62-67`；⚠️ **非 §5** —— §5 是「端口面形态与已知代价」，不含 V13） | V13 的「读侧口径」按 ADR-087 rev.2 订正（**删掉「收紧为 `&& rlast`」的措辞**，改为「条款缺陷 ⇒ D8 的第 4 条 MODIFIED」）+ 补读侧变异与模数盲区 |
| 6 | `.rddf/improvements/stream-bus-composition-2026-12.md` §4 | 「悬案（交 architect）」→ 已裁定；§6 metis 处置表 #20 补"已由 ADR-087 rev.2 D8 裁定" |
| 7 | `.rddf/improvements/stream-bus-composition-2026-12.md` §3 | V13 条目按新措辞改写（读侧 = 事务完成拍）+ 补读侧变异/模数盲区 |
| 8 | `.rddf/state/.planner-handoff.json` | `stream_bus_composition_2026_12.open_for_architect` 段改为「**已裁定**（rev.2 D8）」 |
| 9 | `.rddf/checks/`（新登记 · oracle H4） | 残留⑪ 的闭环载体：(a) backlog 登记（component / requirement / 当前行为 / 为何本 change 不修 / 建议修法 / trigger / owner）或 (b) follow-up change。⚠️ MUST NOT 再用「契约解释」含糊带过 |

## 6. ⚠️ 本交办件**不**包含的（边界）

- **不动**既有 3 个互连组件的实现（`AxiInterconnect4x4` / `AxiLiteMatrix2x2` / `AxiLiteCrossbar`）——
  D8 对它们**行为零影响**（逐条见 ADR-087 §2.8.3；⚠️ crossbar 的**合规状态不变，仍违规**）。
- **不豁免**残留⑪（`AxiLiteCrossbar` 读侧在 `ar_fire` 推进的偏差）⇒ 闭环条件见 §5 第 9 项。
- **不**手改主 spec `openspec/specs/axi-interconnect-routing/spec.md`（openspec 直改主 spec 被禁；
  只能经 change + archive 合并）。
