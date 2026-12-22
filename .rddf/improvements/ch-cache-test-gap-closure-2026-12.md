---
name: ch-cache-test-gap-closure-2026-12
priority: P1
source: 用户 2026-12-22 指示 planner 对 ch-cache 测试完整性审计的 P1/P2 缺口立项（选方案 A：单个 improvement 合并 P1+P2）；依据 = .rddf/reviews/ch-cache-stream-native-2026-12-verify.md + tests/test_ch_cache.cpp 复查
phase: phase-6
category: testing
type: feature
状态: "✅ **已完成并归档**（2026-12-22 归档） · 原记录：approved（planner 2026-12-22 批准 · metis 第 1 轮已处置 · 待 builder P0）"
状态依据: planner 2026-12-22 起草并批准（用户选方案 A：单个 improvement 合并 P1+P2；metis 第 1 轮 gap 分析已逐条处置，见 `## metis 结论`）
created_at: 2026-12-22
evidence: unmeasured
依赖: ADR-098, ADR-092, ADR-096
roadmap_ref:
  project_id: 层次化父侧落点收口 + mem 端口实参跨层支持 + RV32I ISA 缺口 + PortPolicy 三档分化
  phase: phase-6
---

# Improvement: `ch-cache` 测试缺口收口（P1 回归/反压/错误路径 + P2 广度/双后端补测）

**主题**: stream-native cache 与 ch-riscv SoC 组合（ADR-098）

- **关联 ADR**: `docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md`（Accepted · 2026-12-21）D1/D5/V1/V3 ·
  ADR-092 D2a（MemMapped 规范）· ADR-096 D1（零 `include/cpu` 依赖纪律）
- **上游 change（已归档）**: `openspec/changes/archive/2026-12-22-ch-cache-stream-native-2026-12/`
  （实现与首期判据）；验收报告 `.rddf/reviews/ch-cache-stream-native-2026-12-verify.md`（8/8 AC pass）
- **审计来源**: 2026-12-22 对 `tests/test_ch_cache.cpp` 的完整性复查（P1 6 项 + P2 5 项）；本 improvement
  是补测/缺口收口，不新增 cache 功能
- **关联 change**: `openspec/changes/ch-cache-test-gap-closure-2026-12/`（待 builder P0 由本 improvement 生成；
  **无 spec delta ⇒ `.openspec.yaml` 声明 `skip_specs: true`**；若测试暴露契约冲突按 `design_drift` 停下路由
  architect，不得用 `skip_specs` 掩盖）
- **上游依赖**: `ch-cache-stream-native-2026-12`（已完成并归档）；可与 `feat-ch-cache-stream-soc` 下的
  SoC 装配 change 并行（本 change 只动 `tests/` + 必要锚点；生产代码预期零 diff）
- **审稿指针**: `.rddf/reviews/ch-cache-stream-native-2026-12-verify.md`

## metis 结论

