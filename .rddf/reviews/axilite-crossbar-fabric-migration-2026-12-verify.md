# axilite-crossbar-fabric-migration-2026-12 —— 验收报告

> 判据来源 = `openspec/changes/axilite-crossbar-fabric-migration-2026-12/proposal.md` 的 **A1–A7**
> （= `.rddf/improvements/axilite-crossbar-fabric-migration-2026-12.md` 的 `## Acceptance` · **逐字节同源**）。
> 实现设计 = 同 change 的 `design.md`（含 §7 未覆盖项与 §8 实施期发现）。
> 架构依据 = ADR-101 §2.4.1/§2.4.2/§7（Accepted 2026-12-29）· ADR-103（Accepted · `RoutedWindowDesc`/`kErr`/N≠S）。
> 审查 = critic 第 1 轮 **APPROVE_WITH_CONDITIONS**（0 BLOCKER · `mergeable: yes` · `scope_exceeded: false`）。

| 项 | 值 |
|---|---|
| 基线 SHA | `5bfdee68`（P0/P1 产物提交） |
| 实现提交 | `1edfd565`（迁移）· `548f9c59`（critic 处置） |
| 分支 | `openspec/axilite-crossbar-fabric-migration-2026-12` |
| 执行模式 | **lightweight**（同一分支 · 主仓工作区）—— 原因：worktree 冷构建在并发预算 `-j1` 下不可行（237 个 ctest target 各编一次 `catch_amalgamated.cpp`）⇒ 记于 `.rddf/state/builder/<change>.json::execution_mode_decision.reason` |
| 已用轮次 | critic 1 轮（预算 2 轮）· verifier 0 轮（归档门在 P3） |

---

## 1. 逐条判定

### A1（硬前置 · 机判）—— **PASS**

| 判据 | 证据 |
|---|---|
| `openspec/changes/archive/*fabric-window-target-2026-12/` 存在 | `ls openspec/changes/archive/2026-12-29-fabric-window-target-2026-12/` ⇒ `proposal.md` · `design.md` · `tasks.md` · `specs/generic-interconnect-contract/spec.md` |
| `include/interconnect/window_desc.h` 含 `RoutedWindowDesc` / `kErr` | `include/interconnect/window_desc.h:34-40`（非聚合三参 `constexpr` ctor）· `:43`（`inline constexpr uint32_t kErr = 0xFFFF'FFFFu`） |
| 本 change 引用 ADR-103 与 ADR-101 §2.4.1/§2.4.2 | `proposal.md` 的 `## Why` + `design.md` 头部 + `improvement` 的 `## 架构依据` ⇒ 三处逐字引用 |

### A2（窗口语义）—— **PASS**

| 判据 | 证据 |
|---|---|
| `riscv-soc` 8 窗口（2 `kErr` + 6 段）逐段 `static_assert` | `examples/riscv-soc/src/rv32i_soc_top.h`：**8 条 base/size 断言 + 7 条 target 断言**全部保留（`kClint`/`kDma` → `ch::interconnect::kErr`；`kGpio`→0 · `kUart`→1 · `kTimer`→2 · `kSpi`→3 · `kI2c`→4 · `kPwm`→5）⇒ **编译期**钉死 |
| `riscv-full-soc` 8 窗口（1 `kDma`→s6 + 7 `kErr`） | `examples/riscv-full-soc/src/rv32i_full_soc_top.h`：窗 6 → `6u`，其余 7 窗 → `ch::interconnect::kErr`；既有 2 条 `static_assert`（窗口 6 的 base/size + target=6）保留 |
| `kErr` 段 `DecErr` 且无死从口 | 差分判据的序列 ③/④（`kErr` 段读 + 写）：**主设备 `rresp`/`bresp` == `0b11`（DECERR）** · 读回 `rdata == 0` · **7 个从口的 `awvalid`/`wvalid`/`arvalid` 逐拍恒 0** ⇒ `test_rv32i_full_soc` 断言全绿（694 断言） |
| N≠S 合法（N=8 vs S=6/7） | `WindowTable` 的 `interconnect-window-target-invalid` 守卫（`include/interconnect/window_desc.h:109-110`）在**编译期**生效 ⇒ 两处 SoC 全量编译通过即证 |

### A3（端口/几何按侧 + tie-off 位宽）—— **PASS**

