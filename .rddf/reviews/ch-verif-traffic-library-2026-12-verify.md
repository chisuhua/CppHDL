# 验收报告 · `ch-verif-traffic-library-2026-12`

- 判据来源：`openspec/changes/ch-verif-traffic-library-2026-12/proposal.md` 的 `## Acceptance` 段（AC-1..AC-14，`ac_fingerprint=6e9d4d18bb48b3acc43db326b189503cd0f850c8b90c5b742d8c0b7e9bdcd77c`）
- 实现锚点：分支 `openspec/ch-verif-traffic-library-2026-12` tip `8c435a2c7fe6465a3dbb8177b4b64b506eb65a09`（首轮实现 `973c3b27` + 本轮 gap 修复 `8c435a2c`）
- verdict cache：`.rddf/state/verifier/.ac-verdict-ch-verif-traffic-library-2026-12.json`（schema v3 · `verification_state=passed` · `failed_acs=[]`）
- 已用轮次：循环 1/3（跑 2 轮验证：轮 1 AC-7 `implementation_gap` → 回 builder 补测 → 轮 2 全 PASS）

## 逐条判定

| AC | 判定 | 置信 | 证据摘要 |
|---|---|---|---|
| AC-1 (V1) | pass | 0.90 | 宽度 `static_assert`（70/80/64/64 约束）+ 两角色 `is_same_v` 绑定；4 位宽负例 TU + 正例 + 误绑负例；`ctest -R ch_verif` 12/12；库头顶部角色↔端口束视角映射 + `include/ch-verif/AGENTS.md` 视角对照表 |
| AC-2 (V2) | pass | 0.95 | 内部驱动口/重复绑定 ⇒ `binding_error`（`std::logic_error`）；空闲值逐叶表（5 个 `*_ready=1`、`valid=0`、`wr_beat_last=1`）；`direct_*`/`rst_n` 由 harness 驱动，soc 场景用 RegBlock 写副作用触发一次 `direct_we` 并读回 `0xCAFE0001` |
| AC-3 (V3) | pass | 0.95 | Driver 返回 resp/反压/逐拍 resp·corrupt/last 与拍数/id 回显/写通道双 valid 独立握手（W 先于 AW）/`protocol_error` 含端口前缀+事务描述+expected/actual/超时异常/同方向二次 submit 排队；双后端 12/12 |
| AC-4 (V4) | pass | 0.93 | 稀疏字节存储 + preload/peek、wstrb 选字节无 RMW、`beat_addr` INCR/FIXED、字节道公式、len+1 拍末拍 last、保持型 wr_resp、反压保持、`wstrb=0`、默认 `SlaveErr` 判定（注入优先）、复位保留存储、len=255 边界；双后端 12/12 |
| AC-5 (V5) | pass | 0.90 | 桥 `norm` / cache 失效重发成对 `corrupt=0/1` 用例；evidence 表 V5 两行投毒 rc=2 → 还原 rc=0 |
| AC-6 (V6) | pass | 0.95 | `verify_ch_verif_oracle_whitelist.sh` main rc=0 + `--self-test` rc=0（0x8000_1234 / ch_dev / `__io(` 等投毒必红，合法常量不误报） |
| AC-7 (V7) | pass（轮 2） | 0.92 | 具名 DUT 独立夹具（RAM/RegBlock/cache 同实例 up Driver+down Responder/bridge）；RAM/RegBlock/cache 窗口内 `len=1` ⇒ 2 拍 `SlaveErr`/末拍 last/id 回显/后续正常读成功；RegBlock 错误路径（len=1、size=1）；Core `kOpHint` ⇒ `DecErr` 单拍（分层错误期望）；≥2 Driver 争用不比较 grant 序列；bridge 不列 len=1 载体；cache 窗口外 1:1 透传由既有用例与实现覆盖 |
| AC-8 (V8) | pass | 0.95 | 同测试内 DUT 构造→`toVerilog` sha256 A→绑定 BFM+跑事务→`toVerilog` sha256 B⇒A==B；HandshakeSpy 五通道握手≥1；DUT 输出回读手推值；注入 `ch_reg` 投毒⇒sha256 必变（evidence V8 行） |
| AC-9 (V9) | pass | 0.95 | 每个 TEST_CASE/PAIR 含 `@expect-source:` 与 `@observe:`（driver 22/22 · guards 2/2 · responder 12/12 · scenario 6/6 · soc 1/1）；判据②期望右值禁 `get_port_value(`；`--self-test` 正反 fixture；ci.yml 双调用；guard-reachability 登记；实跑 rc=0 |
| AC-10 (V10) | pass | 0.95 | C1 正向白名单 / C2 生产面反向禁令 / C3 纯库 `.d` 闭包；`--self-test` 投毒必红；脚本 mode 100755；ci.yml C3 步骤先 build `ch_verif_pure_lib` 且断言 `.d` 非空 + 主/self-test 两调用；guard-reachability 同步；目标名不含 `ch_dev` |
| AC-11 (V11) | pass | 0.82 | 13 护栏实跑：12 个 rc=0（含 `verify_example_test_wiring` rc=0 PASS、`verify_product_lines` 重生后 main+self-test rc=0）；`verify_public_api_visibility` rc=1 为**基线既有缺陷**（`9beef1a2` 已缺 `## 用户可见变更`、本 change 未改归档目录），已记录 evidence:32；ODR target PASS；根 `AGENTS.md` 69,923 B ≤ 73,728 B |
| AC-12 (V12) | pass | 0.95 | 根 tests 经 `add_dual_backend_test`；examples 场景经 `set_tests_properties`（LABELS base;verilator_e2e + RESOURCE_LOCK + PATH env + TIMEOUT）；`ctest -L verilator_e2e -R 'test_ch_verif_(driver|responder|scenario|soc_scenario)' -V` 4/4 passed、`DUAL_BACKEND: verilator=RAN` 出现 33 次、WARN-skip 0；CI step grep marker 且断言无 WARN-skip；五锚点同步（`verify_test_counts` rc=0） |
| AC-13 (V13) | pass | 0.92 | Scenario DSL 步骤顺序/失败即停且异常含 step 号+端口+描述/超时含 step+端口；并发多主走 Scheduler+句柄 API；evidence 表（固定表头）覆盖 V5/V6/V8/V12 必红项及实测结果 |
| AC-14 (V-A-Amends) | pass | 0.88 | ADR-098 仅追加 dated 行（Amends ②）、ADR-101 仅新增 dated addendum 块（Amends ③）；治理面文件集 = 枚举并集（include/AGENTS.md 分类表+STRUCTURE、架构文档 §10 表行、FABRIC_DENY 元组+投毒、example-only-headers.tsv、guard-reachability、ci.yml、AGENTS.md 五锚点仅改数字） |

