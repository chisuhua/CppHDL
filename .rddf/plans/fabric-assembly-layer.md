# fabric-assembly-layer Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.
>
> 权威引用：行为/架构权威 = `docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md`（D1/D3/D4/D5/D6/D7 · V1–V10）；
> 范围/AC = `.rddf/improvements/fabric-assembly-layer.md`（A1–A11）+ `openspec/changes/fabric-assembly-layer/proposal.md`
> （`## Acceptance` A1–A11 · spec delta `interconnect-fabric-assembly`）。
> **无条件零 diff 面**：`include/interconnect/core/**` · `include/interconnect/canonical/**` · `include/interconnect/proto/**` ·
> `include/axi4/**` · `include/interconnect.h` · `docs/adr/ADR-092-*.md`。

**Goal:** 在 `include/interconnect/fabric/` 落库级 Component 化装配层（per-profile 抽象先行 · 首批 MemMapped 两几何
`MemMappedFabric<2,2,32,1,32,4,FabricLite2x2Map,Axi4LiteAdapter<32,32,4>>` 与
`MemMappedFabric<4,4,32,4,32,4,FabricFull4x4Map,Axi4FullAdapter<32,4,32,4>>`），接 `WindowTable` + `MemMappedCore` +
L2 适配器，配三层等价判据（公共可等价子集逐拍 vs legacy golden / 多 master 契约 / 非等价行 scoreboard）+ 4 个判别变异，
并补边界/依赖护栏与全部登记锚点。

**Architecture:** ① `fabric_assembly.h` 提供按 profile 槽位参数化的装配骨架（骨架头对 MemMapped 专属端口字段名 0 直接引用）；
② `mem_mapped_ports.h` 定义 `FabricMemMappedPorts<M,S,AW,IDW,DW,SW>` 具名 `__io` 端口结构体（`rst_n` + `m{i}_*`/`s{i}_*`）；
③ `mem_mapped_fabric.h` 的 `MemMappedFabric<...>` 调 `MemMappedCore<...>::build` + 适配器 `master_*`/`slave_*` 双向接线；
④ 判据用 legacy `AxiLiteMatrix2x2` / `AxiInterconnect4x4` 同 `TEST_CASE` 双跑（`tests/**` 允许同时 include 两边）。

**Tech Stack:** C++23, CMake, Catch2 v3.7.0, Verilator 后端（`DUAL_BACKEND_TEST_PAIR` + `verilator_e2e`）, bash 护栏（`--self-test`）。

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/interconnect/fabric/fabric_assembly.h` | per-profile 装配骨架：槽位参数化的装配入口模板（不引用 MemMapped 专属端口字段名；无空 Trait / 未使用模板参数） |
| `include/interconnect/fabric/mem_mapped_ports.h` | `FabricMemMappedPorts<M,S,AW,IDW,DW,SW>` 端口结构体（根 `__io` 具名 `rst_n` + `m{i}_*` / `s{i}_*` 扁平字段） |
| `include/interconnect/fabric/mem_mapped_fabric.h` | `MemMappedFabric<M,S,AW,IDW,DW,SW,Map,Adapter>`（`ch::Component`）+ `FabricLite2x2Map` / `FabricFull4x4Map` 窗口表 |
| `include/interconnect/fabric/AGENTS.md` | fabric 档边界 / 依赖 / per-profile 说明 / 与 ch-stream / noc / legacy 分工 |
| `scripts/verify_interconnect_fabric_boundary.sh` | `core/` helper-only + fabric 依赖边界（denylist/反向/`.d` 闭包）护栏，`--self-test` 投毒 |
| `docs/architecture/generic-interconnect-architecture.md` | 修 stale 依赖 DAG 句（`:145` `noc → fabric … + ch-stream` 按 ADR-101 D2 dated 修订） |

### Tests

| File | Responsibility |
|---|---|
| `tests/test_interconnect_fabric.cpp` | 双后端判据源（target `test_interconnect_fabric`）：公共可等价子集逐拍 vs legacy golden、多 master 契约、非等价行 scoreboard、边界/复位/反压、判别变异自证 |
| `openspec/changes/fabric-assembly-layer/design.md` | 必枚举钉死项（公共可等价子集 / legacy golden 形态 / 观测矩阵 / 复位语义 / 边界 / Map 窗口表 / 端口名对照表）+ `## V6 证据表` + 变异清单 |
| `.rddf/reviews/fabric-assembly-layer-verify.md` | 验收报告（逐条 AC 判定 + 工具证据 + 遗留清扫 + 轮次） |

