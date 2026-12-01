# 验收报告：`axi-tcm-slave-rst-n-2026-12`

> **角色**：builder 的固定审查者 = verifier（角色内建，按「verifier 产出契约」执行）
> **轮次**：**1 / 3**
> **判据来源（按优先级）**：① 用户本次口令「选择 A 推进」= 交付 rst_n 并归档；
> ② `openspec/changes/axi-tcm-slave-rst-n-2026-12/proposal.md` 的 `## 验收标准`（AC1–AC10）；
> ③ 本 change 的 commit `344c3b2` 承诺的行为；④ ADR-084 D3 / §2.2 的 Verification 要求。

---

## 1. 逐条判定

| AC | 判定 | 工具证据 |
|---|---|---|
| **AC1** 端口 + 9 个复位 pattern | ✅ PASS | `grep -c 'ch_reg<'` = **9**；`grep 'select(!io()\.rst_n,'` 排除注释后 = **9**；`ch_in<ch_bool> rst_n;` 在 `tcm_axi_slave.h:88` |
| **AC2** 写事务中途复位 + 释放后可用 | ✅ PASS | `./build/tests/test_tcm_axi_slave` ⇒ **56 断言 / 6 用例全绿**（新增用例断言 `bvalid` 撤销 / `aw_ready` 恢复 / `w_ready` 拉高，双后端各 1 次） |
| **AC3** 全实例化点驱动 + `verify_rst_n_wiring` | ✅ PASS | `rv32i_core_top.h:315` `dslave.io().rst_n <<= !io().ext_rst;` · `test_tcm_axi_slave.cpp:108` wrapper 透传；`verify_rst_n_wiring.sh` **PASS**（`rst_n wiring OK`）；护栏 R4 PASS；提交后 `verify_input_port_additions.sh` 列出 **1 端口 / 2 实例化点**，两点均「内部驱动 / 驱动（TB）」 |
| **AC4** 登记齐备 | ✅ PASS | `input-port-required-registry.md:32` 有 `TcmAxiSlave`/`rst_n` 行；`public-api-surface.md` **:157**（新增公开符号）与 **:111**（行为变更）各 1 行 |
| **AC5** 新护栏 + `--self-test` + guard-reachability | ✅ PASS | `verify_tcm_axi_slave_rst_n.sh` PASS；`--self-test` **四投毒全部转红 · 基线复绿**；`verify_guard_reachability.sh` PASS（引用 **64** · 双向 1:1）+ `--self-test` 六投毒绿 |
| **AC6** delta 门 + spec 校验 | ✅ PASS | `verify_openspec_delta.sh axi-tcm-slave-rst-n-2026-12` **R1–R4 全绿**（R4 检查 8 个 bash 块）；`openspec validate axi-tcm-slave-rst-n-2026-12` ⇒ **valid**（1 条 WARNING：Requirement >500 字符，与主 spec 既有同类条目同形态，非红项） |
| **AC7** 锚点 | ✅ PASS | `verify_dual_backend_parity.sh`：`TOTAL (68) matches` / `PAIRS (311) matches`；`verify_test_counts.sh` 口径打印一致；`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` 未改 |
| **AC8** mini 线 / 产物级回归 | ✅ PASS（带边界注记，见 §2） | 金丝雀 `test_rv32i_soc_dual_parity` ctest 通过（`store_cycles` **无漂移**）；`tb_rv32i_soc` ⇒ `RESULT: checks=24 fails=0`；`rv32i_rtl_sim_env.sh` **PASS**（flat + hier 各 24/0）；`verify_rv32i_official_rtl.sh` **PASS=10 FAIL=0** |
| **AC9** 变异判别力 | ✅ PASS | M-c（抽 `b_valid` 复位 pattern）⇒ **红**（2 failed / 48 of 50）⇒ 还原 + **重建** ⇒ 绿（56 断言）；S1–S4 护栏四投毒各自必红（其中 S2 在修判据前**恒绿**，见 §3） |
| **AC10** 诚实边界 | ✅ PASS | `design.md` §5.2（复位沿上生效 / 不复位 TCM 内容 / 不含 mux / `ext_rst` 极性）与 §5.1（读侧无残留、TCM 不被误写）；roadmap C-B3 前置段已写明**装配义务不变** |

