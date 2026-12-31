# ch-verif Specification

## Purpose

定义 canonical MemMapped 家族**测试侧**激励与参考模型库（`include/ch-verif/` · namespace `ch::ch_verif`）的契约：提供 `MemMappedDriver`（绑 `MemMappedMasterPorts` · 扮演总线主端）与 `MemMappedResponder`（绑 `MemMappedSlavePorts` · 扮演总线从端）两个角色，由单一 `MemMappedScheduler` 以一拍微步推进，并配套 `Scoreboard` / `Scenario` 场景机制。库**非 synthesizable**，只服务 tests / examples，不产生硬件节点、不进 RTL 产物面。

- **覆盖**：两角色与端口束绑定 · 绑定校验与面外输入职责 · 单调度器与通道握手契约 · 异常类型与断言纪律 · 事务语义与顺序契约 · Responder 字节存储与协议机制 · 依赖正向白名单与生产面反向禁引 · 零硬件库与非 RTL 产物面 · 期望来源与观测点双白名单 · 场景机制与语料分离。
- **边界**：不改任何硬件 IP 行为；库内不含业务寄存器偏移 / 器件合法性真值表（业务语料与真值表留在测试侧）；协议层驱动器 / 随机化流量 / 覆盖率闭环机制不在本 capability。

## Requirements

### Requirement: 两角色与端口束绑定（req-roles）

库 MUST 提供两个 canonical 角色且各自绑定一套 canonical 端口束：`MemMappedDriver` 只收 `MemMappedMasterPorts<AW,IDW,DW,SW>&`（扮演总线主端 · 驱动 20 个 `ch_in` / 消费 13 个 `ch_out`）、`MemMappedResponder` 只收 `MemMappedSlavePorts<AW,IDW,DW,SW>&`（扮演总线从端 · 驱动 13 个 `ch_in` / 消费 20 个 `ch_out`）；误绑 MUST 编译期失败（compile-fail TU）；同一 sim 内同一端口叶 MUST NOT 被两个 BFM 绑定（重复绑定 MUST 抛 `std::logic_error`）。**边界流族（ADR-105）**：库 MUST 另提供两个**单通道**角色 `StreamProducer` / `StreamConsumer`，其绑定对象是**调用点注入的纯端口叶映射 traits**（payload / valid / ready 三叶）而非 canonical 端口束 ⇒ traits 方法 MUST NOT 接收 `Simulator&`、MUST NOT 接收数值 payload、MUST NOT 返回硬件节点类型；角色类 MAY 持 `Simulator&`；流族角色 MUST 复用既有 `MemMappedBfm` 相位契约并注册进**同一个** `MemMappedScheduler`（MUST NOT 新建第二套 `tick()` 循环）；误绑 MUST 编译期失败且诊断 token 固定

#### Scenario: scenario-role-binding（两个角色）

- **WHEN** 以错误的端口束对象类型构造
- **THEN** MUST 编译失败且诊断可归因

#### Scenario: scenario-stream-role-binding（流族角色的三物理维度误绑）

- **WHEN** ①把整束端口结构当单通道三叶面传入 ②把 DUT 输出侧绑 producer / 输入侧绑 consumer ③payload 宽度 ≠ traits 声明宽度或 > 64 bit / valid·ready 宽度 ≠ 1
- **THEN** MUST 编译期失败，且诊断 MUST 是**静态断言**（固定 token `ch-verif-stream-face-shape` / `ch-verif-stream-role-dir` / `ch-verif-stream-leaf-width`）⇒ MUST NOT 出现 `no member named` / `no matching constructor` 等**形状硬错误**级联诊断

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

期望来源 MUST 限于「人手推字面量 / 测试预装载进 Responder 字节存储的字面量图案 / 协议不变量」，MUST NOT 从仿真输出采样生成或回填期望；观测点 MUST 取自 DUT 驱动或拥有的端口，MUST NOT 把 BFM 自己驱动的 `ch_in` 叶经 `get_port_value` 读回的值当作 DUT 行为证据；每个场景 MUST 显式登记期望来源与观测端口名，**登记载体 MUST 是规范注释集**：每个 `TEST_CASE` 内 MUST 含一行 `@expect-source:` 标记（取值 hand-derived / preloaded-pattern / protocol-invariant）与一行 `@observe:` 标记（其后写该场景的 DUT 观测端口名），二者各至少 1 条。**边界流族（ADR-105）**：扫描面 MUST 保持「`tests/**/test_ch_verif_*.cpp` ∪ `examples/**/tests/test_ch_verif_*.cpp`」（**递归** + examples 侧只扫 `**/tests/` 下的同名文件）；MUST NOT 按文件名**全量**判红；扫描面**逃逸防线** MUST 以**依赖触发**实现；**豁免 ≠ 免检** ⇒ 豁免文件 MUST 含 0 个 Catch2 用例宏；**不含** ch-verif 依赖的普通测试 MUST 一律绿

