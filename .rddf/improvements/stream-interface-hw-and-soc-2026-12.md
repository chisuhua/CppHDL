---
name: stream-interface-hw-and-soc-2026-12
priority: P1
source: >-
  ADR-088（Accepted · 2026-12-10 · oracle×2 + critic×2 双审闭合）+
  设计权威 docs/architecture/stream-bus-product-line-design.md（rev 2026-12-10b）。
  引擎进产品被 ADR-086 D1 挡住 ⇒ 并行轨：legacy 冻结 golden + 新 stream SoC。
phase: phase-6
category: axi4
type: feature
状态: implemented
状态依据: >-
  2026-12-11 归档（`openspec/changes/archive/2026-12-11-stream-interface-hw-and-soc-2026-12/` · tasks 6/6）·
  验收报告 `.rddf/reviews/stream-interface-hw-and-soc-2026-12-verify.md`（轮 1–3 终判 mergeable YES）·
  全量回归 `ctest -j2 -L base` 270/270 · A9 记 **PARTIAL**（层次化形态经用户裁决分期 · 见 tasks ⑨）。
created_at: 2026-12-10
evidence: test:tests/test_full_adapter_fields.cpp
---

# Improvement: stream 接口版硬件模块 + stream 接口版 IP/SoC（并行轨落地）

- **Date drafted**: 2026-12-10 · **rev**: metis 1 轮（P0 全处置）
- **Status**: ✅ **已完成并归档**（2026-12-11 归档 · A9 记 PARTIAL · 见 tasks ⑨）
**主题**: stream-bus 产品线并行轨（ADR-088 · FullAdapter · stream SoC · golden 差分）
- **关联 ADR**: ADR-088（本线）· ADR-087（引擎）· ADR-086（legacy 边界）· ADR-084（共口 mux 不变）· ADR-071 v1.3（取指侧 ISA 口径）· ADR-078 D8（归线 marker）

## 架构依据

- ADR-088 D1–D6 + V1–V9（`docs/adr/ADR-088-stream-bus-product-line.md`）；
- 设计权威 = `docs/architecture/stream-bus-product-line-design.md` **rev b**（§1 拓扑 / §2 地址表 / §2.5 不变量 I1–I7 / §3 逐腿契约 / §4 根面与落点裁定 / §5 mini 51/53 口径 / §6 判据-suite 与锚点表 / §7 T0 spike）；
- 既有实证：`tests/fixtures/full_ic_skeleton/b2_reset.cpp:29-40`（混合腿 signals 归一 + `build(...,rst_n)` · **仅仿真面**）· `LiteAdapter`（`stream_interconnect_lite.h:115-172`）。

## 范围

**在内**：`FullAdapter` 库层头 + `EngineMS::kM/kS` 编译期纯常量（唯一引擎改动 · 零行为）· stream full SoC
（wrapper/地址表/顶层/TB 四模式/独立 SV TB）· golden manifest + 差分与 DECERR/复位判据套件 · compile-fail
反例 harness（新脚本）· 归线/锚点登记链 · `StreamRiscvMini`（**同 change 后置批** · 按批判）· 文档同步 ×9。
**在外**（机械判据化 · metis P2-17）：
- `examples/riscv-full-soc/**` 的 diff 为空（唯一例外 = manifest 允许并登记的 bugfix）；
- `include/cpu/**` 的 diff 为空（唯一例外 = 设计 §8② `rv32i_mem_map.h` 的 **注释** dated 限定；数值行零变动）；
- 引擎行为面 / `LiteAdapter` / IP 内部重写 / DMA 腿上引擎 / 数据侧 DECERR→ISA / `decode` 类型级重构 /
  第三条产品线叙事（归线 = 既有线 members 追加）。

## Why

