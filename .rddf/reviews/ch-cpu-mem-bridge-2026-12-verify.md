# 验收报告 —— `ch-cpu-mem-bridge-2026-12`

> **落点**：`.rddf/reviews/`（产品落点 · 由 verifier 角色层撰写）；**记账落点**：`.rddf/state/verifier/`（verdict cache + audit log + loop state）。

- **判定**：全部 AC **pass**（8/8）· `verification_state = passed` · `failed_acs = []`
- **实现锚点**：`openspec/ch-cpu-mem-bridge-2026-12` @ `40fc212bd3adfabba38b1325fa10bb18393a205c`
- **运行时间**：2026-12-21T15:07:30Z（by `rdd-verifier`）
- **已用轮次**：1 轮（无失败 ⇒ 无回环）

## 判据来源

1. `openspec/changes/ch-cpu-mem-bridge-2026-12/proposal.md` 的 `## Acceptance` 段（**8 条** A1–A8，逐字提取）
2. `docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md` D2 + V2（Accepted · 2026-12-21）
3. `.rddf/improvements/ch-cpu-mem-bridge-2026-12.md` 的「架构依据 / metis 结论 / Acceptance」（实施前置）

## 逐条判定

### AC-1 —— pass（confidence 0.9）

**AC 原文**：**A1 组件/端口/实例**：`ChCpuMemBridge` 在 `include/ch-cpu/core/mem_bridge.h`（namespace `ch::ch_cpu`）；

**推理**：AC-1 的每一条子要求均有实现落点与可复跑的工具证据（组件实现 + 组件级判据 + 登记/护栏输出），逐条比对后无缺口、无与 AC 文本的偏差。

**证据**：

- `Bash` — `grep -nE 'class ChCpuMemBridge|ChCpuBridgeDwPort|static_assert' include/ch-cpu/core/mem_bridge.h`
  - ⇒ class ChCpuMemBridge : public ch::Component @:59；__io 内 ChCpuBridgeDwPort<kWriteCapable,PDW> @:75（false 偏特化为空 ⇒ I 腿端口面无 DW）；4 条 static_assert（ch_cpu_sw_pow2_violation / ch_cpu_dw_width_violation / ch_cpu_idw_violation）
- `Bash` — `grep -n 'I 腿只读特化：\*\*写通道完全 tie 0\*\*' -A 12 include/ch-cpu/core/mem_bridge.h`
  - ⇒ :282-294 I 腿写通道 12 个叶子（wr_addr_* / wr_beat_*）全部 tie 0（含 payload）⇒ 字段契约表的 tie 值与实现一致
- `Bash` — `ctest --test-dir build -R test_ch_cpu_mem_bridge --output-on-failure`
  - ⇒ 5/5 通过：1 个双后端 target + 3 个 compile_fail（sw_non_pow2 / dw_mismatch / idw_zero）+ 1 个 positive_control；测试二进制 259 断言全绿
- `Bash` — `grep -n 'DUAL_BACKEND_TEST_PAIR(' -A 2 tests/test_ch_cpu_mem_bridge.cpp`
  - ⇒ 5 个双后端 pair：读路径 / 写路径 / norm·tag 回填 / 响应合流 / 两腿装配（BridgePairDut：I 腿只读 + D 腿读写各 1 实例 ⇒ 满足「每腿 1 实例 · 共 2」的装配断言）

### AC-2 —— pass（confidence 0.9）

**AC 原文**：**A2 映射表与真值**：D2 表逐字段成立；`norm` 与 `bad == (status != Okay)` 恒成立（含

**推理**：AC-2 的每一条子要求均有实现落点与可复跑的工具证据（组件实现 + 组件级判据 + 登记/护栏输出），逐条比对后无缺口、无与 AC 文本的偏差。

**证据**：

- `Bash` — `grep -n 'mapping table field-wise' tests/test_ch_cpu_mem_bridge.cpp + ctest`
  - ⇒ 逐字段映射用例 @:586（rd_req.addr/opcode/size/len/burst/id + wr_addr.* + wr_beat.data/wstrb/last + R.data/mask/status/bad/dst/opcode/last）+ ctest 259 断言全绿
- `Bash` — `grep -n 'norm() truth table' tests/test_ch_cpu_mem_bridge.cpp`
  - ⇒ norm() 真值表用例 @:673：ExOkay / Retry / Denied / SlaveErr 原样传递且 bad=1；corrupt=1&&resp=Okay⇒SlaveErr 由双后端 pair「norm/bad identity」覆盖
- `Bash` — `grep -c 'ChCpuMemBridge.slave' .rddf/checks/interconnect-adapter-field-contracts.md`
  - ⇒ 29 行 bridge 字段契约（转接 / 生成 / tie / 拒收逐条登记，含捕获测试名）

### AC-3 —— pass（confidence 0.9）

**AC 原文**：**A3 tag 回填与无 ID 路径**：R.tag 由锁存的 CPU tag 回填（不依赖下游 id；下游 id=0 的 AXI4-Lite 路径

