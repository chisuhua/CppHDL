# interconnect-real-protocol-adapters-and-examples Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use skill_use("execute") to implement this plan task-by-task.
> 决策权威 = ADR-094（Accepted · 含 §6 G1–G4 dated addenda）+ ADR-095（Accepted）；主题文档
> `docs/architecture/generic-interconnect-architecture.md`；基线 = `68de7fe82ece4733d639c22ea0ca4d4d10385196`。
> 保护路径零 diff：`include/chlib include/core include/bundle include/axi4 src include/interconnect/core include/interconnect/canonical examples/stream-*`。

**Goal:** 交付 11 个真实协议 MemMapped/PacketChannel L2 适配器（AXI4 Full / AXI4-Lite / APB /
Wishbone classic / Wishbone pipelined / AHB-Lite / Avalon-MM / TL-UL / TL-UH / TL-C / CHI）+ 12 协议
`examples/interconnect` 示例集 + 字段契约表/捕获测试/编译负例/双后端 parity/护栏/簿记，满足 AC-1..AC-11。

**Architecture:** L2 适配器一律 `XxxPorts`（宿主 `__io`，叶子全 `ch_in/ch_out`，`rst_n` 留 wrapper 根级）+
`XxxAdapter`（四象限 `master_in/master_out/slave_in/slave_out` + 显式通道模型）；含状态 L2 以实参接收
`rst_n`；运行期 `SlaveErr` 由 L2 承担（master 侧拦非法 burst/size、slave 侧拦单拍 `len!=0`/size），
三条防死锁不变量；不改 `core/**` 与 `canonical/**`。

**Tech Stack:** C++23, CMake, Catch2 v3.7.0, Verilator（双后端），bash/python 护栏。

---

### Task 1 (批 1): AXI4 Full + AXI4-Lite + APB 适配器 + 护栏派生/收紧 + WSkid 必填 rst_n

**Files:** `include/interconnect/l2_err_gate.h` · `include/interconnect/proto/axi4_full/axi4_full_ports.h` · `include/interconnect/proto/axi4_full/axi4_full_adapter.h` · `include/interconnect/proto/axi4_lite/axi4_lite_ports.h` · `include/interconnect/proto/axi4_lite/axi4_lite_adapter.h` · `include/interconnect/proto/apb/apb_ports.h` · `include/interconnect/proto/apb/apb_adapter.h` · `include/interconnect/proto/pilot_mem/pilot_mem_adapter.h` · `tests/test_interconnect_mem_mapped.cpp` · `tests/test_interconnect_dual.cpp` · `tests/test_interconnect_axi4_full.cpp` · `tests/test_interconnect_axi4_lite.cpp` · `tests/test_interconnect_apb.cpp` · `tests/compile_fail/interconnect_axi4_full_no_wid.cpp` · `tests/compile_fail/interconnect_apb_single_beat.cpp` · `tests/compile_fail/interconnect_axi4_lite_single_beat.cpp` · `tests/compile_fail/interconnect_single_beat_positive_control.cpp` · `tests/CMakeLists.txt` · `scripts/lib/interconnect_protocol_isolation.py` · `scripts/lib/interconnect_field_contracts.py` · `.rddf/checks/interconnect-adapter-field-contracts.md` · `examples/interconnect/axi4_full/axi4_full_example_top.h` · `examples/interconnect/axi4_full/tb_axi4_full_example.cpp` · `examples/interconnect/axi4_lite/axi4_lite_example_top.h` · `examples/interconnect/axi4_lite/tb_axi4_lite_example.cpp` · `examples/interconnect/apb/apb_example_top.h` · `examples/interconnect/apb/tb_apb_example.cpp`

- [ ] Step 1 (Red)：写失败测试/targets——AXI4 Full 多拍读/写、W-before-AW skid、ID 回显、WRAP 运行期
      `SlaveErr`（读 `len+1` 拍末拍 last、写收完 W 末拍后保持型）、窄传 `SlaveErr`；AXI4-Lite tie/窄传/
      `awprot/arprot` 丢弃；APB 两相 FSM/串行化/响应保持/`PSLVERR→SlaveErr`；WSkid 复位 flush 用例；
      Ports 结构断言（无 `wid`、`awlen/arlen=8`、`awprot/arprot=3`）→ 缺实现 ⇒ 红
- [ ] Step 2：先做护栏派生/收紧（`PROTO_ALLOWED` 派生 + 空占位投毒；`interconnect_field_contracts.py`
      R3 限 `tests/test_interconnect_*.cpp` 真实 `TEST_CASE` 名 + R4 旧 AXI4 引擎/方言禁令扫描 + R5）；
      `WSkid(MP &p, ch_bool rst_n)` 必填签名 + 既有 call sites 更新；新增 `l2_err_gate.h` 与三协议
      Ports/Adapter；字段表逐字段行（含捕获测试名）