ADR-087 的通用 stream 互连引擎已归档但**零产品消费者**——价值未兑现。就地替换 legacy full SoC
被 ADR-086 D1（s2 预留 tie0 · U6 逐字不变）硬挡，且 legacy 背 930 断言重回归面。ADR-088 定并行轨：
legacy 冻结为 golden reference，新建 stream-native SoC（独立地址语义：未映射 ⇒ DECERR）。
当前缺的不是路线而是**硬件件**：`FullAdapter` 不存在（只有 Lite 侧）、stream 地址表/wrapper/SoC 顶层
/mini 变体未建、差分与 DECERR 判据未落。本 improvement = 把这些件一次立齐。

## What Changes

1. **`FullAdapter`（新库层头 `include/axi4/stream_interconnect_full.h`）**：四象限（inputs build 前 rebind /
   outputs build 后 `<<=`）；**异构腿**用 `if constexpr (requires { lp.x; })` 逐字段守卫；`awprot/arprot`
   tie 0；D/I 腿逐字段「转接-vs-tie」= 设计 §3.1/§3.2 表（事实基线：D 腿 22 / I 腿 29 / Tcm·L2 腿 29+rst=30 /
   Lite 19）。
2. **`EngineMS` 增 `static constexpr kM/kS`**（纯编译期常量 · 零行为）+ 登记 `public-api-surface.md`
   ——`N==S` 断言的两个派生源（设计 §2 义务 2）。
3. **stream full SoC 产品线（`examples/stream-full-soc/`）**：`StreamFullIc` 薄 wrapper（D3.1 · `__io`
   端口结构体 · build 显式传 rst_n）+ `stream_full_soc_map.h`（4 窗 `{kItcm,kDtcm,kDram,kDma}` ·
   `static_assert(N == Eng::kS)`）+ `StreamFullSocTop`（根面 = 声明 7 + 框架 2 = 9 · **line_id=3** ·
   DMA 腿不上引擎）+ TB 四模式 + 独立 SV TB。
4. **T0 前置 spike（设计 §7）**：`ch_layer` 子件 `__io` 含端口结构体的**层次化发射形态**先验
   （emit-rtl --hierarchical + 端口表 + flat≡hier）；失败 ⇒ 回退逐根平面端口 + dated 设计订正。
5. **golden manifest + 差分**：`.rddf/checks/stream-golden-manifest.md`（必填列：基线 commit / 已登记偏差
   〔类别+理由+过审〕/ 程序清单+固件哈希〔对象+算法〕/ 观测矩阵六列 / 允许变更面 / 回滚清单）；
   读回判据按设计 I6（**首选 test-only 总线监视**，次选轮询+下界）；「语料新增」单列偏差类别（非 bugfix）。
6. **DECERR/复位判据**：穿透交付 wrapper 的 4-beat DECERR + I5 边界集 + ID 回显 + 保持型 B +
   trap 三元组（构造 `csrw mtvec,0xF000_0000` → 跳未映射；C++ 读**子组件** `dbg_illegal_reason==2`/mepc/mcause；
   活性 = m1 腿 AR 计数续增 + 无 CHFATAL；SV 侧只判总线面）+ I3 复位代际（「复位释放后第一笔写的 B 不得
   来自旧事务」）+ 对交付 wrapper 在途复位。
7. **`StreamRiscvMini`（后置批 · 设计 §5）**：端口基线 = **C6 快照 51 条 / 产物 53**（非「34」——S4a G-9
   前旧值 · dated 订正入 A10⑧）；表 = `{kDtcm}` N=S=1（`kSrc` 废弃 = 库层无常量）；DECERR 判据 = **总线探针
   形态**（取指 trap 联动在 mini 结构性不可达 · 写明）；语料共享 = 程序/期望头，TB 各写（不改
   `tb_rv32i_soc.cpp`）+ 守恒判据「legacy mini checks=24 与产物不变」。
8. **V8 compile-fail harness（设计 §6 行）**：反例 TU 落 `examples/stream-full-soc/compile_fail/`
   （**不进** `tests/`——`verify_example_test_wiring` C1 计入并编译 ⇒ 先红）；驱动 = 新脚本
   `scripts/verify_stream_ic_compile_guards.sh`（专属 stderr token + 挂 ci.yml + `guard-reachability.md`
   双向登记；不进 ctest）。
