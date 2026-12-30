---
name: ch-verif-traffic-library-2026-12
priority: P1
source: "ADR-104（Accepted · 2026-12-30 用户签批 · oracle 2 轮 + critic 第 1 轮 APPROVE_WITH_CONDITIONS · 0 BLOCKER）· 用户 2026-12-30 提出「建流量发生器对所有 MemMapped ch-* IP 读写」并经 4 轮提问裁决（形态三件套 / 落点 include/ch-verif/ / 首版不做随机化 / 只做 canonical 层 / ch-* 口径用具名例外行）"
phase: phase-6
category: test-infra
type: feature
状态: "✅ **已完成并归档**（2026-12-30 归档） · 原记录：approved（planner 2026-12-30 批准 · ADR-104 Accepted · metis 第 1 轮 22 条已处置 · 待 builder P0）"
状态依据: "planner 2026-12-30 起草（依据 ADR-104 Accepted + 审稿记录 `.rddf/reviews/ADR-104-ch-verif-traffic-library.md` + 契约详文 `docs/architecture/ch-verif-traffic-library-contract.md`）；metis 第 1 轮（2026-12-30）提出 22 条（H1–H4 / A1–A15 / S1–S6 / M1–M9 / B1–B11）⇒ **已逐条处置**，处置账本见下方 `## metis 结论`；处置原则 = **不重开 ADR-104 的任何决策**（用户已签批），仅在本稿内补齐**实现层契约细节**与**可机判判据**，并把 12 条实现层缺口登记为「契约细化项」（落 change 的 `design.md`）"
created_at: 2026-12-30
evidence: unmeasured
依赖: ADR-092, ADR-093, ADR-098, ADR-099, ADR-101
上游依赖: "无（不依赖任何未立项的 change）· 可与 `ch-riscv-full-soc-2026-12` / `ch-riscv-soc-multiprotocol-2026-12` 并行 —— **但共享文件互斥**：两者与本 change 同时触碰 `AGENTS.md` 五个计数锚点 · `.github/workflows/ci.yml` · `.rddf/checks/guard-reachability.md` · `.rddf/checks/example-only-headers.tsv` · `scripts/verify_interconnect_fabric_boundary.sh` ⇒ ⇒ **合并顺序 = 后合入者统一刷新锚点与登记面**（严禁两方各自改锚点数字）；本 change **不**触碰 `docs/adr/ADR-098-*` / `ADR-101-*` 正文之外的文件 ⇒ 与 ADR-099 Amends ⑦ 先例（dated 段落）不冲突"
roadmap_ref:
  project_id: 层次化父侧落点收口 + mem 端口实参跨层支持 + RV32I ISA 缺口 + PortPolicy 三档分化
  phase: phase-6
---

# Improvement: canonical MemMapped 测试流量库（`include/ch-verif/`）—— 主端驱动器 + 从端应答模型 + 场景机制

**主题**: canonical MemMapped 测试流量库（ch-verif 三件套）

- **关联 ADR**: `docs/adr/ADR-104-ch-verif-traffic-library.md`（**Accepted** · 2026-12-30 用户签批）· ADR-092（canonical 三族 profile · 首期能力：**单 outstanding 按方向、按序、无乱序重排**）· ADR-093 / ADR-094（协议适配器契约）· ADR-099（`ch-dev` 设备语义）· ADR-101（装配层 + 库族分类表 D5）· ADR-098（`ch-cache`/`ch-cpu` 边界 + D6 保护面）
- **契约详文（规范细则载体）**: `docs/architecture/ch-verif-traffic-library-contract.md`（一拍微步契约 · 角色与绑定 · Driver/Responder 语义 · 期望/观测双白名单 · 护栏三判据 · 位宽约束 · 复位契约）
- **审稿指针**: `.rddf/reviews/ADR-104-ch-verif-traffic-library.md`（oracle 第 1 轮 `REJECT` → 复审轮 `REJECT`（余 3 条契约行级错误）→ critic 第 1 轮 `APPROVE_WITH_CONDITIONS` · **0 BLOCKER** · 3 SHOULD_FIX + 2 NITS 已收编）
- **来源请求单**（材料 · 非决策记录）: `.rddf/reviews/ch-verif-traffic-library-design-2026-12.md`
- **关联 change**: `openspec/changes/ch-verif-traffic-library-2026-12/`（目录由 planner 2026-12-30 创建（`planner_stage_entry/exit.sh` 要求该目录存在）⇒ **`proposal.md` 待 builder P0 由本 improvement 生成** · planner **不**创建 openspec proposal）
- **roadmap fragment**: `.rddf/roadmap/features/feat-ch-verif-traffic-library.md`（`active` · phase-6）
- **不在本稿范围**: 协议层驱动器（AXI4-Lite 等，后补）· 随机化流量（后补）· 覆盖率闭环的机制选型（后补）· 存量测试收敛（不删/不改名既有捕获 `TEST_CASE`）· **任何硬件 IP 行为 / canonical 端口束 / `MemMappedCore` 的改动** · **ADR-104 的任何决策**（已签批）

**delta**: added ch-verif

