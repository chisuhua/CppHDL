# design · rv32i-full-fetch-bus-2026-11（b1：取指 fork + 握手契约 + 判据）

> **本文件的作用**：把已签批的决策**落成可执行契约** —— ADR 给推导与取舍，本文只给
> 「**实现必须长成这样**」与「**判据怎么判**」⇒ ⇒ AC-4 / AC-5 的判据源**就是本文**。
>
> **权威链**（冲突时按序）：
> 1. `docs/adr/ADR-080-…md`（Accepted rev.4 · **形态 ε**）—— I-L1 的读口快照与 `ready`/`data` 相位
> 2. `docs/adr/ADR-079-…md`（Accepted rev.4）—— 落点 / 停顿语义 / ADR-048 重推 / 拍约定 / 站点③
> 3. 本文 —— 上述两者的**可执行展开** + 实施顺序 + 判据形态 + **§11 的落地口径**（ADR 未覆盖的空白，逐条可裁）
> 4. `proposal.md` 的 AC 列表 —— 验收条目
>
> ⇒ ⇒ 本文**不得**引入新决策：与 1/2 冲突时以 1/2 为准并回头修本文。
> 本文的写作依据 = ADR-079/080 + oracle 咨询（2026-11-29 · 相位/AC-6/重定向/护栏四问）。

---

## 1. 术语与拍约定（承重 · 判据的时间基准）

**拍**（cycle）= 沿后稳定、可观测的一拍；**沿 T→T+1** = T 拍结束的那个时钟沿。

| 术语 | 定义 |
|---|---|
| **呈现拍 T** | `addr` 在 T 拍稳定呈现给 I-L1 |
| **接受拍** | `ready = 1` 的那拍 —— **请求被取走**（hit ⇒ = T；miss ⇒ = F） |
| **冻结窗** | miss 路径的 `[T, F]` ⇒ 窗内 `addr` MUST 保持不变（见 §5 的重定向例外） |
| **可观测拍** | 沿后稳定可读的拍 ⇒ 「T+1 到达」= 沿 T→T+1 之后的那拍 |

**恒等式（ε 的核心）**：`data` = `ready` + 1 ⇒ 消费者在**接受拍的下一拍**取数。

| | `ready` / `miss` | `data` | `if_id_valid` / `if_id_pc` |
|---|---|---|---|
| **hit** | **T**（相对地址拍提前 1 拍 = 组合判定） | **T+1** | **T+2**（IF/ID 在 T+1→T+2 的沿装载） |
| **miss** | **F**（fill 完成拍） | **F+1** | **F+2** |

⚠️ **`if_id_valid` 记在判定拍 = 少一拍的错位**；相对「接受拍」的偏移与 mini 一致（mini 的 `instr_ready` 恒 1 ⇒ 二者退化为同一式）。

---

## 2. I-L1 侧：形态 ε 的落地形态

### 2.1 读口（ADR-080 D1）

| 对象 | 读口 | 理由 |
|---|---|---|
| `tag_mem_way{0,1}` / `valid_mem_way{0,1}` | **`aread(index)`** | 与当拍 `addr` 同快照 ⇒ 消除跨 line 假命中 |
| `data_mem_way{0,1}`（128 bit × 2 way × 128 set） | **`sread(index)`**（不变） | 大阵列保 BRAM |
| `lru_mem` | 现状不变 | 只用于 way 选择，不参与相位契约 |

**`sread` 的物理语义（本设计的地基）**：`sread` 输出在 **T+1 整拍**保持 `mem[index(T)]`，到 T+1→T+2 沿才换。
⇒ ⇒ **T+1 拍读 `data_way0/1` 拿到的就是 T 拍地址所指的那条 line** ⇒ D2 的「接受拍锁存」在物理上由 SRAM 输出寄存器承担。

### 2.2 禁止形态（ADR-080 D4 · 违反任一条即判缺陷）