- **第 1 轮（2026-12-22 · 单份审查）已逐条处置**：
  1. **精确用例清单与锚点（已并入设计前置 §4–§5 表）**：列出 P1/P2 每一项对应的 TEST_CASE/
     DUAL_BACKEND_TEST_PAIR 名称、新增/扩展、是否 dual；明确 P2-7 的 7 个转换项（含 `write miss`）与
     plain `out-of-window read bypasses...` 保留单后端（与 dual 旁路用例互补，不转换）；固定
     `DUAL_BACKEND_PARITY_PAIRS` **382 → 395（+13：7 转换 + 6 新增 dual pair）**；固定
     `CTEST_TOTAL` lib **368 → 370**（+2 compile-fail target：`test_ch_cache_window_invalid_violation_compile_fail` /
     `test_ch_cache_window_fits_violation_compile_fail`）；`^test_ch_cache` ctest 匹配数 8 → 10；
     `non-perf` 快照 373 → 375；`DUAL_BACKEND_PARITY_TOTAL` / `VERILATOR_E2E_TOTAL` /
     `tests/test_*.cpp` / `EXAMPLES_TEST_SOURCES` 不变。
  2. **低两位语义（已钉死）**：引用 ADR-098「低两位：cache 按 `addr[AW-1:2]` 索引字（忽略 `addr[1:0]`），
     写按 `wstrb` 合并」与 design §3（`word = addr[OFF_BITS-1:2]`）；`addr[1:0]` 只作字节偏移/旁路保留，
     **写合并严格按 `wstrb` 原始位选道、不按 `addr[1:0]` 移位**；给出手推例子（见 A11）。若要求低两位影响
     lane 对齐则先停下路由 architect，不写测试固化未确认行为。
  3. **reset 指针用例（已修正）**：必须使用 `DCacheBig`（4KB `TestWindow` 同 set 只有 2 个可达 tag，无法观测
     第 3 次驱逐）；给出复位前奇数 fill 使 `repl_ptr=1` + 复位后 A/B/C 精确驱逐预期（见 A6）；响应
     `rsp_valid`/`wrsp_valid` 待消费 + `ready=0` 的复位检查分拆；同步复位断言在 `tick()` 后做。
  4. **编译负例判别性（已收紧）**：两个新 TU 各加另外两个谓词为真的 `static_assert` 隔离证明（invalid TU
     断言 `window_fits` 与 `size>=16`；fits TU 断言 `window_is_valid` 与 `size>=16`），既有
     `ch_cache_window_violation.cpp` 同步补隔离断言；每个 TU 失败点唯一且输出必含 `ch_cache_window_violation`。
  5. **无 spec delta 的 OpenSpec 处置与缺陷修复门槛（已明确）**：纯补测 change 走 `.openspec.yaml`
     `skip_specs: true`（不裸用 CLI `--skip-specs`）；若测试暴露缺陷，必须引用具体 spec/design 条文 +
     最小 diff + design 记录 + 独立回归用例；任何需新增/改契约语义的情况停下路由 architect，不借补测扩
     `include/ch-cache/**` 改动。
  6. **范围与验收措辞（已收紧）**：A4/A5 opcode/burst 用具名 canonical 常量（含 `kOpReservedFirst` /
     `kBurstFixed` / `kBurstReserved`）；排空反压拆成「上游延迟 beat」与「响应 ready=0 保持」两个场景；
     fill 错误断言只锁 spec 字段（不新增 `data=0` 的未入 spec 约束）；A12 加入「重新 configure/构建后
     `ctest -N` 核对锚点」、改动文件白名单、保护面/`include/ch-cache` 预期零 diff；
     `verify_*` 护栏（含 `--self-test`）全绿。
  7. **字段契约表（已消除误改）**：转换既有 TEST_CASE 为 DUAL_BACKEND_TEST_PAIR 时保持原描述字符串不变
     （dual 展开追加 ` [interpreter]`/` [verilator]` 仍包含原串）；`interconnect-adapter-field-contracts.md`
     无需改动（R3 只是子串匹配捕获名）；除非改名否则不改表。
  8. **测试实现纪律/边界（已补充）**：dual lambda 内禁止 Catch2 `SECTION`；带逗号聚合初始化数组移到文件
     作用域（DUAL_BACKEND_TEST_PAIR 宏参数限制）；期望值必须显式字面手推，禁止复用实现算法做 oracle；
     循环多场景之间必须 `cache_reset()`/重新 `cache_idle()`；补边界：fill 第 0 拍失败、`corrupt=1 && resp=Okay`、
     非法写上游不发 beat、`wrsp_valid` 待消费、旁路写 `wr_resp` 反压、窗口最后一行低两位、PutFull 部分
     `wstrb`、同拍读因下游反压未成交时写的处理不锁定、`rst_n` 在捕获响应/排空途中。
  9. **运行成本（已约束）**：同类变体合并为少量 dual 用例内循环，避免每变体单独 pair；记录
     `test_ch_cache` 冷/热 Verilator 运行时间并确认 600s 余量；不预先改 CI timeout。
  10. **保持原判**：P1/P2 全纳入单个 improvement（方案 A）；P1 优先但不拆两个 change；生产代码预期零 diff
      （仅暴露缺陷时最小修复）；不新增 guard 脚本/字段行/capability。

## 设计前置（规划期已裁决 · builder 按此实现，不再重开）

1. **交付粒度**：一个 improvement → 一个 openspec change（用户 2026-12-22 选定方案 A：P1+P2 合并）；
   不拆分多个 improvement。P1/P2 条目映射见下方精确用例表与 Acceptance。
2. **用例落点唯一**：修改既有 `tests/test_ch_cache.cpp`（不新建 `tests/test_ch_cache_*.cpp`，避免
   `tests/test_*.cpp` 计数、`interconnect_field_contracts` 扫描面、`interconnect_protocol_isolation`
   黑名单等无谓扩散）；测试命名用既有 `[ch-cache]` Catch2 标签。
3. **双后端策略与精确清单**：
   - 既有 5 个 dual pair **保持原样**（cold miss/warm hit · write-through · write hit merge ·
     write error invalidates · out-of-window request bypasses）；
   - 既有 plain `TEST_CASE` 中下列 **7 个转成 `DUAL_BACKEND_TEST_PAIR`**（描述字符串保持不变；局部带逗号
     聚合初始化数组按需移到文件作用域）：
     1) `ch-cache d-cache: write miss does not allocate`
     2) `ch-cache d-cache: fill commits atomically (partial failure leaves the victim invalid)`
     3) `ch-cache d-cache: replacement prefers an invalid way then rotates`
     4) `ch-cache: illegal in-window request fails explicitly (len!=0 / size mismatch / unsupported opcode)`
     5) `ch-cache i-cache: write request is rejected with SlaveErr and no downstream write`
     6) `ch-cache: rst_n=0 clears valid bits and holds r_valid/wr_resp_valid low`
     7) `ch-cache: stray downstream response is drained and never forwarded`
   - 保留 plain 的 2 个：`ch-cache d-cache: out-of-window read bypasses 1:1 without allocation`（与 dual
     旁路用例互补，不转换）与 `ch-cache: valid does not combinationally depend on ready`（lnode fanin，
     建图期判据，不 dual）；
   - **新增 6 个 `DUAL_BACKEND_TEST_PAIR`**（每组可含循环/多场景，不按变体拆 pair）：
     1) `ch-cache: downstream backpressure holds requests and follows ready`（P1-1）
     2) `ch-cache: single outstanding rejects new requests and read has priority`（P1-2）
     3) `ch-cache d-cache: reset clears replacement pointer`（P1-6 · 用 `DCacheBig`）
     4) `ch-cache: response backpressure holds fill, write-through and bypass payloads`（P2-8）
     5) `ch-cache d-cache: PutFull hit merge and wstrb boundaries`（P2-9）
     6) `ch-cache d-cache: in-window low address bits select word by addr[3:2]`（P2-11）
   - P1-3（读 fill 错误变体）扩展已转换的 fill 原子性 dual 用例；P1-4（非法写字段/非法读 opcode）扩展已转换的
     illegal dual 用例；P1-5（I-cache 多拍/窗口外）扩展已转换的 I-cache write dual 用例；P1-6 的响应寄存器
     复位检查扩展已转换的 reset dual 用例（`DCache`）。
   - **锚点精确值**：`DUAL_BACKEND_PARITY_PAIRS` 382 → **395**（+13 = 7 转换 + 6 新增）；
     `DUAL_BACKEND_PARITY_TOTAL` 80 不变（文件已计数）；`VERILATOR_E2E_TOTAL` 93 不变（同 target 已带
     `verilator_e2e`）；`CTEST_TOTAL` lib 368 → **370**；`non-perf` 快照 373 → **375**；
     `tests/test_*.cpp` 198 不变；`EXAMPLES_TEST_SOURCES` 不变。