**语义要求**: 两角色与端口束绑定（req-roles） | 库 MUST 提供两个角色且各自绑定一套 canonical 端口束：`MemMappedDriver` 只收 `MemMappedMasterPorts<AW,IDW,DW,SW>&`（扮演总线主端 · 驱动 20 个 `ch_in` / 消费 13 个 `ch_out`）、`MemMappedResponder` 只收 `MemMappedSlavePorts<AW,IDW,DW,SW>&`（扮演总线从端 · 驱动 13 个 `ch_in` / 消费 20 个 `ch_out`）；误绑 MUST 编译期失败（compile-fail TU）；同一 sim 内同一端口叶 MUST NOT 被两个 BFM 绑定（重复绑定 MUST 抛 `std::logic_error`） | scenario-role-binding（两个角色） | 以错误的端口束对象类型构造 | MUST 编译失败且诊断可归因
**语义要求**: 绑定校验与面外输入职责（req-binding） | 绑定 MUST 校验被驱动 `ch_in` 叶 `num_srcs()==0` 且其 node id 在 `sim.data_map()` 中，失败 MUST 抛 `std::logic_error`（不得用 `assert`）；BFM MUST 把**自己驱动的全部 `ch_in` 叶**初始化为**逐叶表定常量**（契约详文 §2.3 的两张表：5 个 `*_ready` 默认 `1`、所有 `valid` 默认 `0`、`wr_beat_last` 默认 `1`、其余 payload 默认合法值）⇒ 初始化后每个 `ch_in` 叶读值 MUST == 表定常量；`rst_n` 与面外输入 MUST 由**场景 harness**（测试文件内 helper · 不入库）驱动；BFM MUST NOT 绑定已连接边界口（`num_srcs()>0`） | scenario-binding-guard（一个已被内部 driver 驱动的口） | 尝试绑定该面 | MUST 抛 `std::logic_error` 且不进入仿真
**语义要求**: 单调度器与通道握手契约（req-timing） | 一拍 MUST 由唯一调度器推进：驱动 → `eval_combinational` → 沿前采样握手与 payload → 仅调度器 `tick()` → 用沿前快照更新状态；任何 BFM 方法 MUST NOT 调用 `sim.tick()`；BFM MUST 提供非阻塞句柄式内核（`submit_read`/`submit_write` 返回可查询句柄），阻塞式 API MUST 只是「请求调度器推进直到句柄完成」的包装；调度器 MUST 提供单拍推进原语与 `run_until(done, max_cycles)`，且 MUST 区分「done 先为真 ⇒ **正常返回**」与「到界未完成 ⇒ **抛超时异常**」；`max_cycles == 0` 且 `done()` 已真 MUST 正常返回、否则 MUST 超时；**复位通知机制 MUST 钉死**：`rst_n` 由 harness 驱动、调度器每拍采样后 MUST 调用各 BFM 的 `notify_reset()`；复位沿 MUST 使 Driver 在途句柄转 `aborted`（阻塞包装抛 reset-abort 异常）、清空期望队列，Responder 清在途/待发响应/`valid` 但保留字节存储；复位释放后新事务 MUST 正常 | scenario-single-clock（一个 Driver 与一个 Responder 同时在线） | 场景推进多拍 | 每拍只被推进一次且握手采样落在沿前窗口
**语义要求**: 事务语义与顺序契约（req-transaction） | Driver 事务 API MUST 返回 `resp`（不得假设 `Okay`）、MUST 容忍反压（等 `ready`，不丢拍不重发）、MUST 保留逐拍 `resp`/`corrupt` 序列、MUST 断言 `last` 恰在第 `len` 拍且总拍数 == `len+1`、MUST 逐笔断言 `id` 回显（`id` 不得作配对键）；**参数面 MUST 完整**：读写均 MUST 能指定 `addr` / `opcode` / `size_log2` / `len` / `burst` / `id`，写 MUST 支持**逐拍** `data`/`wstrb`/`last`（含 `wstrb=0` 与逐拍不同值），并 MUST 提供**低层原始入口**以便构造非法编码（保留 opcode / `kBurstWrap` / 保留 burst / 超 `size`）；写通道的 `wr_addr_valid` 与 `wr_beat_valid` MUST 各自独立保持到各自 `ready` 握手后撤销（同拍两者皆 `ready` 时各算一次握手）；顺序契约 MUST 为「每方向单 outstanding、按方向按序，读写可并行」；**同方向在首笔未完成时再次 submit MUST 排队至前一笔完成**（不抛错）；读写同 `id` MUST 合法；**`total_single_outstanding` MUST 由场景显式开启（默认 `false` · 不写死在 Driver）** | scenario-transaction-semantics（一个返回 `SlaveErr` 的从端） | Driver 发起一笔读 | 返回值 MUST 携带 `resp=SlaveErr` 而非断言失败
**语义要求**: 异常类型与断言纪律（req-errors） | 库内**协议违例 MUST 一律 `throw` 具名异常**（如 `ch::ch_verif::protocol_error` · 继承 `std::runtime_error` · `what()` 含端口前缀 + 事务描述 + expected/actual）；MUST NOT 使用 `assert`（CI 有 `-DNDEBUG` ⇒ 恒绿）或 Catch2；异常类型 MUST 区分：协议违例 / 超时 / 绑定失败（`std::logic_error`）/ 非法运行时参数；测试侧用 `REQUIRE_THROWS_AS` / `REQUIRE_THROWS_WITH` 判；异常消息构造 MUST 避开局部变量名 `msg`（`CHERROR` 宏同名变量陷阱） | scenario-error-contract（一笔 `last` 位置错误的响应） | Driver 收集该响应 | MUST 抛 `protocol_error` 且消息含端口前缀与期望/实际
**语义要求**: Responder 字节存储与协议机制（req-responder） | Responder MUST 只提供 TB 参数化字节存储与 canonical 协议机制，MUST NOT 内置 `ch-dev` 合法性真值表或任何业务语义常量；存储 MUST 为**稀疏字节存储**（`std::map<uint64_t,uint8_t>` · 默认读 `0` · 越界写自动扩展），并 MUST 提供 `preload(addr, bytes)`（预装载字面量图案）与 `peek(addr, n)`（回读已提交字节）公共 API；存储 MUST 按 `wstrb` 选字节（无 RMW · 邻字节保持）；字节道地址 MUST 为 `beat_addr(k) = (burst==kBurstIncr) ? addr0 + k*(1<<size_log2) : addr0` 且 `byte_addr(k,i) = (beat_addr(k) & ~(SW-1)) + i`；MUST 支持读 `len+1` 拍且末拍 `last=1`、写收至 `last` 后发单笔保持型 `wr_resp`、响应在 `ready==0` 时保持 `valid`+payload、`wstrb=0` 时无字节变更但回 `Okay`；**默认可服务判定 MUST 钉死**：`opcode ∈ {Get}`（读）/ `{PutFull, PutPartial}`（写）且 `burst ∈ {Incr, Fixed}` ⇒ 默认 `Okay`，其余（未知 opcode / 保留 burst / `size_log2 > log2(DW/8)` / `len > kMaxBeats-1`）⇒ 默认 `SlaveErr`，**场景注入规则优先于默认**（未命中注入规则 ⇒ 走默认）；复位 MUST 清在途但保留字节存储内容 | scenario-responder-store（一个以 `wstrb=0b0101` 写入的字节道） | 读回该字 | 未选字节 MUST 保持原值
**语义要求**: 期望来源与观测点双白名单（req-oracle） | 期望来源 MUST 限于「人手推字面量 / 测试预装载进 Responder 字节存储的字面量图案 / 协议不变量」，MUST NOT 从仿真输出采样生成或回填期望；观测点 MUST 取自 DUT 驱动或拥有的端口，MUST NOT 把 BFM 自己驱动的 `ch_in` 叶经 `get_port_value` 读回的值当作 DUT 行为证据；每个场景 MUST 显式登记期望来源与观测端口名，**登记载体 MUST 是规范注释集**：每个 `TEST_CASE` 内 MUST 含一行 `@expect-source:` 标记（取值 hand-derived / preloaded-pattern / protocol-invariant）与一行 `@observe:` 标记（其后写该场景的 DUT 观测端口名），二者各至少 1 条 | scenario-oracle-whitelist（一个 DUT 完全未收到激励） | 断言读回值 | 断言 MUST 取自 DUT 输出端口而非 BFM 自己的输入槽位
**语义要求**: 依赖正向白名单与生产面反向禁引（req-dependency） | `include/ch-verif/**` MUST 只依赖 `interconnect/canonical/**` · `interconnect/window_desc.h` · `core/**` · `utils/**` · `ch-verif/**` · `simulator.h`，MUST NOT 依赖 `cpu/**` · `ch-cpu/**` · `ch-cache/**` · `ch-dev/**` · `axi4/**` · `interconnect/{core,proto,fabric}/**` · `noc/**` · `interconnect.h`；系统/标准库头 `#include <...>` MUST 豁免；`include/**`（除 `ch-verif` 自身）与 `src/**` MUST NOT include `ch-verif/`；MUST 有常驻护栏（库源码正向白名单 + 生产面反向禁令 + 纯库 `.d` 闭包 三判据 + `--self-test` 投毒自证） | scenario-dependency-guard（一个生产库头 include 了 `ch-verif/`） | 护栏运行 | MUST 报红
**语义要求**: 零硬件库与非 RTL 产物面（req-not-hardware） | 库 MUST NOT 产生硬件节点（MUST NOT 含 `__io(` / `ch_reg<` / `ch_mem<` / `ch_module<` / `public ch::Component`），MUST NOT 进入 RTL 产物面；**测量程序 MUST 钉死**：同一测试内 DUT 构造 → 第一次 `toVerilog` 存 sha256 A → 构造 Simulator + 绑定 BFM + 跑 N 拍 → 第二次 `toVerilog` 存 sha256 B → 断言 A == B（以**扁平 Verilog 文件字节**为准；「context 节点集合」无公共 API ⇒ 不作为判据）；位宽 MUST 以 `static_assert` 编译期约束（`DW == 8*SW` · `SW <= 8` · `AW <= 64` · `IDW <= 64`）并配负例 TU | scenario-not-hardware（一个绑定 BFM 的 DUT） | 发射扁平 Verilog | 产物 MUST 与未绑定时逐字节相同
**语义要求**: 场景机制与语料分离（req-coverage-form） | 同一套 Driver/Responder MUST 可复用覆盖 ≥ 3 个不同的 MemMapped ch-* IP；MUST 支持同一 DUT 实例上 Driver+Responder 并发、≥2 Driver 争用；正常多拍 `Okay` MUST 只在 Driver↔Responder 回路（或支持多拍的测试从口）测；RAM/RegBlock 与 cache `up`（**仅窗口内**）上的 `len=1` MUST 作错误多拍 framing 判据（恰收 `len+1` 拍 `SlaveErr` · 末拍 `last=1` · `id` 回显 · 随后下一笔正常读仍成功）；**cache `up` 窗口外**是 1:1 原样透传、**不校验 `len`** ⇒ 不属该判据；**bridge MUST NOT 列入 `len=1` 载体**（其 `fabric` 是主端面、不能用 Driver 驱动；CPU 侧非法帧**本地消费** ⇒ 期望 = `opcode_err` 单拍脉冲 + 下游请求计数**不增** + **无 `r_out` 响应** ⇒ 按「等响应」写必超时） | scenario-reuse-coverage（三个具名 DUT（RAM / RegBlock / cache 或 bridge，均为**独立夹具实例**）） | 用同一套 Driver/Responder 驱动 | 三个 DUT 均 MUST 有具名用例且错误路径族各至少一条

## metis 结论

- **第 1 轮（2026-12-30 · planner 主会话）22 条已逐条处置**（metis 输出为**材料**，判定与处置由 planner 落盘）：