#### Scenario: scenario-oracle-whitelist（一个 DUT 完全未收到激励）

- **WHEN** 断言读回值
- **THEN** 断言 MUST 取自 DUT 输出端口而非 BFM 自己的输入槽位

#### Scenario: scenario-oracle-escape（一个 ch-verif 测试落在扫描面外）

- **WHEN** 该文件含 Catch2 用例宏且含 ch-verif 依赖，但文件名不在扫描面之内
- **THEN** 护栏 MUST 报红；且**不含** ch-verif 依赖的普通 examples 测试 MUST 保持绿（不得误杀）

### Requirement: 依赖正向白名单与生产面反向禁引（req-dependency）

`include/ch-verif/**` MUST 只依赖 `interconnect/canonical/**` · `interconnect/window_desc.h` · `core/**` · `utils/**` · `ch-verif/**` · `simulator.h`，MUST NOT 依赖 `cpu/**` · `ch-cpu/**` · `ch-cache/**` · `ch-dev/**` · `axi4/**` · `interconnect/{core,proto,fabric}/**` · `noc/**` · `interconnect.h`；系统/标准库头 `#include <...>` MUST 豁免；`include/**`（除 `ch-verif` 自身）与 `src/**` MUST NOT include `ch-verif/`；MUST 有常驻护栏（库源码正向白名单 + 生产面反向禁令 + 纯库 `.d` 闭包 三判据 + `--self-test` 投毒自证）。**边界流族（ADR-105）**：**正向白名单配置 MUST 逐字不变**；MUST NOT 依赖 `include/ch-stream/**` 与 `include/bundle/**`；系统头豁免 MUST **收紧**（明显属于项目库的顶层前缀不再无条件豁免）；纯库 `.d` 闭包禁表 MUST 增加 `ch-stream/` 与 `bundle/`

#### Scenario: scenario-dependency-guard（一个生产库头 include 了 `ch-verif/`）

- **WHEN** 护栏运行
- **THEN** MUST 报红

#### Scenario: scenario-dependency-angle-bracket（尖括号形式的项目库 include）

- **WHEN** `include/ch-verif/**` 内出现**尖括号形式**引用 `ch-stream/` 或 `bundle/` 下的头
- **THEN** C1 MUST 报红（收紧后的尖括号洞关闭），且 C3 `.d` 闭包 MUST 同时命中禁项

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

### Requirement: 流族单通道角色与面语义 traits（req-stream-roles）

库 MUST 提供**单通道**的 `StreamProducer`（驱动 payload/valid、采样 ready ⇒ 面向 DUT **输入**侧端口）与 `StreamConsumer`（采样 payload/valid、驱动 ready ⇒ 面向 DUT **输出**侧端口）；traits MUST 是**纯端口叶映射**（把面映射为 payload/valid/ready 三叶）⇒ 库内 MUST NOT 出现 payload 编解码实现；CPU-profile 字段的**宿主 C++ 编解码** MUST 落在**测试侧**支持头（纯 `uint64_t` 位运算）；MUST NOT 调用 `ch_cpu_pack`/`ch_cpu_unpack`（它们是建 HDL 节点的硬件算子）；每个通道 MUST 一个角色实例；`ready` 的驱动归属 MUST 写死（producer 只采样 DUT 驱动的 ready · consumer 驱动自己那侧）；MUST 编译期约束方向与位宽（valid/ready 宽 == 1 · payload 宽 == traits 声明宽且 ≤ 64 bit ⇒ 超宽编译期拒收，MUST NOT 静默截断）

#### Scenario: scenario-stream-producer-binding（producer 绑 DUT 输入侧）

- **WHEN** 以 DUT 输入侧端口面构造 producer 并驱动一笔
- **THEN** producer MUST 在 valid 且 ready 的沿前握手时完成该笔；MUST NOT 读取或修改 DUT 输出侧端口

#### Scenario: scenario-stream-codec-location（宿主 codec 的位置）

- **WHEN** 检查 `include/ch-verif/**` 的源码
- **THEN** MUST NOT 出现 CPU-profile 字段的编解码实现，也 MUST NOT 出现建 HDL 节点的 pack/unpack 调用

### Requirement: 流族记分板与两层不变量（req-stream-oracle）

