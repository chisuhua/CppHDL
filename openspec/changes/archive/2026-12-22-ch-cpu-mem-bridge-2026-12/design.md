# Design —— `ch-cpu-mem-bridge-2026-12`

> **权威层级**：ADR-098（Accepted · 2026-12-21）D2 + V2 为**决策权威**；
> `.rddf/improvements/ch-cpu-mem-bridge-2026-12.md` 的「架构依据 / metis 结论」为**实施前置**（已钉死，builder 不重开）。
> 本文件只把已钉死的决策展开成**可实现的形态**（端口面 / 状态机 / 手推表），不改任何决策。

## 1. 组件定位

| 项 | 值 | 依据 |
|---|---|---|
| 组件 | `ChCpuMemBridge<AW, IDW, DW, SW, kWriteCapable>` | ADR-098 D2 |
| 落点 | `include/ch-cpu/core/mem_bridge.h` · namespace `ch::ch_cpu` | ADR-098 D2（bridge 归 `include/ch-cpu`；ch-cache 不认识 CPU profile） |
| 角色 | CPU-profile **从端** ↔ canonical MemMapped **从端**（fabric 侧 master 对它发请求） | ADR-098 D2 |
| 实例数 | 每腿 1 实例（I 腿只读 / D 腿读写） | ADR-098 D2 |
| 零依赖 | 不 include `include/cpu/**`、不 include `include/ch-cache/**`、不 include `interconnect/proto/**` | ADR-096 D1 / ADR-098 D1 |

## 2. 端口面

### 2.1 CPU 侧（flat stream 端口 · 与 `ChCpuCoreT` 的 `d_a` / `d_dw` / `d_r` 同形）

| 端口 | 方向 | 说明 |
|---|---|---|
| `a_in`（`StreamInPorts<PA>`） | in | CPU → 桥：A 请求（payload / valid / ready） |
| `dw.dw_in`（`StreamInPorts<PDW>`） | in | CPU → 桥：DW 写数据 —— **仅 D 腿存在**（I 腿不暴露） |
| `r_out`（`StreamOutPorts<PR>`） | out | 桥 → CPU：R 响应（读 + 写合流） |
| `rst_n` | in | 系统级同步复位（ADR-098 D7） |
| `opcode_err` | out | 违例单拍脉冲（寄存 & `rst_n`） |

**I 腿端口面（钉死）**：`kWriteCapable == false` ⇒ **无 DW 端口**（`ChCpuBridgeDwPort<false, PDW>` 为空 ⇒ 端口面不含 DW），
且 CPU 侧只暴露 `a_in` + `r_out`。

### 2.2 fabric 侧（`canonical::MemMappedSlavePorts<AW, IDW, DW, SW>` · 宿主 `__io` 内）

方向按 ADR-092 D1 / ADR-093 四象限：桥是**从端** ⇒ 请求侧（`rd_req_*` / `wr_addr_*` / `wr_beat_*`）是桥的**输出**，
应答侧（`rd_beat_*` / `wr_resp_*`）是桥的**输入**。

**I 腿 tie 表**（未用写通道）：

| 信号 | 处置 | 值 |
|---|---|---|
| `wr_addr_valid` / `wr_beat_valid` | tie（桥**输出**） | 0 |
| `wr_addr_addr` / `wr_addr_opcode` / `wr_addr_size` / `wr_addr_len` / `wr_addr_burst` / `wr_addr_id` | tie（桥**输出**） | 0（**含 payload** ⇒ 不得残留读请求地址） |
| `wr_beat_data` / `wr_beat_wstrb` / `wr_beat_last` | tie（桥**输出**） | 0 |
| `wr_addr_ready` / `wr_beat_ready` / `wr_resp_resp` / `wr_resp_corrupt` / `wr_resp_id` / `wr_resp_valid` | 未使用**输入** | 由 fabric 侧驱动（桥不读） |
| `rd_beat_ready` / `wr_resp_ready` | 桥**输出** | 按 §7 的捕获窗口门控（I 腿无响应源 ⇒ 空闲拍为 1 = 排空，其余拍为 0） |

## 3. 状态机