---

### Task 1: `design.md` 必枚举钉死项（A5/A6/A9 前置）

**Files:**
- Create: `openspec/changes/fabric-assembly-layer/design.md`

- [ ] **Step 1 (Red)**：写 `design.md` 提纲（标题 + 空的小节占位骨架）并跑 `grep -cE '^##+ ' openspec/changes/fabric-assembly-layer/design.md`，对照下列**必经小节**逐项核对缺项（`公共可等价子集` / `legacy golden 形态` / `观测矩阵` / `复位语义` / `边界清单` / `Map 窗口表` / `端口名对照表` / `per-profile 抽象`）—— 缺项即红
- [ ] **Step 2**：写全各小节：① **公共可等价子集** = 单请求者 · 无 `prot`/`wid` · `len ≤ 15`（4-bit↔8-bit 映射）· `burst ∈ {INCR, FIXED}` · 无 W-before-AW · 观测信号集（两几何各自明确列名）· 采样拍点 · 比对窗口起止事件；② **legacy golden 形态** = 同一 `TEST_CASE` 内 legacy 与 fabric 双跑逐拍比对；③ **观测矩阵**（ADR-088 D5 格式）落 `## V6 证据表`；④ **复位语义**（中途复位在途事务丢弃 · 复位期 `out_valid`/ready 值）与**边界**（M/S 最小 · 窗口重叠/未映射 ⇒ 对表 scoreboard · `len` 截断映射 · 未对齐地址若双方不同须补差异行 · 同 master 并发读写 · 跨 slave 乱序响应/ID 复用 · `last` 丢拍）；⑤ `FabricLite2x2Map` / `FabricFull4x4Map` 窗口表（`WindowDesc` 数组 · 两两不重叠）；⑥ 端口名对照表（`m{i}_*` / `s{i}_*` 字段全表）；⑦ per-profile 槽位抽象可判形态
- [ ] **Step 3 (Green)**：`grep -n "公共可等价子集\|legacy golden\|观测矩阵\|复位语义\|Map 窗口表\|端口名对照表" openspec/changes/fabric-assembly-layer/design.md` 命中全部小节；`test -f` 通过
- [ ] **Step 4**：`design.md` 里记录 per-profile 抽象形态的可机判判据（骨架头对 MemMapped 专属端口字段名 0 直接引用 + 两几何真实实例化 + `-Wall -Wextra` 无未使用模板参数告警）供 Task 2 / A9 引用
- [ ] **Step 5**：不 commit（按仓约定留待 archive 统一提交）

### Task 2: per-profile 装配骨架 + 端口结构体 + `MemMappedFabric`（A9 / A5 前置）

**Files:**
- Create: `include/interconnect/fabric/fabric_assembly.h`
- Create: `include/interconnect/fabric/mem_mapped_ports.h`
- Create: `include/interconnect/fabric/mem_mapped_fabric.h`
- Create: `include/interconnect/fabric/AGENTS.md`
- Test: `tests/test_interconnect_fabric.cpp`

