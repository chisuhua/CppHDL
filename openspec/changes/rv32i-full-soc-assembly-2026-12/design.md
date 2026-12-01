# Design: RV32I full 线 SoC 装配（b2 · C-B3）

> **权威链**：ADR-084（D1/D2/D3）> ADR-078（D5/D8）> ADR-079（取指）> 本文。
> 本文只给「**实现必须长成这样**」与「**判据怎么判**」；不引入新决策。

## 1. 拓扑（D-4′ = B 的落地形态）

```
              ┌──────────── fetch 侧（ICacheSync 的 AXI4-full 读通道 11 根）────────────┐
  Rv32iFullPipeline ── instr_addr/instr_data ──▶ ICacheSync ──AR/R(11)──▶ ┐
                                                                          │ 2:1
              ┌──────────── DMA 侧（**本批 tie-off**，C-B4 接入）──────────▶│ TcmAxiPortMux
              │                                                           │
              └───────────────────────────────────────────────────────────┘
                                    ▼ 共享 11 根（只读）
                             TcmAxiSlave(I) ──▶ InstrTCM
                                    ▲ rst_n（与 mux 同窗口）

  D 侧沿用 mini 的形态：DCacheSync ──AXI4 full──▶ TcmAxiSlave(D) ──▶ DataTCM
```

**为什么 mux 在核内而不是 SoC 层**：I-TCM 是**核内**存储（mini 的 D 侧 `TcmAxiSlave → DataTCM` 就在核内）
⇒ I 侧对称放置；且 DMA 的 boot 装载目标是**同一个 I-TCM 实例**（ADR-084 Q0：写目标 I-TCM / 源在外部）⇒ 共口必须在核内。

## 2. `TcmAxiPortMux` 合同（ADR-084 §2.3 的**可执行展开**）

### 2.1 端口面（两主一从）

| 侧 | 通道 | 方向 | 说明 |
|---|---|---|---|
| fetch（m0） | AR/R | in/out | 只读主口 —— 与 `ICacheSync` 的 11 根一一对应 |
| dma（m1） | AW/W/B/AR/R | in/out | 完整主口（本批 tie-off；C-B4 接入） |
| 共享（s） | AR/R/AW/W/B | out/in | 与 `TcmAxiSlave` 一一对应 |

⇒ ⇒ **fetch 侧无 AW/W/B**（`ICacheSync` 只读）；`dma` 侧五通道齐全 ⇒ 共享侧按 **m1 需要**引出五通道。

### 2.2 五条硬约束（逐条可测）

| # | 约束 | 实现要点 | 判据 |
|---|---|---|---|
| ① | **grant 区间 = 首个有效握手 → 完成握手** | 读的完成 = `r_valid & r_ready & r_last`；写的完成 = `bvalid & bready`。**MUST NOT** 用 `w_last`（会丢 B 响应） | 变异 M1：改成 `w_last` ⇒ AC7 必红 |
| ② | **未授予侧双向 mask** | `s_arvalid = grant==m0 ? m0_arvalid : m1_arvalid`；`m0_arready = (grant==m0) & s_arready`（**反向也 mask**） | 变异 M2：只 mask 正向 ⇒ 双 master 幻影握手 ⇒ AC7 必红 |
| ③ | `rst_n`（低有效 · 时钟沿生效） | 全部状态寄存器 `select(!rst_n, <init>, ...)`；**复位优先于所有分支** | `verify_rst_n_wiring.sh` + 本 mux 的复位用例 |
| ④ | **每 burst 轮转** | 完成握手后 `grant` 指向**另一个** master（若其有请求）；否则保持 | 探针：连续两笔请求 ⇒ grant 交替 |
| ⑤ | **停摆上界 ≤ 1 burst** | 核内**无 watchdog** ⇒ 上界由「grant 一旦给出即持到完成」+「burst 长度有限（I-L1 的 `ar_len=3`）」共同保证；被饿死的一侧最多等 **一个完整 burst** | `design.md §2.4` 的推导 + 探针 |