| 状态 | 值 | 含义 | 退出条件 |
|---|---|---|---|
| `kIdle` | 0 | 无在途事务 | 接受合法 A ⇒ `kSendRd` / `kWaitDw` |
| `kWaitDw` | 1 | 已接受写 A，等 DW | DW tag 匹配 ⇒ `kSendWrAddr`；违例 ⇒ `kIdle` |
| `kSendRd` | 2 | 读请求已发出，等 `rd_req_ready` | `rd_req_ready` ⇒ `kWaitR` |
| `kSendWrAddr` | 3 | 写地址已发出，等 `wr_addr_ready` | `wr_addr_ready` ⇒ `kSendWrBeat` |
| `kSendWrBeat` | 4 | 写数据已发出，等 `wr_beat_ready` | `wr_beat_ready` ⇒ `kWaitR` |
| `kWaitR` | 5 | 等 fabric 响应 | 捕获响应 ⇒ `kIdle` |

**canonical 写通道顺序（硬约束）**：`MemMappedCore` 的 `wr_beat_ready` 在 `act[master]` 置位前恒 0
（`include/interconnect/core/mem_mapped_core.h` 的 `w_ready = ... select(act[i], rdy_from_route, 0)`）
⇒ ⇒ 桥**必须先发 `wr_addr`、被接受后再发 `wr_beat`**（与 L2 适配器的 WSkid 同源约束）。

**单 outstanding**：任一时刻至多一笔事务在途 ⇒ `a_in.ready = (st == kIdle) & !rd_rsp_valid & !wr_rsp_valid`。

## 4. 映射真值表（显式映射 · 禁按值透传）

CPU profile（ADR-096 D2）⇒ canonical MemMapped（ADR-092 D2a）：

| CPU 侧 | canonical 侧 | 处置 |
|---|---|---|
| `A.opcode = Get` | `rd_req.opcode = kOpGet` | 生成 |
| `A.addr` | `rd_req.addr` | 转接 |
| `A.size` | `rd_req.size` | 转接（首期生产侧恒 `log2(SW)`） |
| — | `rd_req.len = 0` | tie（单拍） |
| — | `rd_req.burst = kBurstIncr` | tie（单拍） |
| `A.tag`（锁存） | `rd_req.id` | 转接（锁存值，非当拍值） |
| `A.opcode = PutFull` | `wr_addr.opcode = kOpPutFull` | 生成 |
| `A.opcode = PutPartial` | `wr_addr.opcode = kOpPutPartial` | 生成 |
| `A.addr` | `wr_addr.addr` | 转接 |
| `A.size` | `wr_addr.size` | 转接 |
| — | `wr_addr.len = 0` · `wr_addr.burst = kBurstIncr` | tie |
| `A.tag`（锁存） | `wr_addr.id` | 转接 |
| `DW.data` | `wr_beat.data` | 转接 |
| `DW.mask` | `wr_beat.wstrb` | 转接 |
| — | `wr_beat.last = 1` | tie（单拍） |
| `rd_beat.data` | `R.data` | 转接 |
| — | `R.mask = 全 1`（读） | 生成 |
| — | `R.mask = 0`（写） | 生成 |
| `norm(rd_beat.resp, rd_beat.corrupt)` | `R.status` | 生成（见 §5） |
| `norm(wr_resp.resp, wr_resp.corrupt)` | `R.status` | 生成（见 §5） |
| — | `R.dst = 0` · `R.opcode = 0` · `R.last = 1` | 生成 |
| `R.bad` | `R.bad` | 生成 = `(status != Okay)` |
| 锁存的 `A.tag` | `R.tag` | **回填**（不取下游 id） |
| — | `R.data = 0` · `R.mask = 0`（写响应） | 生成 |

**`R.tag` 回填（硬约束）**：下游 `rd_beat.id` / `wr_resp.id` **不得**透传给 CPU ——
无 ID 协议恒回 0 ⇒ 透传 ⇒ 失配 ⇒ 死锁。桥只用自己的锁存 tag 回填；下游 id 仅作可选一致性观测，不影响交付。

## 5. `norm(resp, corrupt)` 与 `bad` 恒等式

| `resp` | `corrupt` | `R.status` | `R.bad` |
|---|---|---|---|
| `Okay` | 0 | `Okay` | 0 |
| `Okay` | 1 | `SlaveErr` | 1 |
| `ExOkay` | 任意 | `ExOkay`（原样） | 1（非 Okay 保守处置） |
| `SlaveErr` / `DecErr` / `Retry` / `Denied` | 任意 | 原样 | 1 |

恒等式：`bad == (status != Okay)`；**不得**出现 `bad = 1 && status = Okay`。

## 6. CPU-profile 从端契约（A / DW 时序 · 手推表）