| # | 严重度 | finding | 处置 |
|---|---|---|---|
| A1 | BLOCKER | 头文件数量自相矛盾（行 56「三个头」vs What Changes 列 2 个）；`MemMappedScheduler` 归属头未定 | ✅ 落「头文件清单表」（3 头 + 聚合头，Scheduler 归 `ch_verif_mem_mapped.h`） |
| A2 | BLOCKER | `example-only-headers` 登记结论未定（三者耦合） | ✅ 钉死：**建聚合头 `ch_verif.h`** ⇒ 子头有库侧消费者 ⇒ **不登记**；仅登记 `ch_verif.h` 1 条 ⇒ `EXPECTED` **70 → 71**（builder MUST 以护栏实测三态判定为准） |
| A3 | BLOCKER | 「确定空闲值」未量化（漏驱 `*_ready=0` ⇒ 死锁） | ✅ `req-binding` 引用契约 §2.3 两张逐叶表 + 关键默认值 + 「初始化后逐叶读值 == 表定常量」断言 |
| A4 | BLOCKER | `rst_n` 通知机制空白（builder 只能自创） | ✅ `req-timing` 钉死：**harness 驱动 `rst_n` → 调度器每拍采样 → 调用 BFM `notify_reset()`** + 复位沿/释放后的句柄与队列语义 |
| A5 | BLOCKER | 「MUST 断言」与库不得依赖 Catch2 / `assert` 被 `-DNDEBUG` 编译掉 ⇒ 恒绿 | ✅ 新增 `req-errors`：协议违例一律 `throw` 具名异常（`protocol_error` · 继承 `std::runtime_error`）· 禁 `assert`/Catch2 · 四类异常分工 · 测试侧用 `REQUIRE_THROWS_AS/WITH` |
| A6 | BLOCKER | 事务 API 缺 `opcode`/`burst`/逐拍 `wstrb`/原始入口 ⇒ 无法构造非法编码用例 | ✅ `req-transaction` 钉死完整参数面 + 低层原始入口；差异登记为**契约细化项 C-1**（落 `design.md`） |
| A7 | SHOULD_FIX | 超时语义模糊（默认上界 / 单位 / 优先关系） | ✅ `req-timing` 钉死 `max_cycles` 语义 + `max_cycles==0` 边界 + 「默认上界 MUST ≥ `len+1`」 |
| A8 | SHOULD_FIX | 场景机制只有骨架，无 DSL 行为/诊断/并发表达 | ✅ 新增 Capability Requirement「场景机制与语料分离」+ AC **V13**；并发用例走 Scheduler+句柄 API 不受顺序 DSL 限制 |
| A9 | SHOULD_FIX | harness 归属与「有判据」形态未定 | ✅ `req-binding` 钉死 harness = **测试文件内 helper（不入库）** + `direct_*` 反证判据（正常路径置空闲值后读回不变；故意 `direct_we=1` 一次 ⇒ 存储被污染 ⇒ 反证未驱动端口读到未定义值） |
| A10 | SHOULD_FIX | 同方向二次 submit 行为未定；`total_single_outstanding` 在稿中缺失 | ✅ `req-transaction` 钉死：同方向二次 submit **排队至前一笔完成**；读写同 `id` 合法；`total_single_outstanding` **场景显式开启 · 默认 `false`** |
| A11 | SHOULD_FIX | 字节存储容器语义与预装载/回读 API 未定 | ✅ `req-responder` 钉死稀疏 map + 默认读 0 + `preload`/`peek` + 越界自动扩展 |
| A12 | SHOULD_FIX | 「合法」判定边界未定 | ✅ `req-responder` 钉死默认可服务判定与**默认 `SlaveErr`**，且**场景注入规则优先** |
| A13 | SHOULD_FIX | 缺 `beat_addr(k)` 的 INCR 步进 / FIXED 不变规则 | ✅ `req-responder` 补公式原文 + AC 各配一条用例（INCR 跨字 / FIXED 同址） |
| A14 | SHOULD_FIX | V7 丢三处限定（具名 DUT / cache 仅窗口内 / bridge 不属该列） | ✅ V7 按 ADR V7 + 契约 §4.4 四行载体表**原文恢复** |
| A15 | SHOULD_FIX | 声称「与 ADR V1–V12 一一对应」但多处不等强 | ✅ 逐条补齐（见下「AC 补齐清单」）+ 保留一一对应声明 |
| H1 | SHOULD_FIX | 「所有 ch-* IP」隐含已装配 SoC 内网口可插驱动 —— 实际一律拒绑 | ✅ `## 范围` Out Scope 写明「**已装配 SoC 内网口一律拒绑**（V2 抛 `std::logic_error`）⇒ 覆盖面 = 独立夹具 / 未连线子口 / SoC 顶层外引口」；V7 具名 DUT 注明「独立夹具实例」 |
| H2 | SHOULD_FIX | 后补项（多 outstanding / 协议层 / 随机化）不得被首版 API 堵死 | ✅ Out Scope 增「**后补项 MUST NOT 被首版 API 形态阻断**：同方向多 outstanding、协议层、随机化均为可叠加扩展；Driver/Responder 构造签名与热点接口 MUST NOT 写死单 role 特例」 |
| H3 | SHOULD_FIX | 器件语义真值表落点未定（激励与期望各写一份会漂移） | ✅ In Scope 写明「**器件合法性真值表落测试侧具名文件**（`tests/` 或 `examples/**/tests/`），且**同一张表同时生成激励与期望**（禁两处各写一份）」；库内 grep 判据（V6）只扫 `include/ch-verif/**` |
| H4 | NIT | Why 未提「为什么不是扩 `.verif`」 | ✅ Why 末行加指针（ADR-104 §2.6 · IR 无运行期变量/读值槽/地址索引存储） |
| S1 | SHOULD_FIX | 大段复述 ADR；数字已漂移；9↔6↔12 三套编号不可查 | ✅ Why/Impact/架构依据压成「指针 + 本稿增量」；数字改实测；新增**映射表**（req-id ↔ Capability Requirement ↔ V 编号 ↔ 测试目标） |
| S2 | SHOULD_FIX | 四处「必红 / 非 skip」是口号式判据（无载体） | ✅ 新增 **V13 判别力自证清单**（判据 / 投毒方式 / 期望失败信号 / 载体 / 实测结果），V5/V6/V8/V12 的「必红」全部挂进该表 |
| S3 | SHOULD_FIX | 「四个计数锚点」漏 `EXAMPLES_TEST_SOURCES`（实为**五个**）；examples 侧不能用 `add_dual_backend_test` | ✅ 改为**五个**锚点（含 `EXAMPLES_TEST_SOURCES` 及 bucket 归属）+ V12 区分「根 `tests/` 用 `add_dual_backend_test`」与「`examples/**/tests/` 用同款 `set_tests_properties`（`LABELS base;verilator_e2e` + `RESOURCE_LOCK` + `ENVIRONMENT` + `TIMEOUT`）」+ 新 target 清单表 |
| S4 | NIT | 数字漂移（72,929/799 → **73,046/682**） | ✅ 改实测值 + 注「ADR §1.2 ㉑ 为决策时快照，已漂移 117 B，不构成决策变更；实施时以 `wc -c` 实测为准」 |
| S5 | NIT | 未声明共享文件互斥 | ✅ front matter `上游依赖` 增共享文件清单 + 合并顺序（后合入者统一刷新锚点/登记面） |
| S6 | NIT | 空 change 目录与 fragment「已处置」句的状态不一致 | ✅ 关联 change 行写明「目录由 planner 创建（脚本前置要求）⇒ `proposal.md` 由 builder P0 填充」；fragment 措辞与本稿状态同步 |
| M1 | BLOCKER | V9 无载体（登记载体 / grep 落点 / `--self-test` / ci 调用都没有）；「期望容器」形状未定义 | ✅ 新增护栏 `scripts/verify_ch_verif_oracle_whitelist.sh`（判据：① `tests/test_ch_verif_*.cpp` 与 `examples/**/tests/test_ch_verif_*.cpp` 每个 `TEST_CASE` 含 `// @expect-source:` + `// @observe:` ② 期望赋值右值不得含 `get_port_value(`（剥注释后））+ `--self-test` 正反 fixture + `ci.yml` 调用 + `guard-reachability.md` 登记；V9 写死注释格式与实跑命令 |
| M2 | SHOULD_FIX | V6 的「业务魔数」无操作定义、无投毒 fixture | ✅ 与 M1 合并进同一护栏（多判据）并写死正则（十六进制 ≥ 16 位地址字面量 + 黑名单符号 `ch_dev`/`RamSlave`/`RegBlock`）+ 正反 fixture（注入 `0x8000_1234` 必红；合法 `0`/`SW`/`DW` 不误报） |
| M3 | SHOULD_FIX | V11 漏 `verify_example_test_wiring.sh` / `verify_example_assertion_quality.sh` / `verify_runtime_budget_registry.sh` | ✅ V11 补齐这三个护栏 + 要求每条记录「命令 + 退出码」 |
| M4 | SHOULD_FIX | 「非 WARN-skip」无机判（exit 0 会被骗过） | ✅ V12 钉死 marker（`DUAL_BACKEND: verilator=RAN`）+ CI 步骤 grep marker 且断言无 WARN-skip 文案 + 指明 verilator job 名 |
| M5 | SHOULD_FIX | 无统一「判别力自证」载体 | ✅ 新增 **V13 判别力自证清单**（表头固定） |
| M6 | SHOULD_FIX | A-Amends「`git diff` 只落在 dated 段落」不可机判 | ✅ 拆两份清单：① **dated 段**（仅 ADR-098 §2.6 D6 / ADR-101 §2.5 D5）② **文件 × 改动点**枚举；验收句改为「`git diff --stat` 文件集 == 本表并集，且 ADR 文件 hunk 仅覆盖 dated 段」 |
| M7 | SHOULD_FIX | V8 缺测量程序（节点集合无公共 API） | ✅ V8 钉死 sha256 前后比对流程（以扁平 Verilog 字节为准）+ 删「节点集合」措辞 + 投毒落 V13 |
| M8 | SHOULD_FIX | 无场景机制 AC | ✅ 新增 **V13**（Scenario DSL 行为 + 失败诊断） |
| M9 | NIT | V1/V2/V4/V10 细项缺失 | ✅ 逐条补齐（见 AC 补齐清单） |
| B1 | BLOCKER | 复位与在途事务竞态未定义 | ✅ `req-timing` 钉死：复位沿 ⇒ 句柄 `aborted` + 阻塞包装抛 reset-abort + 期望队列清空；Responder 清在途/响应但保留存储；释放后新事务正常 |
| B2 | SHOULD_FIX | `len=0 ↔ len>0` 切换与 `wr_beat.last` 默认值易踩 | ✅ 边界用例 **B-2**（先单拍再 `len=3` 四拍，逐拍 `last` 仅末拍为 1、总拍 `len+1`、中间拍 `resp/corrupt` 原样） |
| B3 | SHOULD_FIX | `wstrb=0` / 窄传 / 非对齐 / `size` 超限未定 | ✅ `req-responder` 钉死 `wstrb=0` ⇒ 无字节变更但回 `Okay`；**窄传 lane 约定 = 要求 `wstrb` 与 `addr` 低位一致（测试侧按地址移位 · 库不自动移位）**；`size_log2 > log2(DW/8)` ⇒ Driver 透传 / Responder 默认 `SlaveErr`；边界用例 **B-3** |
| B4 | SHOULD_FIX | 非对齐地址是常规错误路径输入 | ✅ 钉死「**Driver 不校验地址对齐，一律透传；Responder 按公式落字节、不判合法性**（非法判定由场景规则注入）」；边界用例 **B-4** |
| B5 | SHOULD_FIX | `len` 域宽 8 bit（0..255）/ `len=255` / 默认 `max_cycles` | ✅ 钉死支持 `len ∈ [0,255]`（含 `len=255` 构造与收尾）+ 默认上界 MUST ≥ `len+1` 且可调大；边界用例 **B-5** |
| B6 | SHOULD_FIX | 64 位地址回绕 / 越界行为 | ✅ 钉死「地址算术按 `AW` 解释 · **无符号自然回绕**；稀疏 map 越界写自动扩展」；边界用例 **B-6** |
| B7 | SHOULD_FIX | 写通道独立缓冲的配对规则 / 同拍双握手 | ✅ `req-transaction` + `req-responder` 钉死「两 `valid` 各自握手 · 同拍皆 `ready` 各算一次 · 不重发」；边界用例 **B-7**（W 先于 AW 多拍 + Core 路径 `wr_beat_ready` 延迟不 deadlock） |
| B8 | SHOULD_FIX | 记分板多 Driver / 同 `id` 串配 | ✅ 钉死「记分板按（**BFM 实例 × 方向**）各一个 FIFO · 按线序配对 · 逐笔断言 `id` 但绝不作键」；边界用例 **B-8**（两 Driver 同 `id` 不串配 + 同 Driver 读写同 `id` 并行不串配） |
| B9 | SHOULD_FIX | 同一端口叶被两个 BFM 绑定 | ✅ 钉死「同一 sim 内同一端口叶只能被一个 BFM 绑定（构造时登记叶集合 · 重复绑定抛 `std::logic_error`）」；边界用例 **B-9** |
| B10 | SHOULD_FIX | 拍间 `valid=0` 间隙 / 反压保持 | ✅ 钉死「beat 间 `valid=0` 间隙 MUST NOT 触发超时（超时按 `max_cycles` 计）· 响应保持直到握手」；边界用例 **B-10**（`ready` 每 2 拍拉 1 次的脚本用例） |
| B11 | NIT | `verify_rst_n_wiring.sh` 是**文本提及**判据 ⇒ 注释里写类名也误红 | ✅ 测试规范写明「注释用**角色名**（片上从设备 / TCM 从口）不用类名；每个 `TEST_CASE` MUST 经 harness 驱动 `rst_n`」 |