| 判据 | 证据 |
|---|---|
| master 侧 `awsize/arsize` = `ch_uint<3>(2_d)` | mini：`rv32i_soc_top.h` m0 面 2 处 · full：`rv32i_full_soc_top.h:238,247`（`2` = `log2(DW/8)` = `log2(32/8)`） |
| master 侧 `awprot/arprot` = `ch_uint<3>(0_d)`（常量 tie 0，**非** slice） | mini m0 面 2 处 · full m0 面 2 处；**值保真依据** = 核侧 `axil_awprot/arprot` **恒 0**（`include/axi4/axil_mmio_master.h:163,173` 的 `= ch_uint<2>(0_d)`）⇒ 0→0 |
| slave 侧 `awprot/arprot` 经 `ch::core::bits<1,0>` 显式 slice | mini 6 个从口各 2 处（12 处）· full s6 2 处 ⇒ 共 14 处显式 slice（**禁隐式截断**） |
| slave 侧 `awsize/arsize`（fabric 输出）**不接** | mini s0..s5 · full s6 ⇒ 均无 `<<=`（legacy 2-bit 外设无此口 ⇒ 接了会 `WIDTHEXPAND`） |
| `m1` 全输入按**真实位宽** tie-off（13 根） | mini 13 根 · full 13 根（`awsize`/`arsize` = 3 bit ⇒ **不是** `ch_uint<2>`）⇒ **行为必需**：fabric 的 L2 拦截门（`include/interconnect/l2_err_gate.h:139-140`）的 `rd_bad_`/`wr_bad_` 是**电平** ⇒ 未 tie ⇒ `m1` 的 `awready/arready` 恒 1（假 ready）⇒ 已记入 `design.md` §8 F2 |
| 几何钉死 S=6 / S=7 | mini `MemMappedFabric<2,6,...>` · full `MemMappedFabric<2,7,...>`（`kDma` target=6 ⇒ **不可缩为 S=1**） |
| **仅两处 SoC 顶层** `AxiLiteCrossbar` 实例零残留 | `grep -n "AxiLiteCrossbar" examples/riscv-soc/src/rv32i_soc_top.h examples/riscv-full-soc/src/rv32i_full_soc_top.h` ⇒ **0 命中**（仅注释里的继任关系说明）⇒ 仓内 `AxiLiteCrossbar` 仍被 `tests/test_axi_lite_crossbar.cpp` / 本 change 的 legacy DUT 引用 ⇒ **未退役**（不授权） |
| 层次化发射 fail-closed（无未驱动后代 `ch_in`） | `tb_riscv_soc --check-products` 的 CHECK 2 ⇒ **PASS（端口 10/10 · 后代未驱动 0）** |
| Verilator lint 无 `WIDTHEXPAND` | mini 层次化产物：`verilator --lint-only --top-module top` ⇒ **rc=0**；full 层次化产物（`/tmp/opencode/hier-full/top.v`）⇒ **rc=0** |

### A4（等价判据 · 最小判别集）—— **PASS**

落点 = `examples/riscv-full-soc/tests/test_rv32i_full_soc.cpp` **新增 1 个 TEST_CASE**（`[full-soc][fabric]`）⇒ **不新增 ctest target / 测试源** ⇒ `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` / `EXAMPLES_TEST_SOURCES` **Δ=0**（`scripts/verify_test_counts.sh` ⇒ PASS）。