**推理**：AC-3 的每一条子要求均有实现落点与可复跑的工具证据（组件实现 + 组件级判据 + 登记/护栏输出），逐条比对后无缺口、无与 AC 文本的偏差。

**证据**：

- `Bash` — `grep -n 'norm/bad identity + tag backfill' tests/test_ch_cpu_mem_bridge.cpp`
  - ⇒ 双后端 pair：下游 rd_beat_id=0（无 ID 协议路径）时 R.tag 仍等于桥锁存的请求 tag（=3）⇒ 不透传下游 id
- `Bash` — `grep -n 'IDW=1 tag wrap variant' tests/test_ch_cpu_mem_bridge.cpp`
  - ⇒ IDW=1 变体用例 @:1247：1-bit tag 回绕下 R.tag 回填仍正确（=1）

### AC-4 —— pass（confidence 0.9）

**AC 原文**：**A4 CPU-profile 从端契约**：A/DW 同拍/先后；early-DW 1 深槽；孤儿 DW（异 tag/非写 A/槽占又来 DW）

**推理**：AC-4 的每一条子要求均有实现落点与可复跑的工具证据（组件实现 + 组件级判据 + 登记/护栏输出），逐条比对后无缺口、无与 AC 文本的偏差。

**证据**：

- `Bash` — `grep -nE 'early-DW slot|orphan DW cases|slot orphan|mask consistency|DW last!=1|illegal opcode' tests/test_ch_cpu_mem_bridge.cpp`
  - ⇒ 从端契约用例齐备：early-DW 1 深槽 @:987 · 孤儿 DW（异 tag / 槽占 / 读在途）@:1022 · 槽孤儿（非写 A / 异 tag A 丢槽 + 脉冲）@:1120 · mask 一致性（读非全 1 / A.mask≠DW.mask / PutFull 非全 1）@:792 · DW last!=1 @:848 · 表外 opcode / len!=0 / last!=1 @:742
- `Bash` — `ctest --test-dir build -R test_ch_cpu_mem_bridge --output-on-failure`
  - ⇒ 上述用例全部通过（259 断言 0 失败）；违例路径均断言「不发事务 · 不等 R · opcode_err 单拍」

### AC-5 —— pass（confidence 0.9）

**AC 原文**：**A5 响应合流/失败形态**：读/写响应合流单一 R；同拍均到达 = 固定优先级 `rd_beat` 优先 + `wr_resp` 1 深保持

**推理**：AC-5 的每一条子要求均有实现落点与可复跑的工具证据（组件实现 + 组件级判据 + 登记/护栏输出），逐条比对后无缺口、无与 AC 文本的偏差。

**证据**：

- `Bash` — `grep -nE 'response merge|rd_beat.last!=1|reset clears state|write response in the last wr_beat' tests/test_ch_cpu_mem_bridge.cpp`
  - ⇒ 响应合流双后端 pair @:500（同拍 rd+wr ⇒ 读优先 + 写延后一拍）· rd_beat.last!=1 显式失败（SlaveErr/data=0/bad=1/锁存 tag + opcode_err）@:705 · 复位清空 @:1065 · 写响应与末拍 wr_beat 同拍到达不丢 @:880（ready 捕获窗口门控）
- `Bash` — `ctest --test-dir build -R test_ch_cpu_mem_bridge --output-on-failure`
  - ⇒ 全部通过（259 断言 0 失败）

### AC-6 —— pass（confidence 0.9）

**AC 原文**：**A6 字段契约表**：`.rddf/checks/interconnect-adapter-field-contracts.md` 增 `core:ch_cpu` 行

**推理**：AC-6 的每一条子要求均有实现落点与可复跑的工具证据（组件实现 + 组件级判据 + 登记/护栏输出），逐条比对后无缺口、无与 AC 文本的偏差。

**证据**：

- `Bash` — `bash scripts/verify_interconnect_field_contracts.sh`
  - ⇒ ✅ interconnect field contracts: PASS（R3 捕获测试名逐条命中 tests/test_ch_cpu*.cpp 的真实 TEST_CASE；扫描面已含 tests/test_ch_cpu_mem_bridge.cpp，无需扩脚本）
- `Bash` — `grep -c 'ChCpuMemBridge.slave' .rddf/checks/interconnect-adapter-field-contracts.md`
  - ⇒ 29 行（含 I 腿 tie 0 行 + ready 捕获窗口行 + 违例拒收行）

### AC-7 —— pass（confidence 0.9）

**AC 原文**：**A7 双后端与锚点**：组件级测试双后端 parity（interpreter + verilator，`verilator_e2e` 标签）；

**推理**：AC-7 的每一条子要求均有实现落点与可复跑的工具证据（组件实现 + 组件级判据 + 登记/护栏输出），逐条比对后无缺口、无与 AC 文本的偏差。

**证据**：

