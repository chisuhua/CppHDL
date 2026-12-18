# Capability: generic-interconnect-contract

## MODIFIED Requirements

### Requirement: 规范字段编码、适配器契约与能力不足 MUST 编译期 fail-closed

所有规范 bundle MUST 满足 ADR-091 D3.1（`bundle_base` + `CH_BUNDLE_FIELDS_T`，固定宽度叶子为
`ch_bool`/`ch_uint<N>`/嵌套 Bundle）。`opcode`/`resp`/`burst` MUST 以 `ch_uint<N>` 承载且编码/保留位
登记 `.rddf/checks/interconnect-canonical-fields.md`。适配器契约 MUST 为 `XxxPorts` + `XxxAdapter`
（仅存在实际模板消费者时才定义 `ProtocolTraits`，MUST NOT 预造空 Trait / 空模板参数）；`XxxPorts`
MUST 位于宿主 `__io` 且递归叶子全为 `ch_in`/`ch_out`，`rst_n` MUST 留在 wrapper 根级。能力不匹配
MUST 编译期拒收（`static_assert`/concepts），MUST NOT 静默降级或 tie。缺失字段/转接/生成/拒收/扩展头
处置 MUST 逐项登记 `.rddf/checks/interconnect-adapter-field-contracts.md`，每条 tie 绑定捕获测试名
且错 tie 变异 MUST 转红（禁止抽样）。隐式跨族连接 MUST 编译期拒绝。`ExtraHeader` MUST 固定宽度且
含反压/多拍条件下跨 Core 逐位不变。未实施协议 MUST NOT 创建占位适配器文件。

运行期错误拦截 MUST 由 L2 适配器承担（ADR-094 §6.4）：非法 burst / 窄传（`size != log2(DW/8)`，适用保留
`size` 端口的真实协议 L2）/ 单拍协议 slave 侧 `len != 0` / TL 非法参数 MUST 显式应答
（`SlaveErr` 或 TL 线 `d_denied`）且 MUST NOT 发出总线事务；读回 `len+1` 拍且末拍 `last`、写收完 W 末拍后
保持型响应、ID 一律回显；写拒收 MUST 排空至 `wlast`。含状态 L2（W skid / FSM / 响应保持）MUST 以实参接收
`rst_n` 并同步 flush 清空（`WSkid` 签名必填、无默认值）。TL/CHI 的 `opcode` 命名空间 MUST 逐项显式映射且
表外 opcode 闭集拒收（禁止别名到已定义码）；PacketChannel（TL-C/CHI）不合成协议级错误包。

#### Scenario: 能力不足的配置编译失败

- **WHEN** 编译单拍协议请求 burst、WRAP、多 outstanding、无 TLAST 多拍、窗口重叠、`N!=S`、
  超宽 `ExtraHeader` 或隐式跨族连接的负例 TU
- **THEN** 编译 MUST 失败且诊断含固定 `static_assert` 子串
- **AND** 对应正例 TU MUST 编译通过

#### Scenario: 缺失字段 tie 可追溯且变异必红

- **WHEN** 适配器缺少协议中不存在的固定字段（如 `id` / `wstrb` / `corrupt`）
- **THEN** 该 tie MUST 在字段契约表逐项登记并绑定捕获测试名
- **AND** 故意改错 tie 的变异 MUST 使对应捕获测试转红

#### Scenario: ExtraHeader 哨兵逐位透传

- **WHEN** 自定义协议 pilot 以 `ExtraHeader` 哨兵载荷经 Core 传输并注入反压与多拍
- **THEN** 哨兵字段 MUST 逐位保持不变且 Core 源码 MUST NOT 引用扩展字段名

#### Scenario: 运行期非法请求显式应答且不发总线事务

- **WHEN** 真实协议 L2 收到运行期非法请求（非法 burst / 窄传 / 单拍 `len != 0` / TL 非法参数）
- **THEN** L2 MUST 显式应答（`SlaveErr` 或 TL 线 `d_denied`），读 `len+1` 拍末拍 `last`、写收完 W 末拍后保持型，
  ID 回显，且 MUST NOT 向下游发出总线事务
- **AND** 写拒收 MUST 排空至 `wlast`（不遗留未消费 beat）；复位时含状态 L2 MUST 同步清空（去 flush 变异必红）

### Requirement: 协议接口矩阵、分期边界与一致性预留 MUST 被登记