### 2.2b **结构性约束（C1 实测补充 · 拓扑排序的硬约束）**

**数据通道（R/W/B）的 mask MUST 用寄存态 `holder`，MUST NOT 用组合 grant `g1`。**

理由 = 否则**结构上**成环（IR 拓扑排序直接报 `Cycle detected in IR graph`）：

```
ar_valid → pick_m1 → g1 → r_valid(mask) → r_fire → fill_complete
         → ready_now → miss_now → ar_issue → ar_valid        ← 环
```

即：master 的 `r_valid` 若被**组合** grant 门控，master 自己的「miss 判定」就经由
grant 回到自己的 `ar_valid` ⇒ ⇒ 环。**地址通道（AR/AW）用组合 grant 是安全的**：
master 的 `ar_valid` → AR 握手只喂**寄存器**（`ar_active->next`）⇒ 不成环。

⚠️ **语义等价性**：`busy = 1` 时 `g1 == holder` ⇒ ⇒ 改前/改后**逐拍行为相同**
（C1 的 P1–P4 判据零改动、全绿）。

### 2.3 grant 的持有点（承重）

```
grant_next = 完成握手 ? (另一侧有请求 ? 另一侧 : 空)
           : 首个有效握手 ? 请求方
           : grant                       // 空闲时保持（避免抖动）
```

- **「首个有效握手」**：读 = `mX_arvalid & mX_arready`；写 = `m1_awvalid & m1_awready`（fetch 无写）。
- **空闲时保持**：否则同一 burst 的下一个 beat 会换 grant（`ar_valid` 只在首拍握手）。
- ⚠️ **写方向的 grant 必须覆盖 AW→W→B 全程**：`w_last` 不是完成条件；B 握手才是（ADR-084 §2.3 明写）。

### 2.4 停摆上界的推导（无 watchdog 时的唯一保证）

设两侧 burst 长度分别为 `L0`（fetch，固定 4 beat）与 `L1`（DMA，`aw_len+1`）。
grant 持有到完成 ⇒ 被饿死的一侧最多等 **对面一个完整 burst** + 当前 burst 的剩余拍
⇒ ⇒ **上界 = 1 burst**（ADR-084 Q3 的「停摆 ≤ 1 burst」）。
⚠️ 若某侧 burst 中途**永不完成**（从端不应答）⇒ 两侧都冻结 —— 这是 ADR-084 §7 已登记的**已知边界**（无超时）。

### 2.5 为让「串行」**可判定**而加的两条额外约束（**实现侧收敛 · 非 ADR 原文**）

| # | 约束 | 为什么 | 判据 |
|---|---|---|---|
| ① | **地址通道只在 mux 空闲时接新请求**（`busy == false`）| 下游 `TcmAxiSlave` 本就单 outstanding / 读写串行 ⇒ 接了也只能排队；同时消掉「在途期第二笔 AR 穿透到共享侧」这一歧义（否则 grant 语义不再唯一）| P1 / P2（在途期未授予侧 `ar_ready` 恒 0）|
| ② | **同一 master 同拍发 AW 与 AR ⇒ 写优先**（`ar_valid_m1 = m1_ar_valid & !m1_aw_valid`）| DMA 是**单事务启动器**（不会同拍读+写）⇒ 该规则只用于让「误用」有确定行为（AR 延后一拍），不改变正常路径 | P3（同拍 AW+AR 时 `s_ar_valid = 0`）|

⚠️ 这两条**不是** ADR-084 §2.3 的原文约束 ⇒ ⇒ 属**实现侧收敛** ⇒ MUST NOT 被当成「ADR 已覆盖」；
若将来改成「在途期也接新地址」，则 grant 持有点必须重新定义（一个 burst 内可能出现第二笔地址）⇒ ⇒ 属**架构级变更** ⇒ 需回 architect。

## 3. 核装配（`rv32i_full_core_top.h`）

