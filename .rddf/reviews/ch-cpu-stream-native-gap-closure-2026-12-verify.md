# 验收报告 — ch-cpu-stream-native-gap-closure-2026-12

- 日期：2026-12-21
- 验收人：build/builder 会话（角色内建 verifier 环节）
- 判据来源（优先级序）：
  1. 用户 2026-12-21 指令：「切 planner 做 收口 ch-cpu 首期未闭合项 和簿记补齐」→ 切 builder 继续推进
  2. `openspec/changes/ch-cpu-stream-native-gap-closure-2026-12/proposal.md` §Acceptance A1–A8
  3. `.rddf/improvements/ch-cpu-stream-native-gap-closure-2026-12.md` §设计前置（R-A1..R-A8）
  4. 行为权威 = ADR-096（D3/D4/D5 L1/D7 R6/R7 · V3/V7）；分层权威 = ADR-097
- 基线：`.rddf/reviews/ch-cpu-isa-independent-core-2026-12-baseline.md`（commit `ddf2aea1`，
  24 TEST_CASE / 1130 断言；verify 报告的「21 cases / 295 assertions」为陈旧数字已订正）
- 已用轮次：第 1 轮
- 实现分支 / worktree：`openspec/ch-cpu-stream-native-gap-closure-2026-12` ·
  `.rddf/wt/ch-cpu-stream-native-gap-closure-2026-12`

## 逐条判定

### A1 early-DW 暂存槽 + 孤儿 DW 观测脉冲（D7 R6）— PASS

| 判据 | 证据 |
|---|---|
| slave 模型 R-A1 语义（可定向驱动 · per-leg 1 深槽 · 同 tag 配对 · Get/异 tag 丢弃 + 1 拍脉冲 · 槽满丢新 + 脉冲 · `rst_n=0` 清空 + 脉冲屏蔽） | `tests/ch_cpu_tb.h` `SlaveState::{begin_cycle,reset_state,on_dw_accept,on_a_accept,mark_orphan_dw}`；`examples/ch-riscv-mini/tb_ch_riscv_mini.cpp` `Slave::{...}` 同语义。判别性用例：`tests/test_ch_cpu.cpp` `TEST_CASE("ch-cpu V3 slave 模型: early-DW 暂存槽 + 孤儿 DW 单拍脉冲（D7 R6）")` 5 组场景（配对提交 / 异 tag A / 非写 Get / 槽满 / 复位清空）全绿 |
| 脉冲宽度 = 1 拍断言 | 同用例：`s.orphan_dw_pulse` 在 `begin_cycle()` 后清零；`REQUIRE(!s.orphan_dw_pulse)` 下一拍断言；`orphan_dw_tags` / `orphan_dw_count` 记录丢弃标签与次数 |
| 不阻塞后续合法请求 | 同用例：异 tag A 丢弃后 `pending[1].active && tag==6`、随后 DW tag6 配对提交断言 `read_word == 0x12345678` |
| 示例 TB 同步具备语义 + ≥1 条判别断言 | `tb_ch_riscv_mini.cpp` 直驱 `Slave ms` 断言 7 条（锁存/配对提交/清槽/孤儿脉冲/不写错地址/单拍/复位清空）+ `RESULT: checks=27 fails=0` |

### A2 `len!=0` / `last!=1` 运行期闭集拒收（D5 L1）— PASS

