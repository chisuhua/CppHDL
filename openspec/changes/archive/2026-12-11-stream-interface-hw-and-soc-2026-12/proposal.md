# stream-interface-hw-and-soc-2026-12

**ac_sharing**: full
**source_improvement**: stream-interface-hw-and-soc-2026-12
**siblings**: []
**decision_authority**: ADR-088（Accepted）· `docs/architecture/stream-bus-product-line-design.md` rev b

## Why

ADR-087 的通用 stream 互连引擎已归档但**零产品消费者**——价值未兑现。就地替换 legacy full SoC
被 ADR-086 D1（s2 预留 tie0 · U6 逐字不变）硬挡，且 legacy 背 930 断言重回归面。ADR-088 定并行轨：
legacy 冻结为 golden reference，新建 stream-native SoC（独立地址语义：未映射 ⇒ DECERR）。
当前缺的不是路线而是**硬件件**：`FullAdapter` 不存在（只有 Lite 侧）、stream 地址表 / wrapper / SoC 顶层
/mini 变体未建、差分与 DECERR 判据未落。本 change = 把这些件一次立齐。

## What Changes

- **新库层头 `include/axi4/stream_interconnect_full.h`**：`FullAdapter`（四象限 · `requires` 守卫 · prot tie）；
- **`EngineMS` 仅加编译期纯常量 `kM/kS`**（零行为改动 · public-api-surface 登记）；
- **`examples/stream-full-soc/`**：`stream_full_soc_map.h`（4 窗 · `static_assert(N==Eng::kS)`）+
  `StreamFullIc` 薄 wrapper（D3.1 形态）+ `StreamFullSocTop`（声明 7 + 框架 2 = 9 根 · **line_id=3** ·
  DMA 腿不上引擎）+ `tb_stream_full_soc.cpp`（四模式）+ 独立 `tb_stream_full_soc.sv` + 判据 tests；
- **golden manifest**：`.rddf/checks/stream-golden-manifest.md`（基线 commit / 固件哈希 / 观测矩阵 /
  差异登记 / 允许变更面 / 回滚清单）+ 共享语料读回补强；
- **compile-fail harness**：`examples/stream-full-soc/compile_fail/` 反例 ×2 +
  `scripts/verify_stream_ic_compile_guards.sh`（进 CI + guard-reachability）；
- **`examples/stream-riscv-mini/`（后置批）**：C6 51 / 产物 53 drop-in · 表 `{kDtcm}` N=S=1 ·
  总线探针形态 DECERR；
- **归线/锚点/登记链**：两线 `.rddf-line.yaml::members` + `add_subdirectory` + `product-lines.md` 重生成 +
  ctest/tsv/exempt 锚点逐项 before→after + `EXPECTED_EXEMPT_HEADERS 43→44` + rst_n 登记（R2 窄扩）；
- **文档同步 ×9**（设计 §8 清单）。

## 目标 / 非目标

**目标**：ADR-088 V1–V9 全量落地（映射 A1–A11）。
**非目标（机械判据化）**：
- `examples/riscv-full-soc/**` diff 为空（唯一例外 = manifest 允许并登记的 bugfix）；
- `include/cpu/**` diff 为空（唯一例外 = 设计 §8② `rv32i_mem_map.h` 的 **注释** dated 限定；数值行零变动）；
- 引擎行为面 / `LiteAdapter` / IP 内部重写 / DMA 腿上引擎 / 数据侧 DECERR→ISA / `decode` 类型级重构 /
  第三条产品线叙事（归线 = 既有线 members 追加）。

## 批次（详见 tasks.md）

- **b0** = T0 spike（`__io` 端口结构体的层次化发射形态先验 · 设计 §7）→ 结论回填设计 dated 订正
- **b1** = 引擎 `kM/kS` + `FullAdapter` + 单元判据（三腿实例化 + `requires` 反证）
- **b2** = stream 地址表 + N==S 反例 + compile-fail harness + manifest 初版
- **b3** = `StreamFullIc` wrapper + rst_n 登记/在途复位 + I3 代际判据
- **b4** = `StreamFullSocTop` + TB 四模式 + SV TB + 差分/DECERR/边界集判据（A2/A3/A6）
- **b5** = 归线/锚点/登记链 + 文档同步 ×9 + V7 面
- **b6**（后置批）= StreamRiscvMini（A9 · verifier 按批判）

## Capabilities

- **新增 `stream-bus-product-line`**（ADDED ×5 · delta 载体 `specs/stream-bus-product-line/spec.md`）：
  ① 薄 wrapper 端口面（`__io` + build 显式 rst_n）② `N==Eng::kS` 编译期不变量
  ③ 未映射 MUST 自应答 DECERR 且不挂死（+ 取指侧按 ADR-071 v1.3 陷入）
  ④ golden 差分回归（观测矩阵 + 落点证据 + 手推期望 + 变异有效）⑤ FullAdapter 逐字段契约（转接-vs-tie + `requires` 守卫）
- **受影响**：`axi-interconnect-routing`（引擎消费面从测试进产品）· `rv32i-product-lines`（members 追加 · 无新线）。

## Acceptance Criteria

（= ADR-088 V1–V9 映射 + metis 补强；行内括注为可判形态。来源 = improvement `## Acceptance` 定稿版）

