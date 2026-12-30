# ch-verif Specification

## Purpose

定义 canonical MemMapped 家族**测试侧**激励与参考模型库（`include/ch-verif/` · namespace `ch::ch_verif`）的契约：提供 `MemMappedDriver`（绑 `MemMappedMasterPorts` · 扮演总线主端）与 `MemMappedResponder`（绑 `MemMappedSlavePorts` · 扮演总线从端）两个角色，由单一 `MemMappedScheduler` 以一拍微步推进，并配套 `Scoreboard` / `Scenario` 场景机制。库**非 synthesizable**，只服务 tests / examples，不产生硬件节点、不进 RTL 产物面。

- **覆盖**：两角色与端口束绑定 · 绑定校验与面外输入职责 · 单调度器与通道握手契约 · 异常类型与断言纪律 · 事务语义与顺序契约 · Responder 字节存储与协议机制 · 依赖正向白名单与生产面反向禁引 · 零硬件库与非 RTL 产物面 · 期望来源与观测点双白名单 · 场景机制与语料分离。
- **边界**：不改任何硬件 IP 行为；库内不含业务寄存器偏移 / 器件合法性真值表（业务语料与真值表留在测试侧）；协议层驱动器 / 随机化流量 / 覆盖率闭环机制不在本 capability。

## Requirements

### Requirement: 两角色与端口束绑定（req-roles）

库 MUST 提供两个角色且各自绑定一套 canonical 端口束：`MemMappedDriver` 只收 `MemMappedMasterPorts<AW,IDW,DW,SW>&`（扮演总线主端 · 驱动 20 个 `ch_in` / 消费 13 个 `ch_out`）、`MemMappedResponder` 只收 `MemMappedSlavePorts<AW,IDW,DW,SW>&`（扮演总线从端 · 驱动 13 个 `ch_in` / 消费 20 个 `ch_out`）；误绑 MUST 编译期失败（compile-fail TU）；同一 sim 内同一端口叶 MUST NOT 被两个 BFM 绑定（重复绑定 MUST 抛 `std::logic_error`）

#### Scenario: scenario-role-binding（两个角色）

- **WHEN** 以错误的端口束对象类型构造
- **THEN** MUST 编译失败且诊断可归因

### Requirement: 绑定校验与面外输入职责（req-binding）

绑定 MUST 校验被驱动 `ch_in` 叶 `num_srcs()==0` 且其 node id 在 `sim.data_map()` 中，失败 MUST 抛 `std::logic_error`（不得用 `assert`）；BFM MUST 把**自己驱动的全部 `ch_in` 叶**初始化为**逐叶表定常量**（契约详文 §2.3 的两张表：5 个 `*_ready` 默认 `1`、所有 `valid` 默认 `0`、`wr_beat_last` 默认 `1`、其余 payload 默认合法值）⇒ 初始化后每个 `ch_in` 叶读值 MUST == 表定常量；`rst_n` 与面外输入 MUST 由**场景 harness**（测试文件内 helper · 不入库）驱动；BFM MUST NOT 绑定已连接边界口（`num_srcs()>0`）

#### Scenario: scenario-binding-guard（一个已被内部 driver 驱动的口）

- **WHEN** 尝试绑定该面
- **THEN** MUST 抛 `std::logic_error` 且不进入仿真

### Requirement: 单调度器与通道握手契约（req-timing）

一拍 MUST 由唯一调度器推进：驱动 → `eval_combinational` → 沿前采样握手与 payload → 仅调度器 `tick()` → 用沿前快照更新状态；任何 BFM 方法 MUST NOT 调用 `sim.tick()`；BFM MUST 提供非阻塞句柄式内核（`submit_read`/`submit_write` 返回可查询句柄），阻塞式 API MUST 只是「请求调度器推进直到句柄完成」的包装；调度器 MUST 提供单拍推进原语与 `run_until(done, max_cycles)`，且 MUST 区分「done 先为真 ⇒ **正常返回**」与「到界未完成 ⇒ **抛超时异常**」；`max_cycles == 0` 且 `done()` 已真 MUST 正常返回、否则 MUST 超时；**复位通知机制 MUST 钉死**：`rst_n` 由 harness 驱动、调度器每拍采样后 MUST 调用各 BFM 的 `notify_reset()`；复位沿 MUST 使 Driver 在途句柄转 `aborted`（阻塞包装抛 reset-abort 异常）、清空期望队列，Responder 清在途/待发响应/`valid` 但保留字节存储；复位释放后新事务 MUST 正常