| # | 场景 | 桥的行为 | 观测 |
|---|---|---|---|
| S1 | A 与 DW 同拍（写 · tag 匹配） | 同拍发 `wr_addr` + `wr_beat` | fabric 侧两通道均见请求 |
| S2 | A 先到 · DW 后到（tag 匹配） | A ⇒ `kWaitDw`；DW 到达 ⇒ 发写 | `a_ready` 先拉高；写请求晚一拍 |
| S3 | DW 先到（early-DW） | DW 入 1 深槽（`dw_slot_valid`） | 槽满前无脉冲 |
| S4 | DW 先到 · A 后到（tag 匹配 · 写） | 用槽内 DW 发写（同拍） | 写请求当拍发出 |
| S5 | DW 先到 · A 后到（tag **不**匹配 / A 是读） | 丢弃槽内 DW + 单拍脉冲 | `opcode_err` 1 拍 |
| S6 | 槽已占 · 又来 DW | 丢新 DW + 单拍脉冲 | `opcode_err` 1 拍 |
| S7 | `kWaitDw` 时来异 tag DW | 丢弃 + 单拍脉冲 | `opcode_err` 1 拍 |
| S8 | 读在途（`kSendRd` / `kWaitR`）时来 DW | 孤儿 DW ⇒ 丢弃 + 单拍脉冲 | `opcode_err` 1 拍 |
| S9 | 复位后来 DW | 孤儿 DW ⇒ 丢弃；脉冲被 `& rst_n` 门控 | 复位期间 `opcode_err = 0` |
| S10 | `A.mask`（读）≠ 全 1 | 本地消费（不发事务 · 不等 R）+ 单拍脉冲 | `opcode_err` 1 拍 |
| S11 | 写：`A.mask ≠ DW.mask` | 本地消费 + 单拍脉冲（丢弃配对 DW） | `opcode_err` 1 拍 |
| S12 | 写：`PutFull` 且 `DW.mask ≠ 全 1` | 本地消费 + 单拍脉冲 | `opcode_err` 1 拍 |
| S13 | 表外 opcode（≥ 3） | 本地消费 + 单拍脉冲 | `opcode_err` 1 拍 |
| S14 | `A.len ≠ 0` 或 `A.last ≠ 1` | 本地消费 + 单拍脉冲 | `opcode_err` 1 拍 |
| S14b | `DW.last ≠ 1`（非法帧） | 本地消费（丢弃该 DW · 不发事务）+ 单拍脉冲（沿用 `ChCpuAdapter::slave_forward_out` 的「A/DW 双侧 last」口径）| `opcode_err` 1 拍 |
| S15 | I 腿收到写 opcode | 本地消费 + 单拍脉冲（I 腿只读） | `opcode_err` 1 拍 |

**违例的共同形态（ADR-096 D7 R5）**：**不合成错误应答包**（不发 R）· **不发起事务** · **不等 R** ⇒
CPU 侧等待 R 的场景不成立（真实 CPU 永不产生违例帧；违例仅在测试 DUT 注入时出现）⇒
`opcode_err` 是这类事件的**唯一可观测出口**。

**空闲拍不误报**：`opcode_err` 是**寄存单拍**脉冲（`err_reg`），仅在违例拍置位 ⇒ 空闲拍恒 0。

## 7. 响应合流仲裁（手推表）

R 通道单出口 ⇒ 读响应与写响应合流。**固定优先级：`rd_beat` 优先**；写响应进 1 深保持寄存器。

| 拍 | fabric 输入 | R 输出 | 说明 |
|---|---|---|---|
| N | `rd_beat_valid=1`（`last=1`） | `r_valid=0` | 响应入寄存器 |
| N+1 | — | `r_valid=1`（读） | 读响应交付 |
| N+2 | — | `r_valid=1`（写，若 N 同拍也有 `wr_resp_valid`） | 写响应在读响应交付后的下一拍交付 |

| 拍 | fabric 输入 | 行为 |
|---|---|---|
| N | `rd_beat_valid=1` **且** `wr_resp_valid=1` | 两者分别入读/写寄存器；R 仍**读优先** ⇒ 读先交付，写延后一拍 |
| N | `wr_resp_valid=1` 且 CPU 未 ready（R 被反压） | 写响应保持在寄存器 ⇒ 不丢响应 |
| 空闲 | stray `rd_beat` / `wr_resp`（无在途事务） | `ready` 拉高**排空**，但**不捕获** ⇒ 不误上送（D7 前提：不承诺跨复位区分） |

### 7.1 响应 ready 的捕获窗口（对下游的显式前提）