- [ ] **A1=V1** golden manifest 生效：必填列齐备；diff 机械对象 = `git diff <基线>..HEAD --
  examples/riscv-full-soc/src/rv32i_full_soc_top.h …/full_soc_interconnect_map.h …/test_full_interconnect.cpp
  （U6 所在）+ rv32i_mem_map.h 数值行`；三面为空；「已登记偏差」单列比对（含语料新增类别）。
- [ ] **A2=V2** 差分：共享语料按观测矩阵逐程序成立（七列齐）；写路径落点证据按设计 I6；
  「末次 store W 拍删 ⇒ 红」变异通过；语料无 `kReserved` **与**未实现 MMIO 访问（排除面扩大 = design_drift）；
  含 I7 负对照（空语料空洞真堵死）。
- [ ] **A3=V3** DECERR 穿透交付 wrapper：4-beat/逐拍/末拍/ID 回显/保持型 B/I5 全边界集/未实现 MMIO 段
  同形态/总线无挂死；**trap 三元组**（`csrw mtvec,0xF000_0000` → 跳未映射；C++ 读子组件
  `dbg_illegal_reason==2`/mepc/mcause；活性 = m1 腿 AR 计数续增 + 无 CHFATAL；SV 侧只判总线面）；
  per-leg 单 outstanding 声明随判据写明（I2）。
- [ ] **A4=V4** 装配形态：wrapper 端口结构体在 `__io`（或 T0 失败后的逐根回退形态）；逐字段契约表交付
  （基线根数 22/29/19/30）；三腿各实例化编译必过 + 删 `requires` 守卫 ⇒ 编译红；行为反例 =
  永久敏感判据 + M 编号变异登记表（还原后全量重建再判绿）；`bready` 反例覆盖 mapped 与 ERR 双路径；
  `ar_len` 反例观测点在 slave 侧 R 拍数。
- [ ] **A5=V5** rst_n：`StreamFullIc` 留 examples + R2 窄幅扩；已知边界登记（R1 不识 `ch_layer`；
  wrapper 级 `ch_device` 测试 MUST 驱动）；投毒自证（删登记行 ⇒ R2+R1 必红）；对交付 wrapper 在途复位 + I3 代际判据。
- [ ] **A6=V6** 产物面：两形态同一独立 SV TB + 固定判据集（`interp_checks` 自发行 >0 · hier 行 `-` ·
  `generated=no`+手写理由）+ 顶层端口表 == 手推（声明 7 + 框架 2）+ **line_id==3** 逐值断言 +
  层次化非退化；tsv/期望表/coverage 守恒三项。
- [ ] **A7=V7** MMIO 迁移面：dma_regs 经引擎（轮询量下界 = 手推值）；未实现段 DECERR；跨从口并发 =
  确定性触发（指定构造与观测拍）；口径变更 ⇒ 改 manifest 该列 + design_drift 交回 architect；
  同判据修复 >3 轮仍红 ⇒ 同左。
- [ ] **A8=V8** `static_assert(N == Eng::kS)` 生效（S 从引擎常量派生）；`N<S`/`N>S` 反例 TU 在
  `compile_fail/` 且由 `verify_stream_ic_compile_guards.sh` 驱动必红（专属 token）；脚本进 ci.yml +
  guard-reachability 双向（不进 ctest）。
- [ ] **A9=V9** StreamRiscvMini（后置批 · verifier 按批判）：复用同一适配器契约；端口集合 == riscv-mini
  C6 快照 51（名+方向+位宽）且产物 == 53；`Rv32iCoreTop` 文件与 C6 快照 diff 为空；表 `{kDtcm}` N=S=1；
  DECERR = 总线探针形态（ISA 联动不适用 · 写明）；mini golden 终值差分 + 守恒「legacy mini
  `checks=24` 与产物不变」。
- [ ] **A10** 文档同步 ×9 全落地（逐条「改哪行/谁判」按设计 §8）+ 归线登记链判据（C1/C2/C3 绿 + C1b 不点名）+
  锚点表逐项复算一致 + `verify_port_naming`/`verify_hierarchical_port_naming` 过 +
  「`Rv32iCoreTop`/`Rv32iFullCoreTop` diff 为空（除注释订正）」+ 根 AGENTS 只改数字行（体积纪律）。
- [ ] **A11** 回滚机械判据：按 manifest 回滚清单删除 stream 全部新资产后：legacy 全量测试绿 +
  `openspec/specs/**` 零 diff + `verify_examples_rtl_sim`/`verify_product_lines` 绿。

## 验证

verifier = 差分逐值（manifest 基线）+ 未映射 DECERR 穿透 wrapper + 产物面两形态；
每条判别性用例带变异自证（M 编号表 + 还原后全量重建）；期望值手推（禁抄仿真）。

## 用户可见变更

- 新产物面：stream full SoC 的 `--emit-rtl` / `--emit-rtl --hierarchical` RTL 交付（tsv + 期望表新行）；
- 新 IP 形态（后置批）：StreamRiscvMini（drop-in 现行 mini 端口契约）；
- 无 API 破坏：`FullAdapter`/`kM/kS` 纯新增；legacy 全部行为不变。