- [ ] **Step 1 (Red)**：在 `tests/test_interconnect_fabric.cpp` 先写最小实例化判据：`ch::ch_device<MemMappedFabric<2,2,32,1,32,4,FabricLite2x2Map,Axi4LiteAdapter<32,32,4>>>` 与 `MemMappedFabric<4,4,32,4,32,4,FabricFull4x4Map,Axi4FullAdapter<32,4,32,4>>`；断言 `static_assert(M>=1 && S>=1)` 类内存在（编译期）、实例可建图；先编译 → 红（头不存在）
- [ ] **Step 2**：写 `fabric_assembly.h`（插入式装配入口按 profile 槽位参数化：`Ports` / `Adapter` / `Map` 三个槽位，骨架头不出现 `m0_*`/`s0_*` 等 MemMapped 专属字段名；无空 Trait、无未使用模板参数）；写 `mem_mapped_ports.h`（`FabricMemMappedPorts<M,S,AW,IDW,DW,SW>` 成员：`ch_in<ch_bool> rst_n{"rst_n"}` + `m{i}_*` / `s{i}_*` 全 `ch_in`/`ch_out` 扁平具名，字段集按 `design.md` 端口名对照表）；写 `mem_mapped_fabric.h`（`template <unsigned M, unsigned S, unsigned AW, unsigned IDW, unsigned DW, unsigned SW, typename Map, typename Adapter> class MemMappedFabric : public ch::Component`：`__io(FabricMemMappedPorts<M,S,AW,IDW,DW,SW> ports;)` 或按 design 钉死的端口面；`describe()` 内 `WindowTable<Map,S,AW>` 守卫 + `MemMappedCore<M,S,AW,IDW,DW,SW,Map>::build(...)` + `Adapter::master_in/master_out/slave_in/slave_out` 接线（inputs build 前 / outputs build 后），全 `ch_out` 无条件驱动；`FabricLite2x2Map` / `FabricFull4x4Map` 的 `windows` 静态数组与 design 一致）
- [ ] **Step 3 (Green)**：`test_interconnect_fabric` target 编译通过；两几何实例化 + `-Wall -Wextra` 无告警（编译确认无未使用模板参数）
- [ ] **Step 4**：写 `include/interconnect/fabric/AGENTS.md`（边界/依赖 denylist/per-profile 说明/与 `ch-stream`·`noc`·legacy 的分工/Component 只在 `fabric/**`）；`grep -n "ch::interconnect::fabric" include/interconnect/fabric/AGENTS.md` 命中
- [ ] **Step 5**：`nice -n 10 cmake --build build --target test_interconnect_fabric -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` 绿

### Task 3: 边界护栏 `scripts/verify_interconnect_fabric_boundary.sh`（A3 / A4）

**Files:**
- Create: `scripts/verify_interconnect_fabric_boundary.sh`
- Modify: `.github/workflows/ci.yml`
- Modify: `.rddf/checks/guard-reachability.md`
- Modify: `AGENTS.md`

- [ ] **Step 1 (Red)**：写护栏脚本头（判据 / 反向判据 / 判别力自证三段注释）与三条扫描：① `include/interconnect/core/**` 内 `__io(` / `public ch::Component` 命中 0；② `fabric` 闭包（直接 include + `.d`）不得命中 denylist `ch-stream/**` · `axi4/**` · `cpu/**` · `ch-cpu/**` · `ch-cache/**` · `ch-dev/**` · `noc/**`（扫描面**只含 `include/**`**，`tests/**` 豁免）；③ 反向：既有库不得 include `fabric/**`（`include/interconnect.h` 零聚合 ⇒ 无白名单例外）+ `ch-stream` 不依赖 `interconnect/**`；先跑 → 红（脚本不存在/缺项）
- [ ] **Step 2**：实现 `--self-test` 投毒三例（core 内塞 `__io(` ⇒ 必红 / fabric 内 include `ch-stream` ⇒ 必红 / 既有库 include `fabric/**` ⇒ 必红），投毒-判红-还原-复绿自证；脚本加可执行位（`git update-index --chmod=+x` 或 `chmod +x`）
- [ ] **Step 3 (Green)**：`bash scripts/verify_interconnect_fabric_boundary.sh` 绿 + `bash scripts/verify_interconnect_fabric_boundary.sh --self-test` 绿
- [ ] **Step 4**：登记三处：`ci.yml` 调用点（与既有护栏同形）+ `.rddf/checks/guard-reachability.md` 行 + 根 `AGENTS.md §护栏索引` 领域「互连 / 地址映射」或「头 / API 面」行（按该表既有列）。跑 `bash scripts/verify_guard_reachability.sh` → 绿
- [ ] **Step 5**：`bash scripts/verify_interconnect_protocol_isolation.sh` 绿（`core/**` / `canonical/**` 零 diff ⇒ 白名单不变）；不 commit

