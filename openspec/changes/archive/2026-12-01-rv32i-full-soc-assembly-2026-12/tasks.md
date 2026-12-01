# Tasks: RV32I full 线 SoC 装配（b2 · C-B3）

> **BASELINE** = `866aac7`（change 创建时的真实父提交：C-B2 归档 + 回填）
> **禁令（越界即返工）**：不做 DMA 真实接入（C-B4）/ 不做 full 互连（C-B5）/ 不改 `include/cpu/**` 共享件 /
> 不改 mini 的核与 SoC 顶层 / 不加 watchdog（ADR-084 §7 的已登记边界）。
> **顺序**（`design.md` §8）：C1 mux → C2 核装配 → C3 SoC + 构建 → C4 per-line 护栏 → C5 产物面 → C6 收口。

## 0. 基线

```
BASELINE = 866aac7e  # C-B2 归档提交（父）
```

- AC1（mini 零回归）/ AC5（per-line）的 `git diff` 一律以本 `BASELINE` 为参照，**不随 HEAD 漂移**。

## 1. C1 —— `TcmAxiPortMux`（AC1 / AC7）

- [x] T1.1 `include/axi4/tcm_axi_port_mux.h`（类 `TcmAxiPortMux` · 两主一从 · m0 只读 / m1 五通道）
      · 状态寄存器 4 个（`busy` / `holder` / `wr_mode` / `last_m1`）· 全部带 `rst_n` 复位 pattern
      · `last_m1` 复位初值 = **true**（= 「上次是 m1」）⇒ **首笔优先 fetch**（取指延迟敏感）
- [x] T1.2 grant 五条约束（`design.md` §2.2）全部落地：
      ① 持到完成握手（读 = `r_valid & r_ready & r_last`；写 = `bvalid & bready`）·
      ② 未授予侧**双向** mask（`valid` 不外泄 + `ready` 不回送）·
      ③ `rst_n` 低有效 · 时钟沿生效 · 复位最外层（不被 start/done 压过）·
      ④ 每 burst 轮转（`last_m1` 指针在完成拍更新 ⇒ 下一笔给另一侧）·
      ⑤ 停摆上界 = 1 burst（推导见 `design.md` §2.4）
      ⚠️ 另加**两条实现侧收敛**（地址通道仅空闲时接 / 同拍 AW+AR 写优先）⇒ 登记在 `design.md` §2.5
- [x] T1.3 `tests/test_tcm_axi_port_mux.cpp`（**4 个 dual pair / 8 用例 / 88 断言** · P1–P4 · 期望值全手推）
      · P1 两侧同请求只放一个 + 完成后轮转 · P2 未授予侧 valid/ready 双向 mask
      · P3 写 grant 持到 B 握手 · P4 在途复位清零 grant/写模式
      ⚠️ 读端口 MUST 用 `sim.eval_combinational()`（**禁** `sim.eval()`：后者会翻转时钟
      ⇒ 时钟为 0 时翻到 1 ⇒ 走 `eval_sequential()` ⇒ 组合转发不求值 ⇒ 读到全 0）
- [x] T1.4 两条变异均有判别力（先确认编译 0 error → 跑判据 → 还原 → **重建** → 复绿）：
      · **M1**（`wr_done` 从 `s_b_valid & s_b_ready` 改成 `s_w_valid & s_w_last`）⇒ **2 用例红**
        （P3 的 `m1_b_valid == 1` 断言：grant 在 W 末拍就被释放 ⇒ B 通道不再被授予）
      · **M2**（去掉 `m0_ar_ready` / `m1_ar_ready` 上的 `g0` / `g1` 反向 mask）⇒ **4 用例红**
        （P1/P2 各两后端：`m1_ar_ready == 0` 实得 1 ⇒ 幻影握手）
      ⇒ ⇒ **无无效变异**
- [x] T1.5 登记两处：`input-port-required-registry.md`（`TcmAxiPortMux` / `rst_n` / 判别性用例
      = `tests/test_tcm_axi_port_mux.cpp`）· `public-api-surface.md`（`axi4::TcmAxiPortMux`）
      ⚠️ 顺带修**存量红**：`AxiLiteCrossbar`（`include/axi4/axi_lite_crossbar.h:84` 声明了 `rst_n`
      却**未登记** ⇒ `verify_input_port_required_registry` 的 R2 在 **HEAD 上就是红的** ⇒
      本批补一行登记（判别性用例 = `tests/test_axi_lite_crossbar.cpp`，实测该文件**实例化**该组件
      且**驱动** `rst_n` ⇒ 非编造指针）⇒ 登记面恢复全绿