| 组件 | 说明 |
|---|---|
| `Rv32iFullPipeline` | b1 产物（取指 = `FullIfStage`） |
| `ICacheSync` | I-L1；`req` = 流水线的 `instr_req`（**不是** 恒 1 —— 见下） |
| `TcmAxiPortMux` | 2:1 串行 mux |
| `TcmAxiSlave`(I) | 与 `rst_n` 同窗口；`ar_id` 由 mux tie 0 |
| `InstrTCM` / `DataTCM` | 与 mini 同型（`init_words` 可选） |
| `DCacheSync` + `TcmAxiSlave`(D) | 与 mini **逐字同型**（D 侧不改） |

⚠️ **`ICacheSync.req` 的驱动 = `!ext_rst`**（C2 批实测订正 —— 原稿「按本拍有取指请求驱动」**是错的**）：

- **MUST NOT 用「流水线停顿」门控**：停顿（hazard / 访存等待）时当前 line 仍可能 miss
  ⇒ ⇒ 此时 `req = 0` ⇒ **不发 AR** ⇒ 流水线等的那条指令**永远不来** ⇒ ⇒ **死锁**。
- **MUST 在复位期屏蔽**（`ext_rst = 1` ⇒ `req = 0`）：否则装载期就会对「装载前的 I-TCM 内容」
  发 AR ⇒ I-L1 缓存下陈旧 line ⇒ 固件**永远看不见**。
- 「按呈现的地址取指」不会产生 AR 风暴：流水线停顿时 `instr_addr` **冻结**（`pc_update_en`
  含 `fetch_stall`）⇒ 同一 line ⇒ `fill_active` 期间**不会**重复发 AR。



### 3b. C2 批的三个落地选择（**与立项稿的字面差异，逐条登记**）

| # | 立项稿 | 实际落地 | 理由 |
|---|---|---|---|
| ① | I-TCM 未指定类型 | **`DataTCM`**（不是 `InstrTCM`）| `InstrTCM` **没有 AXI 写口** ⇒ ADR-078 D11 / ADR-084 Q0（「DMA 写目标 = I-TCM」）**无落点**；`DataTCM` 有写口 ⇒ C-B4 的 DMA boot 有落点。固件装载（`prog_*`）与 AXI 写**共用**写口 ⇒ 装载优先、AXI 写被背压；装载期（`ext_rst=1`）AXI 路径完全静止 ⇒ 不争用 |
| ② | 「DMA 侧 5 通道**引出为核端口**并 tie 成无请求」| **核内 tie-off，不引成核端口** | 引成端口就得由 SoC 级驱动，而 SoC 级本批**没有 DMA** ⇒ 未驱动的输入端口读到未定义值 ⇒ **零死端口**（ZERO-DEBT）优先。C-B4 接入时改本文件（把 tie-off 换成 DMA 主口驱动） |
| ③ | D 侧沿用 mini（含 MMIO 旁路）| **本批无 MMIO 旁路**（D 侧全走 D-L1 → D-TCM）| full 线**还没有外设**（ADR-078 D8：S4c-2 = DMA boot · S4c-3 = 互连 + L2/DRAM）⇒ 无 MMIO 窗口 ⇒ 无误路由。接外设的批次 MUST 补旁路 + 核级 AXI4-Lite 主口（**不得**复用 mini 的 example-only 头 `axil_mmio_master.h`）|

### 3c. C2 批查出的 **b1 缺陷**（已修复 · 属「实现漏」⇒ 不切角色）

**现象**：核装配后取指拿到 `0x0000_0000` ⇒ 解码成未知 opcode ⇒ 伪 trap ⇒ PC 跑飞
（端到端 smoke 的 `all_nop` 断言抓到）。

**根因**：`FullIfStage` 的 IF/ID 流上装载（站点 ①）只排除了 **`fetch_stall`（= 本拍 `ready=0`）**，
而 I-L1（ε 形态）的契约是 **`data` = `ready` + 1**（ADR-080 D3）⇒ ⇒
**`ready` 上升沿那一拍 `instr_data` 仍是上一条 line 的陈旧值**
（`fill_complete` 那拍 `hit_r` 被屏蔽、`miss_data_r` 要到下一拍才有效）⇒ 装载即注入陈旧指令。

