## MODIFIED Requirements

### Requirement: 两角色与端口束绑定（req-roles）

库 MUST 提供两个 canonical 角色且各自绑定一套 canonical 端口束：`MemMappedDriver` 只收 `MemMappedMasterPorts<AW,IDW,DW,SW>&`（扮演总线主端 · 驱动 20 个 `ch_in` / 消费 13 个 `ch_out`）、`MemMappedResponder` 只收 `MemMappedSlavePorts<AW,IDW,DW,SW>&`（扮演总线从端 · 驱动 13 个 `ch_in` / 消费 20 个 `ch_out`）；误绑 MUST 编译期失败（compile-fail TU）；同一 sim 内同一端口叶 MUST NOT 被两个 BFM 绑定（重复绑定 MUST 抛 `std::logic_error`）。**边界流族（ADR-105）**：库 MUST 另提供两个**单通道**角色 `StreamProducer` / `StreamConsumer`，其绑定对象是**调用点注入的纯端口叶映射 traits**（payload / valid / ready 三叶）而非 canonical 端口束 ⇒ traits 方法 MUST NOT 接收 `Simulator&`、MUST NOT 接收数值 payload、MUST NOT 返回硬件节点类型；角色类 MAY 持 `Simulator&`；流族角色 MUST 复用既有 `MemMappedBfm` 相位契约并注册进**同一个** `MemMappedScheduler`（MUST NOT 新建第二套 `tick()` 循环）；误绑 MUST 编译期失败且诊断 token 固定

#### Scenario: scenario-role-binding（两个角色）

- **WHEN** 以错误的端口束对象类型构造
- **THEN** MUST 编译失败且诊断可归因

#### Scenario: scenario-stream-role-binding（流族角色的三物理维度误绑）

- **WHEN** ①把整束端口结构当单通道三叶面传入 ②把 DUT 输出侧绑 producer / 输入侧绑 consumer ③payload 宽度 ≠ traits 声明宽度或 > 64 bit / valid·ready 宽度 ≠ 1
- **THEN** MUST 编译期失败，且诊断 MUST 是**静态断言**（固定 token `ch-verif-stream-face-shape` / `ch-verif-stream-role-dir` / `ch-verif-stream-leaf-width`）⇒ MUST NOT 出现 `no member named` / `no matching constructor` 等**形状硬错误**级联诊断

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

## ADDED Requirements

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
