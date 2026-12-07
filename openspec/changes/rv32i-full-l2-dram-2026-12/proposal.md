# Proposal: full 线 **L2 + DRAM** 接入 SoC 级互连（roadmap **C-B5b**）

> **母 improvement**：`.rddf/improvements/rv32i-soc-platform-2026-11.md`（**S4c-3** = ADR-078 **D5**）
> **前置（已闭）**：**C-B5a 已归档**（2026-12-03 · `openspec/changes/archive/2026-12-03-rv32i-full-interconnect-2026-12`
> · 核纯化（零 TCM · 核端口面 **117**）+ SoC 级 `AxiInterconnect4x4` + 窗口表 `FullSocInterconnectMap`）
> **用户裁决（2026-12-02）**：C-B5 拆两批 ⇒ **C-B5b = L2 + DRAM** · **L2 = write-through** ·
> **DRAM = 可编程数组**
> **性质**：在**已就位**的 SoC 级互连上**接两个从设备** ⇒ ⇒ **核零改动**（核已纯化 ⇒ 换内存只改 SoC 侧
> ⇒ ⇒ 这正是 C-B5a 的目的）

## Why

- C-B5a 把互连 + 窗口表落位，但 **s2 / s3 仍是 tie 0 的预留口** ⇒ ⇒ 「可换内存」目前**只到挂点**、
  没有真设备 ⇒ ⇒ full 线与 mini 线的差别仍只剩「TCM vs TCM」；
- **ADR-078 D5** 要求 S4c-3 = 多级缓存（**L2 置于 SoC 层**）+ DRAM ⇒ ⇒ 本批是 D5 的**后半**；
- **窗口表已是单一真相**（库层地址表派生）⇒ ⇒ 扩段的成本远低于当初从零建互连
  ⇒ ⇒ 「先建互连 · 后接设备」的顺序（C-B5a → C-B5b）在本批被**继续沿用**。

## What Changes

1. **库层地址表扩段**：`include/cpu/riscv/rv32i_mem_map.h` 增加 **DRAM 段**（`0xF001_0000` · 容量由 Q3 定）
   与 **预留段**（`0xF000_0000` 的占位 · 语义 = 保留、不接设备）⇒ ⇒ 窗口表由它派生 ⇒ ⇒ **不手写地址**（单一真相）；
2. **SoC 级 L2**（接互连 **s3**）：**write-through · 无 dirty · 16 B 行 · 单 outstanding**
   ⇒ ⇒ **下游私有直连 DRAM**（不经互连 · **不用** m2/m3）⇒ ⇒ 地址视图**单一**（ADR-086 D1–D3）；
3. **SoC 级 DRAM**（**私有于 L2** · **不**作互连从口）：**可编程数组**（`ch_mem` + 装载 API）⇒ ⇒ 内容由装载路径决定；
4. **窗口表**：`FullSocInterconnectMap` 的 **w3** 派生自 `kDram`、路由 **s3（= L2）**；**w2** 派生自预留段、
   保持 **tie 0**（既有 U6 判据的语义不变）；
5. **DRAM 初值的装载通道**（Q1 **已裁决 = ①′**）：`prog_addr` = **绝对字节地址** + 同一张地址表译码
   ⇒ ⇒ **直写 DRAM 记忆体**（装载期 L2 复位 ⇒ 无陈旧行）。

## Out of Scope

- **核的任何改动**（核已纯化 ⇒ **零改动**是本批硬前提 ⇒ 任何「顺手改核」另立 change）；
- **MMIO 改挂 full 互连**（仍挂 Lite 互联 · 用户裁决⑤）；
- **ADR-078 D11 / ADR-077 D1 的 dated addendum**（**architect 侧** ⇒ 前置 · 见下「前置」）；
- **一致性协议**（write-through ⇒ 无 dirty line ⇒ **不需要** coherence）；
- **性能调优**（L2 容量 / 相联度等参数 ⇒ `design.md` §3 Q2）。

## 前置（**architect 侧** · 登记自 C-B5a 的残余）

| # | 待补 | 归属 | 对本批的影响 |
|---|---|---|---|
| A1 | ADR-078 **D11** 的 dated addendum | ✅ **已闭**（2026-12-03 · `docs/adr/ADR-078-...md` **§7.5** + §2.11 指针）⇒ ⇒ 「DMA 目标 = I-TCM」**锁死** | ⇒ ⇒ **「让 DMA 写 DRAM」这条路已被决策面排除** ⇒ ⇒ **Q1 的候选收窄为两条**（见 `design.md` §3 Q1）⇒ ⇒ 本批**不阻塞** |
| A2 | ADR-077 **D1** 的 dated addendum | ✅ **已闭**（2026-12-03 · `docs/adr/ADR-077-...md` §5 末尾 dated addendum）⇒ ⇒ full 线两级形态 + **根端口面 9** 已写进 ADR | ⇒ ⇒ **Q1 由用户 2026-12-03 裁决 = ①′**（不触 ADR-077 D3 · 落点 = capability + change）⇒ ⇒ **开工闸门已闭**（`tasks.md` T0.1 已勾）|

⇒ ⇒ 两条**不阻塞本批实施**，但**归档前 MUST 有结论**（否则主 spec 与 ADR 的拓扑口径会继续分叉）。

## 验收标准