- **禁**「比较操作数与被采样值不同快照」。
- **禁**「`lane` 与 line 不同源」。
- **禁**「`data` 活 mux」（现状 `data <<= select(hit, hit_word, miss_data_r)` 即此形态）。
- **禁**「`ready` 寄存后才成立」。
- **禁**「F 拍的 `hit` 参与 `ready` / `data` 的判定」。

### 2.3 寄存器集合（定稿 · oracle Q1）

**只寄存控制信号（3 个，共 4 bit）；MUST NOT 把 32-bit word 寄存**：

| 寄存器 | 位宽 | 采样源（**T 拍同一快照**） |
|---|---|---|
| `hit_r` | 1 | `hit`（`aread` 判定）**且 `¬fill_complete`**（D1：F 拍屏蔽 hit） |
| `hit_way1_r` | 1 | `hit_way1` |
| `lane_sel_r` | 2 | `addr[3:2]`（T 拍） |

**`data` 的取法**：
`data = select(hit_r, lane_mux(select(hit_way1_r, data_way1, data_way0), lane_sel_r), miss_data_r)`
⇒ ⇒ 这是 **state-derived**，不是 live mux：`data_way*` 在 T+1 整拍保持 `index(T)` 的行，控制信号也只来自 T。

**命中流式拍表（每拍换地址）**：

| 拍 | `addr` | `hit` / `ready`（aread · 组合） | `sread` 输出 | 控制寄存器 | `data` |
|---|---|---|---|---|---|
| T-1 | A₋₁ | hit(A₋₁) | line(index(A₋₂)) | (A₋₂) | word(A₋₂) |
| **T** | **A_T** | **hit(A_T)** | line(index(A₋₁)) | (A₋₁) | word(A₋₁) |
| **T+1** | **A_{T+1}** | hit(A_{T+1}) | **line(index(A_T))** | **(A_T)** | **word(A_T)** ← 期望 |
| T+2 | A_{T+2} | hit(A_{T+2}) | line(index(A_{T+1})) | (A_{T+1}) | word(A_{T+1}) |

⇒ ⇒ **屏蔽 `fill_complete` 拍的 `hit` 对 `data` 同样承重**：F 拍 `hit_r` MUST 为 0 ⇒ ⇒ F+1 的 `data` 才会取 `miss_data_r`（= F 拍锁存的请求 lane 字），而不是「F 拍新行的某个 lane」。
⇒ ⇒ **OQ-1（承重，必须写进判据）**：`data` 的**选择控制**（`hit_r` / `hit_way1_r` / `lane_sel_r`）MUST 与 **T 拍判定同快照**；
MUST NOT 要求「存在一个 32-bit word 寄存器」—— 那会退化成 `data`@T+2（2 拍/次），直接违反 D3 与 D4。

**同 line / 跨 line 都成立**：同 line 换 lane ⇒ `index` 不变、`lane_sel_r` 逐拍变 ⇒ 逐字正确；跨 line ⇒ T+1 仍给 T 的旧行、T+2 自动换新行 ⇒ **无额外停顿，1 指令/拍**。

---

## 3. I-L1 侧：AR 抑制与 fill 完成拍（AC-6 · 定稿）

### 3.1 结论（三条，**必须同批落地**）

| # | 结论 | 理由 |
|---|---|---|
| ① | **删除 `fill_done_r`** | 它只是 `sread` 判定时代的补丁（`:216-218` 注释自陈）；`aread` 判定后 F+1 拍 `hit` 已能看见写回 ⇒ 无需它挡 |
| ② | `ar_valid = miss & req & ¬fill_active & ¬fill_complete` | `¬fill_active` 是主门；`¬fill_complete` 是零成本保险（F 拍 `fill_active` 仍为 1，两者等价） |
| ③ | **F 拍 `miss` = 0**，`miss ≡ req & ¬ready` | F 拍数据在 F+1 交付 ⇒ 已服务完；取 0 使 F 拍判定**后端无关**（不依赖「aread 是否已见写回」） |