### Task 4: 公共可等价子集逐拍 vs legacy golden（A5）

**Files:**
- Modify: `tests/test_interconnect_fabric.cpp`
- Modify: `tests/CMakeLists.txt`

- [ ] **Step 1 (Red)**：在 `tests/test_interconnect_fabric.cpp` 加 `DUAL_BACKEND_TEST_PAIR` 用例（带 `verilator_e2e` 标签；target `test_interconnect_fabric` 用 `add_dual_backend_test(... TIMEOUT 600)`）：Lite 2×2 与 `AxiLiteMatrix2x2` 同 `TEST_CASE` 双跑；Full 4×4 与 `AxiInterconnect4x4` 同 `TEST_CASE` 双跑；激励落在 `design.md` 公共可等价子集内（单请求者 · 无 `prot`/`wid` · `len ≤ 15` · `burst ∈ {INCR, FIXED}` · 无 W-before-AW）；期望值**手推**（写死字面量，禁抄仿真输出）；先编译/断言 → 红
- [ ] **Step 2**：实现比较器：逐拍比对 `design.md` 观测信号集（采样拍点 = design 钉死拍点；比对窗口起止事件 = design 钉死事件），逐 beat 比对载荷；两几何各自用例
- [ ] **Step 3 (Green)**：`ctest --test-dir build -R test_interconnect_fabric --output-on-failure` 绿（含 interpreter + verilator 双后端）
- [ ] **Step 4**：在 `tests/CMakeLists.txt` 注册 `add_dual_backend_test(test_interconnect_fabric SOURCES test_interconnect_fabric.cpp TIMEOUT 600)`（与 `test_interconnect_dual` 同形）；复核 `ctest -N -L verilator_e2e` 计数
- [ ] **Step 5**：`nice -n 10 cmake --build build --target test_interconnect_fabric -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` + 运行绿

### Task 5: 多 master 契约判据 + 非等价行事务级 scoreboard（A6①②）

**Files:**
- Modify: `tests/test_interconnect_fabric.cpp`
- Modify: `openspec/changes/fabric-assembly-layer/design.md`

- [ ] **Step 1 (Red)**：加 `TEST_CASE`：① 多 master 争用契约判据 —— 同 slave 不并发 · 异 slave 可并发 · 请求最终被服务 · stall 期稳定 · 无 beat 丢失/串线；**不比较 grant 序列**（合法并发激励下不得判逐拍）；② 非等价行事务级 scoreboard —— `prot` 丢弃 · `wid` 无 · `len` 8-bit 映射 · `W-before-AW` · 非法 size/burst ⇒ `SlaveErr`；每格一个判据（**不得**用逐拍差分、**不得**仅凭登记放行）；先写期望 → 红
- [ ] **Step 2**：实现契约判据断言器与 scoreboard（事务级：请求记录 → 响应匹配 → 载荷/顺序判据；含 Row 表落 `design.md` 差异表）
- [ ] **Step 3 (Green)**：`ctest --test-dir build -R test_interconnect_fabric --output-on-failure` 绿
- [ ] **Step 4**：`design.md` 补差异表（每行：非等价项 / legacy 行为 / fabric 行为 / 判据）
- [ ] **Step 5**：重建 + 运行绿

### Task 6: 边界 / 复位 / 反压判据（A6③）

**Files:**
- Modify: `tests/test_interconnect_fabric.cpp`

