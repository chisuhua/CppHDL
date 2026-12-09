---
name: stream-interface-hw-and-soc-2026-12
priority: P1
source: >-
  ADR-088（Accepted · 2026-12-10 · oracle×2 + critic×2 双审闭合）+
  设计权威 `docs/architecture/stream-bus-product-line-design.md`。
  引擎进产品被 ADR-086 D1 挡住 ⇒ 并行轨：legacy 冻结 golden + 新 stream SoC。
phase: phase-6
category: axi4
type: feature
状态: "draft"
created_at: 2026-12-10
---

# Improvement: stream 接口版硬件模块 + stream 接口版 IP/SoC（并行轨落地）

- **Date drafted**: 2026-12-10
- **Status**: 📝 draft（待 metis 1 轮）
**主题**: stream-bus 产品线并行轨（ADR-088 · FullAdapter · stream SoC · golden 差分）
- **关联 ADR**: ADR-088（本线）· ADR-087（引擎）· ADR-086（legacy 边界）· ADR-084（共口 mux 不变）· ADR-071 v1.3（取指侧 ISA 口径）

## 架构依据

- ADR-088 D1–D6 + Verification V1–V9（`docs/adr/ADR-088-stream-bus-product-line.md`）；
- 设计形态 = `docs/architecture/stream-bus-product-line-design.md`（逐腿契约表 / 地址表 / wrapper 形态 / 判据-suite 布局）；
- 引擎与适配层既有件：`EngineMS`（`stream_interconnect_s6.h`）· `FullWindowDesc`/`Full*Ports`（`stream_interconnect.h`）· `LiteAdapter`（`stream_interconnect_lite.h`）· fixture 实证 `tests/fixtures/full_ic_skeleton/b2_reset.cpp`（混合腿 signals 归一 + `build(...,rst_n)`）。

## Why

ADR-087 的通用 stream 互连引擎已归档但**零产品消费者**——价值未兑现。就地替换 legacy full SoC
被 ADR-086 D1（s2 预留 tie0 · U6 逐字不变）硬挡，且 legacy 背 930 断言重回归面。ADR-088 定并行轨：
legacy 冻结为 golden reference，新建 stream-native SoC（独立地址语义：未映射 ⇒ DECERR）。
当前缺的不是路线而是**硬件件**：`FullAdapter` 不存在（只有 Lite 侧）、stream 地址表/wrapper/SoC 顶层
/mini 变体未建、差分与 DECERR 判据未落。本 improvement = 把这些件一次立齐。

## What Changes

1. **`FullAdapter`（新库层头 `include/axi4/stream_interconnect_full.h`）**：照 `LiteAdapter` 四象限
   （inputs build 前 rebind / outputs build 后 `<<=`）；30 字段 Ports ↔ 32 字段 Signals；
   `awprot/arprot` tie 0；D/I 腿逐字段「转接-vs-tie」按设计文档 §3.1/§3.2 表。
2. **stream full SoC 产品线（`examples/stream-full-soc/`）**：
   - `StreamFullIc`（D3.1 薄 wrapper：`__io` 端口结构体 + 全腿归一 signals + `build(...,rst_n)`）；
   - `stream_full_soc_map.h`（4 窗表 `{kItcm,kDtcm,kDram,kDma}` · N==S 断言 + `N<S`/`N>S` 编译反例）；
   - `StreamFullSocTop`（根面 = legacy 同集 9 根 · DMA 腿不上引擎 · rst_n 单次取反在 SoC 层）；
   - TB 四模式 + 独立 SV TB（两形态共用）。
3. **golden manifest + 差分**：`.rddf/checks/stream-golden-manifest.md`（基线 commit/固件哈希/观测矩阵/
   差异登记/允许变更面）；共享语料补「末 store 读回哨兵」；变异「末次 store W 拍删 ⇒ 红」。
4. **DECERR/复位判据**：4-beat DECERR 穿透交付 wrapper + ID 回显 + 保持型 B + 未实现 MMIO 段同形态；
   取指侧联动 = `dbg_illegal_reason=2` + mepc/mcause + PC→mtvec（trap loop，ADR-071 v1.3 口径）；
   交付 wrapper 在途复位（非 fixture 代验）+ 登记表落点裁定（D6 缺口）。
5. **`StreamRiscvMini`（IP 级 · 交付后置）**：34 根 drop-in 面 · M=1(D-L1 腿)/S=2(D-TCM+srcmem) ·
   差分对 mini 既有 golden 终值。
6. **文档同步（builder 移交 ×5）**：s6/stream_interconnect 头陈旧 ERR 注释；`rv32i_mem_map.h:114-119`
   s2 描述 dated 限定；`include/axi4/AGENTS.md` 须知的「取指冻结」→「陷入/trap loop」+ Ports(30)/
   Signals(32) 口径；handoff 勘误指针；example-only 登记表 +1 与锚点同步。