## 2. C2 —— 核装配（AC2）

- [x] T2.1 `examples/riscv-full/src/rv32i_full_core_top.h`（`riscv_full::Rv32iFullCoreTop`）
      · I 侧 = `ICacheSync` → `TcmAxiPortMux`(m0) → `TcmAxiSlave`(I) → **`DataTCM`**
        ⚠️ I-TCM 用 `DataTCM`（**不是** `InstrTCM`）：后者无 AXI 写口 ⇒ ADR-084 Q0 无落点
      · D 侧 = `DCacheSync` → `TcmAxiSlave`(D) → `DataTCM`（与 mini 同型 · **本批无 MMIO 旁路**）
      · 观测/诊断面与 mini 线**同名同义**（28 根输出）⇒ 两条线可直接对比
- [x] T2.2 取指 11 根读通道 → mux m0 ✓（`ar_id` tie 0 · I-L1 无 ID）
      ⚠️ **`icache.req` = `!ext_rst`**（**订正立项稿**「按本拍有取指请求驱动」）⇒ 三条论证（`design.md` §3）：
      ① 复位期 MUST 为 0（否则装载期就把陈旧 line 缓存下来 ⇒ 固件永远看不见）·
      ② **MUST NOT** 按「流水线停顿」门控（停顿期当前 line 仍可能 miss ⇒ `req=0` ⇒ **死锁**）·
      ③ 停顿时 `instr_addr` 冻结 ⇒ 同一 line ⇒ `fill_active` 期间不重复发 AR ⇒ 无 AR 风暴
- [x] T2.3 mux 共享侧（AR/R/AW/W/B 五通道）→ `TcmAxiSlave`(I) → I-TCM ✓
      · `rst_n` 同源：mux 与从口都用 `!ext_rst`（**同一表达式** ⇒ 不可能错位 · ADR-084 §2.2）
      · 固件装载优先：`prog_*` 复用到 I-TCM 写口（`strbe = 0xF`）· 装载期从口被背压（`tcm_ready = 0`）
- [x] T2.4 D 侧与 mini **逐字同型**（D-L1 + 从口 + `DataTCM`）· `data_ready` = `!data_req | dcache.ready`
      ⚠️ 本批**无 MMIO 旁路**（full 线尚无外设 ⇒ 无 MMIO 窗口 · `design.md` §3b ③）
- [x] T2.5 DMA 侧 5 通道 = **核内 tie-off**（恒无请求）⇒ ⇒ **不引成核端口**（`design.md` §3b ②）
      ⚠️ 订正立项稿：引成端口就得由 SoC 级驱动，而 SoC 级本批无 DMA ⇒ 未驱动输入读到未定义值
      ⇒ ⇒ **零死端口**（ZERO-DEBT）优先；C-B4 接入时改本文件
- [x] T2.6 `examples/riscv-full/tests/test_rv32i_full_core.cpp`（端到端取指 · 1 用例 / 7 断言）
      · 装载 64 个 NOP ⇒ 释放复位 ⇒ 40 拍：**每个 `dbg_id_valid=1` 的拍 `dbg_id_instr` MUST == NOP**（承重）
        · ID 级有效 ≥ 8 拍 · 退休 ≥ 8 条 · 取指地址与 ID 级 PC 落在装载区 · `dbg_illegal_reason == 0`
      · 装载期：性能计数器 MUST 仍为 0（核在复位）
      ⚠️ **该 smoke 查出一条 b1 缺陷**（`FullIfStage` 的 IF/ID 流上装载漏 `!ready_d1`）
      ⇒ 已修（`design.md` §3c）· 变异（去掉 `!ready_d1`）⇒ 本 smoke **红** · b1 的三个测试文件零改动全绿

## 3. C3 —— SoC 顶层 + 构建面（AC3 / AC4）