⚠️ **硬约束（顺序不可颠倒）**：删除 `fill_done_r` **MUST 与 D1 的 `aread` 判定同批** ——
若先删后做 D1 ⇒ F+1 的 `hit` 仍是陈旧 0 ⇒ 对同一行**重发 AR** ⇒ 新一轮 fill 覆盖当拍拼行 ⇒ **AR 风暴 / 活锁**。
⇒ 变异判据：**去掉 `fill_done_r` 且 `hit` 留 `sread`** ⇒ 判据必须红。

### 3.2 `ready` 的组合式（F 拍只给「确实还是那个请求」的调用方 · oracle Q3-3）

```
ready = fill_complete & match(fill_index, fill_tag)      // miss 路径：只给匹配的请求
      | (¬fill_active & hit)                             // hit 路径
```

- `match(...)` = 当拍 `index` / `tag` 与**锁存值**相等 ⇒ flush 后调用方已换地址 ⇒ 不再收到 phantom `ready` + 旧行 `data`（否则**错误指令进 IF/ID**）。
- ⇒ **零新增端口**（不引入 `busy`）⇒ 不冲击 wrapper / 产品端口面。

### 3.3 逐拍（miss 窗，`ar_ready=1`，4 beat）

| 拍 | `fill_active` | `r_fire` | `fill_complete` | `hit`(aread) | `ready` | `miss` | `ar_valid` |
|---|---|---|---|---|---|---|---|
| T0 | 0 | 0 | 0 | 0 | 0 | 1 | **1**（断言拍：锁存 AR 载荷） |
| T1…T3 | 1 | beat0…2 | 0 | 0 | 0 | 1 | 0 |
| **T4 = F** | 1 | beat3(last) | **1** | **不定**（`aread` 可能已见写回 ⇒ 1）⇒ **MUST 屏蔽** | **1**（fill 路径） | **0** | 0 |
| T5 = F+1 | 0 | 0 | 0 | **1**（新行可见） | 1 | 0 | 0（同地址）；**1**（已推进且新地址 miss） |

---

## 4. 取指侧：三态表与站点改写

### 4.1 定义（承重 · 此前未定义）

```
fetch_stall(X) ≡ ¬ready(X)                      // full 线 fork 内，ready 取自 I-L1
advance_d1(X)  ≡ ready_d1(X) ∧ ¬stall_d1(X)     // 上一拍有请求被接受 ⇒ 到达的这一对同源
```

- `ready_d1` / `stall_d1` MUST 与 `fetch_pc_reg` **同住在 fork 的取指组件内**（不新增 I-L1 端口）。

### 4.2 三态表（照 ADR-079 D2，逐行可直接落代码）

| 条件 | IF/ID 装载 | `if_id_valid_reg` | PC | skid |
|---|---|---|---|---|
| `fetch_stall & !hazard_stall` | **不装** | **清零** | **冻结** | **填**（按 §4.4 完整合取） |
| `fetch_stall & hazard_stall` | **不装** | **保持**（不杀） | **冻结** | **填**（同上） |
| `flush` / `trap_flush`（最高优先） | 不装 | **kill** | 重定向 | 清空 |
| `hazard_stall`（无 `fetch_stall`） | 不装 | 保持（既有语义） | 冻结 | **填**（同上） |
| `skid_valid` ∧ 排空 | **装 `skid_instr` / `skid_pc`** | **置 1**（**不取** `instr_ready`） | 冻结 | 清空 |

### 4.3 站点改写清单（相对共享 `IfStage` ⇒ 白名单来源）

