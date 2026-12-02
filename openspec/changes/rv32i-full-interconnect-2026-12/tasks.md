# Tasks: full 线 **full 互连落地 + 核纯化**（C-B5a = S4c-3a）

> **批次编号**：a1–a4（**一批一提交** · 每批自身站住绿）
> **依据**：`proposal.md` 的 AC1–AC7 · `design.md` §1–§9 ·
> `.rddf/checks/decision-request-c-b5-s4c3-scope-2026-12.md`（用户裁决 2026-12-02）
> **前置**：C-B4 已归档（`2026-12-02-rv32i-full-dma-boot-2026-12`）✔

## 0. 基线

- [x] B.0 **事实取证**（`design.md §1` 的 F1–F14 逐条带出处）· **用户裁决**（范围 = 拆两批 ·
      本批 = 完整核纯化 · D11 改口径 · mini 不动 · MMIO 挂 Lite）⇒ 落
      `.rddf/checks/decision-request-c-b5-s4c3-scope-2026-12.md`
- [x] B.1 **立项**：`proposal.md`（AC1–AC7）· `design.md` · `tasks.md` · spec delta
      （新增 `rv32i-full-memory-bus` · MODIFIED `axi-interconnect-routing` / `axi-dma-boot` /
      `rv32i-mmio-channel`）⇒ ⇒ `openspec validate --strict` exit 0

## 1. a1 —— **接线批**（核纯化 + SoC 级互连 + 装载迁移 + 判据迁移）· **一批一提交**

> ⚠️ **为什么 a1 / a2 / a3 合并成一批**（2026-12-02 立项后补测）：**三者互为依赖** ⇒ ⇒
> 拆开则**工作树不可能绿**（违反「每批自身站住绿」）：
> · 核一旦移出 TCM ⇒ ⇒ SoC 必须**同批**提供 SoC 级 TCM + 互连（否则核的访存无处落地）；
> · `prog_*` 一旦从核移除 ⇒ ⇒ SoC 必须**同批**接管装载（否则固件装不进去 ⇒ ⇒ 全线红）；
> · 核级判据（`test_rv32i_full_core` / `test_full_line_fetch_divergence` / `test_full_mmio`）
>   依赖**核内**的 TCM ⇒ ⇒ 必须**同批**迁到 SoC 级（否则判据失去被测对象）。
> ⇒ ⇒ **a1 = 一个原子接线批**（含三处联动）· 判据（等价性 / DECERR / 变异）另起 a2。

> **a1 进度（2026-12-02）**：**核侧（T1.1–T1.3）已实现并验证「核头自身 0 error」**
> ⇒ ⇒ 但 T1.4–T1.11（SoC 侧 + 判据迁移）**尚未做** ⇒ ⇒ 工作树**已回退**到上一提交
> （**保绿**：`每批自身站住绿`）⇒ ⇒ 核侧改动保存为 **`/tmp/opencode/a1-core-side.patch`**
> （395 行 · 可直接 `git apply` 继续）。
>
> 实测订正（**与立项时的估算不同**）：
> · **D 侧 = 22 根**（AR 6 + R 5 + **AW 6** + W 5 ⇒ 立项时漏了 `aw_ready`）
> · **I 侧 = 29 根**（共口 mux 的 s 面**没有 `w_id`** ⇒ 立项时按 30 算）
> · ⇒ 核端口面 = 2 + (67 − 3 + 22 + 29) = **117** ✔（**总数不变**，但拆分要按实测口径）
> · ⇒ SoC 侧接线注意：`AxiInterconnect4x4` 的每面是 **30 根**（**有 `w_id`**）·
>   `TcmAxiSlave` 的 AXI 面是 **29 根**（**无 `w_id`**）⇒ ⇒ `m1_wid` 与 `s0_wid` / `s1_wid`
>   **无对应** ⇒ MUST tie 0 / 丢弃（不得漏）。

- [ ] T1.1 `examples/riscv-full/src/rv32i_full_core_top.h`：**移出** `itcm` / `dtcm` / `islave` /
      `dslave` 四个子件（**TCM 全部移出核**）⇒ ⇒ 核保留 `pipeline` / `icache` / `imux` / `dcache` /
      `mmio_master`（**零功能删减** · AC1）
- [ ] T1.2 同文件：**引出 D 侧 22 根 `d_*`**（AR 6 + R 5 + AW 6 + W 5 · **无 ID** · **无 B**）
      + **I 侧 29 根 `i_*`**（AR 7 + R 6 + AW 7 + W 5 + B 4 · **含 ID**）⇒ ⇒ 全部**具名**
      （`ident{"name"}` 且 `ident == name`）⇒ ⇒ 核端口面 **69 → 117**（AC2）