| 判据 | 证据 |
|---|---|
| legacy-DUT vs fabric-DUT 逐拍 + 载荷精确 | legacy DUT = `axi4::AxiLiteCrossbar<FullSocCrossbarMapLegacy>`（2×7）· fabric DUT = **产品类型别名** `riscv_full_soc::FullSocFabric`（**类型漂移 ⇒ 编译红**）⇒ 每拍比 **16 项**（主设备侧 7 + 映射从口 s6 的 7 + 其余 6 从口「活动恒 0」逐拍断言）⇒ 覆盖序列：映射写 · **映射写（从口反压，awready/wready 延迟 2 拍）** · 映射读 · `kErr` 读 · `kErr` 写 ⇒ **694 断言全绿** |
| 手推期望（禁抄仿真） | 写：`s6_awaddr == kMappedAddr` · `s6_wdata == 0xDEADBEEF` · `s6_wstrb == 0x5`（**在响应有效拍捕获**）；读：`rdata == 0x0BADF00D` · `rresp == 0b00`；`kErr` 段：`rresp == 0b11` · `rdata == 0` · 写侧 `bresp == 0b11` ⇒ 全部**字面量**（`kMappedAddr = riscv::kDma.base` 派生，非抄输出） |
| legacy `AxiLiteMapWindow` 镜像 + 逐窗 `static_assert` 绑定 | `FullSocCrossbarMapLegacy`（8 窗 · base/size 派生自 `riscv::k*`）· **8 窗 × 3 项**（base/size/target）逐窗 `static_assert` 与产品 map 相等 ⇒ 两张表不可能漂移 |
| 多 master 只做契约判据 | **同从口串行**：两个 master 同时打 s6 ⇒ 逐拍断言「该从口在途事务数（AW 握手数 − B 响应数）MUST ≤ 1」⇒ 绿；**不逐拍、不比 grant 序列** |
| `prot` 0→0 保值 scoreboard（**带判别力构造**） | **驱动两侧 master 的 prot = 1** 并发起一笔指向映射从口 s6 的 AW ⇒ ⇒ 在 AW 在途拍观察从口侧 prot：**legacy 转发 ⇒ `s6_awprot == 1`**（差异表第 1 行）· **fabric 丢弃 ⇒ `s6_awprot == 0`** ⇒ ⇒ 「fabric 丢弃 master prot」得证 ⇒ ⇒ 产品的 tie 0 ⇒ 从口侧恒 0 ⇒ **与 legacy 的转发值（核侧恒 0 ⇒ 转发 0）同值** ⇒ 「0→0 保值」成立 |
| 判别变异清单齐 | `design.md` §4 的 M1–M7（**实测见 §3**） |

### A5（期望同步与 RTL 判据）—— **PASS**

| 判据 | 证据 |
|---|---|
| `soc_product_face.h` | `"AxiLiteCrossbar"` → **`"MemMappedFabric_2_6_32_1_32_4_"`**（1 换 1 ⇒ 仍 **17**）· 推导注释改「2×6」 |
| `soc-rtl-expectations.md:279` | module 集合同步为 `MemMappedFabric_2_6_32_1_32_4_`（仍 **17**） |
| `examples-rtl-expectations.md:1922` | `AxiLiteCrossbar` → **`MemMappedFabric_2_7_32_1_32_4_`**（仍 **18**） |
| `examples-rtl-sim-targets.tsv` | `tb_riscv_soc` 行（2×7 ⇒ **2×6**）· `riscv-full-rv32i-soc-hier` 行（module 名单同步 + **旧漂移 17 ⇒ 18**（补 `FullSocL2`）—— 与实测发射一致） |
| 两份 README + `docs/CHANGELOG.md` | 同批同步（mini 2×6 / full 2×7 · 变更流水含「不授权 `AxiLiteCrossbar` 退役」声明） |
| `tb_riscv_soc --check-products` 绿 | **PRODUCTS-CHECK: PASS**（CHECK 1 module 集 17/17 · CHECK 2 顶层端口 10/10 + 后代未驱动 0 · CHECK 3 lint PASS · CHECK 4 双形态等价 PASS） |
| 两份期望 module 名集 == 实际发射 module 集 | mini：CHECK 1 ⇒ **17/17**（`--check-products` 自动判）；full：`grep '^module ' /tmp/opencode/hier-full/*.v` ⇒ **18 个**，名单 = `top` · `Rv32iFullCoreTop` · `SocTraceCounter` · **`MemMappedFabric_2_7_32_1_32_4_`** · `AxiDmaLiteRegs` · `AxiDma` · `AxiInterconnect4x4` · `TcmAxiSlave`(`_1`/`_2`) · `FullSocL2` · 5 stage + `HazardUnit` · `ForwardingMux_32_` ⇒ 与 `examples-rtl-expectations.md:1922` **逐项相等** |
| `verify_docs_links.sh` 绿 | **PASS** |

### A6（未越界）—— **PASS**