9. **归线登记链 + 锚点表（设计 §6）**：两目录进既有线 `members` + `add_subdirectory` +
   `product-lines.md` 重生成 + 判据 C1/C2/C3；锚点逐项 before→after（含 `EXPECTED_EXEMPT_HEADERS 43→44` ·
   tsv `16/2/2 → +新行` · 「main() 程序 34→+N」 · `CH_TRACKED 30→+N` · ctest 三类分桶）。
10. **文档同步 ×9（设计 §8 清单）**：含 mini「34」四处订正、`i_*` 30→29、「Full 30 字段」Ports30/Signals32、
    root AGENTS 只改数字行（体积已超 WARN）。

## Acceptance

判据 = ADR-088 V1–V9 的逐条映射（A↔V 对齐见各行前缀）+ metis 补强项。**每行括号内为可判形态**。

- [ ] **A1=V1** golden manifest 生效：必填列齐备；diff 机械对象 = `git diff <基线>..HEAD --
  examples/riscv-full-soc/src/rv32i_full_soc_top.h …/full_soc_interconnect_map.h …/test_full_interconnect.cpp
  （U6 所在）+ rv32i_mem_map.h 数值行`；三面为空；「已登记偏差」单列比对（含语料新增类别）。
- [ ] **A2=V2** 差分：共享语料按观测矩阵逐程序成立（程序|固件哈希|观测量|精确/下界/集合|完成条件|超时|变异
  七列齐）；写路径落点证据按 I6；「末次 store W 拍删 ⇒ 红」变异通过；语料无 `kReserved` **与**未实现 MMIO
  访问（排除面扩大 = design_drift）；含 I7 负对照（空语料空洞真堵死）。
- [ ] **A3=V3** DECERR 穿透交付 wrapper：4-beat/逐拍/末拍/ID 回显/保持型 B/I5 全边界集/未实现 MMIO 段
  同形态/总线无挂死；**trap 三元组**（构造与观测按 What Changes 6）；per-leg 单 outstanding 声明（I2）
  随判据写明；A3 的 4 拍判据断言「每腿单 outstanding」前提证据。
- [ ] **A4=V4** 装配形态：wrapper 端口结构体在 `__io`（或 T0 失败后的逐根回退形态 · 按 spike 结论）；
  逐字段契约表交付（基线根数 22/29/19/30）；三腿各实例化编译必过 + **删 `requires` 守卫 ⇒ 编译红**；
  行为反例 = (a) 永久敏感判据 + (b) M 编号变异登记表（变异点/期望红点/实测/无效变异如实登记 +
  「还原后全量重建再判绿」）；`bready` tie 0 反例 MUST 覆盖 **mapped act 与 ERR ew_bpend 两条路径**；
  `ar_len` 反例观测点在 **slave 侧 R 拍数**；事实行「`ar_len` 是 D-L1 输出常量非可配输入」入表。
- [ ] **A5=V5** rst_n：`StreamFullIc` 留 examples + R2 窄幅扩到 `examples/stream-full-soc/src`（裁定
  = 设计 §4）；已知边界（R1 不识 `ch_layer`；wrapper 级 `ch_device` 测试 MUST 驱动）写进登记表；
  **投毒自证**：删登记行 ⇒ `verify_input_port_required_registry` R2 + `verify_rst_n_wiring` R1 必红；
  对交付 wrapper 在途复位 + I3 代际判据。
- [ ] **A6=V6** 产物面：两形态同一独立 SV TB + 固定判据集（`interp_checks` 自发行 >0 · hier 行 `-` ·
  `generated=no`+手写理由）+ 顶层端口表 == 手推（声明 7 + 框架 2）+ **line_id==3** 逐值断言 +
  层次化非退化；tsv/期望表/coverage 守恒三项按设计 §6。