- [x] T3.1 `examples/riscv-full-soc/src/rv32i_full_soc_top.h` 接核（`ch_layer<Rv32iFullCoreTop>`）
      · 根端口面 = 框架 2 + 根自有 **7** = **9**：`ext_rst` · `prog_we/addr/data` ·
        `store_count` / `writeback_count`（`SocTraceCounter` 的**根自有语义**）· `line_id`
      · ⚠️ 空壳期端口 `line_ready` **已删**（接真核后它恒为 1 会是**假话**）
      · ⚠️ 跨线复用 `SocTraceCounter`（住 `examples/riscv-soc/src/`）⇒ 用**相对路径**
        显式复用（不加跨线 `-I`）；第二处复用时上移 `include/chlib/`（本批不做）
- [x] T3.2a `examples/riscv-full/CMakeLists.txt` 已建（**本批**：`test_rv32i_full_core` 进 CTest）
      + `examples/CMakeLists.txt` 已增 `add_subdirectory(riscv-full)` ⇒ 否则 T2.6 的 smoke 无法编译
      ⚠️ 产品级可执行 `tb_rv32i_full` 仍归 T3.2（SoC 级接线那批）
- [x] T3.3 `verify_product_lines` C3 覆盖完备性 PASS（两 target 均归 `riscv-full`）
      · `test_rv32i_full_soc`（CTest · 4 用例 / 10 断言）⇒ 端到端：装载 `addi/sw/jal` + NOP 填充
        ⇒ `store_count == 1` 且 `writeback_count == 1`（**手推**；装载期两者仍为 0）
      · `tb_riscv_full_soc`（产品级可执行）⇒ `RESULT: checks=5 fails=0`
        + `SOC-FIRMWARE-TRACE: store_count=1 writeback_count=1`

## 4. C4 —— per-line 护栏参数化（AC5）

> ⚠️ **口径订正**（ADR-078 D8 / N1 + scope 表）⇒ ⇒ **C1 不按线分组**（ADR-078 AC13：
> full 线 basename 与 mini 全不相同 ⇒ C1 天然绿）⇒ ⇒ 要改的是**扫描面**与**C6 快照**
> ⇒ ⇒ 逐条登记见 `design.md` §5b。

- [x] T4.1 `verify_no_duplicate_rv32i_headers.sh`（**扫描面按 marker** + **C6 逐线快照**）
      · **C1 / C4 的 example 侧扫描面** = marker（`examples/*/.rddf-line.yaml` 的 `members:`）
        派生 **∪** 磁盘实际存在的 `examples/**/src/`（深度 ≤ 3）
        ⇒ ⇒ 实测：example 侧头文件数 3 → **8**（full 线的 5 个头**从「结构性不可见」变为在扫描面内**）
      · **C6 逐线快照**（`CH_PORT_SNAPSHOTS`）：mini 51 / full 32 ⇒ ⇒ 两条**互不串扰**
        （`SOC_TOP_PORTS` 改为**从登记表派生** ⇒ 单一真相 ⇒ 失同步结构性不可能）
- [x] T4.2 `verify_riscv_soc_core_ports.sh --line` + per-line 端口表
      · **逐线参数表**（`AGENTS_MD` / 发射器 / 核 module / 端口数 / 核自有数 / V4 的目录）
      · mini：`examples/riscv-mini/AGENTS.md` · `Rv32iCoreTop` · **53**（核自有 51）
      · full：`examples/riscv-full/AGENTS.md`（**新建** · 34 行表）· `Rv32iFullCoreTop` · **34**（核自有 32）
      · **V3 的 C6 快照取「该线」那一行**（`c6_registry()` 跨行解析 `CH_PORT_SNAPSHOTS`）
      · **未知线 ⇒ exit 2**（fail-closed）· `--line` 缺值 / 未知参数 ⇒ exit 2
      · ⚠️ **契约表归位**（ADR-077 R3e）：full 线的表建在**核的家** `examples/riscv-full/AGENTS.md`
        ⇒ ⇒ SoC 侧只引用 ⇒ ⇒ 不复制第二份