| 判据 | 证据 |
|---|---|
| `include/axi4/**` 零改动 | `git diff 5bfdee68..HEAD -- include/axi4` ⇒ **空** |
| `include/interconnect/fabric/**` 零改动 | `git diff 5bfdee68..HEAD -- include/interconnect` ⇒ **空** |
| 不做物理移除 / 弃用 | `AxiLiteCrossbar` 头与测试**仍在**（legacy DUT 仍引用它）⇒ 仓内 `grep -rn "AxiLiteCrossbar" include/` 命中数不变 |
| 其它 crossbar 实例保留 | `tests/test_axi_lite_crossbar.cpp` 未改 |
| `ctest -LE perf` 零回归 | **396/396 Passed**（0 failed） |

### A7（回填 ADR-101 §7 `AC 映射`）—— **PASS**

`docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md`：§7.4 的 **V13**（片 2 前置）由本 change 承接 ⇒ 已回填 `AC 映射`（V13 → A1–A6）+ `关联 change` 指针（归档路径 `openspec/changes/archive/2026-12-30-axilite-crossbar-fabric-migration-2026-12/`）⇒ **「§7 的 AC 编号待立项后回填」占位已消除**（回填提交 `ecc6a456`（指针）+ 归档后提交（改指归档路径））。

---

## 2. 验证命令与结果

| # | 命令 | 结果 |
|---|---|---|
| 1 | `nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"`（全量） | **0 error** · 本次改动文件 **0 warning** |
| 2 | `ctest -LE perf --output-on-failure` | **100% tests passed, 0 tests failed out of 396**（`base` 371 + `chlib` 1 + `spinalhdl-ported` 24；含 `verilator_e2e` 标签 100 个 ⇒ wall 7142 s · 预算 `-j1`）⇒ ⇒ **零回归** |
| 3 | `./build/examples/riscv-full-soc/test_rv32i_full_soc` | **All tests passed (694 assertions in 5 test cases)** |
| 4 | `./build/examples/riscv-soc/tb_riscv_soc` | `RESULT: checks=16 fails=0` |
| 5 | `./build/examples/riscv-full-soc/tb_riscv_full_soc` | `RESULT: checks=8 fails=0` + `SOC-FIRMWARE-TRACE: store_count=2 writeback_count=9`（**手推值未变** ⇒ 路由仍对） |
| 6 | `VERILATOR=… ./build/examples/riscv-soc/tb_riscv_soc --check-products --out /tmp/opencode/chk-mini` | **PRODUCTS-CHECK: PASS**（4/4） |
| 7 | `verilator --lint-only --top-module top /tmp/opencode/hier-full/top.v` | **rc=0** |
| 8 | 护栏清单（见 §2.1） | 全绿 |

### 2.1 护栏清单

| 护栏 | 结果 |
|---|---|
| `verify_docs_links.sh` | PASS |
| `verify_test_counts.sh` | PASS |
| `verify_public_api_visibility.sh` | PASS |
| `verify_rst_n_wiring.sh` | PASS（修正后：rst_n **直连**驱动 ⇒ 护栏按文本可判） |
| `verify_example_test_wiring.sh` | PASS |
| `verify_example_assertion_quality.sh` | PASS |
| `verify_input_port_required_registry.sh` | PASS |
| `verify_interconnect_fabric_boundary.sh` | PASS |
| `verify_interconnect_protocol_isolation.sh` | PASS |
| `verify_interconnect_window_guard.sh`（含 `--self-test`） | PASS |
| `verify_dual_backend_parity.sh` | PASS |
| `verify_header_self_contained.sh` | 未跑（本次**零 `include/**` 变更** ⇒ 头面未变 ⇒ 头面判据的输入未变） |
| `verify_examples_rtl_sim.sh` | **PASS**（30 项 · 登记数守恒 · status 合规 · 四件套（manifest 端口表 == 产物端口表）· 编译通过 · 跑通 · 断言 == 登记（等式）· 生成覆盖度三方一致 · 生成物形态/新鲜度/双向键集合/无残留）⇒ 含 `tb_riscv_soc`(`kind=soc`) · `tb_riscv_full_soc`(`kind=target`) · `riscv-full-rv32i-soc-hier`(`kind=hier`) 三行 |
| `verify_openspec_delta.sh` | PASS（本 change **无 spec delta** ⇒ 无 delta 待合并） |
| `verify_product_lines.sh` / `verify_roadmap_fragments.sh` / `verify_arch_ledger_residuals.sh` / `verify_guard_reachability.sh` / `verify_openspec_purpose.sh` / `verify_improvement_index.sh` / `verify_improvement_status_truth.sh` | PASS |