- `Bash` — `ctest --test-dir build -R '^test_ch_cpu_mem_bridge$' -V`
  - ⇒ VerilatorBackend 真实 dlopen libVtop.so（3 个不同模型）+ 「Simulator backend set to 'verilator'」⇒ 双后端 parity 真跑（含两腿装配 ⇒ I 腿只读变体也过产物面）
- `Bash` — `bash scripts/verify_test_counts.sh`
  - ⇒ CTEST_TOTAL（lib=360, riscv-mini=3, riscv-full=13 = 376）与 ctest -N 一致 ✓；VERILATOR_E2E_TOTAL 一致 ✓
- `Bash` — `bash scripts/verify_dual_backend_parity.sh`
  - ⇒ DUAL_BACKEND_PARITY_TOTAL=80 ✓ / PAIRS=377 ✓ 与 analyzer 一致（新增 1 文件 / +5 pair）

### AC-8 —— pass（confidence 0.9）

**AC 原文**：**A8 护栏/登记/零依赖**：`verify_ch_cpu_no_cpu_dep.sh`（主 + `--self-test`，含新 test target 的 `.d`

**推理**：AC-8 的每一条子要求均有实现落点与可复跑的工具证据（组件实现 + 组件级判据 + 登记/护栏输出），逐条比对后无缺口、无与 AC 文本的偏差。

**证据**：

- `Bash` — `for g in verify_ch_cpu_no_cpu_dep verify_header_self_contained verify_component_naming verify_port_naming verify_header_odr verify_public_api_visibility verify_interconnect_field_contracts verify_input_port_required_registry verify_rst_n_wiring verify_test_counts verify_dual_backend_parity verify_openspec_delta verify_openspec_purpose verify_roadmap_fragments verify_arch_ledger_residuals verify_guard_reachability verify_docs_links verify_agents_size verify_product_lines; do bash scripts/$g.sh; done`
  - ⇒ 19 条护栏全部 exit=0（含 verify_ch_cpu_no_cpu_dep ⇒ OK、verify_rst_n_wiring ⇒ OK、verify_input_port_required_registry ⇒ R1–R6 全绿、verify_test_counts ⇒ 锚点一致）
- `Bash` — `nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"`
  - ⇒ 全量构建：error 计数 = 0（唯一失败是 vendored verilator 的 bison m4sugar 路径（环境限制，见 plan Task 11 注记）⇒ 项目代码 0 error）
- `Bash` — `ctest --test-dir build -R '^test_ch_cpu$' + ./build/examples/ch-riscv-mini/tb_ch_riscv_mini`
  - ⇒ 既有 test_ch_cpu 100% 通过；示例 RESULT: checks=27 fails=0 ⇒ 零回归
- `Bash` — `grep -n 'ChCpuMemBridge' .rddf/checks/input-port-required-registry.md`
  - ⇒ rst_n 必需端口已登记（永久复位类 · 判别性用例 tests/test_ch_cpu_mem_bridge.cpp）⇒ verify_rst_n_wiring 认得该组件并判每用例驱动 rst_n

## 失败项与路由建议

- **失败项**：无（8/8 pass · `failed_acs = []`）。
- **路由**：无（`route = archive-ready`）⇒ 可进入 P3 归档门。

## 遗留清扫（本次范围内）

| 项 | 结果 | 证据 |
|---|---|---|
| TODO / FIXME / XXX / HACK | 0（新增代码内） | `git diff f46ad39e..40fc212b | grep -cE '^\+.*(TODO|FIXME|XXX|HACK)'` = 0 |
| 临时调试输出（printf / CHINFO / CHWARN / std::cout） | 0 | 同上 grep = 0 |
| 被 skip 的测试（SKIP） | 0 | `grep -cE 'SKIP\('` = 0 |
| 未替换的 mock / 半截实现 | 0 | 11 个任务全部勾选（`tasks.md` 11/11）· 无 TODO 标记 |
| 未使用端口（新增组件的输入口） | 全部显式驱动 | `verify_rst_n_wiring` OK · 测试夹具 `bridge_idle` 逐口拉值 |
| 未登记的公开 API 变更 | 无需登记（仅**新增**，未移除/改名） | `verify_public_api_visibility` exit=0 |
| 保护面零 diff | 成立 | `verify_ch_cpu_no_cpu_dep` OK（零 `include/cpu` 依赖）· 改动文件清单全在 ADR-098 D6 允许面 |
| 范围外遗留 | 仅记录不改 | 基线既有 `scripts/verify_example_only_headers.sh` 为红（65 条存量违规）⇒ 非本 change 引入 |

## 附：环境限制（非本 change 缺陷）

- worktree 内 vendored **verilator** 目标构建失败于本机 bison 的 m4sugar 查找（`/usr/share/bison/m4sugar/m4sugar.m4` 不存在 · 路径写死在本机 bison 二进制内 · `/usr/share` 不可写）⇒ **项目代码全量构建 0 error**（构建日志 `error:` 计数 = 0）⇒ 双后端判据复用主仓已构建的 verilator（测试内 `VerilatorBackend` 真实 dlopen `libVtop.so` 逐拍比对 ⇒ 判别力未受影响）。