**修法**：站点 ① 的 kill 集 **+ `!ready_d1`**（= 「上一拍请求被接受 ⇒ 本拍 data 与它同源」）。
⚠️ **不用 `advance_d1`**：它还含 `!stall_d1` ⇒ 会让 hazard 释放那一拍多插一拍气泡（那是 skid 的判据，不是流上的）。

**判别力（变异）**：去掉 `!ready_d1` ⇒ 端到端 smoke **红**（`core smoke` 的 `all_nop` 失败）；
b1 的三个测试文件（smoke 5 / A4 8 / A5 10 用例）**零改动全绿** —— 因为它们的 `ready` 序列
从不含「0→1 上升沿 + 装载」（b1 的用例缺口，**如实登记**）。

### 3d. C6 批查出的**第三处发现**：full 线的取指**周期性**停顿（**性能性质 · 非缺陷**）

⚠️ **发现形态**：AC-S4c1b-10（两线行为分叉可观测）的用例初次写成「full 一旦开始取指就
**连续**有效」⇒ ⇒ **实测红** ⇒ ⇒ 逐条从源码重推后**订正**为下述形态 ⇒ ⇒
**手推结论与实测一致**（⇒ ⇒ 说明重推正确、不是「把输出抄成期望」）。

**源码推导**（逐条可核对）：

| 步 | 依据 | 结论 |
|---|---|---|
| ① | `include/cpu/cache/i_cache_sync.h`：`LINE_SIZE = 16` · lane = `addr[3:2]` | 一条 line = **4 条指令** |
| ② | 同上：set index = `addr[10:4]`（`NUM_SETS = 128`） | **顺序**取指时，每条 line 落在**不同的 set** |
| ③ | ② ⇒ 每条 line 都是该 set 的**首次访问** | 每条 line **必然 miss**（2-way 只在绕回 128 条后才命中） |
| ④ | ③ ⇒ 每取 **4 条指令**就要换 line ⇒ 换 line 就要 AR + 4-beat burst | `dbg_id_valid` **每 4 条指令**出现一次 0 |
| ⑤ | mini 线取指 = **TCM 直连**（组合读 ⇒ 零反压） | mini 的 `dbg_id_valid` 灌满后**恒 1**（**零间隙**） |

⇒ ⇒ **可观测形态**：**mini 连续** vs **full 周期性间隙**（实测模式
`0000000001110100000001110100000001110100…` ⇒ 周期 **12 拍 / 4 条指令**）。

⚠️ **性质判定**：这是 **b1 / S4c-1a 的 I-L1 设计**（4 KB · 2-way · 128 set · 16 B line）
对**顺序取指**的**性能**后果（⇒ ⇒ 该 I-L1 对顺序代码**不命中**⇒ ⇒ 缓存无收益），
**不是正确性缺陷** ⇒ ⇒ **不在本 change 的范围**（属 I-L1 容量 / 相联度的设计取舍）
⇒ ⇒ **如实登记**，不擅自改设计。

⚠️ **D 侧未观测**：本用例的程序是**纯 NOP** ⇒ ⇒ **无数据访问** ⇒ ⇒ D-L1 的同类形态
**未被观测** ⇒ ⇒ 不作断言（如实登记）。

### 3e. C6 批**补做**的判据：两线取指分叉的可观测性（AC-S4c1b-10）

