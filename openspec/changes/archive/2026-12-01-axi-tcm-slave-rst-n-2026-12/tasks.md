# Tasks: `TcmAxiSlave` 的**低有效复位**（D-4′ 硬前置）

> **BASELINE** = `8949540`（change 创建时的真实父提交：C-B1′ 回填）
> **禁令（越界即返工）**：不做 2:1 mux（C-B3 本体）/ 不改 `DataTCM` / 不改 `d_cache_sync.h` /
> 不改 `axi_dma.h` / 不改读侧 `r_pending` 置位条件 / 不加 ID 路由与 burst 校验 /
> 不重基线 mini 线 golden（漂移 ⇒ **停批交用户裁**）。
> **偏离登记**：roadmap §3.5 原文「建议作为 C-B3 的第一批（不另立 change）」——
> 因 C-B3 被 C-B2 归档阻塞，本项另立独立 change；roadmap 的 C-B3 前置段已改为指向本 change（T7.3）。

## 1. T1 —— 代码（AC1）

- [x] T1.1 `include/axi4/tcm_axi_slave.h` 加 `ch_in<ch_bool> rst_n`（低有效 · 时钟沿生效）
- [x] T1.2 读侧 5 个状态寄存器改 `select(!io().rst_n, <init>, ...)`（复位最外层）
- [x] T1.3 写侧 4 个状态寄存器（含 `b_valid`）同形态
- [x] T1.4 `examples/riscv-mini/src/rv32i_core_top.h` 接线：`dslave.io().rst_n <<= !io().ext_rst;`

## 2. T2 —— 测试（AC2 / AC3）

- [x] T2.1 测试 DUT wrapper 加 `rst_n` 端口并透传 `slave.io().rst_n <<= io().rst_n;`
- [x] T2.2 2 个既有用例补 `sim.set_input_value(io.rst_n, 1)` 默认态
- [x] T2.3 新增双后端用例：写事务中途复位 ⇒ `bvalid` 撤销 + `aw_ready` 恢复；释放后新 AW + `w_ready` 拉高
- [x] T2.4 `./build/tests/test_tcm_axi_slave` 绿（**56 断言 / 6 用例**）

## 3. T3 —— spec delta（AC6）

- [x] T3.1 `specs/axi4-full-slave-burst/spec.md` 写 **ADDED ×1**（`TcmAxiSlave` 低有效复位 + 4 Scenario）
- [x] T3.2 delta 门 ⇒ **4 条全绿**（R4 检查了 8 个 bash 块）

```bash
bash scripts/verify_openspec_delta.sh axi-tcm-slave-rst-n-2026-12
```

- [x] T3.3 `openspec validate axi-tcm-slave-rst-n-2026-12` ⇒ **valid**，仅 1 条
      WARNING（Requirement 正文 > 500 字符 —— 与主 spec 既有同类条目形态一致，非红项）

```bash
openspec validate axi-tcm-slave-rst-n-2026-12
```

## 4. T4 —— 护栏（AC5）

- [x] T4.1 `scripts/verify_tcm_axi_slave_rst_n.sh`（R1 端口 / R2 复位 pattern / R3 登记表 / R4 全实例化点驱动 + `--self-test`）
- [x] T4.2 `chmod 755` 入库位
- [x] T4.3 `ci.yml` 加 2 个 step（主跑 + `--self-test`，**无条件执行**）
- [x] T4.4 登记表由 `--render` 重生成（**禁手改**）

```bash
scripts/verify_guard_reachability.sh --render
```

- [x] T4.5 两条自检（**PASS**：护栏 R1–R4 绿 + 四投毒全红；guard-reachability 引用=64 · 双向 1:1 绿 · 六投毒自检绿）：

```bash
scripts/verify_tcm_axi_slave_rst_n.sh
scripts/verify_tcm_axi_slave_rst_n.sh --self-test
scripts/verify_guard_reachability.sh
```

## 5. T5 —— 登记面（AC4）

- [x] T5.1 `.rddf/checks/input-port-required-registry.md` 加 `TcmAxiSlave` / `rst_n` 行
- [x] T5.2 `.rddf/checks/public-api-surface.md` 的「新增公开符号」+「行为变更」各 1 行
- [x] T5.3 复核 `verify_rst_n_wiring.sh`（per-test-case + wrapper 透传）

```bash
bash scripts/verify_rst_n_wiring.sh
```

