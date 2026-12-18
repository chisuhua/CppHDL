---
id: feat-generic-interconnect
kind: feature
status: active
phase_refs: [phase-6]
主题: 通用可插拔互连（协议可插拔互连 + 自定义 NoC 接口协议）
---

## 概述

通用可插拔互连架构（ADR-092 / ADR-093 · Accepted 2026-12-17）：三层分层
（L0 `ch_stream` → L1 协议无关 Fabric Core → L2 协议适配器）、三族规范 profile
（StreamLink / MemMapped / PacketChannel）、封闭产品协议接口矩阵；新层独立并行，
现有 stream-bus（`EngineMS` / `FullAdapter` / `LiteAdapter` / `StreamFull*Top` /
`include/axi4/**`）保存不动。设计权威 = `docs/adr/ADR-092-*` + `docs/adr/ADR-093-*`
与主题文档 `docs/architecture/generic-interconnect-architecture.md`。

实施载体 = `.rddf/improvements/generic-interconnect-architecture.md`（planner 2026-12-17
批准 · `.rddf/improvement-approved.md`）→ 待 builder P0 立项 openspec change（new
capability `generic-interconnect-contract` 经 ADDED delta 产生）。首期 ≡ P0（P0a–P0e）。
后续分期：P1 协议适配器（TileLink UL/UH · CHI 协议层 · AHB-Lite / Avalon-MM / Wishbone
pipelined）· P2 既有 AXI4 Full/Lite 接入（非承诺）。

## 跨阶段拆分

### phase-6
- P0a 脚手架（`include/interconnect/{canonical,core,proto}` + `window_desc.h` + 聚合头）+ 两张登记表 schema + 护栏扩展设计/登记
- P0b L1 Fabric Core（framing 锁 ①–⑨、静态译码、仲裁/缓冲/错误应答）+ MemMapped 合成 pilot `pilot_mem`
- P0c StreamLink pilot（真实 AXI4-Stream 适配器）
- P0d PacketChannel pilot = 自定义 NoC 协议 pilot `pilot_noc`（`ExtraHeader` 透传 · Core 零感知）
- P0e 宽 payload 产物面 + 编译负例全集 + 窗口共享夹具/守卫 + 文档/登记/锚点/台账
- 护栏扩展：R8/stream-ready 扫描扩面 + 窗口守卫共享夹具双跑 + `verify_interconnect_*.sh` 双向登记
- 公共面与簿记：`public-api-surface.md` += `include/interconnect.h`、锚点同步、openspec delta、`docs/CHANGELOG.md`、ADR-092/093 关联 change/AC 映射回填

## 验收标准

- [x] A1 L1 协议无关性扫描 + mock 协议实例化测试（`core/` 对协议字段零引用）
- [x] A2a MemMapped pilot `pilot_mem`（单拍/INCR 多拍、W 先于 AW 手推表、DECERR / 运行期未支持 opcode、公平性、双后端 parity + 变异）
- [x] A2b StreamLink pilot（AXI4-Stream 反压/TLAST 末拍、双后端 parity + 变异）
- [x] A2c PacketChannel pilot `pilot_noc`（多通道独立、反向通道推进、ExtraHeader 逐位透传、Core 零感知）
- [x] A2d 宽 payload（<64/=64/>64 与顶层拆分重组、产物面 Verilator lint）
- [x] A3 编译期拒收负例 TU 具名清单 + 正例对照（含隐式跨族连接、窗口重叠、N!=S）
- [x] A4 既有回归零变化（基线 SHA + 保护路径 diff 为空 + 回归命令清单）
- [x] A5 规范字段/表示与一致性预留（固定宽度 ExtraHeader、无空 Trait/空模板参数、Core 无一致性状态机）
- [x] A6 两张登记表与主题文档协议矩阵逐列完整（tie 绑定捕获测试名 + 错 tie 变异必红）
- [x] A7 护栏与 Core 稳定性（首个含 Core pilot commit → 第 2 个 L2 commit，`core/**` diff 为空；护栏非空/投毒/还原/双向登记）
- [x] A8 边界与零债务（静态译码白名单/禁止项清单、无占位 adapter、ADR-082 不适用裁定记录）
- [x] A9 公共面与文档/构建登记（聚合头、public-api-surface、CMake 注册、锚点、技能寄存器、openspec/roadmap/CHANGELOG/ADR 回填）
