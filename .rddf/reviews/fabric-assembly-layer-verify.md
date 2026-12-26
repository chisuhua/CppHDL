# fabric-assembly-layer 验收报告

- **判据来源**：`openspec/changes/fabric-assembly-layer/proposal.md` `## Acceptance`（A1–A11）·
  ADR-101 §5 V1–V10（AC 映射已回填 ADR-101 元数据）· `.rddf/improvements/fabric-assembly-layer.md`。
- **执行环境**：worktree `.rddf/wt/fabric-assembly-layer`（分支 `openspec/fabric-assembly-layer` ·
  基线 `251b05bd`）· `cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_VERILATOR=ON` ·
  Verilator 5.052（`本机 Verilator 安装前缀`）。
- **已用轮次**：1（首轮全绿）。

## 逐条 AC 判定 + 工具证据

| AC | 判定 | 证据（命令 + 输出摘要） |
|---|---|---|
| A1=V1 目录 / 命名 / 库族分类表 | ✅ | `test -d include/interconnect/fabric` · `grep -n "ch::interconnect::fabric" include/interconnect/fabric/AGENTS.md` · `grep -n "fabric" include/AGENTS.md include/interconnect/AGENTS.md` · `grep -n "noc → fabric.*ch-stream" docs/architecture/generic-interconnect-architecture.md`（空）· `grep -n "## 2026-12-26" docs/CHANGELOG.md` |
| A2=V2 ADR-092 零 diff | ✅ | `grep -n "2026-12-25 dated 修订" docs/adr/ADR-092-*.md` 命中 · `git diff --stat -- docs/adr/ADR-092-*.md` 空 |
| A3=V3 `core/` helper-only | ✅ | `bash scripts/verify_interconnect_fabric_boundary.sh --self-test` → `PASS` · `grep -rnE "__io\(|public[[:space:]]+ch::Component" include/interconnect/core`（空）· `ci.yml` / `guard-reachability.md` / `AGENTS.md §护栏索引` 已登记 |
| A4=V5 依赖单向无环（三条边） | ✅ | `bash scripts/verify_interconnect_fabric_boundary.sh` → `OK`（denylist/反向/`.d` 闭包 · 扫描面只含 `include/**`） |
| A5=V6① 公共可等价子集逐拍 + 载荷精确 | ✅ | `ctest --test-dir build -L verilator_e2e -R test_interconnect_fabric --output-on-failure` → `All tests passed (5876 assertions in 16 test cases)`（Lite 2×2 vs `AxiLiteMatrix2x2`、Full 4×4 vs `AxiInterconnect4x4` 同 TEST_CASE 双跑 · 手推期望 · 观测矩阵见 `design.md §V6 证据表`）|
| A6=V6②③ 多 master 契约 + 非等价行 scoreboard + 边界 | ✅ | `ctest --test-dir build -R test_interconnect_fabric --output-on-failure` → 16/16 通过：`[contract]`（异 slave 并发 / 在途并发 / 同 slave 不并发 + 锁保持 + 两请求最终服务）、`[non-equivalent]`（prot 丢弃 / `wid` 无 / `len=15` 16 拍 W skid / W-before-AW / 非法 size·burst ⇒ SlaveErr）、`[boundary]`（中途复位 / 反压 / 并发读写 / 未映射 ⇒ DecErr / `last` 丢拍 / 跨 slave 乱序 ID 复用 / 无效拍 payload 归零） |
| A7=V6④ 判别变异自证 | ✅ | `design.md §变异` + `design.md §V6 证据表`：M1–M6 六条变异逐条 RED（rc≠0）→ 还原 + 重建 → GREEN；还原后 `diff -q` 与原始 core 头逐字节一致，零残留 |
| A8=V7/V9 继任者与固定证据载体 | ✅ | `grep -n "V6 证据表" openspec/changes/fabric-assembly-layer/design.md` 命中 · `test -f .rddf/reviews/fabric-assembly-layer-verify.md` · 门控声明在 `design.md §V6 证据表`（legacy 移除与 noc 集成验收前置 = fabric V6 绿）；ADR-094/100/101/102 决策正文零 diff（ADR-101 仅 AC 映射行）|
| A9=V10 架构全家族 / 实施分批 | ✅ | `grep -rn "PacketChannel" include/interconnect/fabric/` 仅 `fabric_assembly.h` 头部注释约束，无占位实现；两几何真实例化 · `-Wall -Wextra` 无未使用模板参数告警 · `test_interconnect_fabric` 绿 |
| A10 全量护栏与 capability / 锚点 | ✅ | `bash scripts/verify_test_counts.sh`（402 = lib 386 + 3 + 13）· `verify_example_only_headers.sh`（EXPECTED 69）· `verify_rst_n_wiring.sh` · `verify_input_port_required_registry.sh` · `verify_docs_links.sh` · `verify_guard_reachability.sh`（79 个脚本双向 1:1）· `verify_header_self_contained.sh` · `verify_header_odr.sh` · `verify_port_naming.sh` · `verify_component_naming.sh` · `verify_hierarchical_port_naming.sh` · `verify_input_port_additions.sh` · `verify_stream_ready_ownership.sh` · `verify_product_lines.sh` · `verify_openspec_delta.sh` · `verify_roadmap_fragments.sh` · `verify_agents_size.sh` 全绿；`openspec/changes/fabric-assembly-layer/specs/interconnect-fabric-assembly/spec.md`（capability `interconnect-fabric-assembly`）|
| A11 新组件 `rst_n` 登记义务 | ✅ | `.rddf/checks/input-port-required-registry.md` 新增 `MemMappedFabric` 行（真实用例 `tests/test_interconnect_fabric.cpp`）· `verify_rst_n_wiring.sh` / `verify_input_port_required_registry.sh` / `verify_example_only_headers.sh` 全绿 |

## 已知边界（非本 change 引入）

- `scripts/verify_interconnect_protocol_isolation.sh` 在基线 main 已因 `include/interconnect/core/mem_mapped_core.h:58` 注释里的 `valid` 报红（实测基线同红），属既有漂移，本 change 对 core 零 diff，不在本 change 修。
- `scripts/verify_runtime_budget_registry.sh` 因 2026-12-24 的 `review_by` 已过期报 17 处日期漂移，与本次 `TIMEOUT 600` 无关；未改登记表。
- 本仓 L1 `MemMappedCore` 的 RR 指针更新循环在 `M>2` 时仅末位 master 完成会推进指针（既有核心实现特性，core 无条件零 diff）⇒ 本 change 的多 master 契约判据采用「有限请求最终被服务 + 同 slave 不并发 + 异 slave 可并发」，不比较 grant 序列（符合 ADR-101 §2.4.1）。

## 遗留清扫

- 本次范围内无未完成标记 / 半截实现 / 注释掉的代码 / 临时调试日志 / 被 skip 的测试 / 未替换 mock / 临时 fallback；
  变异投毒全部还原（`diff -q` 逐字节一致）；`grep -rn "DBG\|MUT\|TBD\|TODO" include/interconnect/fabric/ tests/test_interconnect_fabric.cpp` 为空。
- 零 diff 面复核：`git diff --stat -- include/interconnect/{core,canonical,proto}/** include/axi4 include/interconnect.h docs/adr/ADR-092-*.md src/` 为空。

## 路由建议

无失败项；P2.5 审查 4 选项由用户裁决（HARD pause）。