- [ ] Step 3 (Green)：`test_interconnect_axi4_full/lite/apb` 独立 target + `test_interconnect_dual.cpp`
      追加 3 个 dual pair → 全量重建 + ctest 绿 + 两护栏（含 `--self-test`）绿
- [ ] Step 4：编译负例 TU ×3（固定 `static_assert` 子串）+ 正例对照；错 tie/去 flush/错映射变异
      逐条投毒 → 红 → 还原 → 重建 → 复绿；登记 `.rddf/checks/interconnect-mutation-evidence.md`
- [ ] Step 5：3 个示例（`examples/interconnect/{axi4_full,axi4_lite,apb}/`）手推期望 + `RESULT: checks=N fails=0`；
      按路径 commit

### Task 2 (批 2): Wishbone classic/pipelined + AHB-Lite + Avalon-MM + TL-UL + TL-UH + 示例

**Files:** `include/interconnect/proto/wishbone_classic/wishbone_classic_ports.h` · `include/interconnect/proto/wishbone_classic/wishbone_classic_adapter.h` · `include/interconnect/proto/wishbone_pipelined/wishbone_pipelined_ports.h` · `include/interconnect/proto/wishbone_pipelined/wishbone_pipelined_adapter.h` · `include/interconnect/proto/ahb_lite/ahb_lite_ports.h` · `include/interconnect/proto/ahb_lite/ahb_lite_adapter.h` · `include/interconnect/proto/avalon_mm/avalon_mm_ports.h` · `include/interconnect/proto/avalon_mm/avalon_mm_adapter.h` · `include/interconnect/proto/tilelink_ul/tilelink_ul_ports.h` · `include/interconnect/proto/tilelink_ul/tilelink_ul_adapter.h` · `include/interconnect/proto/tilelink_uh/tilelink_uh_ports.h` · `include/interconnect/proto/tilelink_uh/tilelink_uh_adapter.h` · `tests/test_interconnect_wishbone_classic.cpp` · `tests/test_interconnect_wishbone_pipelined.cpp` · `tests/test_interconnect_ahb_lite.cpp` · `tests/test_interconnect_avalon_mm.cpp` · `tests/test_interconnect_tilelink_ul.cpp` · `tests/test_interconnect_tilelink_uh.cpp` · `.rddf/checks/interconnect-adapter-field-contracts.md` · `.rddf/checks/interconnect-canonical-fields.md` · `tests/compile_fail/interconnect_*.cpp` · `examples/interconnect/wishbone_classic/` · `examples/interconnect/wishbone_pipelined/` · `examples/interconnect/ahb_lite/` · `examples/interconnect/avalon_mm/` · `examples/interconnect/tilelink_ul/` · `examples/interconnect/tilelink_uh/`

- [ ] Step 1 (Red)：6 协议行为判据（协议独有断言：WB ack/err/rty、WB pipelined stall、AHB 两相、
      Avalon waitrequest、TL opcode 映射/`a_mask`/`a_size` 换算、TL-UL 多拍 Denied）+ 编译负例 → 红
- [ ] Step 2：6 适配器（Ports+Adapter；AHB 共享总线串行化 + 两相 FSM；Avalon 读/写通道；TL 映射与
      `d_denied`/`d_corrupt`）+ 字段表行 + `.rddf/checks/interconnect-canonical-fields.md` 追加
      PacketChannel opcode 命名空间小节（G1）
- [ ] Step 3 (Green)：6 个 `test_interconnect_<proto>` target + 6 个 dual pair → 重建 + ctest 绿 +
      护栏绿（含 R3/R5）
- [ ] Step 4：变异（错 tie/错映射/去 flush）转红 → 还原 → 复绿；mutations 登记
- [ ] Step 5：6 个示例 + 登记；commit

### Task 3 (批 3): AXI4-Stream 示例 + 全示例登记收口 + emit-only smoke + CI/护栏登记

**Files:** `examples/interconnect/axi4_stream/axi4_stream_example_top.h` · `examples/interconnect/axi4_stream/tb_axi4_stream_example.cpp` · `examples/interconnect/AGENTS.md` · `examples/interconnect/CMakeLists.txt` · `examples/CMakeLists.txt` · `examples/.non-product-lines` · `.rddf/checks/examples-rtl-sim-exclusions.tsv` · `scripts/verify_examples_interconnect_emit.sh` · `.github/workflows/ci.yml` · `.rddf/checks/guard-reachability.md` · `AGENTS.md` · `.rddf/checks/runtime-budget-registry.tsv`