桥的 `rd_beat_ready` / `wr_resp_ready` **只在「可捕获」（`kWaitR`）或「空闲排空」（`kIdle`）时为 1**，
其余拍恒 0 ⇒ **fabric 保持 `valid`**（标准 valid/ready）⇒ 响应**不会被销毁**。

| 拍 | fabric 输入 | 桥的行为 |
|---|---|---|
| N（末拍 `wr_beat` 握手**同拍**） | `wr_resp_valid=1`（**组合应答**从端，例：wishbone_classic 的 typ=0 ack） | 桥仍在 `kSendWrBeat` ⇒ **不拉高** `wr_resp_ready` ⇒ fabric **保持** valid ⇒ 响应**不被销毁** |
| N+1（`kWaitR`） | 响应仍有效 | `wr_resp_ready=1` ⇒ 捕获 ⇒ 正常交付（读优先 / 写 1 深保持的合流规则不变） |

⚠️ **若下游在末拍 `wr_beat` 握手同拍给出 `wr_resp`，而 fabric 侧又**不保持** `valid`
⇒ 响应被销毁 ⇒ 桥随后在 `kWaitR` **无超时死等** ⇒ ⇒ **对下游的显式前提**：
canonical 从端的写响应 MUST NOT 在末拍写数据握手同拍被**消费掉**（组合应答从端 MUST 保持 `valid`
直到 `ready`）；读方向因 `MemMappedCore` 用寄存器 `act` 门控 `rd_beat_valid` ⇒ 结构上免疫。

## 8. 失败形态

| 事件 | 行为 |
|---|---|
| `rd_beat.last ≠ 1` | **显式失败应答**：`R.status = SlaveErr` · `R.bad = 1` · `R.data = 0` · `R.tag = 锁存 tag` + `opcode_err` 单拍脉冲；**不静默拼接**后续 beat |
| 下游 `resp ≠ Okay` | 原样映射（`R.status = resp` · `R.bad = 1`） |
| `corrupt = 1` 且 `resp = Okay` | `R.status = SlaveErr`（`norm`） |

## 9. 复位行为（ADR-098 D7）

- `rst_n = 0` ⇒ 状态机回 `kIdle` · 锁存字段清零 · early-DW 槽清空 · 读/写响应寄存器清空
  ⇒ ⇒ **R 输出 `valid = 0`**（无陈旧响应上送）。
- **不承诺**跨复位在途事务的区分（系统级同步复位含外部从端 ⇒ 不做区分）。
- `opcode_err` 脉冲被 `& rst_n` 门控 ⇒ 复位期间恒 0。

## 10. 编译期守卫（固定诊断 token · 沿用 ADR-096 范式）

| 条件 | token |
|---|---|
| `SW` 非 2 的幂 / 为 0 | `ch_cpu_sw_pow2_violation` |
| `DW != 8 * SW` | `ch_cpu_dw_width_violation` |
| `IDW < 1` | `ch_cpu_idw_violation` |

## 11. 与护栏 / 登记表的对应

| 义务 | 载体 |
|---|---|
| 字段逐条登记（转接 / 生成 / tie / 拒收） | `.rddf/checks/interconnect-adapter-field-contracts.md`（`core:ch_cpu` 新行） |
| `rst_n` 必需端口登记 + 判别性用例 | `.rddf/checks/input-port-required-registry.md` |
| 零 `include/cpu` 依赖 + `.d` 闭包 | `scripts/verify_ch_cpu_no_cpu_dep.sh`（`tests/test_ch_cpu*.cpp` 已在扫描面） |
| 头自包含 | `scripts/verify_header_self_contained.sh` |
| 端口命名 / 组件命名 | `scripts/verify_port_naming.sh` · `scripts/verify_component_naming.sh` |
| 双后端 + 计数锚点 | `add_dual_backend_test` + `AGENTS.md` 锚点 + `scripts/verify_test_counts.sh` |
| spec delta | `openspec/changes/ch-cpu-mem-bridge-2026-12/specs/ch-cpu-mem-bridge/spec.md`（`## ADDED Requirements`） |

## 12. 非承诺（显式）

- 不做多拍 / burst（`len != 0` 一律拒收）
- 不做多 outstanding · 不做跨族桥接（除本桥这一处放开点）· 不做 `include/ch-cache/**`
- 不改 `ChCpuCore` / `ChCpuAdapter` 的端口面 · 不改 ADR-092/093/094/096/097 正文
- 不承诺跨复位在途事务区分 · 不承诺下游 `id` 与锁存 tag 的一致性（仅可选观测）