| 判据 | 证据 |
|---|---|
| `ChCpuAdapter::slave_forward_out` 返回 `ch_bool` 拒收（`a.len!=0 \|\| !a.last \|\| !dw.last`，`R.last` 不纳入） | `include/ch-cpu/core/channel_adapter.h::slave_forward_out`（`len_ok & a.last & dw.last` → `frame_ok`；返回 `!frame_ok`） |
| 拒收时 `s.a_valid`/`s.dw_valid` 门控为 0 | 同文件：`s.a_valid <<= a.valid & frame_ok;` `s.dw_valid <<= dw.valid & frame_ok;` |
| 负例 + 正例对照 | `tests/test_ch_cpu.cpp` `TEST_CASE("ch-cpu V3 adapter 闭集拒收: len!=0 / last!=1 不发起事务（D5 L1）")`：正例 `len=0,last=1` 通过；负例 `A.len=1`、`A.len=0xFF`、`A.last=0`、`DW.last=0` 均 `reject=1` 且 `a_valid/dw_valid=0`；拒收后正例恢复；表外 opcode + 非法 len/last 同拍两观测位都置位 |
| 端口面字段集零变化 | `git diff HEAD -- include/ch-cpu/core/channel_profile.h` 为空（`ChCpuMasterPorts`/`ChCpuSlavePorts` 未改） |
| 既有 master 生成侧 `len=0`/`last=1` 断言保持 | 既有 `TEST_CASE("ch-cpu V2 adapter 字段契约…")` 全绿（含 `out_a_len == 0`、`out_a_last == 1`、`out_dw_last == 1`） |
| 字段契约登记 | `.rddf/checks/interconnect-adapter-field-contracts.md` 新增 2 行（`ChCpuAdapter.slave` len/last 拒收，绑定 `ch-cpu V3 adapter 闭集拒收`）；`verify_interconnect_field_contracts.sh` PASS |

### A3 半笔写 + 复位 / tag 回绕上界用例（D4/R3）— PASS

| 判据 | 证据 |
|---|---|
| TB slave 在 `rst_n=0` 清 `inflight`/响应队列/暂存槽 | `ChCpuTb::reset()` 调 `slave.reset_state()`（清 `pending[2]`/`rsp[2]`/`early[2]`）+ 清 `req`/ready/`driven_r_leg`；断言见 `TEST_CASE("ch-cpu V3 半笔写复位：A 已握手无 DW → 复位 → 新写（D4/R3）")`（复位后 `pending/rsp/early` 均空） |
| 「A 已握手 → 无 DW → 复位 → 新写」用例：旧地址未写、新地址=新数据、新 tag 续号、不死锁 | 同用例：旧地址哨兵 `0xDEADBEEF` 保持；`kDBase+0x24 == 0x77`；`new_tag == (half_tag+1)%16`；`run(200)` 完成 |
| 「多次未排空中途复位」+ 上界可证伪断言 | `TEST_CASE("ch-cpu V3 复位后陈旧 R（旧 tag）被丢弃 + r_ready 恒 1（D4/R3）")`：旧 tag 响应对 `d_m.r_valid` 呈现一拍被排空（`rsp[1].empty()`）、`data_err==0`、`d_m.r_ready==1`、新写 `kDBase+0x40 == 0x5A`、`new_tag == (old_tag+1)%16` |
| `next_tag` 初值 1 / 不随 `rst_n` 清零的既有判据保持 | 既有 `TEST_CASE("ch-cpu V3 取指腿: tag 序列（R3）…")` 保持全绿（1..15,0 序列） |
| tag 编码维持现状 + design 记录差异 | `git diff HEAD` 未改 `data_unit.h`/`fetch_unit.h`；`design.md` §4 记录 `1..15,0` 与 ADR-096 R3 公式差异（不改 ADR 正文） |

### A4 `valid` 不组合依赖 `ready` 的机判（D3/V3）— PASS

| 判据 | 证据 |
|---|---|
| lnode 组合 fanin 遍历（遇 `type_reg`/`type_mem` 停；`type_input` 穿透 driver） | `tests/test_ch_cpu.cpp` `collect_comb_inputs()` / `valid_fanin_hits_any()`（匿名命名空间） |
| 覆盖节点清单 | `TEST_CASE("ch-cpu V3 valid 不组合依赖 ready：lnode 组合 fanin 判据（D3）")`：`ChIfStage`/`ChIdStage`/`ChExStage`/`ChMemStage` `out.valid`；`ChFetchUnit` `a_out.valid`/`out.valid`；`ChDataUnit` `a_out.valid`/`dw_out.valid`；`ChCpuCore` `i_a.valid`/`d_a.valid`/`d_dw.valid`；`AdapterValidDut` `o_a_valid`/`o_dw_valid`（`r.valid` 不纳入） |
| 非空遍历证明 | 首节点 `collect_comb_inputs` 结果 `REQUIRE(!ins.empty())`（判据不是空转） |
| 负例投毒必红 | `BadValidDut`（`valid = a & b_ready`）⇒ `valid_fanin_hits_any == true`，输出 `valid_not_depend_ready: negative_control PASS`；正例输出 `positive_controls PASS` |
| 不新建 guard 脚本 | `git status` 无新增 `scripts/verify_*` |