- [x] T4.3 反向判据保留：新线未登记 marker ⇒ C1 仍红
      · **C1b（新增）**：未登记进任何 marker 的 example 侧目录 ⇒ **判红 + 点名**
      · 且该目录**仍在扫描面内** ⇒ ⇒ C1 / C4 **不会**静默漏检它
      · 自检用例 ㉛ 实测：造未登记目录 ⇒ 必红
- [x] T4.4 登记：`guard-reachability.md` + `ci.yml` + `product_line_scope.tsv`
      · `ci.yml`：`pr-verilator-fast` 的两条 step 改为**逐线**（`--line riscv-mini` +
        `--line riscv-full`）· step 名同步（登记面随之更新）
      · `guard-reachability.md`：引用列同步新 step 名（`verify_guard_reachability` PASS）
      · `product_line_scope.tsv`：两行 class-B 的 `action` / `grouped_when` 改为「**已落实**」
        ⇒ ⇒ 派生登记面 `.rddf/checks/product-lines.md` 已重生成（`--check` PASS）
- [x] T4.6 顺带收口 `verify_example_only_headers.sh` 的**存量红**（§5b ⑤）
      · **基线取证**：在 `866aac7`（C-B2 归档基线）的临时 worktree 上跑同一脚本
        ⇒ ⇒ **同样 4 处红** ⇒ ⇒ 与本 change 零因果（**如实登记**）
      · 处置：3 处**补登记**（`tcm_axi_port_mux.h` ← 本 change C1 批新增的公开头 ·
        `rv32i_full_pipeline.h` ← C-B2 的 · `axi_lite_crossbar.h` ← SoC 外设批的）
        + 2 处**移除 stale 登记**（`rv32i_csr.h` / `rv32i_exception.h` ⇒ 已被
        `include/cpu/pipeline/rv32i_pipeline.h` 消费 ⇒ ⇒ 不再是 example-only）
      · ⇒ `EXPECTED_EXEMPT_HEADERS` **39 → 40** ⇒ ⇒ 护栏**全绿**（含 6 条投毒自检全绿）
      ⚠️ **为什么这不算「趁机清理范围外历史遗留」**：登记表是**当前状态的声明**
        ⇒ ⇒ stale 条目是**错误数据**（不是「可选项」）⇒ ⇒ 移除它 = **纠正**；
        ⇒ ⇒ 而 3 处未登记的头**只有登记这一条合法出路**（护栏的既定豁免通道）
- [x] T4.5 判别力自证（护栏自带 `--self-test` ⇒ **无无效变异**）
      · `verify_no_duplicate_rv32i_headers.sh`：㉚（full 线端口方向翻转 ⇒ **只**红 full 线）
        · ㉛（未登记进 marker 的目录 ⇒ C1b 红）
      · `verify_riscv_soc_core_ports.sh`：P8（full 线基线独立通过 ⇒ `--line` 真切了参数）
        · P9（两线的核 module 互不串扰）· P10（未知线 ⇒ exit 2）
      ⇒ ⇒ 两个 `--self-test` 全绿（前者 全部用例 · 后者 **10 条**投毒各自必红）

## 5. C5 —— 产物面（AC6）

- [x] T5.1 full 线 `--emit-rtl`（扁平 + 层次化）+ 独立 Verilog TB
      · `examples/riscv-full-soc/tb_riscv_full_soc.cpp` = **发射入口 = TB 自身**（自发行）
        （默认 = 验证模式 · `--emit-rtl` = 扁平 · `--emit-rtl --hierarchical` = 层次化）
        ⚠️ fail-closed：默认模式收到任何未知参数 ⇒ exit 2；发射模式缺 `--out` ⇒ exit 2
      · `examples/riscv-full-soc/tb_riscv_full_soc.sv` = **独立 Verilog TB**（手写 · `generated=no`）
        · 顶层端口 **9**（框架 2 + 根自有 7）⇒ ⇒ 与 manifest `port_table[]` **逐字逐序**一致
        · **8 条手推判据**（C1/C2 复位后两计数 == 0 · C3 装载全程 clean ·
          C4 `store_count == 1` · C5 `writeback_count == 1` · C6 单调不减 ·
          C7 尾段不再增长 · C8 `line_id == 2`）⇒ ⇒ 与 C++ 侧**同 8 条**（`interp_checks == min_checks == 8`）
        · ⚠️ **fail-closed**：有断言失败 ⇒ `$fatal(1)` ⇒ 退出码非零
      · **变异自证**（打在**发射产物**上 ⇒ 仓内产物零改动）：M1（`retire_event` ← `1'b1`）
        ⇒ 3 条红 · M2（`line_id` ← `32'd3`）⇒ 1 条红 · M3（`store_event` ← `1'b0`）⇒ 1 条红
        ⇒ ⇒ **无无效变异**
      · 两种形态的 lint 均**零告警零错误**（`verilator --lint-only`）
