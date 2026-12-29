# fabric-window-target-2026-12 — 验收报告（V1–V7）

- **日期**: 2026-12-29
- **执行**: builder（worktree `.rddf/wt/fabric-window-target-2026-12` · 分支 `openspec/fabric-window-target-2026-12`）
- **基线**: `49d885f8`（执行分支起点）· 工作树相对基线
- **判据来源**: ① 用户指令（按 ADR-103 落地）；② `openspec/changes/fabric-window-target-2026-12/proposal.md` 的 `## Acceptance`（V1–V7）；③ `docs/adr/ADR-103-window-routing-target-and-kerr.md` §5；④ `.rddf/improvements/fabric-window-target-2026-12.md`
- **已用轮次**: 1（首轮验收）

## 逐条判定

| AC | 判定 | 证据（工具输出摘要） |
|---|---|---|
| **V1 路由语义（含运行期判别）** | ✅ pass | `ctest --test-dir build -R ^test_interconnect_scaffold$` → 1/1 Passed（含 `NonIdentityErrTable` 0x1000⇒1 / 0x2ABC⇒2(=S, ≠0xFFFFFFFF) / 0x3000⇒0 / miss⇒2；`LessWindowThanSlaveTable` 0x5000⇒3 且 `miss != 2`；`SharedTargetTable` 0x1000⇒1 与 0x2000⇒1 两窗同 target）· `ctest --test-dir build -R ^test_interconnect_fabric$` → 1/1 Passed（92.75 s，含 Verilator half；新增 `KErrLiteFabric` 用例：读 0x2000 ⇒ rresp=3、rdata=0；写 0x2000 ⇒ 收完 W 后 bresp=3；过程中 s0/s1 `arvalid/awvalid/wvalid` 恒 0）· `grep -c 'DUAL_BACKEND_TEST_PAIR(' tests/test_interconnect_fabric.cpp` = 9（8→9，Δ=+1） |
| **V2 强不变式与 fail-closed** | ✅ pass | `ctest -R ^(test_interconnect_window_overlap_compile_fail|test_interconnect_window_target_invalid_compile_fail|test_interconnect_positive_control_compile_ok|test_ch_cache_positive_control_compile_ok)$` → 4/4 Passed；正例对照含 `!std::is_aggregate_v<RoutedWindowDesc>` / `!std::is_constructible_v<RoutedWindowDesc, uint64_t, uint64_t>` / `is_routed_window_map<GoodMap>` 与 `!is_routed_window_map<LegacyWindowDescMap>` / `window_overlap` 同型正反 + 异型 `WindowDesc × RoutedWindowDesc` / `static_assert(ch::interconnect::kErr == axi4::kErr)`（见 `tests/compile_fail/interconnect_positive_control.cpp`）· 变异 M2 见下。**评审记录（`N==0` 与单窗口合法性）**：逐字引用类作用域 `static_assert` 源行 —— `include/interconnect/window_desc.h:94: static_assert(N >= 1, "interconnect-window-empty: 至少一个窗口");` 与 `include/interconnect/window_desc.h:118-119: static_assert(all_windows_valid(), "interconnect-window-single-guard: 每个窗口合法且落在地址域内");`；C++ 零长 C 数组不可移植 ⇒ `N==0` 以本评审说明核对，不新增 ctest target |
| **V3 多窗口同从口 & 与 legacy 一致** | ✅ pass | `bash scripts/verify_interconnect_window_guard.sh --self-test` → R1 双跑一致（含 `RoutedWindowDesc ↔ AxiLiteMapWindow` 向量组、`kErr == axi4::kErr`）+ R2 投毒 `< a.size`→`<= a.size` 必红 + 还原复绿 → PASS；`windows_non_overlapping` 两个重载（C 数组 + `std::array`）保留且泛型（`:65-79`，正例 `test_interconnect_scaffold` `to_neutral` 返回 `std::array<WindowDesc,2>` 经该重载编译通过） |
| **V4 存量消费者零回归** | ✅ pass | 全量重建 `nice -n 10 cmake --build build -j"$(build-budget)"` → `BUILD_RC=0`（改动文件 0 error / 0 warning）· `ctest --test-dir build -LE perf --output-on-failure` → **396/396 Passed**（0 failed，总耗时 4375.71 s；含 `verilator_e2e` 100 条）· grep 点检：`grep -rn 'WindowDesc windows\[' include src tests examples` 剔除 `RoutedWindowDesc` 后仅剩 `tests/compile_fail/` 夹具与 `include/ch-cache/ch_cache_config.h:115` 注释；26 文件 / 28 map 已迁 `RoutedWindowDesc`（identity target）· `ch_cache_config.h` diff 仅 `:115` 注释 + `:123` `const auto &fw` 两处；`ch_cache_positive_control.cpp` 新增 `RoutedFabric` 夹具断言通过；`MemMappedCore` / `include/axi4` / `include/cpu` / `examples/riscv-mini` `git diff --stat` 为空 |
| **V5 判据面与锚点同步** | ✅ pass | `tests/compile_fail/interconnect_n_ne_s.cpp` 已删（用户确认后）；`interconnect_window_target_invalid.cpp`（S=2，target=2）新建；`tests/CMakeLists.txt:1750-1757` 4 处 1 换 1（NAME/SRC/TOKEN/set_tests_properties）；`interconnect_window_overlap.cpp` 几何 `{0x2000,0x2000,0}`/`{0x3000,0x1000,1}`（均对齐且重叠，S=2）；`verify_test_counts.sh` → `CTEST_TOTAL (lib=391, riscv-mini=3, riscv-full=13 = 407)` matches ctest -N；`verify_dual_backend_parity.sh` → `PAIRS=445` 与 `AGENTS.md` 锚点 `riscv-mini=445` 一致，`PARITY_COUNT=86` / `DUAL_BACKEND_PARITY_TOTAL=86` 不变 |
| **V6 spec / 公开面 / 文档 / 护栏** | ✅ pass | `openspec validate fabric-window-target-2026-12` → valid；`scripts/verify_openspec_delta.sh fabric-window-target-2026-12`（**archive 之前 · active 时**）→ R1–R4 全绿；spec delta 两条 MODIFIED（Req1 3 Scenario + Req2 4 Scenario = 7，标题逐字一致，仅替换指定句，不含 change 名）；`public-api-surface.md` 新增公开符号行 + 行为变更（契约）行；`docs/CHANGELOG.md` 2026-12-29 条目；`include/interconnect/AGENTS.md` 窗口条款；主题文档 `:97` 正文替换且 `:98-101` 预告块已删；ADR-092 `:141` ⑧ 替换且 `:142-146` dated 注记已删；护栏全绿：`verify_docs_links.sh`（main + `--self-test`）· `verify_interconnect_window_guard.sh`（main + `--self-test`）· `verify_interconnect_protocol_isolation.sh` · `verify_interconnect_fabric_boundary.sh`（main + `--self-test`）· `verify_dual_backend_parity.sh`（main + `--self-test`）· `verify_examples_interconnect_emit.sh` · `verify_public_api_visibility.sh`（main + `--self-test`）· `verify_header_self_contained.sh` · `verify_test_counts.sh` |
| **V7 回填 ADR-103 `AC 映射`** | ✅ pass | ADR-103 元数据已回填：`关联 change` → `openspec/changes/fabric-window-target-2026-12/`（归档后路径 `openspec/changes/archive/2026-12-29-fabric-window-target-2026-12/`）· `AC 映射` V1→AC-1 · V2→AC-2 · V3→AC-3 · V4→AC-4 · V5→AC-5 · V6→AC-6 · V7（回填动作）→ AC-7（占位「待立项/立项后回填」已消除） |