- [x] T5.4 提交后复核 `verify_input_port_additions.sh` ⇒ 列出 **1 个新增输入端口 / 2 个实例化点**（`rv32i_core_top.h:186` 内部驱动 · `tests/test_tcm_axi_slave.cpp:82` 内部驱动/TB）

```bash
bash scripts/verify_input_port_additions.sh
```

## 6. T6 —— 文档与锚点（AC7）

- [x] T6.1 `include/axi4/AGENTS.md`：`tcm_axi_slave.h` 的复位面（`rst_n` + 9 pattern）
- [x] T6.2 `docs/CHANGELOG.md` 一行
- [x] T6.3 根 `AGENTS.md`：`DUAL_BACKEND_PARITY_PAIRS` **310 → 311**
- [x] T6.4 锚点复核（**PARITY_PAIRS 311 匹配** · test_counts 口径打印一致 · public_api PASS · agents_size 52 KiB · docs_links PASS）：

```bash
bash scripts/verify_dual_backend_parity.sh
bash scripts/verify_test_counts.sh
bash scripts/verify_public_api_visibility.sh
```

## 7. T7 —— 回归（AC8）

- [x] T7.1 全量重建（**0 error**；本批 3 个改动文件 0 warning —— 输出里的 `-Wnonnull-compare` 全来自既有 `logger.h`）
- [x] T7.2 `ctest -LE perf`：**275/276**。唯一红 = `test_rv32i_official_suite_g3` **Timeout**（`TIMEOUT=300`）
      ⇒ **判定 = 环境负载导致的偶发，非本批回归**，证据三条：
      ① 基线 worktree（`8949540`，同编译器 Release）单跑 **202 s** ⇒ 本批单跑 **204 s**（增量 ≈1%）；
      ② `ctest -R '^test_rv32i_official_suite_g3$'` 单跑 **202.76 s ⇒ 100% passed**（复绿）；
      ③ 本次 ctest 总耗时 3329 s（历史 ≈2430 s）· 开机 load 15min 均值 3.55 ⇒ 当时机器明显更慢。
      ⚠️ **不在本批改 `TIMEOUT`**（超出 scope）⇒ 该测试余量仅 ~32% 记为已知边界，交验收报告与后续裁决。
- [x] T7.3 `test_rv32i_soc_dual_parity`（`store_cycles == 5u` 金丝雀）⇒ **ctest 里通过**（275/276 里未失败项），**无漂移**
- [x] T7.4 `tb_rv32i_soc` ⇒ **`RESULT: checks=24 fails=0`**
- [x] T7.5 产物级两条 ⇒ `rv32i_rtl_sim_env.sh` **PASS**（flat + hier 各 `checks=24 fails=0`）·
      `verify_rv32i_official_rtl.sh` **PASS=10 FAIL=0**（flat 8 + hier 2）

```bash
bash scripts/rv32i_rtl_sim_env.sh
bash scripts/verify_rv32i_official_rtl.sh
```

- [x] T7.6 roadmap 同步（C-B3 前置段已加「缺口已关闭 + 偏离登记 + 装配义务不变」）：C-B3 前置段的 `rst_n` 缺口改为「已由本 change 关闭」（含偏离登记）

## 8. T8 —— 变异（AC9）

- [x] T8.1 M-c：抽掉 `b_valid` 复位 pattern ⇒ **红**（2 failed / 48 of 50）⇒ 还原 + 重建 ⇒ 绿
- [x] T8.2 S1–S4：护栏四投毒各自必红（含修 R2 注释行缺陷前后的对照留档）

## 9. T9 —— 收口

- [x] T9.1 提交 `344c3b2`（1 批 · 17 文件 · 逐路径 `git add`）
- [x] T9.2 **验收 PASS（轮次 1/3）** · 报告落 `.rddf/reviews/axi-tcm-slave-rst-n-2026-12-verify.md`
      （AC1–AC10 全过；AC8 带边界注记 = g3 超时属环境 flaky，基线 202 s / 本批 204 s / ctest 单跑 202.76 s 复绿）
- [x] T9.3 **归档完成**（2026-12-01）⇒ `openspec/changes/archive/2026-12-01-axi-tcm-slave-rst-n-2026-12`；
      主 spec `axi4-full-slave-burst` **330 → 378 行**（`+1` requirement · 4 Scenario）
- [x] T9.4 回填：roadmap C-B3 前置段（已写「缺口已关闭」+ 偏离登记）· `docs/CHANGELOG.md` 条目已随 `344c3b2` 落地 ·
      本 change 无 improvement 草稿（按裁决 A 直接从 roadmap 立项）⇒ 索引无变更