- [x] T5.2 `examples-rtl-sim-targets.tsv` / `exclusions.tsv` 登记
      · 覆盖表 **+2 行**：`tb_riscv_full_soc`（`kind=target`）+ `riscv-full-rv32i-soc-hier`（`kind=hier`）
        ⇒ ⇒ 锚点 `REGISTERED_TARGETS` 15 → **16** · `REGISTERED_HIER` 1 → **2**
      · 落选表 **−1 行**：`tb_riscv_full_soc` 移出 ⇒ ⇒ 落选 13 → **12**
      · ⇒ ⇒ 守恒等式更新为 **`30 == 18 ∪ 12`**（`verify_examples_rtl_sim_coverage` ① PASS）
      · ⇒ ⇒ `verify_examples_rtl_sim.sh` **20 项全绿**（含 ⑧ 端口表逐字逐序 + ⑧' 层次化 ≥ 2 module
        + ⑧⁗ 顶层端口身份 1:1 + ⑥ 断言等式 + ⑨ 解释器条数等式）
- [x] T5.3 锚点重算（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES`）
      ⇒ ⇒ **四个锚点均无变化**（本批**未新增** CTest 条目 / `verilator_e2e` 标签 /
      dual pair / 测试源文件 ⇒ ⇒ RTL 产物面**不进 CTest**，与 mini 线同型）
      ⇒ ⇒ `verify_test_counts.sh` PASS（实测复核，非推定）
      ⚠️ 覆盖表的两个桶锚点（`REGISTERED_TARGETS` / `REGISTERED_HIER`）**已按 T5.2 更新**
- [x] T5.4 `examples-rtl-expectations.md` 的 full 线小节
      · `## riscv-full-rv32i-soc {#riscv-full-rv32i-soc}`（产品形态 / 小程序编码推导 /
        8 条判据 + 级别 / C++ 侧 vs `.sv` 侧对照 / 产物形态 / 变异自证 / 诚实边界）
      · ⚠️ **spec_checks = 2**（只有 C4 / C5 是 ISA 语义可推）⇒ ⇒ 护栏 ②'' 的「< 3」
        软告警属**如实登记**（SoC 根只有两个计数可观测量 ⇒ 第三个 ISA 派生判据**无处安放**）
      · ⚠️ **如实登记盲区**：本程序下 store 事件与写回事件**次数恰好相等**（都 = 1）
        ⇒ ⇒ 「事件源接反」在本 TB 上**结构性失明** ⇒ ⇒ 由核级判据承担

## 5b. **预存红（非本批引入 · 如实登记）**

各批跑护栏时命中 **6 处与本批无关**的红 —— 取证结论（①–④ 命中于 C2 批 · ⑤ 命中于 C4 批 · ⑥ 命中于 C6 批）：