| 站点 | 共享件（`if_stage.h`） | fork 的改写 | 理由 |
|---|---|---|---|
| ① `if_id_update_en`（`:264-274`） | `rst` 优先；否则 `(stall \| flush \| flush_d1 \| trap_flush \| trap_flush_d1)` ⇒ 不装 | **+ `fetch_stall`** | 真反压期间不得装载流上指令 |
| ② `skid_valid` 清零（`:334`） | `skid_drain_en \| flush \| … \| rst` | **不变** | 排空后清零是正常语义 |
| ③ `skid_fill_en`（`:309-320`） | `io().stall & io().instr_ready & !skid_valid & !(flush…)` | **完整合取**（§4.4） | 「陈旧字装进 skid」与「该装不装」两种错都要堵 |
| ④ `if_id_valid_reg` 内层 kill 集（`:385`） | `flush \| flush_d1 \| trap_flush \| trap_flush_d1 \| !primed` | **+ `(fetch_stall & !hazard_stall)`** ⇒ **条件式 kill**（**不是** `fetch_stall`） | `fetch_stall & hazard_stall` MUST 保持 `valid`（否则指令既未进 ID/EX 又不再有效 ⇒ 永久丢失） |
| ⑤ `pc_update_en`（`:184-190`） | `rst` 优先；否则 `(stall & !(redirect))` ⇒ 冻结 | **`+ fetch_stall`**（与 `stall` 同权）· **`!(flush_redirect \| trap_redirect)` 保留** | 共享件里 `instr_ready` **不参与** PC 更新 ⇒ fork 若不补 ⇒ 「拉低 ready」= **丢指令而不是停顿** |

**排空条件的独立性**：`skid_drain_en` MUST NOT 继承站点① 的 `!fetch_stall` ⇒ 否则 `fetch_stall` 期间无法排空 ⇒ skid 滞留 ⇒ 与「在途至多一条」冲突 ⇒ ⇒ 排空条件 MUST **独立表达**。
**排空路径的 `valid`**：`if_id_valid_reg` 外层取值是 `instr_ready` ⇒ 排空拍若走同一 select ⇒ `fetch_stall` 时被写 `valid = 0` ⇒ **排空进来的指令被丢** ⇒ ⇒ 排空拍 MUST 直接置 1。

### 4.4 站点③ 的完整合取（缺一不可）

```
skid_fill_en(X) = (hazard_stall(X) ∨ fetch_stall(X))    // 本拍 IF/ID 装不进
                ∧  advance_d1(X)                         // 到达的这一对是新鲜的
                ∧  ¬skid_valid(X)
                ∧  ¬(flush(X) ∨ flush_d1(X) ∨ trap_flush(X) ∨ trap_flush_d1(X))
```

- 只写 `advance_d1` ⇒ 少了「本拍装不进」门 ⇒ **重复装载**。
- 保留 mini 的 `io().stall` 单项 ⇒ `fetch_stall & !hazard_stall` 行 `io().stall = 0` ⇒ 该行**永不成立**。
- **可达反例**：X-1 拍 hit+accept ⇒ PC 越过 A；X 拍新地址 miss ⇒ IF/ID 不装，而 A 的字恰在 X 拍到达 ⇒ 不接住就永久丢失（**每次 line 边界必现**）。

---

## 5. flush / trap 与 accept 同拍（oracle Q3）

### 5.1 AR 载荷 MUST 在 **`ar_valid` 断言拍**锁存（不是 fire 拍）

- 理由：`ar_ready` 可延迟 ⇒ 若按 `ar_fire` 锁存，则 `ar_addr`（当拍组合）在 VALID 拉高期间会随 `addr` 抖 ⇒ **AXI 违规**（VALID 拉起后地址必须稳定）+ 锁到新地址 ⇒ 行写错组 ⇒ 该地址永生 miss。
- 实现：`ar_pending` 寄存器 —— 断言拍锁存 `{line_base_addr, index, tag, lane, way}`，`ar_valid = ar_pending`，fire 才清。
- **`fill_target` 的 lane MUST 用锁存值**（现状用当拍 `lane_sel` ⇒ flush 期间会把**别的 lane** 的字锁进 `miss_data_r` ⇒ F+1 交付错字）。
- 写回 MUST 只用锁存 `fill_index` / `fill_tag` / `fill_way`（现状已是）。