#### Scenario: scenario-single-clock（一个 Driver 与一个 Responder 同时在线）

- **WHEN** 场景推进多拍
- **THEN** 每拍只被推进一次且握手采样落在沿前窗口

### Requirement: 事务语义与顺序契约（req-transaction）

Driver 事务 API MUST 返回 `resp`（不得假设 `Okay`）、MUST 容忍反压（等 `ready`，不丢拍不重发）、MUST 保留逐拍 `resp`/`corrupt` 序列、MUST 断言 `last` 恰在第 `len` 拍且总拍数 == `len+1`、MUST 逐笔断言 `id` 回显（`id` 不得作配对键）；**参数面 MUST 完整**：读写均 MUST 能指定 `addr` / `opcode` / `size_log2` / `len` / `burst` / `id`，写 MUST 支持**逐拍** `data`/`wstrb`/`last`（含 `wstrb=0` 与逐拍不同值），并 MUST 提供**低层原始入口**以便构造非法编码（保留 opcode / `kBurstWrap` / 保留 burst / 超 `size`）；写通道的 `wr_addr_valid` 与 `wr_beat_valid` MUST 各自独立保持到各自 `ready` 握手后撤销（同拍两者皆 `ready` 时各算一次握手）；顺序契约 MUST 为「每方向单 outstanding、按方向按序，读写可并行」；**同方向在首笔未完成时再次 submit MUST 排队至前一笔完成**（不抛错）；读写同 `id` MUST 合法；**`total_single_outstanding` MUST 由场景显式开启（默认 `false` · 不写死在 Driver）**

#### Scenario: scenario-transaction-semantics（一个返回 `SlaveErr` 的从端）

- **WHEN** Driver 发起一笔读
- **THEN** 返回值 MUST 携带 `resp=SlaveErr` 而非断言失败

### Requirement: 异常类型与断言纪律（req-errors）

库内**协议违例 MUST 一律 `throw` 具名异常**（如 `ch::ch_verif::protocol_error` · 继承 `std::runtime_error` · `what()` 含端口前缀 + 事务描述 + expected/actual）；MUST NOT 使用 `assert`（CI 有 `-DNDEBUG` ⇒ 恒绿）或 Catch2；异常类型 MUST 区分：协议违例 / 超时 / 绑定失败（`std::logic_error`）/ 非法运行时参数；测试侧用 `REQUIRE_THROWS_AS` / `REQUIRE_THROWS_WITH` 判；异常消息构造 MUST 避开局部变量名 `msg`（`CHERROR` 宏同名变量陷阱）

#### Scenario: scenario-error-contract（一笔 `last` 位置错误的响应）

- **WHEN** Driver 收集该响应
- **THEN** MUST 抛 `protocol_error` 且消息含端口前缀与期望/实际

### Requirement: Responder 字节存储与协议机制（req-responder）

Responder MUST 只提供 TB 参数化字节存储与 canonical 协议机制，MUST NOT 内置 `ch-dev` 合法性真值表或任何业务语义常量；存储 MUST 为**稀疏字节存储**（`std::map<uint64_t,uint8_t>` · 默认读 `0` · 越界写自动扩展），并 MUST 提供 `preload(addr, bytes)`（预装载字面量图案）与 `peek(addr, n)`（回读已提交字节）公共 API；存储 MUST 按 `wstrb` 选字节（无 RMW · 邻字节保持）；字节道地址 MUST 为 `beat_addr(k) = (burst==kBurstIncr) ? addr0 + k*(1<<size_log2) : addr0` 且 `byte_addr(k,i) = (beat_addr(k) & ~(SW-1)) + i`；MUST 支持读 `len+1` 拍且末拍 `last=1`、写收至 `last` 后发单笔保持型 `wr_resp`、响应在 `ready==0` 时保持 `valid`+payload、`wstrb=0` 时无字节变更但回 `Okay`；**默认可服务判定 MUST 钉死**：`opcode ∈ {Get}`（读）/ `{PutFull, PutPartial}`（写）且 `burst ∈ {Incr, Fixed}` ⇒ 默认 `Okay`，其余（未知 opcode / 保留 burst / `size_log2 > log2(DW/8)` / `len > kMaxBeats-1`）⇒ 默认 `SlaveErr`，**场景注入规则优先于默认**（未命中注入规则 ⇒ 走默认）；复位 MUST 清在途但保留字节存储内容

#### Scenario: scenario-responder-store（一个以 `wstrb=0b0101` 写入的字节道）

- **WHEN** 读回该字
- **THEN** 未选字节 MUST 保持原值

