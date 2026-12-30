# ADR-098 —— `include/ch-cache` stream-native cache、CPU 内存桥与 `ch-riscv-{mini,full}-soc` 组合

- **Status**: **Accepted**（2026-12-21 用户签批；metis 1 轮已吸收 · oracle 第 1 轮 REJECT → 修订 rev.3 → 增量复审 **APPROVE**（审查域=其他审查，无新 BLOCKER）· critic 第 1 轮 **APPROVE_WITH_CONDITIONS**（mergeable: yes · scope_exceeded: false · 0 BLOCKER · 3 SHOULD_FIX + 2 NIT 已逐条修入））
- **Date**: 2026-12-21
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-096（ch-cpu stream-native 权威 · CPU profile · 复位/陈旧响应契约）· ADR-097（ch-cpu ISA 无关 core + RV32I 适配器）· ADR-092（三族规范模型 / L1 分层）· ADR-093（适配器契约 / V8 跨族桥接延后）· ADR-094（真实协议适配器 / 单拍协议拒收 / §6 错误应答）· ADR-091 D3.1（Bundle 物理表示）· ADR-054（ready 所有权）· ADR-042 D5（顶层端口平铺）
- **关联 change**: `openspec/changes/archive/2026-12-22-ch-cache-stream-native-2026-12/`（**已归档**）· `openspec/changes/archive/2026-12-22-ch-cpu-mem-bridge-2026-12/`（**已归档**）· `openspec/changes/archive/2026-12-24-ch-riscv-mini-soc-2026-12/`（**已归档**）· **补测/收口** = `openspec/changes/archive/2026-12-22-ch-cache-test-gap-closure-2026-12/` + `openspec/changes/archive/2026-12-23-ch-cpu-test-gap-closure/`（**已归档**）
- **AC 映射**: V1 → `ch-cache-stream-native-2026-12`/A1 · V2 → `ch-cpu-mem-bridge-2026-12`/A1–A6 · V3 → `ch-cache-stream-native-2026-12`/A3–A5 + `ch-cache-test-gap-closure-2026-12`/A1–A12 · V4 → **形态②** `ch-riscv-full-soc-2026-12`（approved · change 未 P0）的 **full 部分**（mini 部分 → `ch-riscv-mini-soc-2026-12`/A1–A5）⇒ **V4 整体不可勾选**（分期延后）· V5 → **形态②** `ch-riscv-soc-multiprotocol-2026-12`（approved · change 未 P0）的 **其余 7 协议部分**（AXI4-Lite + APB 两协议面 → `ch-riscv-mini-soc-2026-12`/A2）⇒ **V5 整体不可勾选**（分期延后）· V6 → `ch-riscv-mini-soc-2026-12`/A5 · V7 → `ch-riscv-mini-soc-2026-12`/A8 + `ch-riscv-soc-product-shape-2026-12`/A6/A7 · V8 → **回填已由本治理批 G-1b 执行**（V1–V7 的子项级三态映射 + 「关联 change」指针已落 ⇒ 不再需要 backlog 延后） ⇒ **逐条证据表（V · 承接方 · AC · 复现命令 · 输出摘要 · 结论）见 `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §7.3「逐条验收收口」· AC 标题与 proposal 行号见同文件 §7.6 索引**
- **审稿指针**: `.rddf/reviews/ADR-098-ch-cache-and-ch-riscv-soc.md`
- **与既有 ADR 关系**:
  - 不修改 ADR-092/093/094/095/096/097 正文。
  - **本 ADR 是 ADR-093 V8 / ADR-094 D3「跨族桥接待真实消费者另立 ADR」的落实篇**（反向引用 V8 锚点；不改其正文）：仅对 **CPU-profile(PacketChannel) ↔ canonical MemMapped 的单拍桥**开放；其他跨族桥接仍不承诺，`InterconnectCrossFamilyGuard` 继续禁止隐式跨族连接。
  - ADR-096 D1（`include/ch-cpu/**` 零 `include/cpu/**` 依赖、允许 include `include/interconnect/**` 但**不得** include `interconnect/proto/**`）与 D3（取消 `ch-riscv-full` 核线）不变；本 ADR 的 `ch-riscv-{mini,full}-soc` 是 **SoC 组合档位**，不是第二条核微架构。ADR-096 D4 的内核级复位/陈旧响应契约不变（见 D7）。
- **用户裁决记录（2026-12-21）**: ① 新 stream cache 放 **`include/ch-cache`** 独立目录（避免与 ch-cpu 耦合）；② 首期 core 直接经 bridge 接 cache（不加 InstructionBuffer / StoreBuffer；后续若加，位置在 CPU-profile 侧）；③ 多协议范围 = MemMapped 家族；mini/full 为 SoC 组合档位；cache 只覆盖 RAM 窗口、MMIO 旁路。

---

## 1. 背景与问题

- ch-cpu（ADR-096/097）：stream-native RV32I 核，对外总线面 = CPU-profile PacketChannel（A/DW/R，单拍、单 outstanding、带 tag；**写也等 R**；`len!=0`/`last!=1` 闭集拒收，D5 L1）。当前无 cache（L7）、无预取（L2）、性能非目标。
- 既有 cache（`include/cpu/cache/**`）：AXI4-Full 专用端口 + 旧 `req/ready/rdata/miss` 前端契约，绑定旧 riscv-mini 流水线相位；`include/cpu/**` 冻结（ADR-096 D1）⇒ 不能改造，也不能被 ch-cpu include。
- 通用互连（ADR-092/093/094）：三族规范模型；L1 `MemMappedCore`（M×S 静态窗口译码、多拍 framing、按方向单 outstanding、类模板 helper）；L2 真实协议适配器已覆盖 **9 个 MemMapped 协议**（AXI4-Full、AXI4-Lite、APB、Wishbone classic、Wishbone pipelined、AHB-Lite、Avalon-MM、TL-UL、TL-UH）+ PacketChannel 协议层适配器（TL-C、CHI）+ StreamLink（AXI4-Stream）。跨族桥接首期明确延后（ADR-093 V8），只留禁止隐式跨族连接的类型约束。
- 缺口：① 没有 stream-native、协议无关的 cache；② ch-cpu 的 CPU profile 与 canonical MemMapped 之间没有桥；③ 没有 ch-cpu + cache + interconnect 的 SoC 组合裁定；④ 单拍协议（AXI4-Lite/APB/Wishbone classic/pipelined/AHB-Lite/Avalon-MM/TL-UL，以 ADR-094 D2 表/适配器为准）对 `len!=0` 有显式拒收 ⇒ cache line-fill 若默认 burst 就失去「多协议通用」；⑤ **AHB-Lite 适配器丢弃 `wstrb`（字段契约表登记），仅全宽写** ⇒ RV32I `SB/SH` 在该协议下会整字覆盖；⑥ 复位：`MemMappedCore` 复位清 `act/route`、无 ID 协议响应 id 恒 0 ⇒ 「跨复位迟到响应排空」在既有 `include/interconnect/**` 零改动下无法闭环（见 D7）。
- 既有教训：旧 `ICachePrefetch` / `DCacheWriteBuffer` 只是直通 shim，预取/缓冲状态因零消费者已被删（Zero-Debt）⇒ 首期不得用同名直通壳充当真实缓冲。

## 2. 决策

### 2.1 **D1** —— `include/ch-cache` 独立 stream-native cache 库（canonical MemMapped 双边）

- 新顶层目录 `include/ch-cache/**`，namespace `ch::ch_cache`，`include/ch-cache/AGENTS.md` 为局部权威。**独立实现**；不 include、不复制旧 `include/cpu/cache/**`；旧目录一行不动。
- **依赖方向**：只可依赖 `include/interconnect/canonical/**`、`include/interconnect/window_desc.h`、`include/core/**`、`include/chlib/**`、`include/bundle/**`、`include/utils/**`；**MUST NOT** include `cpu/**`、`ch-cpu/**`、`interconnect/proto/**`、`include/interconnect.h` 聚合头（会拉入 proto）。反向同守：`include/ch-cpu/**`（含 bridge）MUST NOT include `ch-cache/**`（反向扫描只扫 `include/ch-cpu/**`，不误伤合法 include 两者的 SoC/示例）。常驻护栏双向 + `.d` 依赖闭包检查（仿 `verify_ch_cpu_no_cpu_dep.sh`，含 `--self-test` 正反例投毒）。
- **端口视角与类型（钉死）**：canonical MemMapped 的既有承载是平铺端口结构体 + `MemMapped*Signals`（**不是** `ch_stream<T>` bundle）⇒ 直接复用既有类型/信号视图，不新造平行 bundle/流类型；端口结构体位于宿主 `__io`（ADR-093 D1 / ADR-042 D5），`rst_n` 在组件根级。
  - **上游口**（接上游 master / bridge，cache 作从端）：`canonical::MemMappedMasterPorts<AW,IDW,DW,SW>`（宿主侧读 `rd_req_*`/`wr_addr_*`/`wr_beat_*` 输入、驱动 `rd_beat_*`/`wr_resp_*` 输出，经 `mem_mapped_master_in/out`）。
  - **下游口**（接 fabric `MemMappedCore` 的从信号，cache 作主端）：`canonical::MemMappedSlavePorts<AW,IDW,DW,SW>`（宿主驱动请求输出、读响应输入，经 `mem_mapped_slave_in/out`）。
  - 命名口径：上游/下游（不再用「CPU 侧」指 cache 上游）。
- **首期交付形态**：`ChStreamICache`（I 腿，只读）与 `ChStreamDCache`（D 腿，读写）两个组件（可共享配置与内部 helper）。I-cache 上游若收到写请求（正常不会）按**显式失败应答**（收 `wr_addr` + 排空 `wr_beat` 至 `last`，回保持型 `wr_resp` `SlaveErr`，id 回显）；其 `ch_out` 一律无条件驱动，不得悬空（tie 值登记字段契约表）。
- **首期宽度 / 容量 / 几何**：**首期 `static_assert(DW == 32 && SW == 4)`（固定 token `ch_cache_width_violation`；位段公式只在该宽度下成立）**；后续泛化须把字选/字节位段改为 `log2(SW)` 并补负例。默认几何沿用旧 cache（4KB / 2-way / 16B line / 128 sets；`SETS = CAPACITY/(ASSOC*LINE_SIZE)`，`BEATS_PER_LINE = LINE_SIZE/(DW/8)`）；`CAPACITY/ASSOC/LINE_SIZE` 模板参数带**固定诊断 token 的 `static_assert`**（`ch_cache_cap_pow2_violation` / `ch_cache_assoc_violation` / `ch_cache_line_violation` / `ch_cache_strb_width_violation`（`STRB_W == DW/8`）/ `ch_cache_window_violation`（`window_is_valid`、`window_fits`、`WINDOW.size >= LINE_SIZE`））+ 编译负例 TU ×N + 正例对照（范式同 ADR-096 V2 / ADR-094 D3）。地址位段公式（`offset=[OFF_BITS-1:0]`、`index=[OFF_BITS+IDX_BITS-1:OFF_BITS]`、`tag=[AW-1:OFF_BITS+IDX_BITS]`、字选 `addr[OFF_BITS-1:2]`、字节道 `addr[1:0]`）写入 `include/ch-cache/AGENTS.md` 与 change design。
- **首期策略**：**write-through + write-no-allocate**（写 miss 不分配；读 miss 分配/填充；无 dirty 位、无写回 eviction）；替换策略 = 优先 invalid way，两路都 valid 时 1-bit 轮换指针；字节道由 `wstrb` 承担、按 `wstrb` 合并。
- **写语义（write-through）**：写命中/写透传都发出下游 `wr_addr` + `wr_beat` 并**等 `wr_resp`**；仅当 `resp == Okay && !corrupt` 时按 `wstrb` 合并更新命中行（未选道保持）；**写命中遇任何非 Okay / `corrupt` ⇒ 必须失效命中行**（写 miss 不分配）；错误按 `norm` 映射回上游。
- **读 miss fill（原子提交）**：`BEATS_PER_LINE` 次单拍读（D5）；**填充开始即把选中的 victim 标记为无效**（旧有效行在填充期间不得再命中）；数据写入整行临时缓冲，**全部 beat 成功后才一次性提交** data/tag/valid；**任一拍 `resp != Okay || corrupt` ⇒ 中止后续 beat（不再发起）、不提交、victim 保持无效、错误按 `norm` 映射回上游**；后续同址读重新 fill。不得逐拍直接写 victim 造成「旧 tag + 新旧混合数据」的有效行。
- **请求支持集（窗口内）**：`opcode ∈ {Get, PutFull, PutPartial}`、`size == log2(DW/8)`、`len == 0`、`burst == INCR`；其余在窗口内按 ADR-094 §6.4 形态显式失败应答（读：`len+1` 拍 `SlaveErr`、末拍 `last=1`、id 回显；写：排空 `wr_beat` 至 `last` 后保持型 `wr_resp` `SlaveErr`、id 回显）；不得静默丢弃/截断。（窗口外旁路请求原样透传、不审判。）
- **单 outstanding 口径**：每个 cache 实例**读/写合计单 outstanding**（任一在途时另一方向与新的上游请求 `ready=0`；fill 期间不接收新上游请求）。下游亦按方向单 outstanding（canonical cap），fill 只用读方向、写穿只用写方向。
- **id / 陈旧响应**：上游请求 `id` 锁存并在响应 `rd_beat_id`/`wr_resp_id` 回填（ADR-094 §6.4 ③ 不变）；**不得依赖下游 `id` 判陈旧**（无 ID 协议如 AXI4-Lite 恒 0）。**跨复位在途事务排空不属本 SoC 契约**（见 D7 系统复位契约）；组件级须保证「无在途时 stray 响应按 `ready` 排空丢弃、不上送、不卡死下游」，但不承诺复位后新事务与旧响应可区分（无 ID 协议不可能）。
- **窗口旁路**：cache 持有静态可缓存窗口（`WindowDesc`，对齐/非重叠/在地址域内/`size >= LINE_SIZE` 编译期 `static_assert`）；窗口内过 cache，**窗口外地址透明旁路（不分配、不填充，请求 1 笔原样透传）**供 MMIO/设备；窗口外 fabric 返回的 `DecErr` 原样返回上游、不得缓存。**cache 窗口 MUST 是 fabric `WindowTable` 某个窗口的子集或相等**，在 SoC 装配处 `static_assert` 校验。低两位：cache 按 `addr[AW-1:2]` 索引字（忽略 `addr[1:0]`），写按 `wstrb` 合并；旁路保留原始 `addr`（含 `addr[1:0]`）与 `wstrb`/`size`。
- **复位/流纪律**：根级 `rst_n` 同步清空（有效位/tag/在途状态）；`valid` 不组合依赖 `ready`（给可机判 fanin 判据，仿 ch-cpu）；不得用无 `rst_n`/无 flush 的 `chlib` pipe 承载会被复位作废的 token；**不得把 valid 位存进无复位的 `ch_mem`**（用可复位 `ch_reg` 位向量或等价结构，保证一次同步清空，不做 256 拍扫描）；`rst_n=0` 期间上游响应 `valid=0`。

### 2.2 **D2** —— `ChCpuMemBridge`：唯一的 CPU-profile ↔ canonical MemMapped 桥

- **归属**：bridge 归 **`include/ch-cpu`**（ch-cpu 允许 include `include/interconnect/**` 但不含 `proto/**`，ADR-096 D1），放 `include/ch-cpu/core/mem_bridge.h`（最终文件名由 change 定），namespace `ch::ch_cpu`，组件名 `ChCpuMemBridge`。`include/ch-cache` **不**认识 CPU profile；bridge 是**唯一**理解 CPU profile 的地方。
- **实例与端口（方向钉死）**：**每腿一个实例（共 2 个：I 腿只读、D 腿读写）**（不得 1 个共享 bridge —— 会破坏「每腿单 outstanding」前提）。
  - CPU 侧：A/DW 为**输入**（接 `ChCpuCore` 的 `StreamOutPorts<ChCpuAddrPayload<…>>` / `StreamOutPorts<ChCpuDataPayload<…>>`），R 为**输出**（接 `StreamInPorts<ChCpuRspPayload<…>>`）。
  - fabric 侧：`canonical::MemMappedSlavePorts<AW,IDW,DW,SW>`（宿主驱动 `rd_req`/`wr_addr`/`wr_beat` 出、读 `rd_beat`/`wr_resp` 入）。
  - **I 腿特化**：I 腿无 DW 通道 ⇒ I 腿 bridge 为**只读实例**（`kWriteCapable = false`：只有 A→`rd_req` 与 `rd_beat`→R；W 侧 `wr_addr_valid`/`wr_beat_valid` 恒 0、`wr_resp_ready` 等未用输入/输出按字段契约表 tie 常量，全部 `ch_out` 无条件驱动、不得悬空）；D 腿为读写实例。两实例共用同一组件模板。
  - **`opcode_err` 汇总**：bridge 输出自身 `opcode_err`（寄存单拍 `& rst_n`）；SoC 顶层 `opcode_err = core.opcode_err | I-bridge.opcode_err | D-bridge.opcode_err`（或按 change 设逐源 obs 口；不得悬空）。
  - bridge 在 SoC 内取代 `ChCpuAdapter` 的位置（SoC 顶层不再暴露 A/DW/R 平铺标量面）；既有 `ChCpuAdapter` 与 `examples/ch-riscv-mini` 保持不动。
- **模板参数**：`AW/IDW/DW/SW` 与所接协议 canonical 类型同源（**per-protocol IDW**，见 D3 能力矩阵）；`DW == 8*SW` 等固定 token 断言沿用 ADR-096 既有编译负例范式。
- **映射表**（CPU-profile A/DW/R ↔ canonical MemMapped；**显式映射、禁止按值透传**，逐行登记 `.rddf/checks/interconnect-adapter-field-contracts.md` 并绑定捕获测试名）：

  | CPU profile（ch-cpu，ADR-096 D2） | canonical MemMapped（ADR-092 D2a） |
  |---|---|
  | `A.opcode = Get`（读；`A.mask` 全 1） | `rd_req`：`opcode = kOpGet`，`addr = A.addr`，`size = A.size`（首期 = log2(SW)），`len = 0`，`burst = INCR`，`id = 锁存的 A.tag` |
  | `A.opcode ∈ {PutFull, PutPartial}` + `DW`（同 tag 齐备） | `wr_addr`（`opcode = kOpPutFull/kOpPutPartial`、`addr = A.addr`、`size = A.size`、`len=0`、`burst=INCR`、`id = 锁存的 A.tag`）+ `wr_beat`（`data = DW.data`、`wstrb = DW.mask`、`last = 1`） |
  | `rd_beat`（单拍） | `R`：`data = rd_beat.data`、`mask = 全 1`、`status = norm(rd_beat.resp, rd_beat.corrupt)`、`bad = (status != Okay)`、`tag = 锁存的 A.tag`、`dst = 0`、`opcode = 0`、`last = 1` |
  | `wr_resp` | `R`：`data = 0`、`mask = 0`、`status = norm(wr_resp.resp, wr_resp.corrupt)`、`bad = (status != Okay)`、`tag = 锁存的 A.tag`、`dst = 0`、`opcode = 0`、`last = 1` |

  - **`norm(resp, corrupt)`**：`resp == Okay && corrupt ⇒ SlaveErr`；其余 `resp` 原样（`ExOkay`/`Retry`/`Denied` 等按 `!= Okay` 判 bad）⇒ 恒有 `bad == (status != Okay)`（CPU profile 不变式），不得出现 `bad=1 && status=Okay`。**`ExOkay` 按非 Okay 处置**（保守；当前 interconnect 无生产者/消费者），实施不得另写分支把它当 Okay。
  - **`tag` 回填**：由 bridge 锁存的 CPU 请求 tag 生成（读取 `A.tag`，写取 `A.tag`/`DW.tag` 一致性校验后的值）；下游 `rd_beat.id`/`wr_resp.id` 仅作可选一致性观测，**不得**直接把下游 id 透传回 CPU（无 ID 协议恒 0 会失配死锁）⇒ V2/V3 须含 id=0 下游（AXI4-Lite）路径。
- **CPU-profile 从端契约（对齐 ADR-096 D2/D7 R5/R6）**：
  - A/DW 可同拍/先后；**early-DW 1 深暂存槽**（DW 先到暂存）；孤儿 DW（异 tag / 复位后）丢弃 + **寄存单拍观测脉冲**（`& rst_n`）；A 与 DW 同 tag 齐备**才**发下游 `wr_addr`/`wr_beat`；半笔写随共享 `rst_n` 同步清空。
  - `A.mask` 读必须全 1、写必须与 `DW.mask` 一致；`A.size == log2(SW)`、`len == 0`、`last == 1`、`A/DW/R` 强制字段（`dst`/`opcode`/`last`）合法；表外 opcode / 非法帧按 ADR-096 D2/D7 R5 本地消费（不发起事务、丢配对 DW、不等 R、`opcode_err` 寄存单拍 `& rst_n`，空闲拍不误报、无假握手死锁）。
  - 读响应与写响应合流到单一 R：每腿单 outstanding 正常不并发；若同拍均到达须显式仲裁/保持（不丢响应）。`rd_beat`/`wr_resp` 若违反桥发出的单拍契约（`last != 1` 等）按显式失败/观测处理，不静默拼接。
- **复位**：与 SoC 共享系统级同步 `rst_n`（D7）；`rst_n=0` 期间 R 输出 `valid=0`、内部暂存清除；不承诺跨复位在途事务区分（D7 前提：外部从端同复位且不补送旧响应）。
- **跨族边界**：只放开 **CPU-profile(PacketChannel) ↔ MemMapped 单拍** 这一条显式桥；不得据此放行其他隐式跨族连接（`InterconnectCrossFamilyGuard` 不变）。
- **组装顺序**：`ch-cpu core → ChCpuMemBridge → (ChStream*Cache) → MemMappedCore → L2 proto adapter → 顶层平铺端口`。ch-cpu 不 include ch-cache，ch-cache 不 include ch-cpu。

### 2.3 **D3** —— SoC 组合：`ch-riscv-mini-soc` / `ch-riscv-full-soc` 是组合档位，不是两条核

- **共享同一条核**：两者共用 `include/ch-cpu`（ADR-096/097）同一 stream-native RV32I 核，不复制微架构、不分叉 core 代码。**结构判据**（护栏/测试，因既有 `verify_interconnect_protocol_isolation.sh` 不扫 `examples/`）：全仓仅一个共享 SoC core 组件定义（mini/full 仅由模板参数/配置区分 cache 有无）；每个协议薄 wrapper 内**不得**实例化 `ChCpuCore` / `MemMappedCore` / cache，只含对应协议 adapter + 顶层端口（+ 协议专属能力门，见 AHB-Lite 行）。
- **共享 SoC core 落点（钉死）**：唯一的共享 SoC core 头放 **`examples/ch-riscv-soc-common/`**（非产品线目录，登记 `examples/.non-product-lines`；**不建 `src/` 子目录**以避开 `verify_no_duplicate_rv32i_headers.sh` C1b）；它可 include `ch-cpu` + `ch-cache` + `interconnect`（是唯一同时认识三者的组装层）——两示例以相对 include（先例：`examples/riscv-full-soc/src/rv32i_full_soc_top.h` include `../../riscv-soc/src/soc_trace_counter.h`）或 CMake include 路径引入；**不建 `include/` 新库目录**（避免落进 `verify_example_only_headers.sh` 的公开面语义）〔**2026-12-23 · ADR-099 Amends ①**：该半句限定为「**SoC 组装层**」；片上设备库 `include/ch-dev/**` 为 ADR-099 D4 新开的例外〕。mini/full 两示例各自只含协议薄 wrapper（同参实例化对应 adapter 与顶层端口）+ TB，不复制 SoC core。
- **参数面（per-protocol）**：共享 SoC core（`ch-cpu` 核 + 同参 bridge/cache/`MemMappedCore`）以 `ChCpuCoreT<Rv32iIsa, AW, IDW, DW, SW>` 与同参组件实例化；协议薄 wrapper 内的 adapter 亦按同一组 `AW/IDW/DW/SW` 实例化；**`IDW` 取所接协议 canonical IDW（见能力矩阵）**，装配处 `static_assert` 类型一致（bridge/cache/fabric/adapter 的 canonical 端口类型必须同一组 `AW/IDW/DW/SW`）；`AW=32, DW=32, SW=4`；`IDW=1` 的协议变体须补 tag 回绕（正常事务 2 值循环）用例。首期协议全为单拍全宽：`size=log2(SW)`、`len=0`、`burst=INCR`。
- **`ch-riscv-mini-soc`**（最小档）：`ch-cpu core` + I/D 腿 `ChCpuMemBridge` + `MemMappedCore<M=2, S=N>` + 每从口一个 L2 协议适配器；**无 cache**。
- **`ch-riscv-full-soc`**：mini 档 + I/D `ChStream*Cache`（D1；位于 bridge 之后、fabric 之前，每腿一套）+ `MemMappedCore` 多从口窗口（RAM + MMIO 等；每从口各自适配器/从端）+ 协议适配器。
- **拓扑**：`WindowTable` 要求窗口数 == 从口数（`S`）。首期端到端示例以 **`S=1`（单 RAM 窗口）** 为准；**须另有一个 `S=2`（RAM + MMIO）full SoC 微程序用例**验证第二窗口旁路/不分配/不填充/错误原样返回与窗口子集 `static_assert`；`S>=2` 时**每个从口各自拥有自己的下游端口/适配器/从端**，不做「多窗口共享单 adapter」的隐式复用。
- **顶层端口**：SoC 对外的协议引脚 = `XxxSlavePorts`（宿主驱动外部从端：`awvalid` 等 `ch_out`），经对应 L2 adapter 的 `slave_in`/`slave_out` + `MemMappedSlaveErrGate` 接 `MemMappedCore` 从口；顶层端口平铺（ADR-042 D5）、`rst_n` 根级；共享 SoC core 只暴露 canonical MemMapped 边界（**不含任何协议分支/协议字段**）。多协议 = 共享 SoC core + 每协议薄 wrapper（只实例化对应协议 adapter + 顶层端口 + 必要协议专属能力门）。
- **首期协议能力矩阵（9 个 MemMapped 家族，canonical IDW / 字节写选通 / 首期能力）**：

  | 协议 | canonical IDW | 字节写选通（wstrb） | 首期 SoC 能力 / 限制 |
  |---|---|---|---|
  | AXI4-Full | 4 | wstrb 转接 | adapter 上限 = 单拍 + INCR/FIXED burst；**首期 SoC 只发单拍（`len=0`）**；SB/SH 支持 |
  | AXI4-Lite | 1 | wstrb 转接 | 单拍；id/len tie 0；SB/SH 支持 |
  | APB | 1 | pstrb↔wstrb | 单拍；共享总线两相；SB/SH 支持 |
  | Wishbone classic | 1 | sel↔wstrb | 单拍；SB/SH 支持 |
  | Wishbone pipelined | 1 | sel↔wstrb | 单拍按序；SB/SH 支持 |
  | **AHB-Lite** | 1 | **无（适配器丢弃 wstrb）** | **受限：仅全宽写**。`PutPartial` / 非全 1 `wstrb` 在**该协议薄 wrapper 的协议专属能力门**（不修改 `include/interconnect/**`、不进共享 SoC core）拦截 ⇒ 按 ADR-094 §6.4 回保持型 `SlaveErr`（排空 `wr_beat` 至 `last`、id 回显）且**不发起 AHB 总线事务**；**RV32I SB/SH 不支持（显式失败，不得整字覆盖）**；能力门处置行登记字段契约表 + 测试 |
  | Avalon-MM | 1 | byteenable↔wstrb | 单拍；SB/SH 支持 |
  | TL-UL | 4 | a_mask↔wstrb | 单拍；SB/SH 支持 |
  | TL-UH | 4 | a_mask↔wstrb | adapter 上限 = 多拍 Get/Put；**首期 SoC 仅发单拍（`len=0`）**；SB/SH 支持 |

  - **显式边界**：若需要 AHB-Lite 支持完整 RV32I 字节/半字写，必须另立 AHB 窄写/RMW 方案并调整范围（不在本 ADR；非目标）。9 协议宣称的是「接口/装配可用 + 上述能力」，不得把「单拍兼容」当「完整事务语义兼容」。
- **首期交付面**：9 协议薄 wrapper 均做**装配/emit smoke + 单读写 smoke**；**SB/SH 判据**：wstrb-capable 8 协议验证读回 + 邻字节保持；AHB-Lite 验证显式 `SlaveErr` + 零总线写；**端到端**（官方 riscv-tests 子集 + 手推微程序）至少覆盖 **AXI4-Lite**（无 ID 路径）与 **APB**（共享总线两相）两个参考协议；其余 7 协议的官方镜像端到端延后项须在 change 显式登记（不得无声降级为未做）。TL-C / CHI（PacketChannel 家族通道视图/一致性；ADR-096 D2 明文 CPU profile 不可混接）与 AXI4-Stream（StreamLink 非内存总线）**不宣称支持**；同族跨协议突发/窄传转换非目标（ADR-094 D3）。
- 示例/顶层形态遵循 ADR-095 D1 轻量形态（设计头无 main + TB 有 main），目录名由 change 定（暂定 `examples/ch-riscv-mini-soc` / `examples/ch-riscv-full-soc`；与旧线 `examples/riscv-*` 及已取消的 `examples/ch-riscv-full` 不重名/不恢复）；**不建 `examples/**/src/` 子目录**（避开 `verify_no_duplicate_rv32i_headers.sh` C1b；若确需 `src/`，按 ADR-096 D3 先例同 change 登记处置）；既有 `examples/ch-riscv-mini` 保持不动。SoC 顶层观察口沿用 `obs_pc`/`obs_instret`/`fetch_err`/`data_err`/`opcode_err` 口径（`opcode_err` 汇总 D2），官方镜像复用既有 images（`examples/riscv-mini/tests/riscv-tests/images/`，ADR-096 D3），`tohost` 观测 = 对 `0x8001_0000` 的 store 事件。

### 2.4 **D4** —— 首期不经 InstructionBuffer / StoreBuffer

- 首期组装路径固定 **`core → bridge → (cache) → fabric`**；不新增 InstructionBuffer、StoreBuffer 或同级缓冲模块，也不得以旧名直通壳冒充。
- 理由：ch-cpu `ChFetchUnitT` / `ChDataUnitT` 已是单 outstanding FSM（`served_valid`/`last_pc`；`SendA→SendDW→WaitR`），stream 反压即等待（ADR-096 D5 L2/L3 性能非目标）。StoreBuffer 会引入 load-after-store 转发/顺序、MMIO 不可合并、写错误晚到 vs L4（bus error 不入 ISA）、trap/flush 在途写、单 outstanding/tag 假定破坏。InstructionBuffer/预取会越出 RAM 窗口触碰 MMIO 读副作用、需抑制预取错误、重定向丢弃依赖 L6、且缺少 cacheable/device 属性。
- **后续若加**：放 **CPU-profile 侧（`include/ch-cpu` 内）**，对外仍是同一 A/DW/R 契约（bridge/cache/SoC 接口不变）；必须带 `rst_n`/flush 清空、`valid` 不组合依赖 `ready`、陈旧响应按 tag/地址丢弃；**另立 ADR**。cache 内部 next-line 预取同属后续项，且需先有可缓存/设备窗口策略（D1 已留窗口旁路）。
- **`stream_ready_ownership` R8b**：`include/ch-cache/**` **不纳入** R8b 发现器（scope 锁 `include/interconnect/**`，与 ADR-096 对 ch-cpu 的结论同型）；其 ready 所有权由组件级 `valid` 不组合依赖 `ready` 判据 + 反压用例覆盖；若要扩发现器需另开 change 并 `--self-test`。

### 2.5 **D5** —— line-fill 首期单拍；burst 后续按能力 fail-closed

- 首期 cache line-fill 采用**单拍事务**（canonical `len = 0`；每 line 以 `BEATS_PER_LINE` 次单拍读回，地址 = line base + k*(DW/8)，`opcode=Get`、`burst=INCR`、`size=log2(DW/8)`）⇒ 对 9 个 MemMapped 协议**接口通用**（单拍协议对 `len != 0` 的既有拒收不得被触发）；注意「接口通用」不等于「每协议功能等价」（AHB-Lite 写限制见 D3 矩阵）。
- burst fill 延后；若引入，必须由**协议能力 trait + 装配期 `static_assert` fail-closed** 约束（复用 `canonical::MemMappedBurstSupport` 固定 token `interconnect-burst-single-beat`，仅 burst-capable 协议可装配），不得静默降级或依赖运行期丢弃。ADR-094 D3 的单拍协议拒收不变。
- **写路径**：cache 必须消费 fabric 侧 `wr_resp` 并映射上游响应；`resp != Okay` / `corrupt` 须按 D2 `norm` 映射；不得照搬旧 D-cache「无 B 通道、不等写响应」的端口形态。

### 2.6 **D6** —— 边界、登记与护栏

- **非承诺**：cache 一致性、多核、多 outstanding/乱序、写回（dirty eviction）、WRAP、CDC；ch-cpu 既有边界（无 MRET/中断/CLINT、L5 单后端）不因本 ADR 改变；full SoC 若接 MMIO 外设仅 polling 语义（不宣称中断）；不恢复 ADR-096 D3 取消的「full 核」；**SoC 级 CPU-only 复位（fabric/外部从端不复位且保留在途事务）不在契约内**（D7）。
- **保护面（基线 commit 零 diff）**：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`include/chlib/**`、`include/core/**`、`src/**`、既有 examples（含 `examples/ch-riscv-mini`）、ADR-092/093/094/095/096/097 正文。允许：新增 `include/ch-cache/**`；`include/ch-cpu/**` 新增 bridge 文件与 `include/ch-cpu/AGENTS.md` 文档同步；新 examples；新测试/护栏/文档。〔**2026-12-23 · ADR-099 Amends ⑦**：增列 `include/ch-dev/**`（片上设备库 · `ch::ch_dev`）〕〔**2026-12-30 · ADR-104 Amends ②**：增列 `include/ch-verif/**`（测试侧验证库 · `ch::ch_verif` · 非 synthesizable · 不产生硬件节点 · 不进 RTL 产物面）〕
- **字段契约 / canonical 字段表**：本 ADR **不新增 MemMapped canonical 字段**（复用既有 profile，不改 `interconnect-canonical-fields.md` 主表）；bridge/cache（及 AHB 能力门）的 tie/转接/生成/拒收逐行登记 `.rddf/checks/interconnect-adapter-field-contracts.md`（每条绑定真实 Catch2 捕获测试名 + 改错必红变异），其**「协议」列用 `core:ch_cpu`（bridge）/ `core:ch_cache`（cache）**（AHB 能力门行归 `ahb_lite`）；`scripts/lib/interconnect_field_contracts.py` 的捕获测试扫描面扩展到 bridge/cache/SoC 测试文件并配 `--self-test`（先例 ADR-096 D2）。
- **护栏 / 登记**：新 ch-cache 双向零依赖护栏 + `.d` 闭包（含 `--self-test`）登记 `ci.yml`、`.rddf/checks/guard-reachability.md`、根 `AGENTS.md` §护栏索引；`include/ch-cache/AGENTS.md`、`include/ch-cpu/AGENTS.md`、`include/AGENTS.md` 同步（注意 `verify_agents_size.sh` 体积上限）；带 `rst_n` 的新组件（bridge/cache/SoC 顶层）在 `.rddf/checks/input-port-required-registry.md` 登记 `rst_n` 行 + 判别性用例指针（该表只收 `rst_n` 永久复位 / `strbe` 写入放大两类风险，普通 canonical 输入端口不登记）；测试注释勿写带 `rst_n` 组件类名（`verify_rst_n_wiring.sh` 文本判据）；若新增地址常量同步 `address-map-sites.tsv`；新示例登记 `CH_TRACKED_EXAMPLE_TARGETS` / `examples/.non-product-lines` / `examples-rtl-sim-exclusions.tsv` / emit smoke 护栏 / `runtime-budget-registry.tsv`；测试计数锚点变更显式同步。
- **交付标准**：本 ADR 定义架构契约；实施/测试/验收由 planner 依据本 ADR 立项的 change 承担；本 ADR 不创建 openspec change（architect 不立项）。

### 2.7 **D7** —— SoC 级复位契约（**显式裁决**）：系统级同步复位

- **问题**：`MemMappedCore` 在 `rst_n` 时清 `act/route`（`mem_mapped_core.h` 的 `setn(..., rs=!rst_n)`），且响应只按 `route` 选路、**不按 id 匹配**；无 ID 协议（AXI4-Lite/APB/WB×2/AHB-Lite/Avalon/…）响应 `id` 恒 0。因此若 SoC 只复位 CPU 侧而 fabric/外部从端保留在途事务，旧响应在新事务建立后会被当作新事务响应（贴上新 CPU tag ⇒ 错误数据），或在新事务前永远排不掉（Core 仅 `act` 所有者向下游回 `rd_beat_ready`）。在**不改 `include/interconnect/**`** 的前提下，这一点无法闭环。
- **裁决（方案 3）**：**SoC 顶层 `rst_n` = 系统级同步复位**。SoC 内全部组件（core/bridge/cache/`MemMappedCore`/adapter）与**外部协议从端**共享同一 `rst_n`；复位时**全部端点放弃在途事务**，外部从端**不得在复位后补送旧响应**（协议规范通常要求复位后 VALID=0；示例 TB 的从端模型与 SoC 共接同一 `rst_n` 并被复位）。⇒ SoC 内部不存在跨复位的陈旧响应，`MemMappedCore`/L2 既有复位行为安全。
- **与 ADR-096 D4 的关系（不冲突，显式说明）**：ADR-096 D4 约束的是 **ch-cpu 内核自身**对 fabric 迟送旧 R 的丢弃行为（tag 匹配 + `r_ready` 常 1 排空）与 `next_tag` 不随 `rst_n` 清零；**内核契约不变**，独立使用 `ch-cpu`（如 `examples/ch-riscv-mini` 的 TB）仍按 D4 测「复位后陈旧 R」。本 ADR 是在 **SoC 装配层**加上更严格的前提（系统复位含外部从端），不是修改 ADR-096 正文。
- **不承诺 / 后续路径**：SoC 级 **CPU-only 复位**（fabric/外部从端保持不复位、保留在途事务）不在本 ADR 契约内；若需要，必须另立 ADR 并选择：① 修改 `include/interconnect/**` 增加跨复位陈旧响应排空（需同步评估所有协议/回归）；或 ② 分离 CPU 复位与 fabric 复位，在 bridge/cache 增加跨复位 drain 状态机（旧响应排空前禁新事务）。被否的替代方案与理由记入选项对比表。
- **组件级复位义务**：`rst_n=0` 期间上游响应 `valid=0`、`rd_req_valid`/`wr_addr_valid`/`wr_beat_valid`=0；状态同步清空；空闲（无在途）时收到 stray 响应按 `ready` 排空丢弃、不上送、不卡死下游（但不承诺复位后在途响应与新事务可区分 —— 依赖 D7 系统复位前提）。

## 3. 选项对比表

| 决策点 | 选项 | 结论 | 理由 |
|---|---|---|---|
| cache 落点 | A 放进 `include/cpu/cache/` 改造/加文件 | ❌ 拒 | 违反 ADR-096 D1「include/cpu 冻结」，与 ch-cpu「零 include/cpu」护栏冲突 |
| cache 落点 | B 放进 `include/ch-cpu/cache/` | ❌ 拒 | 与 ch-cpu 耦合、无法被其他 MemMapped master 复用；用户明确要独立目录 |
| cache 落点 | C 独立 `include/ch-cache/`（只依赖 canonical 等通用层） | ✅ 采纳 | 解耦 + 协议无关 + 可复用；旧 cache 只作设计参考 |
| bridge 归属 | A 放 ch-cache（同时依赖 ch-cpu 类型） | ❌ 拒 | 破坏 ch-cache 独立性 |
| bridge 归属 | B 放 ch-cpu（`mem_bridge.h`，只依赖 canonical） | ✅ 采纳 | 唯一理解 CPU profile 的地方；ch-cpu 已获准 include interconnect/**（不含 proto）；mini 档无 cache 也需要它 |
| bridge 归属 | C 放 `interconnect/proto/ch_cpu/` | ❌ 拒 | ADR-096 D1 明文禁止建 `proto/ch_cpu`（CPU 是 core 级 master，不是协议） |
| cache 端口 profile | A CPU-profile 双边（A/DW/R） | ❌ 拒 | 与 ch-cpu 强耦合；CPU-profile 映射逻辑要写两遍 |
| cache 端口 profile | B canonical MemMapped 双边（上游 MasterPorts / 下游 SlavePorts） | ✅ 采纳 | 协议无关、可复用、直接接 L1/L2；与三族规范一致 |
| cache 端口 profile | C 旧式 `req/ready/rdata/miss` | ❌ 拒 | 旧契约绑定旧 pipeline 相位，且非 stream 语义 |
| line-fill 策略 | A 首期即 burst（`len=3`） | ❌ 拒 | 单拍协议拒收，失去「多协议通用」 |
| line-fill 策略 | B 首期单拍 + 后续按能力 trait fail-closed burst | ✅ 采纳 | 全部 MemMapped 协议通吃；性能非目标；burst 后续可控 |
| line-fill 策略 | C 在 L2 做 burst↔单拍转换 | ❌ 拒 | ADR-094 D3 同族跨协议转换非目标；越界 |
| mini/full 关系 | A 两条核微架构（恢复 ch-riscv-full 核） | ❌ 拒 | 与 ADR-096 D3 冲突；双核维护面爆炸 |
| mini/full 关系 | B SoC 组合档位（共享同一核；mini 无 cache / full 带 cache） | ✅ 采纳 | 单一核权威；档位差异只在装配 |
| mini/full 关系 | C 只有单一 SoC | ❌ 拒 | 用户要 mini/full 两档 |
| 缓冲模块 | A 首期加 InstructionBuffer/StoreBuffer | ❌ 拒 | 语义风险高（顺序/MMIO/错误/flush/tag），非 ADR-096 范围；旧线有直通 shim 教训 |
| 缓冲模块 | B 首期直连；后续 CPU-profile 侧另立 ADR | ✅ 采纳 | 先打通正确性；接口可无侵入插入 |
| 多协议范围 | A 宣称三族全含（TL-C/CHI/AXIS） | ❌ 拒 | 一致性/通道协议与 CPU profile 不可混接；AXIS 非内存总线 |
| 多协议范围 | B 仅 MemMapped 家族（9 协议）；每协议薄 wrapper | ✅ 采纳 | 与 interconnect L2 现有能力匹配；诚实边界 |
| 多协议范围 | C 只支持单一协议 | ❌ 拒 | 不满足用户「多种互连协议」目标 |
| 首期协议交付面 | A 9 协议全部端到端 + 官方镜像 | ❌ 拒 | 范围爆炸、每协议时序差异大 |
| 首期协议交付面 | B 9 协议装配/单读写 smoke；端到端 2 参考协议（AXI4-Lite + APB） | ✅ 采纳 | 覆盖无 ID 与共享总线两条关键路径；其余显式登记延后 |
| AHB-Lite 字节写 | A 维持 interconnect 零改动，AHB wrapper 拦截部分写回 SlaveErr（受限支持） | ✅ 采纳 | 不改冻结面；诚实登记「仅全宽写、SB/SH 显式失败」；不整字覆盖 |
| AHB-Lite 字节写 | B 修改 `AhbLiteAdapter` 增加 wstrb/RMW | ❌ 拒 | 破 `include/interconnect/**` 零 diff；AHB 无字节选通，RMW 引入原子性/副作用 |
| AHB-Lite 字节写 | C 把 AHB-Lite 从首期 9 协议中剔除 | ❌ 拒 | 过度缩面；wrapper 能力门可显式失败且保留协议接口 smoke |
| 复位架构 | A 修改 `include/interconnect/**`（Core/各 L2）增加跨复位陈旧响应排空 | ❌ 拒（本 ADR） | 破保护面 + 9 协议各自改 FSM + 回归面大；范围不成比例 |
| 复位架构 | B 分离 CPU 复位 / fabric 复位 + bridge/cache 跨复位 drain 状态机 | ❌ 拒（本 ADR） | 需新增复位端口与跨复位状态（旧响应排空前禁新事务），复杂且易错；非用户诉求 |
| 复位架构 | C 显式裁决 SoC 顶层 `rst_n` = 系统级同步复位（含外部从端，放弃在途） | ✅ 采纳 | 零改既有面、闭环（无 ID 协议不需区分旧/新响应）；ADR-096 D4 内核契约不变；CPU-only 复位列为非承诺 |
| cache 宽度 | A 首期 `static_assert(DW==32 && SW==4)` + 负例 | ✅ 采纳 | RV32I 范围；位段公式（`addr[...:2]`/`addr[1:0]`）在该宽度下成立；避免错 lane |
| cache 宽度 | B 首期即泛化任意 DW 位段（`log2(SW)`） | ❌ 拒（延后） | 额外参数分支无测试覆盖；留待后续泛化并补负例 |

## 4. 后果 / 代价

**正面**
- ch-cache 独立、协议无关、可复用；ch-cpu 零 `include/cpu` 护栏不变；旧 cache 与旧产品线零改动。
- 显式 bridge 补上 CPU-profile ↔ MemMapped 缺口（ADR-093 V8 所指真实消费者路径），ch-cpu 由此可接 L1/L2 全量 MemMapped 适配器。
- mini/full SoC 共享同一核与组件；多协议经薄 wrapper 扩展，不复制 SoC 核心。
- 首期单拍 fill + 窗口旁路让全部 MemMapped 协议统一工作，并给后续 MMIO/设备留出旁路。
- 复位决策零改既有面且闭环；cache 写错误失效 + fill 原子提交封闭了陈旧行/混合行的静默错误；AHB 能力门显式失败避免整字覆盖。

**负面 / 风险**
- 单拍 fill（`BEATS_PER_LINE` 次读）慢于 burst；命中延迟无固定拍数承诺（性能非目标，burst/预取后续另议）。
- bridge 需处理 early-DW 暂存、孤儿 DW 观测、读写响应合流到单 R、tag 锁存回填（无 ID 下游不可透传 id）；需组件级反压/同拍到达/id=0 用例。
- cache 无一致性、无 dirty 写回、总单 outstanding；write-through 写延迟受 fabric `wr_resp` 约束。
- 窗口旁路为静态窗口（与 fabric 窗口关系需装配期 `static_assert`）；窗口配置错误会让设备被缓存（靠静态断言 + 旁路/DecErr 测试缓解）。
- **SoC 复位前提更严格**：系统级复位需覆盖外部从端（从端同复位或不产生复位后旧响应）；不支持 CPU-only 复位保留 fabric 在途（需另立 ADR，改动 interconnect 或增加分离复位/drain 状态机）。
- **AHB-Lite 功能受限**：仅全宽写；RV32I `SB/SH` 在该协议下显式 `SlaveErr`（不保证完整 ISA 语义），需用户知悉/接受；其他 8 协议支持字节写。
- **首期仅 32 位（`DW==32 && SW==4`）**；后续泛化需改位段公式并补负例。
- 新增 `include/ch-cache` 需要新 AGENTS.md / 双向护栏 / 测试登记；`include/ch-cpu` 新增 bridge 需同步 `rst_n` 登记与零依赖护栏（bridge 不得引入 include/cpu）。
- full SoC 仍受 ch-cpu 既有边界约束（无 MRET/中断/CLINT、L5 单后端），不能宣称完整特权/中断 SoC。
- 9 协议薄 wrapper 与 SoC 示例带来示例登记/emit 护栏成本；单拍协议上 cache fill 拍数更长，测试期望须手推；端到端首期仅 2 参考协议，其余协议端到端为显式延后项。
- 字段契约表/扫描面扩展（`core:ch_cpu`/`core:ch_cache` 协议列 + 测试文件扫描面）有护栏改造成本。

**回滚路径**：新增目录 `include/ch-cache/**` 与新增 `include/ch-cpu/**/mem_bridge.h` 均为增量；回滚 = 删除新增目录/文件与登记行，旧线零改动。本 ADR 若被否可标 Rejected，不影响旧线。

## 5. Verification（前瞻可勾选验收判据 · 目标态）

- [x] **V1 ch-cache 边界**：`include/ch-cache/**` 存在且仅依赖 canonical / `window_desc.h` / core / chlib / bundle / utils；剥注释后无 `#include` `cpu/`、`ch-cpu/`、`interconnect/proto/`、`interconnect.h`；反向扫描只扫 `include/ch-cpu/**` 且无 `ch-cache/` include（不误伤 SoC/示例）；双向护栏 + `.d` 闭包（`--self-test` 正反例投毒）绿且登记 `ci.yml` / `guard-reachability.md` / 根 `AGENTS.md` 护栏索引；保护面（D6 清单）基线零 diff；`include/ch-cache/AGENTS.md` 含边界/端口方向表/策略表（write-through、write-no-allocate、替换策略、单拍全宽支持集、复位/排空）/位段公式；首期 `DW==32&&SW==4` 与 `ch_cache_width_violation` 负例 TU + 正例对照。
- [x] **V2 bridge 映射与从端契约**：`ChCpuMemBridge` 在 `include/ch-cpu/**` 内、**每腿 1 个实例（共 2）**、CPU 侧 A/DW 入 R 出 / fabric 侧 `MemMappedSlavePorts` 出请求；I 腿只读特化（`kWriteCapable=false`，W 侧 tie 表 + 全部 `ch_out` 驱动）；D2 映射逐字段成立（Get→rd_req；PutFull/PutPartial→wr_addr+wr_beat，`wstrb=DW.mask`；rd_beat→R；wr_resp→R 的 `data=0`/`mask=0`/`dst=0`/`opcode=0`/`last=1`）；`norm`/`bad == (status != Okay)` 恒成立（含 `corrupt=1 && resp=Okay` ⇒ SlaveErr）；**tag 由锁存 CPU tag 回填**（下游 id 仅可选观测；含 id=0 下游路径用例；`IDW=1` 变体 tag 回绕用例）；CPU-profile 从端契约（A/DW 同拍/先后、early-DW 1 深槽、孤儿 DW 丢弃 + 寄存单拍观测脉冲、`A.mask`/`DW.mask` 一致性、A+DW 同 tag 齐备才发下游写、表外 opcode/`len!=0`/`last!=1` 本地消费 + `opcode_err` 寄存单拍 `& rst_n` 空闲不误报、无假握手死锁）；读写响应合流单 R 的仲裁/保持；`rd_beat.last!=1` 显式失败/观测；顶层 `opcode_err` 汇总（core | I-bridge | D-bridge）不悬空；字段契约表登记（协议列 `core:ch_cpu`，每条绑定真实 Catch2 捕获测试名，改错必红变异）、`interconnect_field_contracts.py` 扫描面覆盖 bridge 测试 + `--self-test`；组件级双后端 parity（更新 `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` 锚点）；`rst_n=0` 期间 valid=0、状态清空、空闲 stray 响应排空不误上送（D7 系统复位前提下的复位行为；不承诺跨复位在途区分）。
- [x] **V3 ChStreamCache 语义**：I/D 组件存在，上行 `MemMappedMasterPorts` / 下行 `MemMappedSlavePorts`、根级 `rst_n`、全部 `ch_out` 驱动、I-cache 写请求显式 `SlaveErr`；**判别性判据（事务计数 + 顺序，防直通壳假绿）**：冷 miss = 恰好 `BEATS_PER_LINE` 笔 `rd_req`（`len=0`/`burst=INCR`/`size=log2(DW/8)`/地址=line base+k*(DW/8)）；温命中 = 0 笔下游读；write-through 命中后读同址 = 0 笔下游读且读到新值；写穿 = 1 笔 `wr_addr` + 1 笔 `wr_beat` + 等 `wr_resp`；写 miss 不分配；部分 `wstrb` 写命中按字节道合并、未选道保持；**写 `resp!=Okay`/`corrupt` ⇒ 失效命中行**（判别用例：错误后重读同址不得温命中旧值，产生新的下游 fill）；**fill 整行临时缓冲 + 全成功才原子提交**（判别用例：旧有效 victim 部分 fill 失败后不得出现新旧混合有效行、victim 保持无效）；**fill 任一拍错误 ⇒ 不提交 + 中止后续 + 错误映射上游 + 后续同址重填**；窗口外旁路每次 1 笔透传不分配、`DecErr` 原样返回不缓存；窗口内非法请求（`len!=0`/`size!=log2(DW/8)`/非 Get/Put*）按 ADR-094 §6.4 显式失败应答；替换驱逐（2-way 冲突，invalid 优先 / 1-bit 轮换）；复位中途（fill/旁路/写/半笔）清空 + `rst_n=0` 上游 `valid=0` + 空闲 stray 响应排空不误上送；`valid` 不组合依赖 `ready`（lnode fanin 判据）+ 反压 payload 保持；窗口边界（`size==LINE_SIZE`、最后一字、fill 不越窗）；低两位/`wstrb` 语义；窗口 ⊂ fabric 窗口 `static_assert`（SoC 装配）；模板/窗口 `static_assert` 固定 token（含 `ch_cache_width_violation`）+ 负例 TU + 正例对照；`ch_mem` 不存 valid 位（一次同步清空证据）；组件级双后端 parity（`verilator_e2e`）；字段契约表登记（协议列 `core:ch_cache`）与扫描面覆盖。
- [ ] **V4 SoC mini/full**：⚠️ 已由 ADR-099 Amends ④/⑤ 改写 · 见本 ADR 末尾 `dated addendum（2026-12-24）`：`ch-riscv-mini-soc`（无 cache）与 `ch-riscv-full-soc`（I/D cache）存在且共用**同一** SoC core/ch-cpu 核 + `ChCpuMemBridge`；**结构判据**（护栏/测试，覆盖 examples）：仅一个共享 SoC core 定义（落点 `examples/ch-riscv-soc-common/`，非产品线登记 `.non-product-lines`，无 `src/`）、协议薄 wrapper 内无 `ChCpuCore`/`MemMappedCore`/cache 实例化、L1/Core 无协议分支；fabric = `MemMappedCore<M=2,S=N>` + `WindowTable`（窗口静态校验/不重叠）；顶层协议引脚 `XxxSlavePorts` + adapter slave 侧 + err gate、端口平铺、`rst_n` 根级；`AW/DW/SW` 固定、每协议 `IDW` 与 adapter canonical 类型 `static_assert` 一致；端到端参考协议 AXI4-Lite（id=0）与 APB（共享总线两相）跑官方 riscv-tests 子集 + 手推微程序（复用既有 images；手推期望；负向对照如 tohost=3）；顶层观察口 `obs_pc`/`obs_instret`/`fetch_err`/`data_err`/`opcode_err`（汇总 core | I-bridge | D-bridge）+ `tohost`（`0x8001_0000` store 事件）；I/D 并发功能不变量（固定拍数期望禁用）；**`S=2`（RAM + MMIO 窗口）full SoC 微程序用例**（MMIO 旁路/不分配/不填充、错误原样返回、cache 窗口 ⊂ RAM 窗口 `static_assert`）；**D7 系统复位契约**（TB 从端与 SoC 共接 `rst_n`，中途中止事务后首笔事务正确；复位后不依赖旧响应）；`examples/ch-riscv-mini` 零回归；新示例登记齐（`CH_TRACKED_EXAMPLE_TARGETS`、`.non-product-lines`（含 `ch-riscv-soc-common`）、`examples-rtl-sim-exclusions.tsv`、emit smoke 护栏、`runtime-budget-registry.tsv`）；SoC 端到端首期单后端（继承 ADR-096 L5）并在 change 显式登记残余风险；新示例目录形态无 `src/` 或按 C1b 处置。 ⇒ 分期延后：ch-riscv-full-soc-2026-12（**mini 侧**已满足：唯一共享 SoC core · 协议薄 wrapper 无 cache 实例化 · `obs_retire_count` 根自有 + 3 个粘滞错误口 + 3 个 tohost 事件口 · 官方 riscv-tests 端到端跑片上 RAM 路径（`RESULT: checks=89 fails=0`）· `examples/ch-riscv-mini` 零回归；**未落地**：`ch-riscv-full-soc`（I/D cache）目录不存在 · `S=2` full SoC 微程序用例（MMIO 旁路 / 不分配 / 不填充 · cache 窗口 ⊂ RAM 窗口 `static_assert`）未落地 · `.rddf/checks/soc-rtl-expectations.md` 仅 `#ch-riscv-mini-soc` 节）
- [ ] **V5 多协议边界**：⚠️ 已由 ADR-099 Amends ⑤ 改写 · 见本 ADR 末尾 `dated addendum（2026-12-24）`：9 个 MemMapped 协议薄 wrapper 各自装配/emit smoke + 单读写 smoke；**每协议 SB/SH 判据**：wstrb-capable 8 协议验证读回 + 邻字节保持；AHB-Lite 验证 `PutPartial`/非全 1 `wstrb` ⇒ 显式保持型 `SlaveErr` + **零 AHB 总线写**（不得整字覆盖），且 AHB 能力门处置行入字段契约表（捕获测试）；单拍协议不收到 `len!=0`；cache 单拍 fill 对 9 协议兼容（至少组件级组合 smoke）；端到端固定为 AXI4-Lite + APB（其余 7 协议官方镜像端到端为显式登记延后项）；TL-C / CHI / AXI4-Stream 无支持宣称；`InterconnectCrossFamilyGuard` 仍拒隐式跨族连接；SoC 协议隔离结构判据（见 V4）绿。 ⇒ 分期延后：ch-riscv-soc-multiprotocol-2026-12
- [x] **V6 首期无额外缓冲**：组装路径只有 `core → bridge → (cache) → fabric`，无 InstructionBuffer/StoreBuffer/直通 shim，无旧 `ICachePrefetch`/`DCacheWriteBuffer` 名号冒充；如后续新增，须另立 ADR 并满足 flush/`valid` 不依赖 `ready`/tag 丢弃契约。
- [x] **V7 文档 / 登记 / 护栏**：`include/ch-cache/AGENTS.md`、`include/ch-cpu/AGENTS.md`（bridge）、`include/AGENTS.md` 同步；字段契约表（协议列 `core:ch_cpu`/`core:ch_cache`/`ahb_lite` 能力门）/ `interconnect-canonical-fields.md` **不改**（无新增字段，除非 change 举证）/ `input-port-required-registry.md`（bridge/cache/SoC 顶层 `rst_n` 行 + 用例指针）/ `address-map-sites.tsv`（如新增常量）同步；相关护栏全绿且改动护栏跑 `--self-test`；`interconnect_field_contracts.py` 扫描面扩展 + `--self-test`；测试计数锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES`）变更显式登记；`stream_ready_ownership` R8b 豁免结论入文档；`verify_no_duplicate_rv32i_headers.sh` 的 examples 目录形态处置（无 `src/` 优先）；构建并发按预算 token + `nice -n 10`。
- [x] **V8 回填**：planner 立项后回填 AC 映射（V1–V7 ↔ change AC 编号）与「关联 change」指针；ADR 完成标志 5 条齐备（四要素 / 双审闭合 / Status 转已决 / 关联 change 已落库或 backlog 登记 / 审稿指针落 `.rddf/reviews/`）。


---

### dated addendum（2026-12-24 · change `ch-riscv-mini-soc-2026-12` · **Amends ②③④⑤**）

> **实质变更（非「无决策变更」）** · Author：builder（按 ADR-099 D1/D2/D3/D5/D6/D7 回写）· 关联 change：`openspec/changes/archive/2026-12-24-ch-riscv-mini-soc-2026-12/`（**已归档**）
> **Amends ① 与 ⑦ 归 `ch-riscv-soc-product-shape-2026-12`（已归档）**，不在本段范围。

- **Amends ③（D2 组装顺序）**：显式钉死为 `core → bridge → (cache 接缝组件) → fabric → 从口`（mini 档接缝 = `ChSocDirectPath` 逐字段直通组件；full 档为 `ChStreamICache`/`ChStreamDCache`）。接缝**每腿一个组件实例**（`ChRiscvSocCore<ILegSeam, DLegSeam>` 两个类型参数），不再是策略对象。
- **Amends ②（D3 拓扑句）**：mini 档 `ch-riscv-mini-soc` 的拓扑固定 `MemMappedCore<M=2, S=3>` + 三窗口：s0 `0x8000_0000/0x0002_0000`（片上 RAM）· s1 `0x1000_0000/0x0000_1000`（片上 MMIO 寄存器块）· s2 `0x4000_0000/0x1000_0000`（对外扩展窗口）。
- **Amends ④（D3/V4 观察口）**：根自有观测口固定为 `obs_retire_count`（核 `obs_instret` 的拍间差分累计 · 单调不减）+ 3 个粘滞错误口（`obs_fetch_err`/`obs_data_err`/`obs_opcode_err`，清除仅由 `rst_n`）+ 3 个 tohost 事件口（`obs_tohost_valid` 单拍脉冲 / `obs_tohost_addr` / `obs_tohost_data`）；**不是** `obs_pc`/`obs_instret` 直通。
- **Amends ⑤（V4/V5 端到端面）**：官方 riscv-tests 端到端改跑**片上 RAM 路径**（协议无关）；AXI4-Lite（产品面）/ APB（组件级变体）的官方镜像端到端为**显式延后项**（两者只做组件级双后端判据）。装载走根 `prog_we/prog_addr/prog_data`（绝对字节地址 · 4B 对齐 · 仅全字写 · 仅 `rst_n==0` 有效）；tohost 判定在装配层消费 s0 RAM 的 `wr_obs_*`。
