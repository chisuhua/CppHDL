# ch-riscv-soc-product-shape-2026-12 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use skill_use("execute") to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.
>
> 权威引用：行为权威 = `docs/adr/ADR-099-ch-riscv-soc-product-shape-and-onchip-devices.md`（D4 · D7 ③⑥⑨⑩⑪⑰ · Amends ①⑦）；
> 范围 / AC = `.rddf/improvements/ch-riscv-soc-product-shape-2026-12.md`（A1–A8）与
> `openspec/changes/ch-riscv-soc-product-shape-2026-12/{proposal.md,design.md}`。
> **不改保护面**（`include/{cpu,axi4,interconnect,ch-cpu,ch-cache,chlib,core,bundle,utils}/**` + `src/**` + ADR-092..097 正文）。

**Goal:** 新建 `include/ch-dev/` 片上从端设备库（`ChMemMappedRamSlave` + `ChMemMappedRegBlock`）并完成
其判据 / 护栏 / 登记 / 文档 / ADR-098 Amends ①⑦ 收口（A1–A8）。

**Architecture:** 4 字节银行无 RMW 的 canonical MemMapped 从端；`RegSpec` 策略驱动的寄存器块；
合计单 outstanding + 显式 SlaveErr 分层；direct 写口 + `wr_obs` 写观测口；协议无关 / SoC 无关。

**Tech Stack:** C++23, CMake, Catch2 v3.7.0, 双后端（interpreter + verilator）, bash 护栏。

---

### Task 1 (A1/A2): `ch_dev_common.h` + `ChMemMappedRamSlave`

**Files:** `include/ch-dev/ch_dev_common.h` · `include/ch-dev/ch_mem_mapped_ram_slave.h`

- [ ] Step 1：`ch_dev_common.h`（`ilog2` / 窗口助手 / `RegAccess` / `RegEntry` / `ChRegSpec` / `ChDevBasicRegSpec` / 守卫助手）
- [ ] Step 2：`ChMemMappedRamSlave`（4 字节银行 `ch_mem<ch_uint<8>, Words>` ×4 · `sread` 读 / `wstrb` 选银行写 · direct 写口 · `wr_obs_*` · FSM + 单 outstanding + 显式 SlaveErr + 复位边界）
- [ ] Step 3：4 类编译期守卫 token（`ch_dev_width_violation` / `ch_dev_capacity_violation` / `ch_dev_window_violation` / `ch_dev_regspec_violation`）
- [ ] Step 4：头文件自包含编译通过（`ch_dev_common.h` 与两个组件头各自单独 include）

### Task 2 (A3): `ChMemMappedRegBlock`

**Files:** `include/ch-dev/ch_mem_mapped_reg_block.h`

- [ ] Step 1：`ChMemMappedRegBlock<AW,IDW,DW,SW,RegSpec>` 端口面（canonical 从端 + `rst_n` + 副作用观测口）
- [ ] Step 2：偏移译码 / 复位值 / RO·RW·W1C / 保留位 / 非法偏移 SlaveErr
- [ ] Step 3：读副作用（握手拍 / 重复读 / 复位期间不触发）与写副作用（提交拍 / `wstrb==0` 不触发）脉冲 + 累计计数
- [ ] Step 4：FSM（同 RAM slave 形态 · 单 outstanding · 显式 SlaveErr · 复位清状态与寄存器）

### Task 3 (A2/A3/A7): `tests/test_ch_dev.cpp` 双后端判据

**Files:** `tests/test_ch_dev.cpp` · `tests/CMakeLists.txt`

- [ ] Step 1 (Red)：写 RAM slave 判据（读 1 拍 / 写沿上提交 / wstrb 邻字节保持 / wstrb==0 / direct 写 / wr_obs / 反压保持 / 单 outstanding 三向 / 非法请求 SlaveErr / 窗口外别名反例 / 复位边界）→ 红
- [ ] Step 2 (Red)：写 RegBlock 判据（偏移 / 复位值 / RO·RW·W1C / 保留位 / 非法偏移 / 读副作用 / 写副作用）
- [ ] Step 3 (Red)：Core+设备 harness 判据（不支持 opcode ⇒ Core DecErr 且设备侧请求计数不变）
- [ ] Step 4：`tests/CMakeLists.txt` 注册 `add_dual_backend_test(test_ch_dev … TIMEOUT 600)`
- [ ] Step 5 (Green)：构建 + `test_ch_dev` 双后端全绿；核心判据使用 `DUAL_BACKEND_TEST_PAIR`