- [ ] T1.3 同文件：**移除** `prog_we` / `prog_addr` / `prog_data` 三根端口（TCM 移走后核内无装载目标）
      ⇒ ⇒ ⚠️ `obs_data_rdata` 的**取源** MUST 随 D-TCM 移出而改道（D-L1 的读回数据）⇒ ⇒
      **端口语义登记**进契约表（不得静默改义）
- [ ] T1.4 `examples/riscv-full-soc/src/rv32i_full_soc_top.h`：新增 `FullSocInterconnectMap`
      （4 窗口 · **下标 == 从口下标** · 逐段派生自 `riscv::kItcm` / `kDtcm` + 逐段 `static_assert`）
      ⇒ ⇒ w0 = I-TCM · w1 = D-TCM · w2/s3 = 预留（tie 0）· **MMIO 段 MUST NOT 进表**（AC3）
- [ ] T1.5 同文件：新增 `AxiInterconnect4x4` 实例（**m0** = 核 `d_*` · **m1** = 核 `i_*` ·
      **s0** = SoC 级 I-TCM 从口 · **s1** = SoC 级 D-TCM 从口 · s2/s3 tie 0）⇒ ⇒
      m0 面的 **ID tie 0** + **B 通道丢弃** + **`bready` tie 1**（否则从口写通道挂死 · `design.md §3.1`）
- [ ] T1.6 同文件：新增 **SoC 级 I-TCM / D-TCM**（`ch_layer<TcmAxiSlave>` + 内联 `ch_mem` ·
      与既有 `srcslave` + `src_mem` 同型）⇒ ⇒ `rst_n` 由 `!ext_rst` 驱动（低有效）
- [ ] T1.7 同文件：**装载路径迁移** —— SoC 根的 `prog_*`（**3 根 · 根端口面仍 9** · ADR-077 D3）
      驱动 **SoC 级 I-TCM** 的装载口（TCM 面）⇒ ⇒ 装载**优先**于 AXI 写（装载期 DMA 的写被背压）
      ⇒ ⇒ 语义与改前**逐字相同**（`design.md §3.4` 的选通式）
- [ ] T1.8 同文件：`itcm_init` / `dtcm_init` 的**透传改道**到 SoC 级 TCM（构造**签名不变** ⇒
      既有 TB **零改动**）
- [ ] T1.9 **核级判据迁移**：`examples/riscv-full/tests/test_rv32i_full_core.cpp` ·
      `test_full_line_fetch_divergence.cpp` · `test_full_mmio.cpp` ⇒ ⇒ 三者的被测对象从
      「核（**含** TCM）」改成「SoC 级装配（核 + SoC 级 TCM）」⇒ ⇒ 断言**逐字保留**（期望值不变）
      ⇒ ⇒ ⚠️ 这三条的**期望值是手推的** ⇒ ⇒ 迁移 MUST NOT 改期望值（只改被测装配）
- [ ] T1.10 登记面同批重算：核端口契约表（`examples/riscv-full/AGENTS.md` · 69 → 117 行）·
      `verify_no_duplicate_rv32i_headers.sh` 的 C6 逐线快照 ·
      `verify_riscv_soc_core_ports.sh` 的期望表 ⇒ ⇒ **三方闭环**（V1/V2/V3 全绿）
- [ ] T1.11 **本批的绿判据**：C-B4 的 `test_dma_boot`（**11 断言**）与 `tb_riscv_full_soc`
      （**checks=8 fails=0**）**逐字仍绿**（AC5）· 迁移后的三条核级判据**逐字仍绿**
      · `verify_full_fetch_isolation.sh` PASS（共享件零 diff）

## 2. a2 —— **判据批**（等价性 + DECERR + 变异自证）

- [ ] T2.1 **等价性判据**（AC4 · **承重**）：同一固件在「改路径前 / 后」**逐拍**比对
      ① `store_count` ② `writeback_count` ③ 取指地址序列 ④ `line_id` ⑤ D-TCM 内容 ⑥ I-TCM 内容
      ⇒ ⇒ 期望值 MUST **手推**（禁抄仿真输出）⇒ ⇒ **相对**（前 == 后）+ **绝对**（手推值）**两条都要**
      ⇒ ⇒ 基线取法 = **只读命令**（`git show <base>:<path>` 重演基线版本）