### 5.2 flush / trap 的优先级

- `flush` 会被 `flush_d1` **延迟一拍**生效 ⇒ flush 与「请求被接受」同拍时，`flush_d1` 下一拍杀掉**恰好 T 拍到达的那条**。
- 契约：**flush 优先于 accept** —— flush 拍（及其 `_d1` 拍）**不得**把到达的指令写进 IF/ID 或 skid；`skid` 同拍清空。

### 5.3 上层（取指 fork）必须遵守的 5 条

1. `addr` 只允许在 `req=1 ∧ ready=0`（等待中）或 **flush / trap 重定向拍**变化；
2. flush / trap 同拍 **必须撤 `req`**，且在**在途 fill 消隐之前不得重新呈现新请求**（`miss` 不能当 busy 用 —— 它由 `¬ready` 定义，见 §3.1 ③）；
3. 撤 `req` 后 AR 可能已在总线上 ⇒ **该 fill 无法取消** ⇒ 上层 MUST 容忍「被重定向的旧行填完」（带宽浪费 + 缓存多一条有效行，无害）；
4. 重定向后到达的数据 MUST 被既有 kill 域吞掉（`flush_d1` / `trap_flush_d1`）——**不能**靠 cache 侧单独保证；
5. `fetch_stall` MUST 进 `pc_update_en`（§4.3 ⑤）。

**判据**：一个用例覆盖「flush 与 accept 同拍 ⇒ T 拍到达的指令 MUST NOT 进 IF/ID」，另一个覆盖「flush 后旧 fill 完成 ⇒ 不产生 phantom `ready`」（§3.2 的匹配）。

---

## 6. 白名单（AC-3 的枚举式四要素 · 护栏消费）

| 项 | 内容 |
|---|---|
| **条目** | ① `ready_d1` / `stall_d1` 的声明与 1 拍延迟接线 ② 站点③ 的填充判据（完整合取）③ 站点① 的 `+ fetch_stall` 与站点④ 的条件式 kill ④ 站点⑤（`pc_update_en` 的 `+ fetch_stall`） |
| **期望条数** | **≥ 4**（①②③④ 各自独立 hunk）—— ⚠️ **以本 change 真实 diff 为准**，护栏按枚举逐条锚定 |
| **理由** | ε 把判定提前到 T、把数据推到 T+1 ⇒ 停顿来源从 `instr_ready`（恒 1）变为 `fetch_stall`（真反压）⇒ 装载 / valid / 填充 / PC 更新四处判据必然改动 |
| **失效条件** | 白名单条目变化 MUST 走 dated ADR（ADR-079 §5 AC-3）⇒ 护栏命中「白名单外差异」即红 |
| **锚定标记** | 每个 hunk 用 `// [full-fetch]` 前缀注释锚定，护栏按该标记计数 |

---

## 7. 测试策略（AC-4 / AC-5）

### 7.1 硬约束（否则判据恒绿）

- **激励 MUST 用 `ch_reg` 驱动 `addr`**（TB 直驱 ⇒ 沿前值 == 沿后值 ⇒ 0 拍与 1 拍不可判别 ⇒ 恒绿，ADR-079 §7.1 的 T2 教训）。
- **期望值 MUST 手推**（禁抄仿真输出）；每条期望值在用例里注「由哪张拍表推出」。
- **场景 MUST 声明「无并发写」**（`TcmAxiSlave` 读写互斥 ⇒ miss 延迟无上界）。

### 7.2 AC-4（三态反压）

| # | 场景 | 判据 |
|---|---|---|
| A4-1 | `fetch_stall` 连续 N 拍 | `fetch_pc_reg` / `pc` 不变 · `if_id_valid = 0` |
| A4-2 | `fetch_stall & hazard_stall` 同拍 | `if_id_valid` **保持** · skid 内容不变 |
| A4-3 | **miss 窗首拍** | skid 被填充（内容 = 该拍到达的 `data` + `fetch_pc_reg`） |
| A4-4 | 稳态 miss 拍 | skid 不填（`skid_valid` 保持） |
| A4-5 | 排空拍（`fetch_stall` 仍为 1） | IF/ID 装 `skid_instr`/`skid_pc` 且 `valid = 1` |
| A4-6 | flush 与 accept 同拍 | T 拍到达的指令 **MUST NOT** 进 IF/ID / skid |