- [ ] **A7=V7** MMIO 迁移面：dma_regs 经引擎（轮询量下界 = **手推**值，禁「实测最小」）；未实现段 DECERR；
  跨从口并发 = 确定性触发（构造 D 长 burst + I miss 同拍 · 指定观测拍）；口径变更 ⇒ 改 manifest 该列 +
  design_drift 交回 architect（落点单列，不散正文）；同判据修复 >3 轮仍红 ⇒ 同左。
- [ ] **A8=V8** `static_assert(FullWindowDesc<StreamMap>::N == Eng::kS)` 生效（S 从引擎常量派生）；
  `N<S`/`N>S` 反例 TU 在 `compile_fail/` 且由 `verify_stream_ic_compile_guards.sh` 驱动必红（专属 token）；
  该脚本进 ci.yml + guard-reachability 双向。
- [ ] **A9=V9** StreamRiscvMini（**后置批 · verifier 按批判**）：复用同一 `FullAdapter`/`LiteAdapter` 契约
  （零新形态）；核自有端口集合 == riscv-mini C6 快照（51 · 名+方向+位宽）且产物 == 53；
  `Rv32iCoreTop` 文件与 C6 快照 diff 为空；表 = `{kDtcm}` N=S=1；DECERR 判据 = 总线探针形态（ISA 联动
  不适用 · 写明）；mini golden 程序终值差分 + 守恒判据「legacy mini `checks=24` 与产物不变」。
- [ ] **A10** 文档同步 ×9 全落地（逐条「改哪行/谁判」按设计 §8）+ 归线登记链判据（C1/C2/C3 绿 + C1b 不点名）+
  锚点表逐项复算一致 + `verify_port_naming`/`verify_hierarchical_port_naming` 过 +
  「`Rv32iCoreTop`/`Rv32iFullCoreTop` 文件 diff 为空（除注释订正⑥⑦⑧）」+ 根 AGENTS 只改数字行（体积纪律）。
- [ ] **A11** 回滚机械判据：按 manifest 回滚清单删除 stream 全部新资产（新目录×2 · 新库头 · compile_fail ·
  判据 · tsv 行 · marker members · 锚点回退 · `kM/kS` 保留或随删）后：legacy 全量测试绿 +
  `openspec/specs/**` 零 diff + `verify_examples_rtl_sim`/`verify_product_lines` 绿。

## Capabilities

**delta**: added stream-bus-product-line
**语义要求**: stream 装配 MUST 走薄 wrapper 端口面 | 产品线装配 `EngineMS` 时，每个 M/S 腿 MUST 经 `FullAdapter`/`LiteAdapter` 归一，端口结构体 MUST 位于宿主 `__io`（文本护栏可见），`EngineMS::build` MUST 显式传入 rst_n | 装配产品 TU 构建 | 产品 wrapper 完成装配 | 端口面在 `__io` 反射可见且 build 携带 rst_n（复位面与 slave 同窗） ;; 地址表 MUST 满足 N==S 编译期不变量 | stream 窗口表实例化处 MUST `static_assert(FullWindowDesc<Map>::N == EngineMS::kS)`，N 从表派生、S 从引擎编译期常量派生（第二真相被禁） | 装配 TU 编译 | 窗口数与从口数不等 | 编译失败（`N<S` 与 `N>S` 反例必红） ;; 未映射访问 MUST 由引擎自应答 DECERR 且系统不挂死 | stream SoC MUST 对 `0xF000_0000`、未实现 MMIO 段与一切表外地址自应答：写侧末 W 被收后产生保持型 B（`bresp=DECERR`）；读侧返回 `arlen+1` 拍、每拍 DECERR、末拍 `rlast=1`、ID 回显 | master 发起表外读写 | 访问落在未映射段 | 总线按上述形态应答且 master 不挂死；取指落未映射 ⇒ 按 ADR-071 v1.3 陷入（`mcause=2` · PC→mtvec） ;; 交付 MUST 通过 golden 差分回归 | stream 线程序 MUST 与 legacy manifest golden 在共享语料上按观测矩阵逐程序一致（写路径带落点证据：总线监视或读回哨兵；`kReserved` 与未实现 MMIO 段自语料排除），期望值 MUST 手推 | verifier 执行差分 | 差分套件在 manifest 基线上运行 | 观测矩阵全部成立且「末次 store W 拍删 ⇒ 红」变异有效 ;; FullAdapter MUST 按逐字段契约转接 | IP 的 len/size/burst/ID 类输出 MUST 转接（不得 tie），IP 缺失字段 MUST 按表 tie（D 腿 `bready=1` 同时保 mapped 与 ERR 两路；`awid/arid/wid/prot=0`）；可选字段 MUST 以 `if constexpr (requires)` 守卫适配异构腿 | 适配器实现与判据 | tie/转接任一字段被故意改错 | 对应行为反例转红
- 说明：以上 5 条为本线新增 capability 的承重 MUST；是否并档 `axi-interconnect-routing` 由 design 步定
  （ADR-087 D7 的 5 条 MODIFIED 适用对象需复核是否随本线扩）。