- [ ] **Step 1 (Red)**：加 `TEST_CASE` 覆盖 `design.md` 边界清单逐项：`M/S >= 1` 断言（编译期 `static_assert`）· 窗口重叠/未映射响应（对表 scoreboard）· `len` 截断映射 · 未对齐地址（若双方不同 ⇒ 已补差异行）· 同 master 并发读写 · 跨 slave 乱序响应/ID 复用 · `last` 丢拍 · 中途复位（在途事务丢弃 · 复位期 `out_valid`/ready 值）· 全通道反压；先写期望 → 红
- [ ] **Step 2**：实现各用例；涉及复位语义的用例按 `design.md` 复位语义断言（复位期 `out_valid`/ready 固定值），并保证每个 `TEST_CASE` 都驱动 `rst_n`（含 wrapper `rst_n <<` 形态）
- [ ] **Step 3 (Green)**：`ctest --test-dir build -R test_interconnect_fabric --output-on-failure` 绿
- [ ] **Step 4**：核对测试注释**不点名带 `rst_n` 的组件类名**（`verify_rst_n_wiring.sh` 文本判据陷阱）；跑 `bash scripts/verify_rst_n_wiring.sh` 对照观察
- [ ] **Step 5**：重建 + 运行绿

### Task 7: 判别变异自证 + `## V6 证据表`（A7 / A8）

**Files:**
- Modify: `openspec/changes/fabric-assembly-layer/design.md`
- Modify: `.rddf/reviews/fabric-assembly-layer-verify.md`

- [ ] **Step 1 (Red)**：在 `design.md §变异` 列出变异清单并逐条执行（每条记录：改哪一行 / 编译确认仍可编译 / 转红判据项 / 还原 + 全量重建 / 复绿）：全局 `any_act` 串行化被「异 slave 并发」抓红 · 提前释放锁（破坏 live-until-locked）被 stall 抓红 · 提前清 active · 提前轮转 · 漏末 W 后 B · 错误 idle payload；先做第一条变异 → 对应判据转红
- [ ] **Step 2**：逐条还原 + 重建 + 复绿；把每条结果写入 `design.md §变异`（含复现命令）
- [ ] **Step 3 (Green)**：6 条变异均记录「转红项 + 还原重建复绿」；全部还原后 `ctest --test-dir build -R test_interconnect_fabric --output-on-failure` 绿
- [ ] **Step 4**：在 `design.md` 写 `## V6 证据表` 小节：观测矩阵（ADR-088 D5 格式）+ 逐项命令 + 输出摘要（两几何 / 三层判据 / 变异结果）
- [ ] **Step 5**：`grep -n "V6 证据表" openspec/changes/fabric-assembly-layer/design.md` 命中；不 commit

### Task 8: 登记 / 文档 / 锚点 / capability（A1 / A10 / A11）

**Files:**
- Modify: `include/AGENTS.md`
- Modify: `include/interconnect/AGENTS.md`
- Modify: `docs/architecture/generic-interconnect-architecture.md`
- Modify: `.rddf/checks/input-port-required-registry.md`
- Modify: `.rddf/checks/example-only-headers.tsv`
- Modify: `scripts/verify_example_only_headers.sh`
- Modify: `docs/CHANGELOG.md`
- Modify: `AGENTS.md`
- Modify: `docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md`

- [ ] **Step 1 (Red)**：先跑登记面护栏确认基线，补上登记缺口后再复跑：`bash scripts/verify_example_only_headers.sh` · `bash scripts/verify_rst_n_wiring.sh` · `bash scripts/verify_input_port_required_registry.sh` · `bash scripts/verify_roadmap_fragments.sh`
- [ ] **Step 2**：逐项改：① `include/AGENTS.md` 目录树 + 库族分类表增 `fabric/` 行（装配层不带 `ch-` 前缀）；② `include/interconnect/AGENTS.md` 增 `fabric/**` 档 + core helper-only / fabric Component 纪律；③ `docs/architecture/generic-interconnect-architecture.md:145` 的 stale DAG 句按 ADR-101 D2 dated 修订改写（`grep -n "noc → fabric.*ch-stream"` 须空）；④ `.rddf/checks/input-port-required-registry.md` 新增 fabric Component 的 `rst_n` 行（判别用例指针 = `tests/test_interconnect_fabric.cpp` · per-TEST-CASE 驱动 · wrapper `rst_n <<` · 注释不点名类名）；⑤ `.rddf/checks/example-only-headers.tsv` 登记 `include/interconnect/fabric/**` 新头逐条 + `scripts/verify_example_only_headers.sh` 的 `EXPECTED` 按新增头数递增（现 70）；⑥ `docs/CHANGELOG.md` 一条；⑦ `docs/adr/ADR-101-*.md` 仅回填 AC 映射行与关联 change 指针（决策正文/选项/后果/Verification 零 diff）
- [ ] **Step 3 (Green)**：`bash scripts/verify_example_only_headers.sh` · `bash scripts/verify_rst_n_wiring.sh` · `bash scripts/verify_input_port_required_registry.sh` · `bash scripts/verify_docs_links.sh` · `bash scripts/verify_roadmap_fragments.sh` 全绿；`git diff --stat docs/adr/ADR-092-*.md` 空
- [ ] **Step 4**：能力 spec delta 已由 P0 生成（`openspec/changes/fabric-assembly-layer/specs/interconnect-fabric-assembly/spec.md`，capability 名 `interconnect-fabric-assembly`），核对未被改写；`verify_openspec_delta.sh` 绿
- [ ] **Step 5**：`bash scripts/verify_header_self_contained.sh` + `bash scripts/verify_header_odr.sh` 绿；不 commit