| # | 护栏 / 条目 | 现象 | 判定 |
|---|---|---|---|
| ① | `verify_example_test_wiring` C3 · `test_rv32i_official_suite_g3` | 退出码 **124**（护栏内置 `timeout 300` 到点被杀）· 日志末尾 `9 \| 8 passed \| 1 failed` | **机器速度 / 超时**，非判据失败：该条目在 `ctest` 下的 TIMEOUT 已是 **600**（commit `f5e7723`），直跑二进制可过 |
| ② | `verify_example_test_wiring` C3 · `test_rv32i_soc_dual_parity` | 同上（124）· 日志末尾 `13 \| 12 passed \| 1 failed` | 同上：**直跑该二进制 = `All tests passed (60311 assertions in 18 test cases)`**（实测） |
| ③ | `verify_example_assertion_quality` · `examples/riscv-mini/tests/test_rv32i_soc_dual_parity.cpp` | 「逐用例计数（14）≠ 字面用例数（15）」 | **pre-existing**：该文件最后改动 = `1190a6f`（**93 个提交之前**），而本批未触碰它；分析器/脚本自那以来也未改 ⇒ 与本批无因果 |
| ④ | `run_all_ported_tests.sh` · `tb_riscv_soc`（**mini 线的 SoC 级产品单元**） | `TIMEOUT (>30s)`（护栏的 `EXAMPLE_TIMEOUT_SECONDS` 默认 30）⇒ 退出码 **124** | **环境（机器慢）+ pre-existing**：实测本机 `tb_riscv_soc` 耗时 **94.6 s**（`time` 实测）⇒ ⇒ 超时；该文件最后改动 = `7617081c`（**2026-11-27** · checks 10 → 16）⇒ ⇒ 与本 change **零因果**（见下方「mini 零回归的源码级取证」）。⚠️ **本批的 `tb_riscv_full_soc` 实测 15.5 s** ⇒ ⇒ 30 s 门限内有余量 |
| ⑤ | `verify_example_only_headers.sh`（C4 批跑护栏时命中） | **4 处红**：R4 ×2（`include/axi4/axi_lite_crossbar.h` · `include/cpu/pipeline/rv32i_full_pipeline.h` 未登记）+ R5 ×2（`include/cpu/riscv/rv32i_csr.h` · `rv32i_exception.h` 已出现库侧消费者 ⇒ 可移出登记表） | **pre-existing（基线取证）**：在 `git worktree add --detach /tmp/opencode/base 866aac7`（C-B2 归档基线）上跑同一脚本 ⇒ ⇒ **同样 4 处红** ⇒ ⇒ 与本 change 零因果。⚠️ **本批已收口**（见 C4 批 T4.6）：3 处补登记 + 2 处 stale 移除 ⇒ ⇒ `EXPECTED_EXEMPT_HEADERS` 39 → **40** ⇒ ⇒ 该护栏**恢复全绿**（并顺带修掉一条 **CI 既存红**）|
| ⑥ | `verify_openspec_purpose.sh`（C6 批跑护栏时命中） | `openspec/specs/rv32i-full-fetch-timing/spec.md` 的 **Purpose 仍是占位符**，但登记表无 `kind=placeholder` 行 ⇒ ⇒ 漏登记 ⇒ ⇒ 红 | **pre-existing**：该 spec 由 **C-B2 的归档**（`866aac7`）创建 ⇒ ⇒ `git show 866aac7:…` 实测其 Purpose 已是 `TBD - created by archiving change …` ⇒ ⇒ 与本 change 零因果。⚠️ **本批已收口**：补写该 capability 的 **Purpose**（只描述其**已有**的 5 条 Requirement + 两线取指时序不等价（ADR-078 R3）⇒ ⇒ **不新增任何断言** ⇒ ⇒ 不构成「改已签批 capability」）⇒ ⇒ 护栏恢复「占位符 **0** 个 ⟷ 登记表一致 · 登记债 27 条完整性全绿」|

⇒ ⇒ ①②④ = **环境（机器慢）**，③ = **pre-existing 分析器限制**，⑤⑥ = **pre-existing**
（**均已由本 change 收口** ⇒ ⇒ 相应护栏恢复全绿）；六者都**不掩盖**：本批自己的判据
（`test_rv32i_full_core` + `test_riscv_full_soc` + `tb_riscv_full_soc` + `test_tcm_axi_port_mux` +
b1 三个测试文件）在本机全绿。

### mini 零回归的**源码级取证**（AC8 · 相对本 change 的 `BASELINE = 866aac7`）

```bash
git diff --name-only 866aac7 HEAD | grep -E "^include/cpu|^examples/riscv-mini|^examples/riscv-soc|^src/"
```

⇒ ⇒ 实测输出**只有两行**：`include/cpu/AGENTS.md`（文档）与
`include/cpu/pipeline/stages/full_if_stage.h`（**full 线专属**的 IF stage · 与 mini 用的
`stages/if_stage.h` 是**两个文件**）⇒ ⇒ **mini 线的核 / SoC 顶层 / `src/**` / `include/cpu/**`
共享件零改动** ⇒ ⇒ ④ 的超时**不可能**由本 change 引入。