⇒ ⇒ 载体 = `examples/riscv-full/tests/test_full_line_fetch_divergence.cpp`
（**4 用例 / 88 断言** · 跨线引用 mini 的核顶层 ⇒ ⇒ **唯一**一处跨线 include）。
⇒ ⇒ 四条判据（D1 分叉逐拍可见 · D2 首个 valid 严格更晚 · D3 停顿形态不同
（mini 连续 / full 周期性间隙 ≥ 2）· D4 同一固件 ⇒ 同一指令流）⇒ ⇒ 期望值
**全部从源码手推**（§3d 的五步推导）⇒ ⇒ **禁抄仿真输出**。
⇒ ⇒ **变异自证**：**M1**（把 I-L1 的地址接成常量 ⇒ ⇒ 永远命中同一条 line ⇒ ⇒
停顿消失）⇒ ⇒ **D3 红**（`gaps == 0 ≥ 2` 失败）· **M2**（把 `icache.req` 接成常量 0
⇒ ⇒ 永不取指）⇒ ⇒ **D1 / D3 / D4 红** ⇒ ⇒ **两条均有判别力、无无效变异**。

## 4. SoC 顶层与构建面

- `rv32i_full_soc_top.h`：接核 + `kFullSocTopPorts`（按实际端口数更新）。
- `examples/riscv-full/CMakeLists.txt`：`tb_rv32i_full`（有 main ⇒ 进运行护栏跟踪集合）。
- `examples/CMakeLists.txt`：`add_subdirectory(riscv-full)`。

## 5. per-line 护栏参数化（AC5）

| 护栏 | 现状 | 本批改法 |
|---|---|---|
| `verify_no_duplicate_rv32i_headers.sh` | 把 `include/cpu/**` 与 `examples/*/src/**` 的同名头当重复 | 按 `.rddf-line.yaml` 的 `members` **分组**：**同线内**同名才红；跨线同名允许（两线各自一份核顶层） |
| `verify_riscv_soc_core_ports.sh` | 只判 mini 的 53 端口表 | 加 `--line <name>` + per-line 期望表（full 线单独一张） |

⚠️ **反向判据 MUST 保留**：分组后若「新线忘了登记 marker」⇒ C1 发现集差异红（不被分组掩盖）。

### 5b. C4 批的**口径订正**（**与立项稿 AC5 的字面差异** · 逐条登记）

⚠️ **立项稿 AC5 写的是「C1/C4/C6 按 marker 分组（同线内同名才红；跨线同名允许）」**
⇒ ⇒ **本批的实现口径与 ADR-078（Accepted）不一致 ⇒ ⇒ 按 ADR-078 执行**，理由三条：

| # | ADR-078 的口径 | 出处 | 为什么与立项稿不同 |
|---|---|---|---|
| ① | 「**C1 无需按产品线分组**；仍需分组的是：**C6**（核自有快照）与 `verify_riscv_soc_core_ports.sh` 的 **V1/V2**」 | ADR-078 D8 / N1 | ADR-078 **AC13** 已判定「full 线的核组件 / 头文件 basename 与 mini 线**全不相同** ⇒ ⇒ C1 判据**天然绿**」⇒ ⇒ C1 的问题是**扫描面**（full 线的头**根本不在扫描面内** ⇒ 「漏检即绿」），不是**分组** ⇒ ⇒ 改法 = **扫描面按 marker 派生**（scope 表「C6 的 per-line 快照 + **扫描面按 marker**」逐字要求） |
| ② | scope 表两行的 `grouped_when` = 「**C6 的 per-line 快照 + 扫描面按 marker**」/「**53 行表的 per-line 版本**」 | `scripts/product_line_scope.tsv` | scope 表是 ADR-078 D8 的**逐个处置登记面** ⇒ ⇒ 它比立项稿的 AC 更具体 ⇒ ⇒ 以它为准 |
| ③ | 「加一条线的成本 = **该线自有文件 + 登记条目（per-line marker）**」 | ADR-078 AC3 / P3 | 「跨线同名允许」会**削弱** ADR-046 D3/D4 的消歧纪律（`-I` 顺序消歧）⇒ ⇒ **不引入**跨线同名豁免 |

⇒ ⇒ **本批的落地口径**（与 ADR-078 逐字一致）：