- 受影响：`axi-interconnect-routing`（引擎消费面从测试进产品）· `rv32i-product-lines`（归线 members +
  变体口径 · 无新线）。

## Impact

- **代码面**：`include/axi4/`（新头 1 + `s6.h` 仅加 kM/kS 常量与注释）· `examples/stream-full-soc/`（新）·
  `examples/stream-riscv-mini/`（新）· `examples/CMakeLists.txt` · `scripts/`（compile-guards 新脚本）·
  两线 `.rddf-line.yaml` · 登记/锚点面。
- **不动**：`examples/riscv-full-soc/`（冻结）· IP 内部 · `LiteAdapter` · 引擎行为面。
- **风险**（继承 ADR-088 §4 + metis slop 面）：适配器 tie/转接漏（A4 反例对冲）· 为绿而登记（投毒自证对冲）·
  抄仿真当期望（手推义务+I7 对冲）· 复制 TB 各自演化（语料单源+守恒判据对冲）· scope creep（mini 按批判 +
  范围「在外」机械判据对冲）· __io 结构体发射形态未验先绑（T0 spike 对冲）。

## metis 结论

（1 轮 · 会话 ses_da4294469ffepIGHQm2ycQ0fXz · 2026-12-10）P0×8 全采纳：①34→C6 51/产物 53 机械基线
（已核实 `examples/riscv-mini/AGENTS.md:353-357`）②文档同步 ×5→×9 ③归线登记链入 A10 ④锚点表 before→after
入设计 §6 ⑤`N==S` 的 S 来源 = 引擎加 kM/kS 纯常量（`decltype(eng)::S` 原方案经核实**不可编译**：
s6.h 无 static constexpr M/S）⑥落点裁定 = examples + R2 窄扩 + R1 ch_layer 盲区登记 ⑦读回 = I6 监视首选/
轮询下界二选一 + 语料新增类别 ⑧T0 spike 前置。P1×7 全采纳（A4 变异表格式与双路径反例 · FullAdapter
requires 守卫判据 · A3 trap 三元组可观测构造 · A7 下界手推与并发确定性触发 · 差分测试落点/共享 harness 策略 ·
TB/SV 复用机制与守恒 · A1 diff 机械对象与 manifest 必填列）。P2×4 采 3 拒 1：**采**「在外」机械判据两条 ·
ar_len 输出常量事实入表 · 排除面不得扩大=design_drift · **拒**「未实现 MMIO 段排除差分」原样照抄——
设计差异表已改为「值同路径异 ⇒ 差分失明 ⇒ A3 单列探针判据」（比排除更强），仅保留 kReserved 排除。
隐藏意图核对：可独立退场⇒A11 机械判据 · 外部 TB 可驱动⇒A6 固定判据集禁抄回 · 地址表会长⇒设计 §2 义务 6。