## 变异自证（判别力）

| # | 变异 | 结果 | 还原 |
|---|---|---|---|
| M1 | `decode` 未命中初值 `S` → `N`（`window_desc.h:123`） | 重建 `test_interconnect_scaffold` 后 `ctest` 失败 3 用例（`:191` 未命中、`:213` `miss == 3`、`:239` 未命中）⇒ 必红 | 还原 `S` + 重建 → `test_interconnect_scaffold` 复绿 |
| M2 | `WindowTable::target_valid` 恒 `return true` | `ctest -R ^test_interconnect_window_target_invalid_compile_fail$` → 失败（exit 8）⇒ 负例判别力成立 | 还原 → 该负例与 scaffold 复绿（2/2 Passed） |
| M3 | `verify_interconnect_window_guard.sh --self-test` 投毒 `window_overlap` `< a.size` → `<= a.size` | R2 必红断言成立（脚本 PASS 自证） | 脚本自动还原并复绿 |

## 遗留清扫

- 本次新增/修改行 `grep -inE 'TODO|FIXME|XXX|/tmp|CHWARN|printf|skip\('`：**0 命中**（`git diff -U0 | grep '^+'` 扫描）。
- 无注释掉的代码、无临时调试日志、无未替换 mock、无被 skip 的测试；临时构建日志落 `/tmp/opencode/`，不在仓库内。
- 范围外历史遗留未清理（保持不动）；无关未跟踪文件 `.rddf/reviews/ch-riscv-soc-arch-conflict-options-2026-12-23.md` 未纳入。

## 归档后复核（V6 后半 / V7）

- 归档目录：`openspec/changes/archive/2026-12-29-fabric-window-target-2026-12/`（`openspec archive` 已执行：`generic-interconnect-contract: update ~ 2 modified`）。
- 主 spec `openspec/specs/generic-interconnect-contract/spec.md`：两条 MODIFIED Requirement 各 1 命中；其 Scenario 数为 3 + 4 = 7（标题：写事务保持至写响应握手 / 未映射地址或运行期未支持 opcode 走显式 DECERR / 窗口守卫共享夹具双跑且单侧变异必红 / 能力不足的配置编译失败 / 缺失字段 tie 可追溯且变异必红 / ExtraHeader 哨兵逐位透传 / 运行期非法请求显式应答且不发总线事务）。
- 该文件内 `N==S` = 0 命中 · `N!=S` = 0 命中 · `interconnect-window-n-ne-s` = 0 命中（scope 限该文件）。
- `openspec/specs/ch-riscv-soc-mini/spec.md` 与 `stream-bus-product-line/spec.md` 相对基线 `49d885f8` 零 diff（专属 `N==S` 未触碰）。
- ADR-103 元数据回填见 V7 行。

## Critic 评审（第 1 轮 · `review_profile: build, plan, archive`）

- 结论：**APPROVE**（`mergeable: yes` · `scope_exceeded: false` · 0 BLOCKER · 0 SHOULD_FIX · 2 NITS）。
- NIT 处置：① `is_routed_window_map` 「仅 C 数组 map」注释——与 ADR-103 D1 / metis 边界-2 明文一致（本 change 不支持 `std::array` map），保持不动；② 新增未跟踪文件（`tests/compile_fail/interconnect_window_target_invalid.cpp`、本报告）在 P3 提交前按路径显式 `git add`。
- 评审建议执行：P2.5 通过后、P3 archive 前按门顺序终跑「全量重建 ⇒ `ctest -LE perf` ⇒ `verify_openspec_delta.sh`」；归档后做 7 Scenario / token 0 命中复核并回填 ADR-103 `AC 映射`（Task 9）。
