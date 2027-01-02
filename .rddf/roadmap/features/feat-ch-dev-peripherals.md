---
id: feat-ch-dev-peripherals
kind: feature
status: completed
phase_refs: [phase-6]
主题: ch-dev 外设 IP：6 AXI4-Lite 外设迁 ch-dev + DMA 继任（canonical）
---

## 概述

`include/ch-dev/` 外设 IP 族（ADR-106 / ADR-107 · Accepted 2027-01-01）：
① **6 个 AXI4-Lite 外设**（gpio / uart / timer / pwm / i2c / spi）迁入 `include/ch-dev/peripherals/`
（`ChGpio/ChUart/ChTimer/ChPwm/ChI2c/ChSpi` · 一 IP = 一组件 = 一 MMIO 窗口 · canonical 从端
`up` + 根级 `rst_n` + 功能引脚 · 寄存器与功能逻辑同属 IP 本体 · 共享 canonical 从端骨架 +
各 IP 手写寄存器表 · 封闭 delta 白名单 · ch-verif 驱动场景 V10）；② **DMA 继任** `ChDma`
（`include/ch-dev/peripherals/ch_dma.h` · 双面 IP：MMIO 从口 `up` + canonical 主端数据面
`down` · 单拍 canonical 请求 + `MAX_BURST_LEN` 内部 store-and-forward 分组 · `ch-dev` 定位扩为
「片上设备库（从端设备 + 双面设备）」· ch-verif 三场景 V10）。

实施载体 = `.rddf/improvements/ch-dev-peripherals-2027-01.md`（planner 2027-01-01 批准）→
builder P0 立项 openspec change `ch-dev-peripherals-2027-01`；`.rddf/improvements/ch-dev-dma-2027-01.md`
（planner 2027-01-01 批准 · **硬前置 = `ch-dev-peripherals-2027-01`** 的共享骨架 / RegBlock 收敛 /
`up↔SSig` helper 已落地）→ builder P0 立项 `ch-dev-dma-2027-01`。

## 跨阶段拆分

### phase-6
- **S1 · 共享 canonical 从端骨架 + `ChMemMappedRegBlock` 委托收敛**（ADR-106 D3/D4；骨架不持业务寄存器
  存储 · `rd_accept` / `wr_commit` 一次性值通道 · `ChMemMappedRegBlock` 公开契约 / 观测行为不变）
- **S2 · 6 个外设 IP 迁入** `include/ch-dev/peripherals/ch_{gpio,uart,timer,pwm,i2c,spi}.h`
  （`up` + `rst_n` + 功能引脚；语义 / delta 表事前冻结；封闭 delta 白名单；编译期守卫）
- **S3 · 登记 / 护栏 / 锚点**（`include/ch-dev/AGENTS.md` · 字段契约 · input-port registry ·
  `ch-verif-coverage.tsv` · 计数锚点 · CI `EXPECT`）
- **S4 · V10 ch-verif 场景**（6 IP 各 `examples/ch-dev/tests/test_ch_verif_<ip>_scenario.cpp`）
- **S5 · 装配级链路 V9**（≥2 代表 IP 挂 `MemMappedCore` / `Axi4LiteAdapter` ingress）
- **S6 · DMA 继任 `ChDma`**（ADR-107 · 硬前置 S1 落地；双面 IP · 单拍数据面 · 三场景 V10 ·
  新 capability `ch-dev-dma`）
- **贯穿项**：`include/axi4/**` 零 diff；三份主 spec 不改（退役移交另案）；旧测试 golden 不动；
  delta 表「写 RTL 前冻结」；护栏主 + 对应自证载体；变异自证 ≥5；ADR-106/107 的 V1–V10 逐条勾选主体
  = 实施 change

## 验收标准

- [x] 6 外设 IP 迁入 + 共享骨架 + RegBlock 收敛（ADR-106 V1–V10）
- [x] V10 ch-verif 6 IP 场景 + coverage 台账 `kind=baseline` 原子落地
- [x] DMA `ChDma` 双面 IP + 三场景 V10（ADR-107 V1–V10）
- [x] `include/axi4/**` 零 diff · 旧测试 golden 不动 · 旧头淘汰另立退役 ADR（未授权物理移除）