- [ ] T2.2 **未映射地址判据**：D 侧访问 MMIO 段地址 ⇒ 收到 **DECERR** 且 D-TCM 内容不变
      ⇒ ⇒ 断言「**有响应且是 DECERR**」（不是「没有响应」）
- [ ] T2.3 **变异自证 ≥ 2 条**（各自必红）：如「把 D-TCM 的窗口 base 改错一位」/「去掉 m0 的
      `bready` tie 1」⇒ ⇒ 记录实测（无效变异 MUST 如实登记）

## 3. a3 —— 产物面（扁平 / 层次化 + 独立 TB + 期望源）

### 3.1 a3 的子项

- [ ] T3.1 层次化产物：module 集变化（14 → ?）· 根端口面 **9 不变** ⇒ ⇒
      `.rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-soc` 的期望源同批更新
- [ ] T3.2 `scripts/verify_examples_rtl_sim.sh` 的 ⑧（四件套：manifest 端口表 == 产物端口表）·
      ⑧'（层次化形态：module 数 + 根 = `top`）⇒ ⇒ 全绿
- [ ] T3.3 独立 Verilog TB（`tb_riscv_full_soc.sv`）**两种形态共用** ⇒ ⇒ 逐字仍绿
- [ ] T3.4 `rv32i_rtl_sim_env.sh` + `verify_rv32i_official_rtl.sh` + `verify_flat_rtl_emit.sh`
      ⇒ ⇒ 全绿（mini 线零回归面）

## 4. a4 —— 收口

- [ ] T3.1 全量 `cmake --build`（0 error）+ 全量 `ctest -LE perf`（全绿）+
      `verify_examples_rtl_sim.sh` + `verify_guard_reachability.sh` + 全部受影响护栏
- [ ] T3.2 mini 零回归四条（AC6）：`tb_rv32i_soc` 24/0 · `tb_riscv_soc` 16/0 ·
      `verify_riscv_soc_core_ports.sh --line riscv-mini` PASS · `verify_full_fetch_isolation.sh` PASS
      （R1/R2/R3 · 共享件零 diff）
- [ ] T3.3 登记面：5 个全局锚点 + `product-lines.md`（重生成）+ `public-api-surface.md` +
      `input-port-required-registry.md` + 两线 `AGENTS.md` + `docs/CHANGELOG.md`
- [ ] T3.4 验收报告 `.rddf/reviews/rv32i-full-interconnect-2026-12-verify.md`（逐条 AC + 工具证据 +
      遗留清扫 + 已用轮次）
- [ ] T4.5 归档（`openspec archive` + `rddf archive-sync`）+ 回填母 improvement（S4c-3a 已闭 ·
      残余 = b 批）+ roadmap C-B5 行

## 5. 待 architect 的 addendum（**builder 不单方面改 ADR**）

| # | 待补 | 归属 |
|---|---|---|
| A1 | ADR-078 **D11** 的 dated addendum（「不经 full 互连」限定为 S4c-2 批内 · 目标仍是 I-TCM） | `docs/adr/ADR-078-...md` §2.11 |
| A2 | ADR-077 **D1** 的 dated addendum（full 线的核复合体**不再含 TCM** · 两线形态分叉的理由） | `docs/adr/ADR-077-...md` §2.1 |
| A3 | capability `axi-dma-boot` 的「DMA 数据面直连 I-TCM 从口（**不经 full 互连**）」⇒ 改写为「**目标** MUST 是 I-TCM」 | 本 change 的 spec delta（MODIFIED）⇒ **a5 前 MUST 合并** |

⚠️ **A1 / A2 是 ADR 面** ⇒ ⇒ 本 change **不**改这两个 ADR ⇒ ⇒ 登记为 residual + 交 architect
（先例 = C-B3 的「口径偏差如实登记」）。

## 6. 预存红（**非本批引入 · 如实登记**）

| # | 护栏 | 现象 |
|---|---|---|
| ① | `verify_port_naming.sh` | 5 条未登记的非合规端口（`tcm_axi_slave.h` 的 `rst_n` · `rv32i_full_pipeline.h` 的 4 根）—— **本批的新端口 MUST 全部具名** ⇒ **零新增债** |
| ② | `verify_example_assertion_quality.sh` | `test_rv32i_soc_dual_parity` 逐用例计数 14 ≠ 分析器 15（raw string 破坏 brace-matching） |
| ③ | `verify_example_test_wiring.sh` | `test_rv32i_soc_dual_parity` 退出码 **124**（护栏内 300 s 预算 · 机器慢） |