7. **护栏/锚点**：ctest 锚点（`CTEST_TOTAL`/`VERILATOR_E2E_TOTAL`/`DUAL_BACKEND_PARITY*`/
   `EXAMPLES_TEST_SOURCES`）按实际增减同步；新 wrapper 的 rst_n 进 `COMPONENTS_W_RST_N`（派生链）。

## 范围

**在内**：`FullAdapter` 库层头 · stream full SoC（wrapper/地址表/顶层/TB）· golden manifest + 差分与
DECERR/复位判据套件 · `StreamRiscvMini`（后置批次）· 文档同步 ×5 · 锚点/登记表同步。
**在外**（ADR-088 钉死）：legacy `examples/riscv-full-soc/` 任何语义改动 · IP 内部重写 · DMA 腿上引擎 ·
数据侧 DECERR→ISA 可见化 · `decode` API 类型级重构（改进 backlog）· 第 3 条产品线叙事（变体≠产线）。

## Acceptance

判据 = ADR-088 V1–V9 的逐条映射（A↔V 编号对齐见各行前缀）。

- [ ] **A1=V1** golden manifest 生效；legacy 三面（地址语义/互连装配/U6）对 manifest 基线 diff 为空；行为变更 bugfix 有登记记录。
- [ ] **A2=V2** 差分：共享语料（同固件/期望/harness）按观测矩阵逐程序成立；写路径全带落点证据；「末次 store W 拍删 ⇒ 红」变异通过；语料无 `kReserved` 访问。
- [ ] **A3=V3** 未映射 DECERR 穿透交付 wrapper：4-beat/逐拍 DECERR/末拍/ID 回显/保持型 B/`0xF000_0000`+未实现 MMIO 段同形态/总线无挂死；**联动**：取指未映射 ⇒ `dbg_illegal_reason=2` + mepc/mcause + PC→mtvec（trap loop · 非冻结非挂死）。
- [ ] **A4=V4** 装配形态：wrapper 端口结构体在 `__io`；逐字段契约表交付；每个 tie/len 转接字段带行为反例（`ar_len` 误 tie ⇒ 红；`bready` 误 tie ⇒ 红）。
- [ ] **A5=V5** rst_n：交付 wrapper 登记完成（落点覆盖 examples 缺口的裁定）+ 对交付 wrapper 在途复位 + R3 变异自证。
- [ ] **A6=V6** 产物面：扁平+层次化两形态经同一独立 SV TB + 固定判据集 + 顶层端口表==手推期望 + 层次化非退化；台账同步。
- [ ] **A7=V7** MMIO 迁移面：dma_regs 经引擎（轮询量下界断言）；未实现段 DECERR；跨从口并发证据；口径修改需求出现即 design_drift 交回。
- [ ] **A8=V8** `static_assert(N==S)` + 两反例 TU 编译必红（判别自证）。
- [ ] **A9=V9** StreamRiscvMini：复用同一适配器契约（零新形态）；mini golden 程序终值差分 + 34 根面 drop-in（既有 TB 复用）；`Rv32iCoreTop` diff 为空；产物面同 V6。
- [ ] **A10** 文档同步 ×5 全部落地；各锚点更新可复算；`verify_openspec_delta` 绿。

## Capabilities

- **新增（候选）**：`stream-bus-product-line`（FullAdapter 契约 / stream SoC 装配形态 / golden differential / 地址语义独立）——
  spec delta 载体与是否并档 `axi-interconnect-routing` 由 design 步定（ADR-087 D7 的 5 条 MODIFIED 适用对象需复核是否随本线扩）。
- **受影响**：`axi-interconnect-routing`（引擎消费面从测试进产品）· `rv32i-product-lines`（stream 变体口径）。

## Impact

- **代码面**：`include/axi4/`（新头 1）· `examples/stream-full-soc/`（新目录）· `examples/stream-riscv-mini/`（新目录）· `tests/`（FullAdapter 判据）· CMake（新 target 注册）。
- **不动**：`examples/riscv-full-soc/`（冻结）· IP 内部（core/cache/TCM/外设）· 引擎与 `LiteAdapter`。
- **护栏/锚点**：example-only 表 +1 · `COMPONENTS_W_RST_N` 派生 · ctest 四类锚点 · roadmap fragment `feat-stream-bus-product-line`。
- **风险**（继承 ADR-088 §4）：适配器 tie/转接漏（V4 反例对冲）· 并发度改变拍数（D5 超时语义对冲）· MMIO 迁移面失控（V7 design_drift 通道）。