### Task 9: 计数锚点 + 全量护栏 + 验收报告（A10）

**Files:**
- Modify: `AGENTS.md`
- Create: `.rddf/reviews/fabric-assembly-layer-verify.md`

- [ ] **Step 1**：实测 before→after 复算 5 锚点并同步根 `AGENTS.md §NOTES`（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL`（新 lib 级 dual 计入 `riscv-mini` 历史桶）/ `DUAL_BACKEND_PARITY_PAIRS` / `tests/test_*.cpp` 快照）；`bash scripts/verify_test_counts.sh` 绿
- [ ] **Step 2**：全量护栏：`verify_test_counts.sh` · `verify_example_only_headers.sh` · `verify_rst_n_wiring.sh` · `verify_input_port_required_registry.sh` · `verify_docs_links.sh` · `verify_guard_reachability.sh` · `verify_header_self_contained.sh` · `verify_header_odr.sh` · `verify_port_naming.sh` · `verify_component_naming.sh` · `verify_hierarchical_port_naming.sh` · `verify_input_port_additions.sh` · `verify_interconnect_protocol_isolation.sh` · `verify_stream_ready_ownership.sh` · `verify_interconnect_fabric_boundary.sh`（含 `--self-test`）全绿
- [ ] **Step 3**：全量构建（预算 token + `nice -n 10`）+ `ctest --test-dir build -LE perf --output-on-failure` + `ctest --test-dir build -L verilator_e2e --output-on-failure` 全绿
- [ ] **Step 4**：落 `.rddf/reviews/fabric-assembly-layer-verify.md`（判据来源 / 逐条 A1–A11 判定 + 工具证据 / 失败项与路由 / 遗留清扫 / 已用轮次）并引用 `design.md §V6 证据表` 与 `design.md §变异`
- [ ] **Step 5**：复核无条件零 diff 面（`git diff --stat` 空：`include/interconnect/{core,canonical,proto}/**` · `include/axi4/**` · `include/interconnect.h` · `docs/adr/ADR-092-*.md`）与 `examples/**` 零 diff

### Task 10: P2.5 审查 + P3 归档门

**Files:**
- Modify: `openspec/changes/fabric-assembly-layer/tasks.md`
- Modify: `.rddf/reviews/fabric-assembly-layer-verify.md`

- [ ] **Step 1**：按 `tasks.md` 勾选完成项；复核遗留清扫（本次范围内待办标记 / 半截实现 / 临时日志 / 被 skip 测试 / 未替换 mock）并写入验收报告
- [ ] **Step 2**：暂停交付 P2.5 审查 4 选项给用户裁决（HARD pause —— 不替用户拍板）
- [ ] **Step 3**：按用户选择执行 P2.5；失败项按路由回修（最多 3 轮）
- [ ] **Step 4**：P3 归档门：AC 验证（`rddf rdd-verify` / verifier 判定）+ 债务登记 + commit（按路径显式 add，单独成段）
- [ ] **Step 5**：确认 `design.md §V6 证据表` + `.rddf/reviews/fabric-assembly-layer-verify.md` 固定落点可供 legacy 移除 change 引用