### Task 4 (A4): 编译负例 TU + 正例对照

**Files:** `tests/compile_fail/ch_dev_*.cpp` · `tests/CMakeLists.txt`

- [ ] Step 1：4 个负例 TU（width / capacity / window / regspec）+ 正例对照 `ch_dev_positive_control.cpp`
- [ ] Step 2：`tests/CMakeLists.txt` 注册 4 负例 + 1 正例 ctest 目标（`base` 标签）
- [ ] Step 3：`ctest -R ch_dev` 全绿

### Task 5 (A1): 零依赖护栏 + 登记

**Files:** `scripts/verify_ch_dev_no_forbidden_dep.sh` · `.github/workflows/ci.yml` · `.rddf/checks/guard-reachability.md` · 根 `AGENTS.md`

- [ ] Step 1：新建 `scripts/verify_ch_dev_no_forbidden_dep.sh`（C1 正向 / C2 反向 / C3 `.d` 闭包 / `--self-test` 正反例投毒；可执行位）
- [ ] Step 2：登记 `ci.yml`（主 + `--self-test` 两步）· `guard-reachability.md` 重新渲染 · 根 `AGENTS.md §护栏索引`
- [ ] Step 3：主 + `--self-test` 绿；`verify_guard_reachability.sh` 绿

### Task 6 (A5/A7): 登记面与计数锚点

**Files:** `.rddf/checks/example-only-headers.tsv` · `scripts/verify_example_only_headers.sh` · `.rddf/checks/interconnect-adapter-field-contracts.md` · `scripts/lib/interconnect_field_contracts.py` · `.rddf/checks/input-port-required-registry.md` · 根 `AGENTS.md`

- [ ] Step 1：`example-only-headers.tsv` 增两行 + `EXPECTED` 44→46；主 + self-test 绿
- [ ] Step 2：`interconnect-adapter-field-contracts.md` 增 `core:ch_dev` 行（10 列 + 捕获测试名）；`interconnect_field_contracts.py` 扫描面扩 `tests/test_ch_dev*.cpp` + self-test 绿
- [ ] Step 3：`input-port-required-registry.md` 增两设备行；`verify_rst_n_wiring.sh` 绿
- [ ] Step 4：根 `AGENTS.md` 计数锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS`）同步；`verify_test_counts.sh` 绿

### Task 7 (A6): 文档 + ADR-098 Amends ①⑦

**Files:** `include/ch-dev/AGENTS.md` · `include/AGENTS.md` · `docs/architecture/generic-interconnect-architecture.md` · `docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md`

- [ ] Step 1：`include/ch-dev/AGENTS.md`（边界 / 端口方向表 / 支持集 / 复位边界 / `wr_obs` 语义 / direct 写并发禁止 / 4 字节银行 / 字节序 / 字段契约表指针）
- [ ] Step 2：`include/AGENTS.md` 目录说明 + `generic-interconnect-architecture.md` §2 分层图 + Primary ADRs 加 ADR-099
- [ ] Step 3：ADR-098 D3 落点半句 + D6「允许」清单 dated 修订（Amends ①⑦）
- [ ] Step 4：`verify_docs_links.sh` 绿 + ADR-092..097 正文零 diff

### Task 8 (A8): 全量验证 + 验收

**Files:** `openspec/changes/ch-riscv-soc-product-shape-2026-12/tasks.md`

- [ ] Step 1：全量构建（预算 token + `nice -n 10`）0 error / 0 warning
- [ ] Step 2：`ctest --output-on-failure` 全绿（含既有 `test_ch_cache` / `test_ch_cpu_mem_bridge` 零回归）
- [ ] Step 3：改动护栏全部主 + `--self-test` 绿（ch_dev / example_only / field_contracts / rst_n / test_counts / guard_reachability / openspec_delta / docs_links）
- [ ] Step 4：保护面零 diff 核对 + 提交前 commit-gate 验证