库 MUST 提供**并列**的流族记分板（MUST NOT 模板化既有 MemMapped `Scoreboard` ⇒ 既有判据用例零回归）；记分板 MUST **携带通道句柄**（`expect(ch, payload)` / `on_complete(expected_ch, observed_src_ch, value)`）⇒ 可判别「观测源通道 ≠ 期望通道」；不变量 MUST 分两层：L1 通道局部（DUT 输出反压保持 · 源端自检保持 —— 后者 MUST 标注为 BFM 自检，不计入 DUT 功能证据）；L2 拓扑匹配（1:1 直通 / bridge / core+fetch+data / mux 四类）；MUST 允许合法重复 payload；MUST NOT 以「任意时刻两端 payload 逐拍相等」为判据；笔数 MUST 在 drain + quiescence 窗口（源队列空且连续 K 拍无新握手，K 可调）之后判；所有等待 MUST 带 `max_cycles` 上界并超时抛异常；复位 MUST 沿 `MemMappedBfm` 钩子清在途期望且复位期豁免保持类判据；期望为空时收到握手 MUST 抛 unexpected（先于 idle 判定）

#### Scenario: scenario-stream-xchan（观测源通道与期望通道不符）

- **WHEN** 记分板收到 `observed_src_ch` ≠ `expected_ch` 的一次完成
- **THEN** MUST 抛出带固定 token `stream-xchan` 的异常

#### Scenario: scenario-stream-drain（笔数判定的时机）

- **WHEN** 源队列已空但仍处于 quiescence 窗口内
- **THEN** 笔数 MUST NOT 判定；窗口结束后才判定，且重复 payload MUST 被接受

### Requirement: 流族控制面归属与纯值脚本（req-stream-control）

流族内核 MUST **不读**业务控制面（如 mux 的 select）⇒ 判据 = 剥注释与字符串后库源码无 select 成员访问；控制面 MUST 由**测试侧**给定且 MUST 以**纯值回调**接入：stall 脚本只返回 ready 位（不持 `Simulator&`、禁改 `valid`）⇒ 由 consumer 在其 drive 相写自己的 ready ⇒ 结构上不可能改 select/payload/valid；select 脚本只返回整数值 ⇒ 由**测试侧**一个 `MemMappedBfm` 子类在 drive 相写入并注册进同一调度器；期望 MUST 由**不持 `Simulator&`** 的纯 C++ 函数算出（结构上防训练）；观测 MUST 读 DUT 输出端口（相位③采样）⇒ 禁的是「读 BFM 自驱 `ch_in` 生成期望」，不是「读 DUT 输出」；stall 期 select 计划值 MUST 保持不变（ADR-100 调用方义务，以计划值比较而非仿真回读）

#### Scenario: scenario-stream-select-out-of-range（N=3 且 select=3）

- **WHEN** mux 的 select 值越界
- **THEN** 期望 MUST 为 out_valid 为 0 且全部输入 ready 为 0（ADR-100 D4 表）

#### Scenario: scenario-stream-stall-script-purity（stall 脚本的纯度）

- **WHEN** 检查 stall 脚本的类型与调用点
- **THEN** 它 MUST NOT 持有 Simulator 引用、MUST NOT 写 valid、且 MUST NOT 出现在库内核签名里

### Requirement: 覆盖清单台账与机判护栏（req-coverage-ledger）

库 MUST 维护**覆盖清单台账**（`.rddf/checks/ch-verif-coverage.tsv`）登记「器件 × 面族 × 具名通道组 × 角色组 × 具体载体 `.cpp` 相对路径 + 具名 Catch2 `TEST_CASE` 全名」四元组行；台账行集 MUST 与 ADR-105 表 B 行集**精确集合相等**（MUST NOT 以行数求和代替）；载体列 MUST NOT 含通配符或「同上」；排除项 MUST 逐条登记类别 + 理由 + **机判式重开触发谓词** + 基线快照（MUST NOT 留空触发占位）；MUST 有常驻护栏（静态集合核对 + `--self-test` 投毒自证 + CI 挂载 + 可达性登记），其**清点口径** MUST 为「(`__io` 所属类, 具名端口组) 划分守恒」⇒ 枚举对象 = `include/ch-*/**`（除 `include/ch-verif/**`）的 `__io` 块 ⇒ 组名 = 顶层成员名并对已知 bundle 结构体展开到叶集合 ⇒ 类名去模板实参 + 别名归一 ⇒ 清点集 MUST 与「覆盖 ∪ 显式排除」登记集**精确相等**（MUST NOT 用模糊计数）；词法禁项（器件/面专属符号 · RNG · AXI-Lite 通道词 · `PacketChannelPayload` 字样 · 测试侧 codec 支持头的具名导出符号）MUST 落在既有护栏内并**各有投毒负例**（缺宿主 ⇒ 判据空转 ⇒ 恒绿）

#### Scenario: scenario-coverage-ledger-drift（台账与覆盖面漂移）

- **WHEN** 新增一个带顶层 IO 面的 `ch-*` 组件而台账未增行
- **THEN** 护栏 MUST 报红

#### Scenario: scenario-lexical-guard-hosting（词法禁项的宿主）

- **WHEN** 检查词法禁项的实现位置
- **THEN** 它 MUST 落在既有护栏脚本内，且每条禁项 MUST 各有一条投毒负例（否则该判据为恒绿）