**未采纳 / 需 architect 侧留档的 2 条**（planner **不得**改架构文档 ⇒ 只登记）：

| # | 内容 | 处置 |
|---|---|---|
| C-1 | 契约详文 §3.1 的事务签名是**骨架**（缺 `opcode`/`burst`/逐拍 `wstrb`/原始入口）、§4.2 未给 `preload`/`peek`、§2.4 未定 `rst_n` 通知机制、§1 未定 `notify_reset()` 与异常类型 | ⇒ 登记为下方「**契约细化项**」（C-1 ~ C-5）⇒ **落 change 的 `design.md`**（实现层细则的正确载体）⇒ **不改** ADR-104 的决策、**不改**契约详文正文（若 builder P1 发现需改契约正文 ⇒ 走 architect dated addendum） |
| C-2 | ADR-104 §1.2 ㉑ 的体积快照（72,929 B / 余 799 B）已被本 change 的 fragment 行推进到 73,046 B / 余 682 B | ⇒ **不构成决策变更**（ADR 是决策文档，不是实测快照台账）⇒ 仅在本稿记录实测值；实施时以 `wc -c` 实测为准 |

## 架构依据

> 完整推导见 `docs/adr/ADR-104-ch-verif-traffic-library.md` §1（事实基线 25 条 · 逐条带出处）+ `.rddf/reviews/ADR-104-ch-verif-traffic-library.md`（oracle 2 轮 + critic 1 轮审稿记录）。本节只留**本稿增量**。

- **增量 1 · 能力缺口不是「缺一个流量发生器」而是「缺两个角色」**：canonical 端口束按「对端视角」命名 ⇒ 一个器件只占一个角色 ⇒ 「读写**所有** ch-* IP」在物理上需要**主端驱动器 + 从端应答模型**两个角色（ADR-104 §1.2 ① · §2.2 D2）。
- **增量 2 · 缺的不是「把流量打进去」而是「读回来有人判」**：现有三份 ad-hoc 原型（canonical 主端 helper / AXI4-Lite 夹具 / 手写从端模型）**都没有参考模型** ⇒ 期望值全靠各测试手写 ⇒ 错误路径族（Core `DecErr` / RAM `SlaveErr` / RegBlock RO `Okay` 三层）几乎不可测（ADR-104 §1.2 ⑨⑩⑪⑬）。
- **增量 3 · 落点与登记义务不是实现细节而是治理面**：新库落在 `include/` 且带 `ch-` 前缀 ⇒ 触碰 4 处既有口径（`include/AGENTS.md` 分类表 / ADR-098 §2.6 D6 保护面 / ADR-101 §2.5 D5 / `FABRIC_DENY`）+ 2 处同文副本 ⇒ 不先立决策就落盘 = 越界（ADR-104 Amends ①–⑤）。
- **增量 4 · 期望纪律必须写进库契约**：手推期望、禁抄仿真输出（`tests/test_ch_dev.cpp:16`）⇒ 新库 MUST NOT 引入「从仿真输出采样生成期望」，且 MUST 钉死**观测点**（否则「读回 BFM 自己写的槽位」⇒ DUT 没收到激励也恒绿）（ADR-104 §2.4 D4）。
- **增量 5 · 根 `AGENTS.md` 余量是硬约束**：写稿时实测 **73,046 B / FAIL 73,728 B ⇒ 余 682 B**（ADR §1.2 ㉑ 的 72,929 B / 799 B 为决策时快照，已漂移 117 B，**不构成决策变更**）⇒ 计数锚点**只原地改数字**，变更记录落 `.rddf/checks/`。