---

## 3. 判别变异自证（M1–M7 · design.md §4 · **实测**）

> ⚠️ **诚实登记**：恒绿 = **无效变异**（不改变可观测行为 ⇒ **不是**判别力缺口）⇒ ⇒ 按仓内纪律**如实登记**，不得当作「已验证」。
> 纪律：每条变异 MUST **先确认仍能编译**（编译失败 ⇒ 跑的是旧二进制 ⇒ 假绿）⇒ ⇒ 还原源码后 MUST **重建**再复绿（全部 7 条均记录「还原后复绿」✓）。

| # | 变异 | 实测 | 结论 |
|---|---|---|---|
| M1 | full 线窗 6 target `6` → `5` | **编译红**：`rv32i_full_soc_top.h:90`（「DMA 段 MUST 指向 s6」）+ 判据 `:197`（逐窗绑定） | ✅ 有判别力 |
| M2 | 产品 master `awprot` tie `0` → `1` | **恒绿** | ❌ **无效变异**：fabric 的 L2 适配器**丢弃** master 侧 prot ⇒ ⇒ 该 tie **运行期不可观测** ⇒ ⇒ 「0→0 保值」是**源码级**结论（可判部分由 A4 的专项判据承担） |
| M3 | 产品 master `awsize` tie `2` → `1` | full 线**恒绿**（`tb_riscv_full_soc` 8 条判据不观测 MMIO 写成败 ⇒ **既存覆盖缺口**，非本 change 引入）· **mini 线红**（`tb_riscv_soc` ⇒ A9–A15 **8 条**失败） | ✅ 有判别力（**mini 线**产品判据） |
| M4 | slave 侧 `awprot` 由 `bits<1,0>` 改成直连 | **lint 仍绿** | ❌ **无效变异**：框架的隐式截断在产物面 lint 也干净 ⇒ ⇒ 显式 slice 是**源码级纪律**（禁隐式截断），**非** lint 强制 |
| M5 | `kErr` 段（窗 0）target `kErr` → `0` | **编译红**：判据 `:197`（逐窗绑定） | ✅ 有判别力 |
| M6 | fabric 的 `S` 由 `7` 改 `6` | **编译红**：`mem_mapped_ports.h:67`（`std::get<6>` 越界 ⇒ tuple index 断言） | ✅ 有判别力 |
| M7 | 产品 `s0_awready` tie `0` → `1` | **恒绿** | ❌ **无效变异**：该从口在产品里本就无事务 ⇒ ⇒ 「`kErr` 段不落任何从口」由 DUT 差分测试的**全从口活动恒 0**逐拍断言覆盖（判别力由 M5 间接证明） |

## 4. 未覆盖项（如实登记 · 不假装覆盖）

1. **mini SoC（2×6）的 legacy-vs-fabric 逐拍差分**：mini 的 map 住在 `examples/riscv-soc/src/rv32i_soc_top.h`，该头拉 `rv32i_core_top.h`（`examples/riscv-mini/src`）⇒ **不在 full-soc 测试 target 的 include 面** ⇒ ⇒ 差分判据落在**几何相同**的 full-soc（2×7）上。
   mini 侧的实际覆盖 = ① 逐窗 `static_assert`（编译期）② mini SoC **产品级端到端判据**（`soc-rtl-expectations.md` 的 A10–A14 **逐从口「写特征值 → 读回」**（s1..s5 互不相同的数据 0x53/0x6A/0x17/0x2C/0xE1）+ A15 PWM 地址特征（专治「窗口错位到同偏移可写外设」的结构性失明）+ A8 未映射 DECERR）⇒ ⇒ **每个映射从口的「窗口 → 从口」路由都有带特征值的实跑证据** ③ 几何迁移论证（S=6 vs S=7 只改错误档下标与从口数，二者在比较集内不可观测）。
2. **异从口并发**：full 线只有 1 个映射从口（s6）⇒ 第二 master 无异从口可打 ⇒ **结构性不可达** ⇒ 只做「同从口串行」一条契约判据（已在 A4 的 AC 文本里明写「未覆盖」）。
3. **非等价行族**（ADR-101 §2.4.2）：主设备侧 `wready`（fabric 的 W skid 早一拍）· 主设备侧 `awready/arready` 的**空闲电平**（legacy 热 / fabric 冷）· `W-before-AW` 相位 · 窄传 / 非法 size · 多 master grant 序列 · prot 载荷（走**专项 scoreboard**）⇒ 不做逐拍对比，**逐条登记**在 `design.md` §3.3。