## 轮 1 失败项与路由

- 轮 1 判定：`AC-7 (V7)` = `fail`（`implementation_gap`）：`RAM/RegBlock/cache up 窗口内 len=1 错误多拍 framing` 仅 RAM 一支有测试，RegBlock / cache 缺失；RegBlock 错误路径族缺失；分层错误期望 Core `DecErr` 未由本套件覆盖。
- 路由：`route_loop.sh ch-verif-traffic-library-2026-12 implementation_gap` → `rdd-builder`（loop 1/3）。
- 修复（commit `8c435a2c`）：
  - `tests/test_ch_verif_driver.cpp` · RegDut：新增 `len=1` 2 拍 `SlaveErr`/last/id + `size=1` 错误路径 + 后续正常读；
  - `tests/test_ch_verif_responder.cpp` · CacheDut：新增窗口内 `len=1` 2 拍 `SlaveErr`/last/id + 无下游读 + 后续正常读命中；
  - `tests/test_ch_verif_scenario.cpp` · CoreDut contention：新增 Core `kOpHint` ⇒ `DecErr` 单拍 + id 回显。
- 轮 2：重建后 `ctest --test-dir build -R ch_verif --output-on-failure` → 12/12 passed；marker 重跑 4/4 passed · 33 次 · WARN-skip 0；`verify_ch_verif_oracle_whitelist.sh`(+self-test) / `verify_dual_backend_parity.sh` / `verify_test_counts.sh` 均 rc=0。AC-7 转 pass，14/14 PASS。

## 归档后复核（2026-12-30）

| 项 | 结果 |
|---|---|
| 归档目录 | `openspec/changes/archive/2026-12-30-ch-verif-traffic-library-2026-12/`（proposal · design · specs/ch-verif/spec.md · tasks.md 14/14 勾选） |
| 归档提交 | `ead568e7`（`archive(ch-verif-traffic-library-2026-12): archive completed`）· 实现分支 `openspec/ch-verif-traffic-library-2026-12` 已 ff 合入 `main` |
| `iteration.json` | 该 change 已标记 `archived`（tasks_done 0→14） |
| improvement 终态 | `.rddf/improvements/ch-verif-traffic-library-2026-12.md` 状态已写回终态（2026-12-30 归档） |
| ADR-104 | `关联 change` 指针已改指归档路径 · `AC 映射`（V1–V12 → AC-1–AC-12）已回填 |
| plan 文件 | `.rddf/plans/ch-verif-traffic-library-2026-12.md` 已按归档流程移除 |
| spec delta | 主 spec `openspec/specs/ch-verif/spec.md` 已创建（+10 requirements） |
| 主 spec Purpose | 归档骨架 `TBD ...` 已替换为正式 Purpose（`openspec-specs-guide` 的 archive 后手工写入通道） |

## 遗留清扫复核

- 本次范围内（`include/ch-verif/**`、`tests/test_ch_verif_*.cpp`、`tests/ch_verif_*.h`、`examples/ch-riscv-soc-common/tests/test_ch_verif_soc_scenario.cpp`、`ch_verif_dev_truth_table.h`、两新护栏、治理面文档）：无 TODO / 半截实现 / 注释掉代码 / 临时调试日志 / `SKIP` 测试 / 未替换 mock；仅 `tests/ch_verif_test_support.h:161` 的统一 marker `printf("DUAL_BACKEND: verilator=RAN\n")` 与 V8 sha256 用 `snprintf`（均为判据载体）。
- 范围内未发现残留临时 fallback 分支。范围外历史遗留未触碰。

## 已知基线项（非本 change）

- `verify_public_api_visibility.sh` rc=1：`openspec/changes/archive/2026-12-30-axilite-crossbar-fabric-migration-2026-12` 缺 `## 用户可见变更` 段；基线 `9beef1a2` 同样为 0 命中、本 change 未改 `openspec/changes/archive/**`。已记录于 `.rddf/checks/ch-verif-verification-evidence.md`。

## 复现命令

```bash
# 在 worktree 内
ctest --test-dir build -R ch_verif --output-on-failure
# → 12/12 passed

ctest --test-dir build -L verilator_e2e -R 'test_ch_verif_(driver|responder|scenario|soc_scenario)' -V
# → 4/4 passed；DUAL_BACKEND: verilator=RAN 出现 33 次；WARN-skip 0

bash scripts/verify_ch_verif_no_forbidden_dep.sh && bash scripts/verify_ch_verif_no_forbidden_dep.sh --self-test
bash scripts/verify_ch_verif_oracle_whitelist.sh && bash scripts/verify_ch_verif_oracle_whitelist.sh --self-test
bash scripts/verify_test_counts.sh
bash scripts/verify_dual_backend_parity.sh
```