### 7.3 AC-5（逐拍 golden）

| # | 场景 | 期望值来源 |
|---|---|---|
| A5-1 | 连续两次**不同 line** 的 miss | 两次 miss 的拍数（§3.3：第二次起无 `fill_done_r` 的额外拍） |
| A5-2 | `ar_ready` 延迟 3 拍 | `ar_valid` 连续保持 · **`ar_addr` 在 VALID 期间不变**（§5.1） |
| A5-3 | 连续 3 个不同地址 | `ar_addr` 序列 == PC 序列（块地址） |
| A5-4 | **跨 line 边界**（S6 回归） | 新 line 首字 `miss = 1` / `ready = 0` · MUST NOT 返回上一条 line 的字 |
| A5-5 | 同 line 内 4 个 lane | 每个 offset 返回各自的字（`lane` 与 line 同源） |
| A5-6 | F 拍 / F+1 | `miss`(F)=0 · `ready`(F)=1 · `data`(F+1)= 请求 lane 的字 |
| A5-7 | flush 后旧 fill 完成 | **无** phantom `ready`（§3.2 的匹配生效） |

---

## 8. 护栏设计（AC-2 / AC-3 · oracle Q4）

`scripts/verify_full_fetch_isolation.sh`：

| 项 | 内容 |
|---|---|
| **判据 1（`portset-eq`）** | 候选 = 运行期发射的 mini 层次化产物里的 `module IfStage` 端口表；**主键 = `__io` 注册序上的有序 `(direction, width)` 序列**（未命名端口的编号随注册序位移 ⇒ 按名字比会脆）；**显式具名端口**（`instr_addr` / `trap_target` / `trap_flush` 等）额外按名比 |
| **判据 1 的基线** | **内嵌手推期望序列**（写法先例 = `verify_hierarchical_rtl.sh` 的 R8/R8′ 内嵌期望集）⇒ ⇒ **MUST NOT** 解析同一产物当基线（出生即绿）· **MUST NOT** 同批新写快照文件（AC-2 明文禁止） |
| **判据 2（白名单）** | full 线 pipeline 顶层 与 共享顶层的 `git diff` ⇒ 只允许 §6 枚举的 hunk（按 `[full-fetch]` 标记计数） |
| **判据 3（共享件零 diff）** | 共享 `IfStage` / 共享 pipeline 顶层的 diff 为空 |
| **发射入口** | 默认 `build/examples/riscv-mini/tb_rv32i_soc --emit-rtl --hierarchical --out $(mktemp -d)`；支持 `RV32I_HIER_EMITTER` 覆盖（先例 = `verify_hierarchical_rtl.sh:65`） |
| **缺二进制** | **fail-closed**（打印 `cmake --build build --target tb_rv32i_soc`）⇒ **MUST NOT** skip（skip = 在未构建 examples 的配置里永不跑 = 零覆盖） |
| **`--self-test` 投毒** | ① 产物里改一个端口位宽 ⇒ 判据 1 必红 ② 删一个白名单 hunk ⇒ 判据 2 必红 ③ 改共享件一行 ⇒ 判据 3 必红 |

**登记面（AC-11 b1 部分）**：`.rddf/checks/guard-reachability.md` + `.github/workflows/ci.yml`（双向 1:1，**且该 job 必须构建 examples**）+ `scripts/product_line_scope.tsv`（14 → 15 行）。

---

## 9. 失败模式清单（实现时逐条对照，按严重度）