### A5 R7 共享 RAM 单拍 R 仲裁（D7 R7）— PASS

| 判据 | 证据 |
|---|---|
| slave 模型跨腿全局 accept seq + 每拍至多驱动 1 腿 `r_valid` + 写 R 序位 = A 接受时刻 + `sample()` 绑定实际驱动 | `tests/ch_cpu_tb.h`：`SlaveState::next_accept_seq`、`Response.seq`、`CommitWrite`/`on_a_accept` 分配 seq、`ChCpuTb::drive()` 跨腿取最小 seq 单腿驱动、`sample()` 只对 `driven_r_leg` 出队记 `served_events`；示例 TB 同型 |
| 逐拍用例：I+D 同 valid ⇒ I `a_ready=1`/D `a_ready=0`；下一拍 D `a_ready=1`；写事务在途 ⇒ DW 优先 | `TEST_CASE("ch-cpu V3 共享 RAM 仲裁直驱: N/N+1 拍 ready + 每拍 ≤1 R + 返回序 = accept 全序")` 直驱 `compute_ready()` 断言块 |
| 驱动 `r_valid` 腿数逐拍 ≤1 + 返回序 = accept 全序 | 同用例运行时循环：每拍 `iv + dv <= 1`；`served_events.seq` 严格递增且匹配 `accepts` 对应 `leg`/`tag` |
| 并发 I/D 功能断言保持（不写固定拍数） | 既有 `TEST_CASE("ch-cpu V3 共享 RAM 仲裁：I 腿固定优先 + 逐拍不冲突 + R 按接受顺序")` 全绿 |
| 示例 TB 同步 | `tb_ch_riscv_mini.cpp` 单 R 仲裁 + `r_single_per_cycle` / `served_seqs` 单调 断言 → `RESULT: checks=27 fails=0` |

### A6 登记 / 文档收口（R-A6）— PASS

| 判据 | 证据 |
|---|---|
| registry 非解析小节「设计豁免（无 `rst_n` 端口）」含 `ChCpuRegfile` + 依据 + 现状测试指针 | `.rddf/checks/input-port-required-registry.md` 新增 §「设计豁免（无 `rst_n` 端口 · 非解析段）」；`verify_input_port_required_registry.sh`（主 + `--self-test`）PASS |
| `AGENTS.md` 新增「首期补充边界（非 D5）」+ 已知缺口逐条勾销（每条映射可运行判据） | `include/ch-cpu/AGENTS.md`：§「已知缺口」逐条 ✅ + 指向用例；新 §「首期补充边界（非 D5）」记 `ChCpuRegfile` 豁免 / `opcode_err` tie 0 / tag 实际值域 |
| KNOWN LIMITATIONS 表逐字未改 | `git diff HEAD -- include/ch-cpu/AGENTS.md` 不含 KNOWN LIMITATIONS 表变更（diff 仅已知缺口段 + 新小节） |
| `ChCpuCore::opcode_err` 恒 0 边界说明落盘 | 同新小节 bullet |
| 无 spec delta | 未新增/修改 `openspec/specs/**`；`verify_openspec_delta.sh` 语义不变（PASS） |

### A7 行为零变化 / 保护面零 diff（R-A7）— PASS