| 护栏 | 落地 |
|---|---|
| `verify_no_duplicate_rv32i_headers.sh` | ① **C1 / C4 的 example 侧扫描面按 marker 派生**（`examples/*/.rddf-line.yaml` 的 `members:`）**∪** 磁盘实际存在的 `examples/**/src/` ⇒ ⇒ full 线的 8 个头从「结构性不可见」变为**在扫描面内**；② **C6 逐线快照**（`CH_PORT_SNAPSHOTS`：mini 51 / full 32）⇒ ⇒ 两线**互不串扰**；③ **C1b 反向判据**（新增）：未登记进任何 marker 的 example 侧目录 ⇒ **判红 + 点名** ⇒ ⇒ 「新线忘了登记 marker」**既不静默漏检**（扫描面含它）**也不被掩盖**（C1b 点名） |
| `verify_riscv_soc_core_ports.sh` | **逐线参数表** + **`--line <产品线>`** ⇒ ⇒ mini（`examples/riscv-mini/AGENTS.md` · `Rv32iCoreTop` · **53**）与 full（`examples/riscv-full/AGENTS.md` · `Rv32iFullCoreTop` · **34**）**各自**与各自产物比对；**未知线 ⇒ exit 2**（fail-closed） |

⇒ ⇒ ⚠️ **契约表归位**（ADR-077 R3e「契约表跟随被描述的对象」）：
full 线的核端口契约表建在 **`examples/riscv-full/AGENTS.md`**（核的家）⇒ ⇒
SoC 侧只引用 ⇒ ⇒ **不复制第二份**。

⇒ ⇒ ⚠️ **判别力自证**（护栏自带 `--self-test`）：
`verify_no_duplicate_rv32i_headers.sh` 新增 **2 条**用例（㉚ full 线端口面翻转 ⇒ **只**红 full 线；
㉛ 未登记目录 ⇒ C1b 红）· `verify_riscv_soc_core_ports.sh` 新增 **3 条**（P8 full 线基线独立通过 /
P9 两线的核 module 互不串扰 / P10 未知线 fail-closed）⇒ ⇒ **无无效变异**。

## 6. 判据（AC7 的探针）

| # | 场景 | 判据 |
|---|---|---|
| P1 | fetch 单笔 + dma 单笔并发请求 | `grant` **交替**（每 burst 一次切换）；同一时刻**至多一个** master 的 `*_valid` 被转发到共享侧 |
| P2 | 未授予侧持续拉 `arvalid` | 该侧的 `arready` **恒 0**（反向 mask 生效）；授予侧的 `arready` 跟随共享侧 |
| P3 | 写方向 grant 持到 B | `bvalid & bready` 之前 `grant` **不变**（用 `w_last` 实现的变异会提前释放） |
| P4 | 复位中途 | `grant` / 在途标志清零；`rst_n` 释放后能重新工作 |

### 6b. 探针的**实测结论**（C6 批回填 · 逐条对应 AC7 的三项）

判据载体 = `tests/test_tcm_axi_port_mux.cpp`（**4 个 dual pair / 8 用例 / 88 断言** ·
期望值全手推）⇒ ⇒ 每条探针都在**两个后端**（解释器 / Verilog）各跑一遍。

| AC7 项 | 探针 | 实测结论 | 载体 |
|---|---|---|---|
| ① **同一时刻至多一个 master 有 outstanding** | **P1** | 两侧同时请求 ⇒ **该拍恰好一个** `*_valid` 被转发到共享侧；另一侧的 `ar_ready` **恒 0** ⇒ ⇒ 共享侧**只**看到一个 master ⇒ ⇒ 「至多一个 outstanding」成立 | `tests/test_tcm_axi_port_mux.cpp:88`（P1 · 两后端） |
| ② **每 burst 轮转** | **P1** 的 t4 + **P2** 的 t5 | 第一笔给 m0 ⇒ 完成后（`last_m1` 翻转）下一笔给 **m1**；再下一笔回到 **m0** ⇒ ⇒ 轮转成立（**两向**都验） | 同上（P1 t4 · P2 t5） |
| ③ **停摆 ≤ 1 burst** | **P3**（grant 持到完成握手）+ §2.4 的**推导** | grant 在**完成握手**（读 = `r_valid & r_ready & r_last`；写 = `bvalid & bready`）之前**不释放** ⇒ ⇒ 被饿死的一侧最多等**对面一个完整 burst** ⇒ ⇒ 上界 = 1 burst | 同上（P3）+ §2.4 |
| ④（**复位语义**） | **P4** | 在途复位 ⇒ `grant` / 在途标志 / 写模式**全部清零**；`rst_n` 释放后能**重新工作** | 同上（P4） |

