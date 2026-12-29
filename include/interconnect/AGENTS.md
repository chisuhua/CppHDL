# interconnect/ — 通用可插拔互连层

## 边界

- L0 = `ch_stream`（`include/chlib/stream.h`，不改）；
- L1 = `core/**`（协议无关 Fabric Core）+ `canonical/**`（三族规范 profile 类型）；
- L2 = `proto/<proto>/**`（协议适配器：Ports + Adapter + 可选 Traits）；
- 装配层 = `fabric/**`（`ch::interconnect::fabric` · `ch::Component` 子类 · per-profile 装配骨架 + 首批 MemMapped；
  **只有 `fabric/**` 允许 `__io` / `public ch::Component`**，`core/**` 保持 helper-only · ADR-101 D6）；
- 中立窗口描述符 = `window_desc.h`（不得反向依赖 `include/axi4/**`）：几何 `WindowDesc{base,size}` 保留（`ch-cache` / `ch-dev` 零改动）；
  路由窗口表 = `RoutedWindowDesc{base,size,target}`（非聚合三参 `constexpr` ctor）+ `kErr`（`0xFFFF'FFFFu`）；
  `WindowTable<Map,S,ADDR_W>` 允许 `N≠S`、每窗 `target < S || target == kErr`、保留全表两两不重叠（跨 target 也判），
  `decode` 把 `kErr`/未命中统一映射错误档 `S`（`MemMappedCore` 不变；ADR-103）。

## 铁律

- `core/**` 与 `canonical/**` MUST NOT 出现协议专属字段名/协议分支（协议无关性扫描守）；
  L2 `proto/**` 豁免；`--self-test` 见 `scripts/verify_interconnect_protocol_isolation.sh`。
- 禁止在 L1/L2 实现路由算法 / VC / credit / QoS / 多跳 fabric；自定义路由策略归 L1 之上使用方组合。
- 规范 bundle 必须是 `bundle_base` + `CH_BUNDLE_FIELDS_T`（ADR-091 D3.1），
  叶子限 `ch_bool` / `ch_uint<N>` / 嵌套 Bundle；`opcode`/`resp`/`burst` 一律 `ch_uint<N>`。
- `XxxPorts` MUST 位于宿主 `__io`（递归叶子全 `ch_in/ch_out`）；`rst_n` 留在 wrapper 根级。
- 能力不足 MUST 编译期 fail-closed（`static_assert` / concepts）；缺失字段 tie 必须登记
  `.rddf/checks/interconnect-adapter-field-contracts.md` 并绑定捕获测试名。
- 未实施协议不得创建占位适配器文件；不得预置无消费者空 Trait / 空模板参数。
- 本层组件**不登记** `.rddf/checks/chlib-naming-honesty-registry.md`（ADR-092 D3 dated 澄清 2026-12-17）。
- 既有 `stream-bus`（`EngineMS` / `FullAdapter` / `LiteAdapter` / `StreamFull*Top` /
  `include/axi4/**`）保存不动；本层独立并行。

## 术语

- **四象限**：`master_in` / `master_out` / `slave_in` / `slave_out` —— 适配器端口按
  「主端输入（请求）/主端输出（应答）/从端输入（应答）/从端输出（请求）」四象限组织；
  `a_mask` 等字段的校验或生成按象限分方向处置（`master_in` 校验/丢弃，`slave_out` 生成）。
- **显式通道模型**：PacketChannel 协议适配器（TileLink C / CHI）按协议通道独立显式建模
  （TL-C：A/B/C/D/E；CHI：REQ/RSP/SNP/DAT），每通道独立 FIFO；无隐式共享 FIFO，
  正向通道阻塞不影响反向通道推进。