- [ ] **AC0（Q1 的裁决归属 · 已闭）** Q1 **已裁决 = ①′**（用户 2026-12-03 采纳）
  ⇒ ⇒ full 线采用 mini 2026-11-11 的装载语义（`prog_addr` = **绝对字节地址** + 同一张地址表译码装载目标）
  ⇒ ⇒ **不触** ADR-077 D3 · 落点 = capability + change（**不需要** ADR 修订）
  ⇒ ⇒ 载体 = `.rddf/reviews/decision-recommendations-c-b6-c-b7-c-d3-2026-12-03.md` §1 + 末尾 dated
- [ ] **AC1（库层地址表 · 单一真相）** L2 段与 DRAM 段 MUST 落在 `include/cpu/riscv/rv32i_mem_map.h`
  ⇒ ⇒ 与既有段 MUST **两两不重叠** ⇒ ⇒ 既有段的**地址与大小 MUST 逐字不变**
  ⇒ ⇒ 既有判据的期望值 MUST 逐字不变且仍绿
- [ ] **AC2（窗口表 · 下标 == 从口下标）** `FullSocInterconnectMap` MUST 含 **内存段（w3）**（派生自 `kDram`）
  ⇒ ⇒ 段下标 MUST 对应 **s3** ⇒ ⇒ 每段 MUST 有编译期断言；**w2 MUST 保持预留**（派生自预留段 · s2 tie 0）
  ⇒ ⇒ ⚠️ `AxiAddrWindow` **无 `target` 字段** ⇒ ⇒ 「指错口」只能靠「不进表」表达
- [ ] **AC3（L2 · write-through · **组件级**判据）** L2 MUST 是 write-through（无 dirty · 16 B 行 · 单 outstanding）
  ⇒ ⇒ **判据**（`test_full_soc_l2` 的 **J1 / J7 / J8 / J9 / J10**）：
  · 写经 L2 ⇒ DRAM 侧收到**同址同值**写（含 **AW/W 异拍**生产形态 · J7）；
  · 上游应答 MUST 在 DRAM 写完成**之后**（J1）· **写后同址读回** MUST 返回**新值**（J8 · 副本新鲜度）；
  · **接受互斥**：同拍 `aw_valid`+`ar_valid` ⇒ `aw_ready` 与 `ar_ready` MUST NOT 同拍为高（J9）；
  · **偏移读**：非行基址读 MUST 按行内偏移供数、不返回行首字（J10）
  ⇒ ⇒ 上述均对 ADR-086 D2/D3 **修订后**语义（副本新鲜度 / 接受互斥 / 写地址来源）
- [ ] **AC4（DRAM · 可编程数组）** DRAM MUST 是可编程数组 ⇒ ⇒ **判据**：装载一个值 ⇒ **经 CPU 经 L2** 读回**同一值**；
  未装载处读回**确定值 = 0**（`ch_mem` 初值 · 不得未定义）
- [ ] **AC5（路由）** 内存段（w3）的访问 MUST 路由到 **s3（= L2）**（其余从口 MUST NOT 被选中）
  ⇒ ⇒ **w2 的预留语义 MUST 不变**（路由到 s2 · 从口无设备 ⇒ **不是 DECERR**）
  ⇒ ⇒ **未映射段 MUST 仍是 DECERR + ID 回显**（既有语义不得退化）
- [ ] **AC6（等价性 · 承重）** 既有判据的**断言**期望值 MUST 逐字未变且仍绿（核级三条 + `test_dma_boot`
  + `tb_riscv_full_soc` 既有断言）⇒ ⇒ **装载序列的地址算术改写属 Q1 的授权范围**（只改激励，不改断言语义）
  ⇒ ⇒ checks 计数用「基线值 + 本 change 增量」表述（**不得**写死 `checks=8`：若 C-B7 先落地则基线已变）
  ⇒ ⇒ 新增判据的期望值 MUST **手推**（禁抄仿真输出）
- [ ] **AC7（mini 零回归）** mini 线 MUST **逐字不变**（mini 侧八条护栏全绿）
- [ ] **AC8（治理面 + 遗留清扫）** 受影响锚点 / 护栏 / 期望源 / 登记面 MUST 同批重算且全绿
  ⇒ ⇒ 遗留清扫（TODO / 半截实现 / 死端口 / 临时日志 / 被 skip 的测试）逐条闭合

## 用户可见变更

**新增公开符号**：**待定**（L2 / DRAM 的公开面在 `design.md` §3 Q1/Q2 定案后才登记
⇒ ⇒ 本批 MUST NOT 先把未定案的公开面写进 `public-api-surface.md`）。

**行为变更（符号已在，改的是语义 / 组成）**：

| 符号 | 变更 |
|---|---|
| `riscv::Rv32iFullSocTop`（`examples/riscv-full-soc/src/rv32i_full_soc_top.h`） | ⚠️ **组成变更**：新增 **L2（接互连 s3）** 与 **DRAM（私有于 L2）** ⇒ ⇒ **根端口面仍 9**（`prog_*` 仍是 SoC 根端口）⇒ ⇒ 迁移 = **无**（构造签名 MUST 不变）；⚠️ `prog_addr` 的**语义**变为绝对字节地址（Q1 ①′）⇒ 装载序列需迁移 |
| `FullSocInterconnectMap`（`examples/riscv-full-soc/src/full_soc_interconnect_map.h`） | ⚠️ 窗口表**派生变更**：**w3 派生自 `kDram`（→ s3）** · **w2 派生自预留段（保持 tie 0）** ⇒ ⇒ 段序/下标 MUST 保持 |