| 判据 | 证据 |
|---|---|
| 保护面零 diff | `git diff --name-only HEAD -- include/cpu include/axi4 include/interconnect src include/chlib include/core include/bundle include/utils examples/riscv-mini/tests/riscv-tests` → 空 |
| ADR-096/097 正文零 diff | `git diff --name-only HEAD -- docs/adr/ADR-096-ch-cpu-stream-native-packet-channel.md docs/adr/ADR-097-ch-cpu-isa-independent-microarchitecture-core.md` → 空 |
| `test_ch_cpu` 既有 24 用例保持 + 新增用例 | `All tests passed (1594 assertions in 30 test cases)`（24 既有 + 6 新增） |
| 官方 riscv-tests 40 镜像 cycles/retired 与基线逐值相等 | 8 片 rc=0；41 条 `cycles`/`retired`/`tohost` 记录逐值比 baseline（`...baseline.md`）**diffs=0**（40 镜像 + g1 负向对照） |
| `tb_ch_riscv_mini` | `RESULT: checks=27 fails=0` |
| 计数锚点不变 | `BUILD_DIR=<主仓 build> bash scripts/verify_test_counts.sh` PASS（`CTEST_TOTAL` lib=355/mini=3/full=13；`non-perf 360`、`tests/test_*.cpp 196`、main 54 一致；无新增 ctest target） |

### A8 构建与护栏绿 — PASS

| 判据 | 证据 |
|---|---|
| 全量构建 0 error | `nice -n 10 cmake --build build -j"$(build-budget)"`（worktree，`-DBUILD_VERILATOR=OFF` 因 worktree 无 verilator submodule）→ 见下方「全量回归」 |
| 护栏 | `verify_ch_cpu_no_cpu_dep`（主 + `--self-test`）、`verify_examples_ch_cpu_emit`、`verify_rst_n_wiring`、`verify_input_port_required_registry`（主 + `--self-test`）、`verify_port_naming`、`verify_test_counts`、`verify_openspec_delta`、`verify_docs_links`、`verify_interconnect_field_contracts`、`verify_interconnect_protocol_isolation`、`verify_header_self_contained` 全 PASS |

## 全量回归

- 全量构建：`nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"`
  （worktree；`cmake -B build -DBUILD_VERILATOR=OFF -DCMAKE_BUILD_TYPE=Release`）⇒ **rc=0**
  （100% 全部 target 构建成功，0 error；worktree 无 verilator submodule ⇒ `BUILD_VERILATOR=OFF`；
  `libVtop` 相关测试目标仍正常构建，verilator 二进制相关仅属 external 子模块未建，本 change 未触及）。
- `./build/tests/test_ch_cpu`：`All tests passed (1594 assertions in 30 test cases)`。
- `./build/examples/ch-riscv-mini/tb_ch_riscv_mini`：`RESULT: checks=27 fails=0`。
- 官方 riscv-tests 8 片（`./build/tests/test_ch_cpu_official_g1..g8 -s`）：8/8 rc=0；
  41 条 `cycles`/`retired`/`tohost` 与基线逐值相等（diffs=0）。

## 遗留清扫

| 项 | 结果 |
|---|---|
| TODO / FIXME / XXX / HACK | `grep -rn` 改动文件 → 无 |
| 临时调试日志 / `printf` / `std::cout` | 新增仅显式 PASS/FAIL 判据输出（`valid_not_depend_ready: positive_controls PASS` / `negative_control PASS`）；示例 `FAIL:` 既有 |
| 注释掉的代码 | 无 |
| 被 skip / disabled 的测试 | 无 |
| 未替换的 mock / 临时 fallback | 无 |
| 半截实现 | 无：R-A1..R-A8 全部落点见上表 |

## 既有遗留（非本 change 引入，记录不修）

- `verify_address_map_single_truth.sh`：examples 侧 `kDma`/`kUart`/`kMmio*` 陈旧条目（与本 change 无关，未触及）；
- `verify_public_api_visibility.sh`：两个旧归档 change 缺 `## 用户可见变更` 段（既有）。
- 本 change 无 spec delta ⇒ 未跑 `openspec validate --specs`（无 spec 变动）。

## 路由建议

- A1–A8 全部满足 ⇒ 无 `implementation_gap` / `proposal_drift`；可进入 P2.5 / 归档。