### Requirement: 期望来源与观测点双白名单（req-oracle）

期望来源 MUST 限于「人手推字面量 / 测试预装载进 Responder 字节存储的字面量图案 / 协议不变量」，MUST NOT 从仿真输出采样生成或回填期望；观测点 MUST 取自 DUT 驱动或拥有的端口，MUST NOT 把 BFM 自己驱动的 `ch_in` 叶经 `get_port_value` 读回的值当作 DUT 行为证据；每个场景 MUST 显式登记期望来源与观测端口名，**登记载体 MUST 是规范注释集**：每个 `TEST_CASE` 内 MUST 含一行 `@expect-source:` 标记（取值 hand-derived / preloaded-pattern / protocol-invariant）与一行 `@observe:` 标记（其后写该场景的 DUT 观测端口名），二者各至少 1 条

#### Scenario: scenario-oracle-whitelist（一个 DUT 完全未收到激励）

- **WHEN** 断言读回值
- **THEN** 断言 MUST 取自 DUT 输出端口而非 BFM 自己的输入槽位

### Requirement: 依赖正向白名单与生产面反向禁引（req-dependency）

`include/ch-verif/**` MUST 只依赖 `interconnect/canonical/**` · `interconnect/window_desc.h` · `core/**` · `utils/**` · `ch-verif/**` · `simulator.h`，MUST NOT 依赖 `cpu/**` · `ch-cpu/**` · `ch-cache/**` · `ch-dev/**` · `axi4/**` · `interconnect/{core,proto,fabric}/**` · `noc/**` · `interconnect.h`；系统/标准库头 `#include <...>` MUST 豁免；`include/**`（除 `ch-verif` 自身）与 `src/**` MUST NOT include `ch-verif/`；MUST 有常驻护栏（库源码正向白名单 + 生产面反向禁令 + 纯库 `.d` 闭包 三判据 + `--self-test` 投毒自证）

#### Scenario: scenario-dependency-guard（一个生产库头 include 了 `ch-verif/`）

- **WHEN** 护栏运行
- **THEN** MUST 报红

### Requirement: 零硬件库与非 RTL 产物面（req-not-hardware）

库 MUST NOT 产生硬件节点（MUST NOT 含 `__io(` / `ch_reg<` / `ch_mem<` / `ch_module<` / `public ch::Component`），MUST NOT 进入 RTL 产物面；**测量程序 MUST 钉死**：同一测试内 DUT 构造 → 第一次 `toVerilog` 存 sha256 A → 构造 Simulator + 绑定 BFM + 跑 N 拍 → 第二次 `toVerilog` 存 sha256 B → 断言 A == B（以**扁平 Verilog 文件字节**为准；「context 节点集合」无公共 API ⇒ 不作为判据）；位宽 MUST 以 `static_assert` 编译期约束（`DW == 8*SW` · `SW <= 8` · `AW <= 64` · `IDW <= 64`）并配负例 TU

#### Scenario: scenario-not-hardware（一个绑定 BFM 的 DUT）

- **WHEN** 发射扁平 Verilog
- **THEN** 产物 MUST 与未绑定时逐字节相同

### Requirement: 场景机制与语料分离（req-coverage-form）

同一套 Driver/Responder MUST 可复用覆盖 ≥ 3 个不同的 MemMapped ch-* IP；MUST 支持同一 DUT 实例上 Driver+Responder 并发、≥2 Driver 争用；正常多拍 `Okay` MUST 只在 Driver↔Responder 回路（或支持多拍的测试从口）测；RAM/RegBlock 与 cache `up`（**仅窗口内**）上的 `len=1` MUST 作错误多拍 framing 判据（恰收 `len+1` 拍 `SlaveErr` · 末拍 `last=1` · `id` 回显 · 随后下一笔正常读仍成功）；**cache `up` 窗口外**是 1:1 原样透传、**不校验 `len`** ⇒ 不属该判据；**bridge MUST NOT 列入 `len=1` 载体**（其 `fabric` 是主端面、不能用 Driver 驱动；CPU 侧非法帧**本地消费** ⇒ 期望 = `opcode_err` 单拍脉冲 + 下游请求计数**不增** + **无 `r_out` 响应** ⇒ 按「等响应」写必超时）

#### Scenario: scenario-reuse-coverage（三个具名 DUT（RAM / RegBlock / cache 或 bridge，均为**独立夹具实例**））

- **WHEN** 用同一套 Driver/Responder 驱动
- **THEN** 三个 DUT 均 MUST 有具名用例且错误路径族各至少一条