主题文档协议矩阵 MUST 覆盖封闭产品协议接口清单（AXI4 Full/Lite、AXI4-Stream、APB、Wishbone
classic/pipelined 分列、TileLink UL/UH（A/D）与 TL-C（A–E）、CHI（REQ/RSP/SNP/DAT）、AHB-Lite、
Avalon-MM、自定义 NoC），每行 MUST 含 profile 家族、通道模型、多拍/分帧、ID/outstanding、
响应/错误（含 `d_denied`/`d_corrupt`/`a_mask`/A 通道 `a_corrupt`）、状态（当前/未实施/只接口）与排除项；
未实施项 MUST 标「未实施」。合成 pilot `pilot_mem`（声明非 AXI4）与 `pilot_noc` 是 profile/pilot 实例、
MUST NOT 新增产品协议行。CHI / TileLink-C 本期 MUST 只做协议层包接口/通道/flit 字段与握手适配，
MUST NOT 含一致性协议引擎；一致性预留 MUST 以显式 `opcode` 规范字段 + L3 扩展层边界表达，
MUST NOT 预置无消费者空 Trait / 空模板参数；L1/Core MUST NOT 含一致性状态机。自定义 NoC 协议 MUST 可归入
三族之一（Ports/Adapter + `ExtraHeader`）接入且 Core 对扩展字段零感知。首期 MUST 显式延后 WRAP、
AHB-Lite/Wishbone classic 突发重建、多 outstanding/乱序、跨族桥接实现、TL-XA 原子操作、
TL-UH Hint/Arithmetic/Logical 实现（仅 `opcode` 预留）、AXIS 无 `TLAST` 连续流。

ADR-094/095 交付的真实协议适配器 MUST 与主题文档 §4 矩阵状态一致：已实施协议在矩阵中标注「已实施」
（对应 L2 适配器目录与本层适配器/字段契约表条目齐备），清单包含 **APB**（新入封闭清单）；`examples/interconnect`
MUST 对 D2 清单 12 协议（含 AXI4-Stream）各提供 `<proto>_example_top.h`（无 main）与 `tb_<proto>_example.cpp`
（含 main；`RESULT: checks=N fails=0`；手推期望；≥1 条协议独有区分断言），示例 MUST 登记于
`CH_TRACKED_EXAMPLE_TARGETS` 与落选表并纳入 `verify_examples_interconnect_emit.sh` emit-only smoke；
TL-C/CHI 示例 MUST 仅做协议层通道视图 + 点对点独立通道链路。

#### Scenario: 矩阵完整性逐列核对

- **WHEN** 核对主题文档协议矩阵每行
- **THEN** 每行 MUST 具备 profile / 通道 / 多拍分帧 / ID-outstanding / 响应错误 / 状态 / 排除项，
  且 TL UL/UH=A/D、TL-C=A–E、AXIS TLAST 强制与无 TLAST 排除、Wishbone classic/pipelined 分列、
  自定义 NoC 归三族、未实施标「未实施」MUST 逐条成立

#### Scenario: 一致性边界可静态判

- **WHEN** 静态扫描 `include/interconnect/**` 与 `PacketChannel` 规范定义
- **THEN** `opcode` 规范字段 MUST 存在且为 `ch_uint<N>`（MemMapped 命令流 + PacketChannel payload）
- **AND** L1/Core MUST NOT 含一致性状态机、MUST NOT 有无消费者空 Trait / 空模板参数

#### Scenario: 自定义 NoC 协议仅加 L2 接入

- **WHEN** 构造自定义 NoC 协议 pilot（≥2 通道，含反向通道与 `ExtraHeader`）
- **THEN** 正向阻塞时反向通道 MUST 在有限拍内独立推进，单通道长期 stall MUST NOT 拖死其它通道
- **AND** Core MUST 仅解释规范标准字段且新增该协议 MUST NOT 改动 `include/interconnect/core/**`

#### Scenario: 真实协议适配器与示例交付状态可核对

- **WHEN** 核对主题文档 §4 矩阵、字段契约表与 `examples/interconnect` 示例清单
- **THEN** 12 协议均有已实施状态、L2 适配器/字段契约条目与对应示例文件，示例逐条登记于被跟踪集合与落选表，
  emit-only smoke 可执行且 `RESULT: checks=N fails=0`