| # | 失败模式 | 后果 | 现状/落点 |
|---|---|---|---|
| 1 | `hit` 仍走 `sread` | 跨 line 首字假命中 · `ready=1` 给上一条 line · 不发 AR ⇒ **静默取错指令** | `i_cache_sync.h:159-169` |
| 2 | `data` 仍按当拍 `lane_sel` / `hit` 活 mux | addr 变化时吐新请求的字 / 行旧 lane 新 | `:185-189,295` |
| 3 | AR 载荷不锁存（`ar_addr` 当拍组合） | VALID 期间地址抖动（AXI 违规）+ 锁到新地址 ⇒ 行写错组 ⇒ 该地址永 miss | `:220,252-259` |
| 4 | `fill_target` 的 lane 不锁存 | flush 期间把别的 lane 的字锁进 `miss_data_r` ⇒ F+1 交付错字 | `:239-241` |
| 5 | F 拍 `ready` 不区分「是谁在问」 | flush 后 phantom `ready` + 旧行 `data` ⇒ **错误指令进 IF/ID** | `:291,295` ⇒ §3.2 堵 |
| 6 | 删 `fill_done_r` 却未做 D1 | F+1 对同一行重发 AR ⇒ AR 风暴 / 活锁 | `:216-219` ⇒ §3.1 硬约束 |
| 7 | F 拍 `miss` 留成 `!hit` | `ready=1` 与 `miss=1` 并存；且随读值可见性漂移 | `:292` ⇒ §3.1 ③ |
| 8 | `miss` 不被 `req` 门控 | 空闲/重定向拍 `miss` 恒 1 ⇒ 上层无法当「请求进行中」 | `:292` ⇒ §3.1 ③ |
| 9 | `addr → aread → hit → ready → stall → PC mux` 组合环 | 仿真 `FATAL: Cycle detected` | fork 里 stall 只进寄存器的 `next` |
| 10 | 照抄共享 `IfStage` 的 `instr_ready` 语义 | 拉低 ready ⇒ PC 继续走 + 指令被丢 ⇒ 跑飞 | `:184-190,315,385` ⇒ §4.3 ⑤ |
| 11 | 把 `fill_done_r` 改成 **sticky 电平**「求稳」 | F 之后 `ar_valid` 永久被压 ⇒ 取指死锁 | 禁 |
| 12 | 从设备读通道 tie 0 / 不应答 | `fill_active` 永不消 ⇒ 取指永久冻结（无超时） | 已知边界（b2 的 AC-7 写明后果） |

---

## 10. 不可判项（如实登记，不用别的判据冒充）

| 项 | 为什么不可判 | 处置 |
|---|---|---|
| 产物**字节级** golden | 仓内无基线 ⇒ 同构建比两次恒绿 | 不做；AC-8 登记为未覆盖 |
| mini 的「零行为变化」 | 只能靠 `portset-eq` + 既有测试零 diff + 端口表逐字相等 | 不是字节级等式 |
| fork 与共享件的**内部行为分叉** | 属预期（不是缺陷） | b2 的 AC-10 把它变成可观测判据 |

---

## 11. 落地口径（ADR 未覆盖的空白 · 逐条可裁）

| # | 口径 | 依据 / 理由 | 若被否决的替代 |
|---|---|---|---|
| **OQ-1** | D2 的「接受拍锁存」= **控制信号同快照**，**禁**为字面锁存而把 word 寄存器化 | word 寄存 ⇒ `data`@T+2 ⇒ 违反 D3 / D4（不是取舍问题） | 无可行替代 |
| **OQ-2** | F 拍 `ready` 只给 `fill_index`/`fill_tag` **匹配**的请求（零新端口） | 否则 flush 后 phantom `ready` ⇒ 错误指令进 IF/ID | 新增 `busy = fill_active` 端口（更清楚但冲击端口面，本仓倾向零新增） |
| **OQ-3** | `miss ≡ req & ¬ready`（`req` 门控） | 让上层能把 `miss` 当「本拍请求未完成」；F 拍自动取 0 | 保留 `miss = ¬hit`（上层只能自造状态） |
| **OQ-4** | AR 载荷在 **`ar_valid` 断言拍**锁存（`ar_pending`），不是 `ar_fire` 拍 | `ar_ready` 可延迟 ⇒ VALID 期间地址必须稳定（AXI） | 无（fire 拍锁存 = 协议违规） |
| **OQ-5** | `fetch_stall` MUST 进 `pc_update_en`（与 `stall` 同权，redirect 仍压过） | 共享件里 `instr_ready` 不参与 PC 更新 ⇒ 不补就是「丢指令」 | 无（否则违背三态语义） |