## 6. C6 —— 回归 + 收口（AC8 / AC9）

```bash
cmake --build build -j"$(nproc)"
cd build && ctest -LE perf
```

- [x] T6.1 全量 `ctest -LE perf` 绿 ⇒ **282/282 全绿**（含 **85** 项 `verilator_e2e` · 无 timeout）
      · ⚠️ `ctest -N` 的**总**条数 = **293**（= 非 perf 282 + perf 11）⇒ ⇒ 锚点 `CTEST_TOTAL` 记的是**总**数
      · ⚠️ 锚点同步：`CTEST_TOTAL` `riscv-full=2 → 3`（总 292 → **293**）·
        `EXAMPLES_TEST_SOURCES` `riscv-full=2 → 3` · 派生表 `non-perf` 281 → **282**
        ⇒ ⇒ `verify_test_counts.sh` PASS（实测复核，非推定）
- [x] T6.2 mini 零回归四条 ⇒ **全绿**
      · `tb_rv32i_soc` ⇒ `RESULT: checks=24 fails=0`
      · `rv32i_rtl_sim_env.sh` ⇒ **PASS**（flat + hier 各 24/0）
      · `verify_rv32i_official_rtl.sh` ⇒ **PASS=10 FAIL=0**（flat 8 + hier 2）
      · `verify_full_fetch_isolation.sh` ⇒ **PASS**（R1 portset-eq · R2 白名单 · R3 共享件零 diff）
      · **源码级取证**：`git diff --name-only 866aac7 HEAD` 触及 `include/cpu/**` 的只有
        `AGENTS.md`（文档）与 `stages/full_if_stage.h`（**full 线专属** fork；
        mini 用 `stages/if_stage.h` ⇒ `grep` 确认）⇒ ⇒ mini 零改动
- [x] T6.3 与 mux 串行性相关的探针与变异结论落 `design.md` §6
      · 新增 **§6b**（探针的实测结论 ⇒ 逐条对应 AC7 的三项 + 复位语义）
        ⇒ ⚠️ **第 ③ 项如实登记**：「停摆 ≤ 1 burst」= **语义实测（P3）+ §2.4 推导**
        ⇒ 仓内**无**「停摆拍数 ≤ N」的直接计时判据
      · 新增 **§6c**（变异结论 ⇒ M1 2 用例红 · M2 4 用例红 ⇒ **无无效变异**）
        + C2 批查出的第三处缺陷（组合 grant ⇒ 结构成环 ⇒ 改用寄存态 `holder`）
- [x] T6.4 验收（verifier · **本地验收**）→ 报告落 `.rddf/reviews/rv32i-full-soc-assembly-2026-12-verify.md`
      · **分流依据**：`rddf rdd-verify --dry-run` 实测「no change has all tasks checked
        (1 change(s) incomplete: rv32i-full-soc-assembly-2026-12)」⇒ ⇒ 分流条件 ②
        （P3 archive gate）**未满足** ⇒ ⇒ 走本地验收（与 C-B2 的 T6.5 同一口径）
      · **判据来源**：`proposal.md` 的 AC1–AC9 **+** 母 improvement 的 b2 段
        **AC-S4c1b-6 / 7 / 8 / 9 / 10 / 11 / 13 / 15**（与 C-B2 报告的 b1 段同型）
      · **结论**：**PASS（轮次 1/3）** ⇒ ⇒ 逐条证据见报告 §1–§2
      · ⇒ 报告 §4 登记 **4 条口径偏差**（AC5 分组口径 / AC-6「引出」字面 /
        AC-8 字节级等式豁免 / AC-10 期望值初稿订正）⇒ ⇒ **均未改 ADR / capability**
- [x] T6.5 `openspec archive` + `rddf archive-sync` + 回填（roadmap C-B3 → 已归档 · improvement b2 终态）
      · `openspec archive rv32i-full-soc-assembly-2026-12`（delta 合并：
        `axi-interconnect-routing` **ADDED ×1**（3 个 Scenario））
      · `rddf archive-sync`
      · 回填：improvement `rv32i-full-fetch-bus-2026-11` 的 `状态` / `进度` / `残余`
        + roadmap **C-B3 → ✅ 已归档**