## 范围

- **In Scope**:
  - 新建 `include/ch-verif/`（namespace `ch::ch_verif`）**3 个头 + `AGENTS.md`**（清单见 What Changes）；**非 synthesizable · 不产生硬件节点 · 不进 RTL 产物面**；
  - 依赖边界护栏 `scripts/verify_ch_verif_no_forbidden_dep.sh`（C1 正向白名单 / C2 生产面反向禁令 / C3 纯库 `.d` 闭包 + `--self-test` 投毒）+ `ci.yml` 两调用 + `guard-reachability.md` 登记；
  - **期望/观测白名单护栏** `scripts/verify_ch_verif_oracle_whitelist.sh`（V9 判据 ①登记注释集 ②期望赋值右值禁 `get_port_value(` + V6 业务魔数正则 + `--self-test` 正反 fixture）+ `ci.yml` 调用 + `guard-reachability.md` 登记；
  - `FABRIC_DENY` 增 `ch-verif/` + 其 `--self-test` 投毒；
  - 公开面登记：`example-only-headers.tsv` **登记 1 条**（`include/ch-verif/ch_verif.h` · 聚合头 · 库侧零消费者）⇒ **`EXPECTED` 70 → 71**（被库内聚合头 include 的子头 **MUST NOT** 登记 ⇒ 否则 R5 必红）+ **2-TU ODR 链接目标**（补 `verify_header_odr.sh` 只测 `ch.hpp` 面的盲区）+ 位宽负例 TU 与正例对照；
  - **Amends ①②③⑤ 的 dated 回写**：ADR-098 §2.6 D6 允许清单 · ADR-101 §2.5 D5 dated 段 · `include/AGENTS.md` 分类表与 `STRUCTURE` 目录树 · `docs/architecture/generic-interconnect-architecture.md` §10 库族分类表；
  - 双后端：全部新测试按**根 `tests/` 用 `add_dual_backend_test`**、**`examples/**/tests/` 用同款 `set_tests_properties`**（`LABELS base;verilator_e2e` + `RESOURCE_LOCK verilator_backend` + PATH env + `TIMEOUT`）注册 + **五个**计数锚点同步（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` / **`EXAMPLES_TEST_SOURCES`**）+ `verify_test_counts.sh` / `verify_dual_backend_parity.sh` / `verify_example_test_wiring.sh` 绿；
  - 场景内容落 `examples/**/tests/`（≥1 个端到端业务场景）；**器件合法性真值表落测试侧具名文件**，且**同一张表同时生成激励与期望**（禁两处各写一份）；
  - capability `ch-verif` 的 change-local spec delta（`added ch-verif`）。
- **Out Scope**:
  - 协议层驱动器（AXI4-Lite / APB / …）—— 后补（ADR-104 §6②）；
  - 随机化流量 —— 后补（ADR-104 §6③）；
  - 覆盖率闭环的**机制选型**（登记面 `.tsv` + 护栏 idiom ⟷ 通用 functional coverage）—— 后补（ADR-104 §6①）；
  - **不动存量测试**：不删/不改名被 `.rddf/checks/interconnect-adapter-field-contracts.md` 引用的捕获 `TEST_CASE`（否则触发 `scripts/lib/interconnect_field_contracts.py` R3 白名单问题与 parity 锚点缩面）；
  - **不改任何硬件 IP 行为**、不改 canonical 端口束、不改 `MemMappedCore`；
  - **不改 ADR-104 的任何决策**、不改契约详文正文（实现层细化落 change `design.md`，见「契约细化项」）；
  - `ch-dev` 的 4B 字节道 / 错误码真值表**不**进库（留在测试侧手推期望）；
  - **已装配 SoC 内网口一律拒绑**（`ChRiscvSocCore::s2` / `ChRiscvSocIpBlock::i_fabric,d_fabric` / `ChSocDirectPath::up` 等 `num_srcs()>0` ⇒ V2 抛 `std::logic_error`）⇒ 本库覆盖面 = **独立夹具 / 未连线子口 / SoC 顶层外引口**上的 ch-* IP，**不是**装配体内网；
  - **后补项 MUST NOT 被首版 API 形态阻断**：同方向多 outstanding、协议层、随机化均为**可叠加扩展** ⇒ Driver/Responder 的构造签名与热点接口 MUST NOT 写死单 role 特例。

## 关键场景

- **GIVEN** 一个 `ChMemMappedRamSlave`（独立夹具实例）· **WHEN** 用 `MemMappedDriver` 写 `0x8000_0008`（整字）后读回 · **THEN** 读回值 == 手推期望（`0xA1B2C3D4`）· 非法 `size/len/burst/opcode` **返回** `kRespSlaveErr`（不抛断言失败）· `id` 回显一致。
- **GIVEN** 一个 `ChStreamDCache`（同一 DUT 实例）· **WHEN** `MemMappedDriver` 驱动 `up`、`MemMappedResponder` 应答 `down` · **THEN** 冷 miss 的 4 笔下游读被逐笔观测 · 温命中 0 笔 · 写命中合并（`resp==Okay && !corrupt`）· 注入 `corrupt=1` 时该行失效并重发同址读。
- **GIVEN** 一个 `ChCpuMemBridge` · **WHEN** `MemMappedResponder` 在 `fabric` 面注入 `(resp=Okay, corrupt=1)` · **THEN** 桥 CPU 侧输出 `R.status == kRespSlaveErr`（`norm(resp, corrupt)` 映射）· 对照组 `(resp=Okay, corrupt=0)` ⇒ `R.status == kRespOkay`。
- **GIVEN** 一个 `MemMappedCore`（≥2 master）· **WHEN** 两个 `MemMappedDriver` 实例在同一拍序列同时活动 · **THEN** 请求最终都被服务 · 同从口不并发 · 异从口可并发（**不比较 grant 序列** —— canonical 不承诺）。
- **GIVEN** ch-riscv mini SoC 的 s1 MMIO 窗口（**顶层外引口**）· **WHEN** 场景「写 RegBlock 寄存器 → 读回 → 触发 s0 RAM 写 → 读回比对」· **THEN** 每步期望值来自**手推字面量**、观测点取自 **DUT 输出端口**；另加一条错误路径（窗口外访问 ⇒ `SlaveErr`）。
- **GIVEN** 任何绑定 BFM 的 DUT · **WHEN** 发射扁平 Verilog · **THEN** 产物与未绑定时**逐字节相同**（sha256 A == B）⇒ 证明「库不产生硬件节点」。

## Why

- **为什么不是「再加一个测试文件」**：三份 ad-hoc 原型已证明逐拍驱动 `valid/ready` 的写法会**重复三遍且各不相同**（一份不容忍反压、一份不容忍请求通道反压、一份手写状态机）⇒ 缺陷族（未驱动端口 / 协议违规 / 恒绿）反复出现在**每个新 DUT** 上 ⇒ 收口点必须是**库**而不是文件。
- **为什么必须是两个角色**：canonical 端口束按对端视角命名 ⇒ 单个「发生器」无法同时覆盖从端器件与主端器件 ⇒ 而诉求「读写**所有** ch-* IP」**同时**包含这两类 ⇒ 少一个角色就有一半的 ch-* IP 不可测。
- **为什么必须有参考模型**：没有它，「写后读回」无人判 ⇒ 库退化为「把流量打进去」= 协议冒烟；有了它（且严格分层错误码）⇒ 错误路径族才可测 ⇒ 这是「更接近业务场景」的**前提**。
- **为什么不是扩 `.verif`**：`.verif` 的 IR **无运行期变量 / 无读值返回槽 / 无地址索引存储** ⇒ 表达不了「按 DUT 运行期地址从存储模型取数应答」的通用 Responder 与动态记分板；再加事务原语须在 `.verif` 两执行后端各实现一遍状态机（≠ Simulator 双后端）⇒ **详见 ADR-104 §2.6**。
- **为什么必须先落 ADR**：新库落在 `include/` 且带 `ch-` 前缀 ⇒ 触碰 4 处既有口径 + 2 处同文副本 ⇒ 不先立决策就落盘 = 越界 + 口径漂移（ADR-104 已把 5 项 Amends 显式化）。

## What Changes

### 头文件清单（**数量与归属以此表为准**）

| 头路径 | 内含公共类型 | 库侧消费者 | `example-only-headers.tsv` |
|---|---|---|---|
| `include/ch-verif/ch_verif_mem_mapped.h` | `MemMappedDriver` · `MemMappedResponder` · `MemMappedScheduler` · `MemMappedResp` / `MemMappedReadResult` · `protocol_error` 等异常类型 | 被同目录 `ch_verif_scenario.h` 与 `ch_verif.h` include ⇒ **有库侧消费者** | **不登记**（登记即 R5 必红） |
| `include/ch-verif/ch_verif_scenario.h` | `Scenario` · `ScenarioStep` · 记分板 | 被 `ch_verif.h` include ⇒ **有库侧消费者** | **不登记** |
| `include/ch-verif/ch_verif.h`（**聚合头**） | 聚合入口（include 上述两个） | **无**库侧消费者（消费者 = tests/examples） ⇒ **违规头** | **登记 1 条** ⇒ `EXPECTED` **70 → 71** |
| `include/ch-verif/AGENTS.md` | 库级约定文档（非头文件） | — | 不适用 |

⇒ **3 个头 + 1 份 AGENTS.md**；登记 **1** 条 ⇒ `EXPECTED` = **71**（builder MUST 以 `verify_example_only_headers.sh` 的**实测三态判定**为准；若实现中子头未被聚合头 include，则相应子头变为违规头并需同步改 `EXPECTED`）。

### 新增/修改清单

- **新增** `include/ch-verif/ch_verif_mem_mapped.h` · `include/ch-verif/ch_verif_scenario.h` · `include/ch-verif/ch_verif.h` · `include/ch-verif/AGENTS.md`。
- **新增** `scripts/verify_ch_verif_no_forbidden_dep.sh`（C1/C2/C3 + `--self-test`）· `scripts/verify_ch_verif_oracle_whitelist.sh`（V9 判据 + V6 业务魔数正则 + `--self-test` 正反 fixture）。
- **新增** 测试与目标（**清单**）：

| target | 源 | 类型 | 标签 | CTest 归属 | 锚点增减 |
|---|---|---|---|---|---|
| `test_ch_verif_driver` | `tests/test_ch_verif_driver.cpp` | 双后端（根 `tests/` ⇒ `add_dual_backend_test`） | `base;verilator_e2e` | lib | `CTEST_TOTAL` lib +1 · `VERILATOR_E2E_TOTAL` lib +1 · `DUAL_BACKEND_PARITY_TOTAL` +1 · `DUAL_BACKEND_PARITY_PAIRS` +N |
| `test_ch_verif_responder` | `tests/test_ch_verif_responder.cpp` | 双后端 | `base;verilator_e2e` | lib | 同上（各 +1 文件） |
| `test_ch_verif_scenario` | `tests/test_ch_verif_scenario.cpp` | 双后端 | `base;verilator_e2e` | lib | 同上（各 +1 文件） |
| `test_ch_verif_oracle_whitelist`（护栏自检 ctest） | `tests/test_ch_verif_guards.cpp` | 单后端（护栏 `--self-test`） | `base` | lib | `CTEST_TOTAL` lib +1 |
| `test_ch_verif_compile_fail_*`（4 类位宽负例 + 1 类误绑负例） | `tests/compile_fail/ch_verif_*.cpp` | compile-fail | `base` | lib | `CTEST_TOTAL` lib +N（按既有 compile-fail 目标注册惯例） |
| `test_ch_verif_odr`（2-TU ODR 链接） | `tests/odr/test_ch_verif_odr_*.cpp` | 单后端 | `base` | lib | `CTEST_TOTAL` lib +1 |
| `test_ch_verif_soc_scenario` | `examples/ch-riscv-soc-common/tests/test_ch_verif_soc_scenario.cpp` | **examples 侧**（同款 `set_tests_properties`，非 `add_dual_backend_test`） | `base;verilator_e2e` + `RESOURCE_LOCK` + PATH env + `TIMEOUT` | examples | `EXAMPLES_TEST_SOURCES` 的 `ch-riscv-soc` bucket +1 · `CTEST_TOTAL` 对应 bucket +1 |

- **修改** `scripts/verify_interconnect_fabric_boundary.sh`（`FABRIC_DENY` 增项 + `--self-test` 投毒）· `scripts/verify_example_only_headers.sh`（`EXPECTED` 70 → 71）· `.rddf/checks/example-only-headers.tsv`（+1 行）· `.rddf/checks/guard-reachability.md`（+2 个新护栏）· `.github/workflows/ci.yml`（+4 调用：两个新护栏的主判据与 `--self-test`）· `include/AGENTS.md`（分类表具名例外行 + `STRUCTURE` 目录树）· `docs/architecture/generic-interconnect-architecture.md` §10 · `docs/adr/ADR-098-*.md` §2.6 D6（dated 段）· `docs/adr/ADR-101-*.md` §2.5 D5（dated 段）· 根 `AGENTS.md`（**只原地改五个计数锚点的数字**）。
- **不动** `include/interconnect/**` · `include/ch-*/**`（除新增 `include/ch-verif/`）· `src/**` · 任何硬件 IP 行为 · 既有测试的 `TEST_CASE` 名。

## Acceptance

> 与 ADR-104 的 V1–V12 **逐条对应并已补齐 metis 指出的等强度缺口**（补齐清单见 metis 结论 A15 / M9）��change 立项后由 planner 回填 ADR 的 AC 映射占位。

- [ ] **V1（两角色 + 类型绑定 + 位宽边界）**：两个角色各自只收对应端口束对象类型；误绑 compile-fail TU + 正例对照；**库头顶部含「canonical 端口束视角对照表」**；位宽四类负例 TU（`DW != 8*SW` / `SW > 8` / `AW > 64` / `IDW > 64`）各 ≥1 + 边界合法正例编译通过
- [ ] **V2（绑定校验 + 面外输入归属）**：内部驱动口绑定 ⇒ 抛 `std::logic_error`（非 `assert`）；**同一端口叶被第二个 BFM 绑定 ⇒ 同样抛 `std::logic_error`**；初始化后**逐叶读值 == 契约 §2.3 表定常量**（5 个 `*_ready=1` · `valid=0` · `wr_beat_last=1`）；`rst_n` 与 RAM `direct_*` 由 harness 驱动且有判据（正常路径置空闲值后读回不变；故意 `direct_we=1` 一次 ⇒ 存储被污染 ⇒ 反证未驱动端口读到未定义值）
- [ ] **V3（Driver 事务语义）**：返回 `resp` · 容忍反压（等 `ready`，不丢拍不重发）· 逐拍 `resp`/`corrupt` · `last` 恰在第 `len` 拍且总拍数 == `len+1` · 逐笔 `id` 回显 · 写通道两 `valid` 独立握手（同拍皆 `ready` 各算一次 · W 先呈递不 deadlock）· **协议违例抛 `protocol_error` 且消息含端口前缀 + 事务描述 + expected/actual**（不抛断言）· 超时抛异常（消息含端口前缀与事务描述）· 同方向二次 submit 排队不抛错
- [ ] **V4（Responder 语义）**：稀疏字节存储 + 默认读 0 + 越界自动扩展 · `preload` / `peek` 公共 API · 按 `wstrb` 选字节（无 RMW · 邻字节保持）· `beat_addr(k)` **INCR 步进 `1<<size_log2` / FIXED 不变**（各配一条用例）· 字节道地址 `(beat_addr & ~(SW-1)) + i` · 读 `len+1` 拍末拍 `last=1` · 写收至 `last` 后发保持型 `wr_resp` · `ready==0` 保持 `valid`+payload · `wstrb=0` ⇒ 无字节变更但回 `Okay` · 默认可服务判定（未知 opcode / 保留 burst / `size_log2 > log2(DW/8)` / `len > 255` ⇒ 默认 `SlaveErr`，**注入规则优先**）· 复位清在途但保留字节存储
- [ ] **V5（判别力成对对照）**：`corrupt=0` vs `corrupt=1` 成对用例（桥 `norm` / cache 行失效重读）+ 各自反向对照（改错期望必红）—— **证据挂 V13 自证清单**
- [ ] **V6（库内无业务语义）**：只扫 `include/ch-verif/**` 剥注释后：无业务寄存器偏移 / SoC 地址魔数（**正则 = 十六进制 ≥ 16 位地址字面量 + 黑名单符号 `ch_dev`/`RamSlave`/`RegBlock`**）· 无 `ch-dev` 合法性常量；无 `__io(` / `ch_reg<` / `ch_mem<` / `ch_module<` / `public ch::Component`；**反向判据**：注入 `0x8000_1234` 或 `ch_dev` 符号后该判据**必红**（合法 `0`/`SW`/`DW` 常量不误报）—— **判据落 `verify_ch_verif_oracle_whitelist.sh` 的 `--self-test`**
- [ ] **V7（复用覆盖 + 并发形态）**：**具名 DUT**（`ChMemMappedRamSlave` + `ChMemMappedRegBlock` + `ChStreamDCache`【**同一实例** `up` Driver + `down` Responder】**或** `ChCpuMemBridge`【`fabric` Responder】，**均为独立夹具实例**）；分层错误期望真值表（Core `DecErr` / RAM `SlaveErr` / RegBlock RO `Okay`）· 同实例 Driver+Responder 并发 · ≥2 Driver 争用（不比较 grant 序列）· 正常多拍只在 Driver↔Responder 回路测 · **RAM / RegBlock / cache `up`（**仅窗口内**）** 的 `len=1` 作错误多拍 framing 判据（恰收 `len+1` 拍 `SlaveErr` · 末拍 `last=1` · `id` 回显 · 随后下一笔正常读仍成功）· **cache `up` 窗口外** = 1:1 透传不校验 `len` ⇒ **不属**该判据 · **bridge 不属 `len=1` 载体**（`fabric` 是主端面不能用 Driver；CPU 侧非法帧本地消费 ⇒ 期望 = `opcode_err` 单拍脉冲 + 下游请求计数不增 + 无 `r_out` 响应 ⇒ 按「等响应」写必超时）
- [ ] **V8（非 RTL 产物面 + 不恒绿）**：**测量程序**：同一测试内 DUT 构造 → 第一次 `toVerilog`（sha256 A）→ 构造 Simulator + 绑定 BFM + 跑 N 拍 → 第二次 `toVerilog`（sha256 B）→ 断言 A == B（**以扁平 Verilog 文件字节为准**；「context 节点集合」无公共 API ⇒ 不作判据）；另加「绑定 BFM 后确有事务握手（Driver/Responder 计数与 DUT 输出均非零变化）」+ 静态负向；投毒（临时注入 `ch_reg`）⇒ A ≠ B —— **证据挂 V13**
- [ ] **V9（期望/观测双白名单可核）**：**载体 = `scripts/verify_ch_verif_oracle_whitelist.sh`**（判据 ① `tests/test_ch_verif_*.cpp` 与 `examples/**/tests/test_ch_verif_*.cpp` 每个 `TEST_CASE` 含 `@expect-source:` 标记（hand-derived / preloaded-pattern / protocol-invariant）+ `@observe:` 标记（DUT 观测端口名），各 ≥1 条；判据 ② 期望赋值右值不得含 `get_port_value(`（剥注释后））+ `--self-test` 正反 fixture + `ci.yml` 调用 + `guard-reachability.md` 登记；**实跑命令 + 退出码 MUST 记入验收报告**
- [ ] **V10（护栏三判据 + CI 可达）**：`verify_ch_verif_no_forbidden_dep.sh` 的 C1（库源码正向白名单 · **标准库头豁免**）/ C2（生产面反向禁令）/ C3（纯库 `.d` 闭包 · 按 `CMakeFiles/<target>.dir/` 路径段精确匹配）齐 + `--self-test` 投毒必红/还原复绿 + git mode `100755` + `ci.yml` 主判据与 `--self-test` 两调用（**C3 步骤 MUST 先 build 纯库目标并断言 `.d` 存在非空**）+ `guard-reachability.md` 同步 + **目标名不得含子串 `ch_dev`**（避免被既有 ch-dev 护栏误扫）
- [ ] **V11（既有护栏不回归）**：**13 个**护栏全绿 —— `verify_agents_size` · `verify_docs_links` · `verify_header_self_contained` · `verify_public_api_visibility` · `verify_guard_reachability` · `verify_interconnect_fabric_boundary` · `verify_example_only_headers` · `verify_test_counts` · `verify_dual_backend_parity` · `verify_rst_n_wiring` · `verify_input_port_required_registry` · **`verify_example_test_wiring`** · **`verify_example_assertion_quality`**（+ `verify_runtime_budget_registry` 若登记表要求）⇒ **每条 MUST 记录「命令 + 退出码」**；另加 2-TU ODR 链接目标 + 根 `AGENTS.md` 实测 ≤ 73,728 B（只原地改数字 · 变更记录落 `.rddf/checks/`）
- [ ] **V12（双后端真实执行）**：根 `tests/` 新测试经 `add_dual_backend_test`；`examples/**/tests/` 场景测试经同款 `set_tests_properties`（`LABELS base;verilator_e2e` + `RESOURCE_LOCK verilator_backend` + PATH env + `TIMEOUT`）⇒ **机判非 WARN-skip**：用例在 verilator 真跑通后打印统一 marker **`DUAL_BACKEND: verilator=RAN`**，CI 证据步骤 **grep 该 marker 且断言无 WARN-skip 文案**；**verilator 可用 job = 双后端 CI job（`ctest -L verilator_e2e`）**；五个计数锚点同步（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` / `EXAMPLES_TEST_SOURCES`）
- [ ] **V13（场景机制 + 判别力自证清单）**：① **Scenario DSL 行为**：步骤类型（读 / 写 / 期望断言 / 注入错误规则 / 配置 ready 脚本）顺序执行 · 失败即停且异常消息含**步骤号 + 端口名 + 描述** · `Scenario::run()` 完成 ⇒ 正常返回、超时 ⇒ 异常；**并发/多主用例 MUST 直接用 Scheduler + 句柄 API，不受顺序 DSL 限制** ② **判别力自证清单**（表头固定：判据 | 投毒方式 | 期望失败信号（退出码/文本） | 载体（guard `--self-test` 或 `.rddf/checks/ch-verif-verification-evidence.md` 行）| 实测结果）覆盖 V5 / V6 / V8 / V12 的全部「必红」项
- [ ] **V-A-Amends（治理面同步）**：**两份清单** —— ① **dated 段**（仅 `docs/adr/ADR-098-*.md` §2.6 D6 与 `docs/adr/ADR-101-*.md` §2.5 D5，锚点为新增 dated 段文本）② **文件 × 改动点**枚举（`include/AGENTS.md` 分类表行 + `STRUCTURE` 目录树行 · `docs/architecture/generic-interconnect-architecture.md` §10 表行 · `scripts/verify_interconnect_fabric_boundary.sh` 的 `FABRIC_DENY` 元组 · `.rddf/checks/example-only-headers.tsv` 行 · `.rddf/checks/guard-reachability.md` 行 · `.github/workflows/ci.yml` 调用行 · 根 `AGENTS.md` 五个锚点数字）⇒ 验收句 = 「`git diff --stat` 的文件集 == 本表并集，且**两个 ADR 文件的 hunk 仅覆盖 dated 段**」

### 边界与失败模式（挂进 V3/V4/V7 的用例清单）

| # | 场景 | 期望 |
|---|---|---|
| B-1 | 读在途 → 复位 → 读新地址 | 句柄转 `aborted` + 阻塞包装抛 reset-abort + 期望队列清空 + 释放后新事务正常；Responder 保留字节存储 |
| B-2 | 同一 Driver 先 `len=0` 再 `len=3`（四拍写 + 读） | 逐拍 `last` 仅第 4 拍为 1 · 总拍 `len+1` · 中间拍 `resp/corrupt` 原样保留 |
| B-3 | `wstrb=0` / 窄传（`wstrb` 与 `addr` 低位不一致）/ `size_log2 > log2(DW/8)` | `wstrb=0` ⇒ 无字节变更但回 `Okay`；窄传按**调用方已移位**的 lane 落字节（库不自动移位）；超 `size` ⇒ Driver 透传 / Responder 默认 `SlaveErr` |
| B-4 | 非对齐地址（`0x8000_0002`）写读 | Driver **不校验对齐**、一律透传；Responder 按公式落字节、不判合法性 ⇒ 写后读回一致（合法性判定由场景规则注入） |
| B-5 | `len=255`（256 拍）与 `max_cycles` 边界 | 构造与收尾正确；默认超时上界 ≥ `len+1` 且可调大；`max_cycles==0` 且 `done()` 已真 ⇒ 正常返回，否则超时 |
| B-6 | 极值地址（`AW=64` · `0xFFFF_FFF8`）+ 多拍 INCR | 地址算术按 `AW` 解释 · 无符号自然回绕；稀疏存储越界写自动扩展 |
| B-7 | W 数据拍先于 AW 到达（多拍）+ 经 `MemMappedCore`（`wr_beat_ready` 延迟） | 不 deadlock；两 `valid` 各自握手 · 同拍皆 `ready` 各算一次 · 不重发 |
| B-8 | 两个 Driver 同 `id` 并发 + 同一 Driver 读写同 `id` 并行 | 记分板按（**BFM 实例 × 方向**）各一 FIFO ⇒ 不串配 |
| B-9 | 同一端口叶被第二个 BFM 绑定 | 构造即抛 `std::logic_error` |
| B-10 | `ready` 每 2 拍拉 1 次（拍间 `valid=0` 间隙） | 间隙 **不触发超时**（超时按 `max_cycles` 计）· 响应保持直到握手 |

## 契约细化项（builder P1 MUST 落进 change 的 `design.md`）

> ⚠️ 这些是**实现层细则**（不是架构决策）⇒ 落 `openspec/changes/<name>/design.md`（正确载体）；**不改** ADR-104 的决策、**不改**契约详文正文（若 P1 发现需改契约正文 ⇒ 走 architect dated addendum）。

| # | 契约落点 | 细化要求 |
|---|---|---|
| C-1 | 契约详文 §3.1 事务签名（骨架） | 扩到本稿 `req-transaction` 的**完整参数面**（`addr`/`opcode`/`size_log2`/`len`/`burst`/`id` + 写逐拍 `data`/`wstrb`/`last` + **低层原始入口**）⇒ 并写明 `size_log2` 的透传语义 |
| C-2 | 契约详文 §4.2 存储 | 补稀疏容器语义（默认读 0 · 越界自动扩展）+ `preload` / `peek` API + 地址回绕规则 |
| C-3 | 契约详文 §2.4 复位 | 补 `rst_n` 通知机制（harness 驱动 → 调度器采样 → `notify_reset()`）+ 复位沿的句柄/队列语义 + 异常类型分工 |
| C-4 | 契约详文 §1 调度器 | 补 `notify_reset()` 与异常类型（`protocol_error` 等）的定义位置 + `run_until` 的 `max_cycles==0` 边界 |
| C-5 | 契约详文 §3.2 断言 | 明确「库内协议违例一律抛异常 · 禁 `assert`/Catch2」+ 消息前缀格式 + `msg` 命名禁忌 |

## Capabilities

- **新增 capability `ch-verif`**（change-local delta · `added ch-verif`）—— canonical MemMapped 家族的测试侧激励设施：
  - **Requirement: 两角色与端口束绑定（req-roles）** —— Driver 绑 `MasterPorts` 面、Responder 绑 `SlavePorts` 面；误绑编译期失败；同一端口叶唯一绑定
  - **Requirement: 绑定校验与面外输入职责（req-binding）** —— `num_srcs()==0` + `data_map()` 存在性校验（失败抛异常）；逐叶空闲值表；`rst_n` 与面外输入归 harness；只绑未连接边界口
  - **Requirement: 单调度器与通道握手契约（req-timing）** —— 一拍微步（驱动 → eval → 沿前采样 → 仅调度器 tick → 沿前快照更新）；五通道握手 / 反压保持 / `last` framing / 超时上界 / 复位契约
  - **Requirement: 异常类型与断言纪律（req-errors）** —— 协议违例一律抛具名异常（禁 `assert`/Catch2）；超时 / 绑定失败 / 非法运行时参数各用明确类型；消息含端口前缀 + 事务描述 + expected/actual
  - **Requirement: 事务语义与顺序契约（req-transaction）** —— 完整参数面 + 低层原始入口；`resp` 逐拍可见；按方向单 outstanding、按方向按序、读写可并行；`total_single_outstanding` 场景显式开启
  - **Requirement: Responder 字节存储与协议机制（req-responder）** —— 稀疏存储 + `preload`/`peek`；`wstrb` 选字节；`beat_addr` INCR/FIXED；读写 framing；默认可服务判定 + 注入优先
  - **Requirement: 依赖正向白名单与生产面反向禁引（req-dependency）** —— 只依赖 canonical + core + simulator + utils；标准库头豁免；`include/**`（除自身）与 `src/**` 不得引 `ch-verif/`；三判据常驻护栏
  - **Requirement: 零硬件库与非 RTL 产物面（req-not-hardware）** —— 不产生硬件节点；绑定前后扁平 Verilog sha256 相同；位宽编译期约束 + 负例 TU
  - **Requirement: 期望来源与观测点双白名单（req-oracle）** —— 期望来源白名单 + 观测点白名单 + 登记注释集 + 机械判据
  - **Requirement: 场景机制与语料分离（req-coverage-form）** —— 库只提供机制（步骤类型 / 失败即停 / 诊断）；业务语料与器件真值表在测试侧；并发用例走句柄 API

## 映射表（req-id ↔ Capability Requirement ↔ V 编号 ↔ 测试目标）

| req-id | Capability Requirement | V 编号 | 测试目标 / 载体 |
|---|---|---|---|
| req-roles | 两角色与端口束绑定 | V1 | `tests/compile_fail/ch_verif_bind_*.cpp` + `tests/test_ch_verif_driver.cpp` |
| req-binding | 绑定校验与面外输入职责 | V2 | `tests/test_ch_verif_driver.cpp`（`device` 子例） |
| req-timing | 单调度器与通道握手契约 | V3 · B-1 · B-5 · B-7 · B-10 | `tests/test_ch_verif_driver.cpp` |
| req-transaction | 事务语义与顺序契约 | V3 · V7 · B-2 · B-3 · B-8 | `tests/test_ch_verif_driver.cpp` |
| req-errors | （并入「单调度器与通道握手契约」的异常分工） | V3 · V13 | `tests/test_ch_verif_driver.cpp` |
| req-responder | Responder 字节存储与协议机制 | V4 · V7 · B-3 · B-4 · B-6 | `tests/test_ch_verif_responder.cpp` |
| req-oracle | 期望来源与观测点双白名单 | V9 | `scripts/verify_ch_verif_oracle_whitelist.sh` + `tests/test_ch_verif_guards.cpp` |
| req-dependency | 依赖边界与零硬件库 | V5 · V6 · V10 | `scripts/verify_ch_verif_no_forbidden_dep.sh` + `scripts/verify_ch_verif_oracle_whitelist.sh` |
| req-not-hardware | 依赖边界与零硬件库 | V8 · B-4 | `tests/test_ch_verif_driver.cpp`（sha256 前后比对子例） |
| req-coverage-form | 场景机制与语料分离 | V7 · V13 | `tests/test_ch_verif_scenario.cpp` + `examples/ch-riscv-soc-common/tests/test_ch_verif_soc_scenario.cpp` |

## Impact

- **正面**：canonical MemMapped 家族的**全部** ch-* IP 获得统一的事务级激励 + 参考模型 + 错误码分层 ⇒ 错误路径族从「几乎不可测」变为「一等功能」；新 DUT 不必再手写逐拍 `valid/ready`；三份 ad-hoc 原型有了收敛落点（**不强制迁移** —— 存量测试不动）。
- **负面**：新增一个公开面（`include/ch-verif/`）⇒ 连带 **5 项 Amends** + **3 处登记面**（`example-only-headers.tsv` / `guard-reachability.md` / `ci.yml`）+ **2 个新护栏** + 根 `AGENTS.md` **五个**计数锚点；**根 `AGENTS.md` 余量仅 682 B**（实测 73,046 B / FAIL 73,728 B）⇒ 只能原地改数字（变更记录落 `.rddf/checks/`）。
- **风险**：`ch-*` 前缀语义被开「具名例外」⇒ 后续若有人以为 `ch-` 前缀可自选归类 ⇒ 由「默认语义不变 + 唯一具名例外 + 分类登记」三句约束 + ADR-101 D5 dated 段兜住；库与 `ch-dev` 的 4B 语义**两处并存**（有意为之：库不持器件语义）⇒ 由测试侧**同一张**真值表承接，不是漂移源；**共享文件竞态**（与另两条 ch-riscv change 并行）⇒ 已登记合并顺序。
- **不做**：不改任何硬件行为 ⇒ 对既有 RTL 产物面**零影响**（V8 的逐字节相同判据即证据）。