- [ ] Step 1 (Red)：`verify_examples_interconnect_emit.sh` 首跑缺脚本/缺示例 → 红；示例登记守恒先写
- [ ] Step 2：`examples/interconnect` 聚合 CMake（`CH_TRACKED_EXAMPLE_TARGETS` +12）+ 落选表 12 行 +
      `examples/.non-product-lines` 行 + `AGENTS.md` 锚点/计数（CTEST 316→327 等）+ emit 脚本
- [ ] Step 3 (Green)：`verify_examples_interconnect_emit.sh`（含 `--self-test` 投毒）+ `verify_examples_rtl_sim_coverage.sh`
      + `verify_example_test_wiring.sh` + `verify_example_assertion_quality.sh` + `verify_test_counts.sh`
      + `verify_dual_backend_parity.sh` + `verify_agents_size.sh` + `verify_guard_reachability.sh` 绿
- [ ] Step 4：`all-examples` 构建 + `run_all_ported_tests.sh` 绿；变异（删登记行等）复检
- [ ] Step 5：commit

### Task 4 (批 4a): TileLink TL-C 适配器（A–E 通道视图 + 点对点链路）+ 测试 + 示例

**Files:** `include/interconnect/proto/tilelink_c/tilelink_c_ports.h` · `include/interconnect/proto/tilelink_c/tilelink_c_adapter.h` · `tests/test_interconnect_tilelink_c.cpp` · `tests/test_interconnect_dual.cpp` · `examples/interconnect/tilelink_c/tilelink_c_example_top.h` · `examples/interconnect/tilelink_c/tb_tilelink_c_example.cpp` · `.rddf/checks/interconnect-adapter-field-contracts.md`

- [ ] Step 1 (Red)：TL-C 通道视图（opcode 命名空间「表外闭集拒收」· E 通道 opcode tie 0 ·
      `dst` 常量生成 · ExtraHeader 透传 · 点对点链路「正向阻塞时反向通道独立推进」）→ 红
- [ ] Step 2：Ports/Adapter（`DST_W=4`；PacketChannel payload；不引 `core/**` 改动）
- [ ] Step 3 (Green)：`test_interconnect_tilelink_c` + dual pair 绿；字段表行
- [ ] Step 4：变异（错映射/表外码别名）转红 → 还原复绿
- [ ] Step 5：示例 + 登记 + commit

### Task 5 (批 4b): CHI 适配器（REQ/RSP/SNP/DAT 通道视图 + `last` 生成/剥离）

**Files:** `include/interconnect/proto/chi/chi_ports.h` · `include/interconnect/proto/chi/chi_adapter.h` · `tests/test_interconnect_chi.cpp` · `tests/test_interconnect_dual.cpp` · `examples/interconnect/chi/chi_example_top.h` · `examples/interconnect/chi/tb_chi_example.cpp` · `.rddf/checks/interconnect-adapter-field-contracts.md`

- [ ] Step 1 (Red)：CHI 四通道 opcode 命名空间（§6.1 数值表）· `dst=TgtID`（`DST_W=7`）· `last`
      生成/剥离 · flit 顶层 ≤64 位 · 点对点独立通道推进断言 → 红
- [ ] Step 2：Ports/Adapter
- [ ] Step 3 (Green)：`test_interconnect_chi` + dual pair 绿；字段表行 + R5 校验绿
- [ ] Step 4：变异转红 → 还原复绿
- [ ] Step 5：示例 + 登记 + commit

### Task 6 (批 4c): 文档/状态回填 + spec delta + ADR 映射 + 最终锚点扫尾

**Files:** `docs/architecture/generic-interconnect-architecture.md` · `openspec/changes/interconnect-real-protocol-adapters-and-examples/specs/generic-interconnect-contract/spec.md` · `docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md` · `docs/adr/ADR-095-examples-interconnect-protocol-demos.md` · `docs/CHANGELOG.md` · `include/interconnect/AGENTS.md` · `AGENTS.md`

- [ ] Step 1：主题文档 §4 矩阵状态（未实施→已实施）+ §9/§12 交付说明；ADR-094/095 关联 change/AC 映射回填
- [ ] Step 2：`generic-interconnect-contract` MODIFIED delta（APB 行 / 状态 / 示例义务 / TL-CHI 映射契约）
- [ ] Step 3：`verify_openspec_delta.sh` + `verify_docs_links.sh` + `verify_arch_ledger_residuals.sh` 绿
- [ ] Step 4：`docs/CHANGELOG.md`、`include/interconnect/AGENTS.md` 术语（四象限/显式通道模型）、根 `AGENTS.md` 索引
- [ ] Step 5：全量回归（`ctest -L base`、`run_all_ported_tests.sh`、保护路径零 diff 复算）→ commit