4. **窗口编译负例**：新增 2 个独立 TU（各只触发一个子条件，固定 token `ch_cache_window_violation`，
   `LABELS base`，命名 `test_<src>_compile_fail`）：
   - `tests/compile_fail/ch_cache_window_invalid_violation.cpp`：`WindowDesc{0x1001, 0x1000}`
     （base 未对齐 ⇒ `window_is_valid` 失败；隔离断言 `window_fits(...,32)==true` 且 `size>=16`）；
   - `tests/compile_fail/ch_cache_window_fits_violation.cpp`：`WindowDesc{0x1'0000'0000ull, 0x1000}`
     （base 超出 32-bit ⇒ `window_fits(...,32)` 失败；隔离断言 `window_is_valid==true` 且 `size>=16`）；
   - 既有 `ch_cache_window_violation.cpp` 补隔离断言（`window_is_valid==true && window_fits==true`，仅
     `size>=LINE_SIZE` 失败）；
   - ctest target 名：`test_ch_cache_window_invalid_violation_compile_fail` /
     `test_ch_cache_window_fits_violation_compile_fail`；`ctest -R '^test_ch_cache'` 总数 8 → **10**；
     `CTEST_TOTAL` lib 368 → 370（见第 3 条）；注册在 `tests/CMakeLists.txt` 的 ch_cache foreach 列表。
5. **低两位语义（引用 ADR-098 原句，不新增语义）**：ADR-098 D1 口径 =「低两位：cache 按 `addr[AW-1:2]` 索引字
   （忽略 `addr[1:0]`），写按 `wstrb` 合并；旁路保留原始 `addr`（含 `addr[1:0]`）与 `wstrb`/`size`」；
   design §3 = 字选 `addr[OFF_BITS-1:2]`、字节道 `addr[1:0]`。测试口径：字选只由 `addr[3:2]` 决定；
   写合并只看 `wstrb` 原始位（**不按 `addr[1:0]` 移位**）；旁路已有低两位保留断言保持通过。若需让
   `addr[1:0]` 影响 lane 对齐 → 停下路由 architect，不在本 change 写测试固化。
6. **实现缺陷处置**：新增测试若暴露实现缺陷，允许在 `include/ch-cache/**` 内做**使既有 spec/design 条文成立的最小修复**
   （必须引用具体条文 + 最小 diff + design.md 记录手推期望/修复点 + 独立回归用例），预期零改动；
   若发现 spec/ADR 与实现契约冲突，按 `design_drift` 停下路由 architect。非本范围行为变更不得顺手加入；
   行为/字段语义有变化的修复须同步 `include/ch-cache/AGENTS.md` 并走评审；无行为变化的最小修正可不改 AGENTS。