---

## 4.1 归档后复核（2026-12-30）

| 项 | 结果 |
|---|---|
| 归档目录 | `openspec/changes/archive/2026-12-30-axilite-crossbar-fabric-migration-2026-12/`（`proposal.md` · `design.md` · `tasks.md` 8/8 勾选） |
| 归档提交 | `a924e768`（`archive(axilite-crossbar-fabric-migration-2026-12): archive completed`）· 实现分支 `openspec/axilite-crossbar-fabric-migration-2026-12` 已合入 `main` 并删除 |
| `iteration.json` | 该 change 已标记 `archived`（`tasks_done` 7→8） |
| improvement 终态 | `.rddf/improvements/axilite-crossbar-fabric-migration-2026-12.md` 状态已写回终态（2026-12-30 归档） |
| ADR-101 §7 | `关联 change` 指针已改指归档路径 · `AC 映射`（V13 → A1–A6）已回填 |
| plan 文件 | `.rddf/plans/axilite-crossbar-fabric-migration-2026-12.md` 已按归档流程移除 |
| spec delta | 本 change **无 spec delta**（`Capabilities: delta=none`）⇒ 主 spec 零改动 |

## 5. 遗留清扫

本 change 范围内的清点结果：

| 项 | 结果 |
|---|---|
| TODO / FIXME / XXX | **0**（`grep -rn "TODO\|FIXME\|XXX" ` 于本次改动的 11 个文件 ⇒ 0 命中） |
| 半截实现 / 注释掉的代码 | **0** |
| 临时调试日志 | **0**（无 `printf`/`std::cout` 残留于产品代码；测试里只有 Catch2 的 `INFO`） |
| 被 skip 的测试 | **0**（新 TEST_CASE 无 `SKIP()`） |
| 未替换的 mock / 临时代码 | **0**（无 mock；判据用真实组件） |
| 范围外的历史遗留 | **只记录不动**：`examples/riscv-soc/AGENTS.md:60`（S4b 历史叙事 · 按 improvement 明文保留不改）· `.rddf/checks/examples-rtl-sim-targets.tsv` 的 `tb_riscv_soc` 行数字列（`16/12/11` vs note 里的 `checks=10`）= **既存漂移**，本 change 只修 note 的 module 名与几何（**不顺手改无关列**） |

---

## 6. 审查记录

| 轮次 | 审查者 | 结论 | 处置 |
|---|---|---|---|
| 第 1 轮 | `critic`（review_profile = `build, plan`） | **APPROVE_WITH_CONDITIONS**（0 BLOCKER · `mergeable: yes` · `scope_exceeded: false`） | 2 个 SHOULD_FIX（① A4 的「异从口并发」口径 ⇒ proposal/improvement **逐字节同步**补「未覆盖」；② 差分补「从口反压」序列 ⇒ 断言 548 → **694**）+ 2 个 NIT（design.md §3.3 比较集措辞 · `soc_product_face.h` 的 markdown 破损）⇒ **全部已处置**（提交 `548f9c59`） |

⚠️ critic 提出的**验证建议**中，`verify_examples_rtl_sim.sh` 全表 / `verify_docs_links.sh` / `ctest -LE perf` 已在本报告 §2 实跑（PASS）；变异 M1–M7 见 §3。

---

## 7. 环境注记（如实登记 · 非本次改动引入）

- 本仓 `build/verilator-install/bin/verilator` **不存在**（verilator 子模块未在本 checkout 构建）⇒ `tb_riscv_soc --check-products` 的 lint 检查在**默认 PATH** 下会 FAIL（`find_verilator()` 找不到 linter ⇒ fail-closed）⇒ 需 `VERILATOR=$VERILATOR`（仓外已装的 verilator 5.052）⇒ **CHECK 3 lint 本身 PASS**（rc=0）。
- 仓内 CI 用自建 verilator ⇒ **CI 证据仅 Ubuntu**（ADR-035 的既存边界）。
- 本次执行的并发预算 token 为 **1**（本机 load ≈ 13）⇒ 全量构建与 ctest 均在 `-j1` 下跑（耗时较长但结果有效）。
