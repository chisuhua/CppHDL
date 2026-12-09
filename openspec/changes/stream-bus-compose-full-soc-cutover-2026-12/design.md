# Design: stream-bus-compose-full-soc-cutover-2026-12

> 只替换 full SoC 的互连调用点 + 修预留窗口挂死；引擎本体已归档，不改。

## 1. 形状：EngineMS 薄 wrapper 替代 AxiInterconnect4x4

- full SoC 有 **2 master**（core I-L1 → m1，D-L1 → m0）× **slave**（I-TCM/D-TCM + 预留）。
- 新 wrapper：`class FullSocXbar : ch::Component { __io(FullMasterPorts m0,m1; FullSlavePorts s0,s1; ch_in rst_n); describe: EngineMS<M,S,…>::build(m,s,desc,rst_n); }`
- M=2（I/D-L1），S = 实际从口数（I-TCM/D-TCM = 2；预留不占 slave）。

## 2. 预留窗口 → ERR（修挂死）

- FullWindowDesc 是「下标 == 从口」（无 target）。当前 map 4 窗口（I/D-TCM + 预留×2）⇒ 预留被路由到 s2/s3（挂死）。
- **改法（择一，b1 定）**：
  - (a) map **只留 I/D-TCM 两窗口** ⇒ 预留地址未命中 ⇒ `decode` 返回 N(=2) ⇒ 引擎 mapped=false ⇒ **ERR DECERR**（最小）。
  - (b) 扩展 FullWindowDesc 支持 kErr 窗口（target>=S ⇒ ERR，镜像 LiteWindowDesc）⇒ 保留显式预留条目。
- 选 (a)：`FullSocInterconnectMap` 缩为 2 窗口（I/D-TCM）；`0xF000_0000`/`0xF001_0000`/MMIO/未映射 → 未命中 → DECERR。
  ⚠ 影响 `full_soc_interconnect_map.h` 的既有编译期断言（窗口 2 == kReserved 等）需同步调整。

## 3. 接线

- m0（D-L1）：22 根 D 端口 → FullMasterPorts m0（id=0、无 B ⇒ `bready` tie 1，沿用现逻辑）。
- m1（I-L1）：I 端口 → FullMasterPorts m1。
- s0/s1（I/D-TCM）：TCM AXI slave 端口 ↔ FullSlavePorts s0/s1。
- `rst_n <<= !ext_rst`（低有效；与 TCM slave 同窗口）。

## 4. 回滚

- 新 wrapper 是新增头 + full SoC 装配切换 ⇒ 撤回 `rv32i_full_soc_top.h` 的实例化、保留 `AxiInterconnect4x4` ⇒ 恢复旧路径。

## 5. 判别力

- 已映射零回归：现有 full SoC 测试 + 双后端 parity（mapped）；预留/未映射 DECERR：新判别性用例（AW/AR 接受 + DECERR + 无真实 slave 见）。