⚠️ **第 ③ 项是「探针 + 推导」的合成**：运行期能证的是「grant 持到完成握手」（P3 的实测），
而「上界 = 1 burst」是由该语义 + 「两侧 burst 长度有界」**推导**得出（§2.4）⇒ ⇒
**如实登记**：仓内**没有**「停摆拍数 ≤ N」的直接计时判据 ⇒ ⇒ 该项的证据是
**语义实测 + 推导**，不是独立计时探针。

### 6c. 变异结论（**判别力自证** · C1 批实测 · C6 批回填）

| 变异 | 改法 | 实测 | 命中的判据 |
|---|---|---|---|
| **M1** | `wr_done` 从 `s_b_valid & s_b_ready` 改成 `s_w_valid & s_w_last` | **2 用例红** | **P3** 的 `m1_b_valid == 1`：grant 在 W 末拍就被释放 ⇒ ⇒ B 通道不再被授予 ⇒ ⇒ 「grant 持到**完成**握手」被证伪 |
| **M2** | 去掉 `m0_ar_ready` / `m1_ar_ready` 上的 `g0` / `g1` **反向 mask** | **4 用例红** | **P1 / P2** 各两后端：`m1_ar_ready == 0` 实得 **1** ⇒ ⇒ **幻影握手**（未授予侧的 ready 回送 ⇒ 共享侧误以为两侧都在等）⇒ ⇒ 「未授予侧**双向** mask」被证伪 |

⇒ ⇒ **无无效变异**（两条都把判据从绿转红）⇒ ⇒ P1–P4 **不是恒绿判据**。

⚠️ **C2 批查出的第三处缺陷（不是变异，是集成实测）**：`mux` 的 R/W/B 通道 mask 最初用了
**组合 grant** ⇒ ⇒ 结构上成环（`ar_valid → pick → g1 → r_valid(mask) → r_fire →
fill_complete → ready_now → miss_now → ar_issue → ar_valid`）⇒ ⇒ 修法 = 数据通道改用
**寄存态 `holder`**（`busy = 1` 时 `g1 == holder` ⇒ ⇒ 逐拍行为不变 ⇒ ⇒ P1–P4 判据**零改动**）
⇒ ⇒ 详见 §3c 与 C2 批的提交说明。

## 7. 已知边界（如实登记）

1. **无并发**：mux 是串行的（ADR-084 D1 = B）⇒ 第二笔只能等第一笔的**完成握手**；上界 = 1 burst。
2. **无 watchdog**：从端不应答 ⇒ 两侧冻结（ADR-084 §7 已登记）。
3. **DMA 侧本批 tie-off**：`*_valid` 恒 0 ⇒ mux 的 grant 永远给 fetch（C-B4 才有真实 DMA 请求）。
4. **不经 full 互连**：I/D 两路都直连 TCM（ADR-078 D5）。
5. **`rst_n` 同窗口**：mux / `TcmAxiSlave`(I) / `ICacheSync` 必须同源复位（否则在途标志与锁存不一致 ⇒ 死锁）。

## 8. 实施顺序（每批必须自身可站住）

1. **C1**：`TcmAxiPortMux`（组件 + 判据 P1–P4 + 变异 M1/M2）
2. **C2**：`rv32i_full_core_top.h`（装配）+ 最小 smoke
3. **C3**：SoC 顶层 + 构建面（`CMakeLists.txt`）
4. **C4**：per-line 护栏参数化 + 两处登记
5. **C5**：产物面（`--emit-rtl` + 独立 TB + tsv + 锚点）
6. **C6**：全量回归 + 收口（验收 → 归档）