---

## 12. 实施顺序（避免留下编译不过 / 判据不成立的中间态）

⚠️ **顺序按「提交粒度」切**：每个提交 MUST 自身可站住（编译 + 判据 + 锚点同时到位），
否则那一提交的 CI 红 ⇒ ⇒ 「按绿提交分批 push」不成立（critic rev.1 的 R2）。

1. **I-L1 的 ε 改造**（读口 + 控制寄存器 + `fill_done_r` 删除 + AR 锁存 + `ready`/`miss` 口径）**与既有 cache 测试期望值翻转、`include/cpu/AGENTS.md` 口径/自述计数、`ADR-078 §7.3` 同一批**（改实现不改测试 = 必红；文档与磁盘计数不可拆；删 `fill_done_r` 不配 D1 = 活锁）
2. **fork 的取指变体 + full pipeline 变体**（含 §4.3 五个站点）—— ⚠️ **新头 MUST 同批有消费者**（ZERO-DEBT「no orphan」），故同批带最小组件 smoke
3. **AC-4 单测** —— ⚠️ **同批**更新 `CTEST_TOTAL`（若带 `verilator_e2e` / dual macro ⇒ 对应锚点）
4. **AC-5 golden** —— 同上
5. **护栏 + 三处登记**（`guard-reachability.md` / `ci.yml` / `product_line_scope.tsv`）—— 同批
6. **变异**（在**已提交基线**上做；不新增提交）→ **锚点终检 → P2.5 评审 → 验收 → 归档**

---

## 13. P0 实测结论（2026-11-29）

### P0-1（D-6 · fork 实现方式）→ **复制**

| 项 | 结论 |
|---|---|
| 问题 | fork 用「复制 `rv32i_pipeline.h`（1233 行）」还是「模板参数化取指组件」 |
| **结论** | **复制** |
| 依据 | ① 共享顶层把取指组件**硬编码**为 `ch_layer<IfStage>{"if_stage","IfStage"}`（`rv32i_pipeline.h:154`）⇒ 模板参数化**必须改共享文件**；② 而 **AC-1** 要求共享 `IfStage` / 共享 pipeline 顶层的 `git diff` **为空** ⇒ 二者互斥。 |
| 关于「探针实测」 | 该实验的**实验对象本身违反 AC-1**（要改共享件才能做）⇒ 它只能证明「模板参数化不可选」，不改变结论 ⇒ 记为 **形式性偏差**：改善项要求的是「产出事实」，此处产出的事实就是「前提与 AC-1 互斥」。 |
| 顺带产出 | 发射**确定性**已实测（两次 `--emit-rtl --hierarchical` 产物逐字节相同，`top.v` md5 `c17cfd3f…`）⇒ AC-2 类「产物不变」判据有基础。 |
| 风险 | 复制体量 ≈ 1.2k 行 ⇒ 漂移风险由 **AC-3 的白名单**（§6，`[full-fetch]` 锚定）承担；白名单**条数以真实 diff 为准**（当前 §6 写「≥ 4」）。 |

### P0-2（S6 · 跨 line 边界的 `hit`）→ **已完成（在 ADR-079 §7.1）**

实测确认「跨 line 边界首字假命中」⇒ ADR-080 定案形态 ε ⇒ §2/§3 的契约据此写死（不再是「待确认形态」）。