## 2. AC8 的边界注记（**唯一非「干净全绿」项，如实登记**）

`ctest -LE perf`（`build/` 下，276 项）结果 **275/276**，唯一红：

```
15 - test_rv32i_official_suite_g3 (Timeout)     # TIMEOUT=300
```

**判定 = 环境负载导致的偶发超时，非本批实现回归。** 三条证据：

| # | 证据 | 数据 |
|---|---|---|
| ① | 基线 worktree（`8949540`，同编译器 `g++-14` / Release）单跑同一二进制 | **202 s** 通过（22 断言 / 11 用例） |
| ② | 本批工作树单跑 | **204 s** 通过 ⇒ 相对基线 **+1%** |
| ③ | 本批工作树经 `ctest -R '^test_rv32i_official_suite_g3$'` 单跑 | **202.76 s ⇒ 100% passed**（复绿） |

负载侧证据：本次 `ctest` 总耗时 **3329 s**（历史 ≈2430 s）；运行期间 load 15min 均值 **3.55**。

**为什么不判 `ac-fail` / `blocked`**：判据实质是「mini 线 / 产物级**回归无漂移**」，
四条子判据全绿；那条红既非「本 change 引入的失败」（单跑绿 + 基线耗时对比平），
也不是「取证不可用」（多次取证均可用且为绿）⇒ 归为**环境 flaky**，不路由回 build。

**残余风险（交后续裁决，不在本批改）**：`test_rv32i_official_suite_g3` 的
`TIMEOUT=300` 相对实测 202–204 s 余量仅 **~32%**，高负载下会再红。
建议另立小项把该 target 的 TIMEOUT 抬到 600（**本 change 不动共享 CMake 配置**）。

## 3. 本批修掉的一个「判据自身缺陷」（审查中发现）

首版 `verify_tcm_axi_slave_rst_n.sh` 的 R2 用 `grep -c 'select(!io().rst_n,'` 计**行数**，
而头文件**注释**里就有一行同型文本 ⇒ 计数 10（真 pattern 9）⇒ 抽掉任一 pattern 后
`9 ≥ 9` 仍绿 ⇒ **投毒 2 恒绿**（首轮 `--self-test` 实测抓到）。
修法 = 计数前排除注释行（`grep -vE '^[[:space:]]*//'`）。修后 9/9、四投毒全红。
⇒ 已留档在 `design.md` §6.1，作为「护栏必须 `--self-test` 自证」的实证。

## 4. 遗留清扫（本次范围内的 6 类）

| 类别 | 结果 | 取证 |
|---|---|---|
| TODO / FIXME / 半截实现 | **无** | `git diff 8949540..HEAD` 的 `+` 行中仅有 `mktemp` 模板 `XXXXXX`（非 TODO） |
| 注释掉的代码 | **无** | 匹配 `^\+\s*//\s*(if|for|while|return|ch_\|io\()` = 0 行 |
| 临时调试日志 | **无** | `printf` 命中仅为护栏脚本的颜色函数（`green()` / `red()`），非调试输出 |
| 被 skip 的测试 | **无** | `SKIP` / `.skip` / `WARN(` = 0 行 |
| 未替换的 mock / stub | **无** | `mock|Mock|fake|Fake|stub|Stub` = 0 行 |
| 临时 fallback 分支 | **无** | 本批只加复位分支，无临时代码 |

**范围外（只记录、不清理）**：`test_rv32i_official_suite_g3` 的 TIMEOUT 余量不足（见 §2 残余风险）；
roadmap 原文「不另立 change」的偏离已按用户裁决 A 执行并登记在 roadmap 同段。

## 5. 结论

**PASS（轮次 1/3）** —— AC1–AC10 全部满足，其中 AC8 带 §2 的边界注记（环境 flaky，非回归）。
无失败项需要路由回 build；两条残余风险（TIMEOUT 余量、mux 装配义务）均已在对应载体落字。