7. **保护面与登记**：保护面零 diff（`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、
   `include/chlib/**`、`include/core/**`、`src/**`、既有 examples、ADR-092..097 正文）；
   字段契约表 `.rddf/checks/interconnect-adapter-field-contracts.md` **预期零改动**（既有捕获名保持子串
   不变；除非改名否则不改表）；不改 `include/ch-cache/AGENTS.md` 既有契约语义；
   每个新增 TEST_CASE 必须驱动 `rst_n`（复用 `cache_idle` + `cache_reset`；`verify_rst_n_wiring` 绿）。
8. **不新增护栏脚本**：本 change 只补测试与既有锚点；不动 `ci.yml` / 不新增 guard job；既有
   `verify_ch_cache_no_cpu_dep.sh` / `verify_interconnect_field_contracts.sh` / `verify_test_counts.sh` /
   `verify_dual_backend_parity.sh` 保持绿。
9. **测试实现纪律**：
   - `DUAL_BACKEND_TEST_PAIR` 的 lambda 内**禁止 Catch2 `SECTION`**；带逗号的聚合初始化数组放文件作用域；
     循环多场景之间调用 `cache_reset()` / `cache_idle()` 重置；
   - 期望值全部显式字面/手推（禁止用实现算法（如 `merge_lanes` / `fill_addr`）生成期望；新增 helper 只做
     协议驱动与断言，不计算 oracle）；
   - 同步复位 `rst_n=0` 断言在 `tick()` 之后（不要断言同拍组合立即变 0）；
   - 每次新增/转换用例不新增 `SKIP` / 空测试 / 注释掉的测试 / 临时调试输出；
   - 冷/热 Verilator 运行时间记录并确认 `test_ch_cache` 600s timeout 余量；若超限停下报告，不预改 CI timeout。

## 架构依据

- **ADR-098 D1/D5/V1/V3**：`include/ch-cache` 是独立 stream-native cache；现有 spec
  `openspec/specs/ch-cache-stream-semantics/spec.md` 已写明：冷 miss/温命中事务计数、fill 整行原子提交
  （任一拍 `resp != Okay || corrupt` 中止且不提交）、write-through 写命中合并/写错误失效命中行、写 miss
  不分配、窗口内非法请求显式失败（读 `len+1` 拍 SlaveErr；写排空 `wr_beat` 后保持型 SlaveErr，零下游事务）、
  I 腿任何写请求同形态拒收、窗口外 1:1 旁路、单窗口合法性与窗口子集 constexpr 助手、根级 `rst_n` 同步清空、
  stray 按 ready 排空、单 outstanding、反压 payload 保持、`valid` 不组合依赖 `ready`。
- **首期验收缺口（2026-12-22 复查）**：`tests/test_ch_cache.cpp` 目前 19 个 TEST_CASE / 1119 断言，覆盖
  AC 主路径，但未覆盖以下可点数缺口：
  - **P1**（6 项）：
    1. **下游反压**：`down.rd_req_ready` / `down.wr_addr_ready` / `down.wr_beat_ready` 在 `cache_idle()`
       恒为 1，全文件无拉低测试；未验证 fill 请求 / 写穿 addr·beat / 旁路请求在反压时 valid 与 payload
       保持、不丢不重。
    2. **单 outstanding**：只测温命中响应 pending 时 `up.rd_req_ready==0` 与复位中途
       `up.wr_beat_ready==0`；未测 fill 在途 / write-through 在途 / `wr_resp` pending / `wrsp_valid` 待消费
       期间拒绝新读写，以及同拍读+写时读优先。
    3. **读 fill 错误变体**：fill 失败仅测 `SlaveErr` 且 `corrupt=0`；未测 fill 任一拍 `corrupt=1` /
       `ExOkay` / `Retry` / `Denied`（含 `corrupt=1 && resp=Okay` 与 `resp!=Okay && corrupt=1`）的中止、
       不提交、错误原样上送与后续重填。
    4. **非法写字段**：只测 `wr_addr_len != 0`；未测窗口内非法写的 `size != 2` / 非 Put* opcode /
       `burst != INCR`（排空至 last、零下游写、SlaveErr、id 回显）；非法读 opcode 只测 `Hint`，未测
       写 opcode 落到读通道与保留码。
    5. **I-cache 写拒收**：只测单拍 `wr_beat_last=1`；未测多拍 `wr_beat` 排空、上游延迟 beat、
       响应反压保持、窗口外写也拒收。
    6. **复位细节**：未验证 `repl_ptr` 复位为 0；未测响应 `rsp_valid`/`wrsp_valid` 已捕获但 `ready=0`
       时复位清空。
  - **P2**（5 项）：
    7. **双后端广度**：仅 5 个核心用例为 `DUAL_BACKEND_TEST_PAIR`；fill 原子性、replacement、write miss、
       非法请求、I-cache 写拒收、reset、stray 仅 interpreter。
    8. **正常路径反压保持**：未测 fill 完成 / 写穿 Okay `wr_resp` / 旁路读·写响应的上游反压 payload 保持。
    9. **PutFull 命中合并与 wstrb 边界**：只测 PutPartial 命中合并；未测 PutFull 命中合并、`wstrb=0` 与
       全 1 边界。
    10. **窗口编译负例**：`ch_cache_window_violation.cpp` 只触发 `size < LINE_SIZE`；未覆盖
        `window_is_valid`、`window_fits` 失败子条件。
    11. **窗口内低两位地址**：仅有旁路低两位保留测试；未测 `addr[1:0]` 非零时窗口内读/写的
        word 选择（按 `addr[OFF_BITS-1:2]`，忽略 `addr[1:0]`）与 `wstrb` 字节道合并。

## 精确用例清单（P1/P2 → TEST_CASE 映射）

| P1/P2 | 用例名（描述串保持既有名不变） | 形态 | 新增/扩展 |
|---|---|---|---|
| P1-1 | `ch-cache: downstream backpressure holds requests and follows ready` | **dual 新增** | 新增 pair（fill/写穿/旁路反压） |
| P1-2 | `ch-cache: single outstanding rejects new requests and read has priority` | **dual 新增** | 新增 pair（各在途状态 + 读优先） |
| P1-3 | `ch-cache d-cache: fill commits atomically (partial failure leaves the victim invalid)` | dual（原 plain 转换） | 扩展错误码/拍位置变体 |
| P1-4 | `ch-cache: illegal in-window request fails explicitly (len!=0 / size mismatch / unsupported opcode)` | dual（原 plain 转换） | 扩展非法写字段/非法读 opcode |
| P1-5 | `ch-cache i-cache: write request is rejected with SlaveErr and no downstream write` | dual（原 plain 转换） | 扩展多拍/窗口外/延迟 beat |
| P1-6a | `ch-cache d-cache: reset clears replacement pointer` | **dual 新增**（`DCacheBig`） | 新增 pair（repl_ptr 观测） |
| P1-6b | `ch-cache: rst_n=0 clears valid bits and holds r_valid/wr_resp_valid low` | dual（原 plain 转换） | 扩展 `rsp_valid`/`wrsp_valid` 待消费复位 |
| P2-7 | 上述 7 个原 plain 用例（write miss / fill atomic / replacement / illegal / I-cache write / reset / stray） | dual 转换 | 不新增 pair 目标（+7 pair） |
| P2-8 | `ch-cache: response backpressure holds fill, write-through and bypass payloads` | **dual 新增** | 新增 pair |
| P2-9 | `ch-cache d-cache: PutFull hit merge and wstrb boundaries` | **dual 新增** | 新增 pair |
| P2-10 | 2 个新 compile-fail TU（`ch_cache_window_invalid_violation` / `ch_cache_window_fits_violation`） | 编译期单路径 | 新增 2 个 ctest target |
| P2-11 | `ch-cache d-cache: in-window low address bits select word by addr[3:2]` | **dual 新增** | 新增 pair |
| 保留 | `ch-cache d-cache: out-of-window read bypasses 1:1 without allocation` | 保持 plain | 不转换（dual 旁路已覆盖） |
| 保留 | `ch-cache: valid does not combinationally depend on ready` | 保持 plain | 不转换（lnode fanin 建图期） |
| 保留 | 既有 5 个 dual pair（cold miss/warm hit · write-through · write hit merge · write error · dual bypass） | 保持 dual | 不改语义 |

- 新增/转换 dual pair 后的 `Dual` 总数 = 5（既有）+ 7（转换）+ 6（新增）= **18**；
  `DUAL_BACKEND_PARITY_PAIRS` 382 → **395**（+13，文件数不变）。
- 每个双后端 lambda 内禁止 Catch2 `SECTION`；聚合初始化数组放文件作用域；循环场景之间重置
  （`cache_reset`/`cache_idle`）。

## 范围

- **In Scope**（允许改动文件白名单）：
  - `tests/test_ch_cache.cpp`（P1 1–6、P2 7–9/11 用例新增/扩展/双后端转换；期望值手推）
  - `tests/compile_fail/ch_cache_window_invalid_violation.cpp`、
    `tests/compile_fail/ch_cache_window_fits_violation.cpp`（P2-10）
  - `tests/CMakeLists.txt`（ch_cache compile-fail foreach 列表 +2 TU；不增其他 target）
  - 根 `AGENTS.md`（`CTEST_TOTAL` 368→370、`DUAL_BACKEND_PARITY_PAIRS` 382→395、`non-perf` 373→375 等按实测同步）
  - `openspec/changes/ch-cache-test-gap-closure-2026-12/` 的 change 文档（由 builder P0/P1 生成；含
    `.openspec.yaml` `skip_specs: true`、design 手推表）
  - 若既有字段契约行捕获测试名需因重命名更新：`.rddf/checks/interconnect-adapter-field-contracts.md`
    （预期不改；不改描述名则不碰）
  - 仅当测试暴露实现缺陷：`include/ch-cache/**` 最小修复（按设计前置 §6 门槛，并更新设计/测试）
- **Out Scope**：
  - 新 cache 功能/策略变更（burst fill、writeback、多 outstanding、预取、多窗口等，见 ADR-098 §12 非承诺）；
  - 修改 `include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`include/chlib/**`、
    `include/core/**`、`src/**`、既有 examples、ADR-092..097 正文；
  - 新建 guard 脚本/CI job；新增 capability/spec delta（纯补测 `.openspec.yaml` `skip_specs: true`）；
  - 拆分 P1/P2 为多个 improvement 或多个 change（已选方案 A）；
  - 不改变既有 `ch-cache` 语义/端口/字段契约表协议字段；不新增字段契约行。

## Why

- 首期验收（8/8 AC）证明主路径：冷/温读事务计数、write-through、写命中合并、写错误失效、fill 原子性、
  替换、旁路、非法请求、复位、stray、fanin。但「已 pass」不等于测试完整：反压、单 outstanding、读错误变体、
  非法写字段、I-cache 多拍、reset 指针/响应寄存器等分支没有判别用例，而两个后端 codegen 与组合时序在这些
  分支上最易出现「实现错但测试绿」的假阴性。
- 本 change 只补测试（必要缺陷修复限定 `include/ch-cache/**`），把首期 spec 的每一条 MUST 变成可复跑、
  可判别、双后端可比的用例，同时保持既有 5 个核心 pair、产物/保护面与既有字段契约不变。

## What Changes

- **测试新增/扩展（`tests/test_ch_cache.cpp`，按上表）**：
  1. **下游反压**（P1-1）：新增 dual pair，场景：fill 请求 `down.rd_req_ready=0` 保持；write-through 的下游
     `wr_addr`（`down.wr_addr_ready=0`）/`wr_beat`（`down.wr_beat_ready=0`）保持；旁路读/写上游 ready 跟随
     下游 ready（`down.*_ready=0` 时上游 `up.*_ready=0`、`down.*_valid=0`）且字段不变。注意：窗口内 legal
     write 的 `up.wr_addr_ready` 不跟随 `down.wr_addr_ready`（先锁存后发下游），用例必须按 `up/down` 方向分别断言。
  2. **单 outstanding / 读优先**（P1-2）：新增 dual pair，覆盖状态：fill 在途 / fill 响应已捕获待消费 /
     write-through 在途（`wr_addr`、`wr_beat`、等 `wr_resp`）/ `wrsp_valid` 待上游 / 旁路读在途 / 旁路写在途 /
     非法读 / 非法写排空各状态下 `up.rd_req_ready==0`、`up.wr_addr_ready==0`（按状态）且无下游事务；同拍
     窗口内 legal 读+写同时 valid ⇒ 读接受、`up.wr_addr_ready==0`、零下游写；同拍窗口外读被下游
     `rd_req_ready=0` 阻塞时的写行为不锁定（未入 spec）。
  3. **读 fill 错误变体**（P1-3）：在 fill 原子性 dual 用例中扩展：错误码 `corrupt=1 && resp=Okay`、
     `resp!=Okay && corrupt=1`（至少一组双错）、`ExOkay` / `Retry` / `Denied`；错误位置覆盖第 0 拍 / 中间拍 /
     末拍；断言：中止后续 beat（无下一笔 `down.rd_req_valid`）、不提交（victim 保持 invalid，不出现新旧混合行）、
     上游 `rd_beat_resp`/`corrupt`/`id` 原样、`last=1`、上游消费后同址重读触发完整 4 拍 fill；不新增
     `data=0` 断言（spec 未规定）。
  4. **非法写字段与非法读 opcode**（P1-4）：在 illegal dual 用例中扩展：非法写覆盖
     `size != log2(DW/8)`（如 size=1）、opcode = `kOpGet` / `kOpHint` / `kOpReservedFirst`、
     `burst = kBurstFixed` / `kBurstReserved`；`len` 变体覆盖 `len=0`（1 拍）与 `len>=1`（多拍排空）且均
     排空至 `wr_beat_last=1` 后才给保持型 `SlaveErr`、零下游写、id 回显；上游延迟 `wr_beat_valid=0` 时不提前
     回 `wr_resp`；非法读覆盖 opcode `kOpPutFull` / `kOpPutPartial` / `kOpHint` / `kOpReservedFirst`；
     `len=0` 非法读回 1 拍、`len=N` 回 `N+1` 拍且仅末拍 `last=1`；每例断言零下游事务。
  5. **I-cache 写拒收完整**（P1-5）：在 I-cache dual 用例中扩展：多拍 `wr_beat`（2 拍，last=0→1）排空：
     `last=0` 拍 `up.wr_beat_ready==1` 且 `down.wr_beat_valid==0`、`up.wr_resp_valid==0`；`last=1` 后
     `wr_resp_valid==1`；`up.wr_resp_ready=0` 保持 payload；上游长时间 `wr_beat_valid=0` 不提前响应；
     窗口外写地址同样保持型 SlaveErr + id 回显 + 零下游写；写被拒后原缓存行仍温命中且数据不变。
  6. **复位细节**（P1-6）：(a) 新增 `DCacheBig` dual pair：复位前同组 odd fill（如 1 次）使 `repl_ptr=1`，
     复位后同组填 A（way0）→ B（way1）→ C：按 `repl_ptr` 复位 0，C 应驱逐 way0 的 A，B 保持温命中、A 冷 fill；
     手推地址/数据数组显式给定（测试窗口 0x4000，set stride 0x800）；(b) 在 reset dual 用例扩展：
     温命中响应捕获后 `up.rd_beat_ready=0`，`rst_n=0` + `tick()` 后 `up.rd_beat_valid==0`（释放后仍 0），
     写穿 Okay 响应捕获后 `up.wr_resp_ready=0` 同理清 `wrsp_valid`；同步复位断言均在 `tick()` 之后。
  7. **双后端化**（P2-7）：按设计前置 §3 精确清单转换 7 个既有 plain 用例；新行为用例按清单新增 6 个 dual pair；
     既有 5 个 dual pair 与 2 个 plain 保留用例保持原样；不新增 ctest target。
  8. **正常路径响应反压**（P2-8）：fill 完成响应（`up.rd_beat_ready=0`）、write-through Okay `wr_resp`
     （`up.wr_resp_ready=0`）、旁路读（`up.rd_beat_ready=0`）与旁路写（`up.wr_resp_ready=0`）各保持场景：
     `ready=0` 期间逐拍断言 `valid==1`、payload 逐字段不变、无新请求被接受、无重复事务；解除后恰好一次握手、
     `valid` 归 0；旁路写须断言下游 `down.wr_resp_ready==0` 被一起拉住且下游 payload 保持。
  9. **PutFull / wstrb 边界**（P2-9）：新增 dual pair：PutFull 命中写（全字覆盖）、`wstrb=0`（仍发
     wr_addr+wr_beat，Okay 后原字保持且行仍 valid）、`wstrb=1111`、部分 `wstrb`（仅选道更新、未选道保持、
     同行未写字保持）；读回均温命中并匹配手推字。
  10. **窗口内低两位地址**（P2-11）：新增 dual pair：以 `addr=kWinBase+0x15` 为例（`addr[3:2]=1`、
      `addr[1:0]=1`），预期读回该行 word1；写 with `wstrb=0b0110`、`data=0xAABBCCDD`、旧 word1=0x55667788
      ⇒ 新 word1=0x55BBCC88（bytes 1/2 = 0xCC/0xBB，按 wstrb 原位，不按低两位移位）；另覆盖窗口最后一行
      `kWinBase+kWinSize-1` 读命中（字选 `addr[3:2]=3`、fill 4 拍地址在窗口内不越窗）；期望值全字面手推。
  11. **编译负例**（P2-10）：新增 2 个 TU + `tests/CMakeLists.txt` 注册；每个 TU 用隔离 static_assert 证明
      失败只来自目标子条件（见设计前置 §4）。
- **锚点同步**：根 `AGENTS.md` 按实测更新 `CTEST_TOTAL`（lib 368→370）、`DUAL_BACKEND_PARITY_PAIRS`
  （382→395）、`non-perf`（373→375）；其余锚点（`VERILATOR_E2E_TOTAL` 93 / `DUAL_BACKEND_PARITY_TOTAL` 80 /
  `EXAMPLES_TEST_SOURCES` / `tests/test_*.cpp` 198）保持不变并在改动说明中核对；`verify_test_counts.sh`、
  `verify_dual_backend_parity.sh` 绿。
- **可选实现修复**：见设计前置 §6（仅测试暴露既有契约缺口时最小修复 + design 记录；否则 `include/ch-cache/**` 零 diff）。

## Acceptance

- [ ] **A1 下游反压**：新增 dual pair 驱动 `down.rd_req_ready=0` / `down.wr_addr_ready=0` /
      `down.wr_beat_ready=0`，每拍断言对应下游 `valid==1`、全部 payload 字段不变、无新上游请求接受、
      无重复事务；解除后恰好一次握手且 `valid` 随后按预期归 0/前进；旁路模式下 `down.*_ready=0` 时
      上游 `up.*_ready==0` 且字段保持；`up/down` 方向断言分清（窗口内 legal write 的 `up.wr_addr_ready`
      不被 `down.wr_addr_ready` 直接门控）。
- [ ] **A2 单 outstanding / 读优先**：在 fill 在途 / fill 响应待消费 / write-through 在途（addr/beat/wait resp）/
      `wrsp_valid` 待上游 / 旁路读在途 / 旁路写在途 / 非法读 / 非法写排空各状态断言新请求 `ready==0`、
      零下游事务；同拍窗口内 legal 读+写同时 valid ⇒ 读被接受、`up.wr_addr_ready==0`、零下游写。
- [ ] **A3 读 fill 错误变体**：fill 第 0 拍 / 中间拍 / 末拍出现 `corrupt=1 && resp=Okay`、
      `resp!=Okay && corrupt=1`、`ExOkay` / `Retry` / `Denied` 时：中止后续 beat（无下一笔 `down.rd_req_valid`）、
      不提交（victim 保持 invalid，不新旧混合）、上游 `rd_beat_resp`/`corrupt`/`id` 原样且 `last=1`、
      上游消费后同址重读触发完整 4 拍 fill；不新增 `data=0` 断言。
- [ ] **A4 非法请求字段完整**：窗口内非法写覆盖 size!=2、opcode ∈ {`kOpGet`,`kOpHint`,`kOpReservedFirst`}、
      burst ∈ {`kBurstFixed`,`kBurstReserved`}，`len=0` 与多拍 `len>=1` 均排空至 `wr_beat_last=1` 后才给
      保持型 `SlaveErr`、零下游写、id 回显；上游延迟 `wr_beat_valid=0` 不提前回响应；非法读覆盖 opcode ∈
      {`kOpPutFull`,`kOpPutPartial`,`kOpHint`,`kOpReservedFirst`}，`len=0` 回 1 拍、`len=N` 回 N+1 拍
      且仅末拍 `last=1`；每例断言零下游读/写。
- [ ] **A5 I-cache 写拒收完整**：2 拍 `wr_beat`（last=0→1）排空期间 `up.wr_beat_ready==1` 且
      `down.wr_beat_valid==0`、`up.wr_resp_valid==0`；last=1 后 `wr_resp_valid==1`、`up.wr_resp_ready=0`
      时保持；上游延迟 beat 不提前响应；窗口外写地址同样保持型 SlaveErr + id 回显 + 零下游写；
      写被拒不改写原缓存行（仍温命中且数据不变）。
- [ ] **A6 reset 完整**：使用 `DCacheBig` 的 dual pair 按手推序列验证：复位前 odd fill 置 `repl_ptr=1` ⇒ 复位后
      fill A(way0)/B(way1)/C 时 C 驱逐 way0 的 A、B 仍温命中、A 重读冷 fill（可观测 `repl_ptr=0`）；
      既有 reset dual 用例扩展：`rsp_valid` 与 `wrsp_valid` 已捕获且 `up.*_ready=0` 时 `rst_n=0` + `tick()`
      后对应 valid 为 0、释放后无陈旧响应；既有 fill/写/旁路中途复位与 valid 位清零断言保持通过。
- [ ] **A7 双后端 parity 扩展**：原 5 个 dual pair 保持；7 个既有 plain 用例按下表转成
      `DUAL_BACKEND_TEST_PAIR`；新增 6 个 dual pair；`--list-tests` 可见成对用例且 `test_ch_cache` 通过
      （含 verilator_e2e 真跑）；`DUAL_BACKEND_PARITY_PAIRS` 更新为 **395**、`DUAL_BACKEND_PARITY_TOTAL`
      保持 80、`VERILATOR_E2E_TOTAL` 保持 93，`verify_dual_backend_parity.sh` 绿；`valid` fanin 与 2 个
      compile-fail TU 保持单路径；dual lambda 无 `SECTION`。
- [ ] **A8 正常路径响应反压**：fill 完成响应、write-through Okay `wr_resp`、旁路读/写响应在对应上游
      `ready=0` 时每拍 `valid==1`、payload 逐字段不变、无新请求接受、无重复事务；解除后恰好一次握手；
      旁路写同时断言 `down.wr_resp_ready==0` 且下游 payload 保持。
- [ ] **A9 PutFull / wstrb 边界**：PutFull 命中合并全字覆盖；`wstrb=0` 仍发写事务但 Okay 后原字保持且行
      valid；`wstrb=1111` 覆盖；部分 `wstrb` 仅更新选道、未选道与同行未写字保持；读回温命中且手推值正确。
- [ ] **A10 窗口编译负例**：新增 2 个 TU 各自只违反 `window_is_valid` / `window_fits`（TU 内隔离 static_assert
      另两条件为真），命中 `ch_cache_window_violation` token；既有 window violation TU 补隔离断言；
      ctest target 注册后在重新 configure 的 `ctest -N` 下 `^test_ch_cache` 为 10 项（8→10）；
      `CTEST_TOTAL` lib 368→370、`non-perf` 373→375；`verify_test_counts.sh` 绿；positive control 仍绿。
- [ ] **A11 窗口内低两位地址**：按设计前置 §5 的语义/手推例子断言：`addr=kWinBase+0x15` 选 word1；
      写 `wstrb=0b0110` 仅改字节道 1/2 得 `0x55BBCC88`（不按 `addr[1:0]` 移位）；窗口最后一行最后一字
      `kWinBase+kWinSize-1` 读命中且 fill 4 拍不越窗；窗口外低两位保留旁路既有断言仍通过。
- [ ] **A12 全绿/零回归/清洁**：重新 configure + 构建后运行 `ctest -N` 核对锚点，再运行
      `ctest --test-dir build -R '^test_ch_cache' --output-on-failure`（10 项全过，含 test_ch_cache 双后端）；
      `verify_test_counts.sh` / `verify_dual_backend_parity.sh` / `verify_ch_cache_no_cpu_dep.sh`（主+self-test）/
      `verify_interconnect_field_contracts.sh`（主+self-test）/ `verify_rst_n_wiring.sh` /
      `verify_header_self_contained.sh` / `verify_input_port_required_registry.sh` / `verify_port_naming.sh` /
      `verify_component_naming.sh` / `verify_docs_links.sh` / `verify_guard_reachability.sh` 全绿；
      改动文件落在「范围」白名单内（`git diff --name-only` 名单核对）；保护面零 diff 且 `include/ch-cache/**`
      预期零 diff（若有缺陷修复须按设计前置 §6 留下 design 记录与回归）；无新增 `SKIP`/空测试/注释掉测试/
      临时日志；记录 `test_ch_cache` 冷/热运行时间并确认 < 600s timeout。

## Capabilities

- **MUST**：每条新增/修改用例用手推期望（显式字面常量/手推表；不调用实现算法生成期望）；每个 TEST_CASE
  驱动 `rst_n`（复用 `cache_idle` + `cache_reset`）；改动范围限于白名单文件（`tests/test_ch_cache.cpp`、
  2 个新 compile-fail TU、`tests/CMakeLists.txt`、根 `AGENTS.md` 锚点、change 文档；缺陷修复时
  `include/ch-cache/**` 最小补丁）。
- **MUST**：新增/转换的行为用例使用 `DUAL_BACKEND_TEST_PAIR`（fanin 与编译负例除外）；保持既有描述串不变；
  测试文件保持零禁止依赖（不 include `cpu/**`、`ch-cpu/**`、`interconnect/proto/**`、`interconnect.h`）。
- **MUST NOT**：为让用例通过而删改既有断言、缩小既有覆盖、使用 `SKIP`、把测试期望抄仿真输出；
  不得修改保护面；不得新增 cache 功能/改策略语义；不得新增字段契约行/guard 脚本/CI job；
  `DUAL_BACKEND_TEST_PAIR` lambda 内不得使用 `SECTION`。
- **SHOULD**：公共测试 helper 只做驱动/断言、不做 oracle 计算；同类变体合并到少量 dual 用例内的循环
  （循环间重置），控制 Verilator 成本；测试注释不写带 `rst_n` 的组件类名。

## Impact

- **正向**：把 spec 中此前未判别的反压/单 outstanding/读错误变体/非法写字段/I-cache 多拍/reset 指针与响应
  寄存器/低两位/窗口编译子条件/双后端异常路径变成可复跑 Catch2 判据；若暴露真实缺陷可在同 change 修复并留
  回归用例；既有 5 个核心 dual pair 与既有正确行为保持。
- **改动面（预计）**：`tests/test_ch_cache.cpp`（主要）；新增 2 个 `tests/compile_fail/ch_cache_window_*.cpp`；
  `tests/CMakeLists.txt`；根 `AGENTS.md` 计数锚点；change 文档。生产代码 `include/ch-cache/**` 预期零改动；
  字段契约表预期零改动。
- **锚点**：`DUAL_BACKEND_PARITY_PAIRS` 382→395（+13）；`CTEST_TOTAL` lib 368→370（+2 compile-fail target）；
  `non-perf` 373→375；`DUAL_BACKEND_PARITY_TOTAL` 80 / `VERILATOR_E2E_TOTAL` 93 / `tests/test_*.cpp` 198 /
  `EXAMPLES_TEST_SOURCES` 不变；`^test_ch_cache` ctest 8→10。
- **风险**：新增双后端用例增加 Verilator 编译/运行时间（需 <600s 余量）；若暴露实现缺陷则改动面扩展到
  `include/ch-cache/**`（受 §6 门槛限制，仍不触碰保护面）；新增 2 个 compile-fail target 需同步锚点，
  否则 `verify_test_counts.sh` 红。
- **验证结束判据**：A1–A12 全勾；`test_ch_cache` + 2 个新编译负例 ctest 全绿；相关护栏全绿；保护面零 diff；
  本 improvement 批准后进入 `improvement-approved.md`，由 builder P0 生成 change。
