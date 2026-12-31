# 验收报告 —— ch-verif-dev-cache-scenarios-2026-12（X1 · ch-dev / ch-cache 器件级完整业务场景）

- **产物**：`openspec/changes/archive/2026-12-31-ch-verif-dev-cache-scenarios-2026-12/`（已归档 · `--skip-specs`（`.openspec.yaml` 显式声明无 spec 变更））
- **来源 improvement**：`.rddf/improvements/ch-verif-dev-cache-scenarios-2026-12.md`（metis 第 1 轮 25 条已逐条处置）
- **上游决策**：ADR-104（Accepted · ch-verif 三件套）· ADR-099（ch-dev 语义）· ADR-098（ch-cache 策略表）；**与 ADR-105 解耦**（ADR-105 §6② · 独立 change）
- **验收角色**：verifier（只验不改）· **轮次**：第 1 轮（一次通过 · 无返工）
- **验收日期**：2026-12-31

## 判据来源（按优先级）

| 序 | 来源 | 内容 |
|---|---|---|
| ① | **用户明确给出的验收条件**（2026-12-30） | 「决策定后对 ch-cache / ch-dev 补**完整示例**」⇒ 判据 = 器件级业务场景（写后读回 + 可观测副作用 + 读类错误路径），期望**手推**、激励与期望**同源** |
| ② | **change 的 `## Acceptance`**（proposal.md） | AC-1..AC-8（本报告逐条判定的主判据） |
| ③ | **本次变更自己声明的行为**（commit `ca6305e3` + `042cadfc`） | 两 target 双后端全绿 · 护栏判据 ④ · CI 逐 target marker 核验 · 锚点刷新 |
| ④ | ADR-105 §5 | **不适用**（本 change 不属 ADR-105 的表 B 求和口径 ⇒ 不承担其 V1–V12） |

## 逐条判定（每条 ≥1 条工具证据）

| # | 判据 | 判定 | 证据（命令 + 结果） |
|---|---|---|---|
| **AC-1** | 两个新 target **双后端**全绿 | ✅ 通过 | `ctest --test-dir build -R "test_ch_verif_(dev\|cache)_scenario" --output-on-failure` ⇒ `1/2 test_ch_verif_dev_scenario Passed 1.32 sec` · `2/2 test_ch_verif_cache_scenario Passed 0.54 sec` · `100% tests passed, 0 tests failed out of 2`（含 verilator half：`DUAL_BACKEND: verilator=RAN` marker 实测 dev=**2** / cache=**1**）⇒ 双后端**合计** 130 + 80 断言（每后端 65 / 40） |
| **AC-2** | 期望与激励**同源** | ✅ 通过 | ch-dev：单表 `examples/ch-dev/tests/ch_verif_dev_device_truth_table.h`（`Row` 表 7 + 9 行）同时给出激励与期望 ⇒ `grep -c "kRamRows\|kRegRows" …`；cache：`constexpr word_at(图案, off)` 机械派生 + `static_assert(word_at(kLinePattern, 8) == kWordAt8Hand)`（改图案忘改期望 ⇒ **编译期**红）⇒ 编译通过即证交叉校验成立 |
| **AC-3** | 期望**全部手推**（禁抄仿真输出） | ✅ 通过（**如实登记覆盖盲区**） | `grep -c "get_port_value" examples/ch-{dev,cache}/tests/*.cpp` ⇒ **0 / 0**；`grep -nE "\b(exp\|oracle)[A-Za-z0-9_]*\s*=" …` ⇒ **无命中** ⇒ **护栏判据②对本批期望变量为空转**（期望是 `k*` 常量，非 `exp*`/`oracle*` 命名）⇒ 主防线实为 AC-2 的 `static_assert` 交叉校验 + 「期望函数不持 `Simulator&`」纪律（**已在 improvement 的 AC-3 / metis M22 中如实登记**） |
| **AC-4** | 错误路径族 | ✅ 通过（**cache 侧按范围声明**） | RAM：窗口外读 / 窄读（`size=1`）/ **窗口外写** ⇒ `kRespSlaveErr`（1 拍 · data 恒 0）；RegBlock：未映射偏移 / 窗口外 ⇒ `kRespSlaveErr`；**cache 本 change 不含错误路径**（窗口外 = 1:1 旁路，**不是**错误）⇒ 由 `tests/test_ch_cache.cpp` 承载（**已在 proposal 的 AC-4 与 Out of Scope 中显式声明**）⇒ 断言载体：`grep -c "kRespSlaveErr" examples/ch-dev/tests/test_ch_verif_dev_scenario.cpp` ⇒ 6 处 |
| **AC-5** | 期望来源 + 登记注释集 | ✅ 通过 | `bash scripts/verify_ch_verif_oracle_whitelist.sh --self-test` ⇒ **PASS**（含判据 ④ 的 6 例：逃逸必红 / 普通测试不误杀 / 纯库 TU 绿 / 豁免文件混入必红 / `samples/` 逃逸必红 / 还原复绿）；主判据 ⇒ `verify_ch_verif_oracle_whitelist: OK`；每个测试块含 `@expect-source:` + `@observe:`（来源 ∈ {`hand-derived`, `preloaded-pattern`}） |
| **AC-6** | 守恒 + 质量 + 锚点 + 登记面 | ✅ 通过 | `verify_example_test_wiring.sh` ⇒ C2 **锚点 44 == 实测 44**（其余判据绿）· `verify_example_assertion_quality.sh` ⇒ **PASS**（C4 下限 17 / 40）· `verify_test_counts.sh` ⇒ 五个锚点逐项一致（421 / 106 / 92 / 481 / 44）· `verify_product_lines.sh` ⇒ **PASS**（派生物新鲜度）· `verify_runtime_budget_registry.sh` ⇒ **PASS**（2 条新登记） |
| **AC-7** | CI 逐 target marker 核验 | ✅ 通过 | `.github/workflows/ci.yml` 的 `EXPECT` 表：`test_ch_verif_dev_scenario`=**2** · `test_ch_verif_cache_scenario`=**1** ⇒ 与**实测** marker 数（2 / 1）**逐字相符**（下界不虚高 ⇒ CI 不会恒红）；命令含 `-V`（CTest 默认不输出通过用例的 stdout ⇒ 无 `-V` 则 marker 恒 0）；WARN-skip 检查**大小写不敏感**且覆盖 `dual_backend_fixture.h` 的 **5** 个分支文案 |
| **AC-8** | 生产面**零 diff** | ✅ 通过 | `git diff --stat ca6305e3^..042cadfc -- include src` ⇒ **空**（X1 两个 commit 未触碰任何库代码）⇒ `verify_ch_dev_no_forbidden_dep.sh` ⇒ **OK** · `verify_ch_cache_no_cpu_dep.sh` ⇒ **OK**（⚠️ 全仓口径下 `include/ch-verif/AGENTS.md` 有改动 —— 那属 **ADR-105 的描述同步**（commit `ef2f1381` / `d7584c49`），**不属**本 change） |

### 附：判别力抽样（本批自证）

| 判据 | 抽样 | 结果 |
|---|---|---|
| 期望手推 | **实测踩坑**：首版把「小端 byte1 = 0xAA」写成 `0x00AA0000`（实为 byte2）⇒ 读回 `0x11220044` ≠ 期望 `0x11AA3344` ⇒ **判据自身转红并定位到期望错误**（DUT 行为原本正确）⇒ 修正为 `0x0000'AA00` + 期望 `0x1122'AA44` | ✅ 有判别力（不是恒绿） |
| `id` 越界 | 首版 `id=21/17` 而 `kIDW=4` ⇒ **运行期截断**（期望 21 实得 5）⇒ 改 `static_assert(ids_fit(rows, kIDW))` 编译期钉死 | ✅ 从运行期红前移到编译期红 |
| 写提交观测 | 断言「2 个合法写 ⇒ 2 个脉冲」+ **窗口外写不增加** ⇒ 非法写路径**有反证** | ✅ |
| 写穿下游证据 | `DownWriteSpy` 逐拍采样 ⇒ 断言 addr/data/wstrb + **下游 id 恒 0** | ✅（首版缺失 ⇒ metis M5 指出后补齐） |

## 失败项与路由建议

**无失败项**（第 1 轮全绿 ⇒ 无需回 build 返工）。

## 遗留清扫结果（本次范围内）

| 面 | 结果 |
|---|---|
| TODO / FIXME / XXX / `SKIP(` | **0**（`grep -rnE "TODO\|FIXME\|XXX\|SKIP\(" examples/ch-dev/ examples/ch-cache/ openspec/changes/archive/2026-12-31-…/` ⇒ 空） |
| 注释掉的代码 / 临时调试日志 | **0**（新增文件内无 `printf` / `std::cout` 调试输出；仅 `mark_verilator_ran()` 是**契约内**的 CI marker） |
| 被 skip 的测试 | **0**（两个 target 均真跑双后端 ⇒ 无 WARN-skip） |
| 未替换的 mock / 临时 fallback | **0**（无 mock；Responder 的字节存储用**既有** `MemMappedResponder` ⇒ 非自造） |
| 半截实现 | **0**（两个 target 的 12 个测试块全部有断言且双后端执行） |
| 死常量 | 已清（`kWordAt0` 曾定义未用 ⇒ 改为 `static_assert` 交叉校验的**手推**字面量并参与断言） |

## 基线既有缺陷（**非本 change** · 不在本次范围内修）

| # | 现象 | 归属 |
|---|---|---|
| 1 | `verify_public_api_visibility` 报 **2** 处 R1 违规：`2026-12-30-axilite-crossbar-fabric-migration-2026-12` 与 `2026-12-30-ch-verif-traffic-library-2026-12` 两个**既有**归档 change 缺 `## 用户可见变更` 段 | **既有**（ADR-104 的归档遗留 + axilite change）⇒ 独立立项修复（**本 change 新归档的 `2026-12-31-ch-verif-dev-cache-scenarios-2026-12` 有该段 ⇒ 未进违规列表**） |
| 2 | `verify_example_test_wiring` 的 C3 运行期把 `test_rv32i_official_suite_g1` 判为「退出码 143（elapsed 340s）」⇒ **SIGTERM**（非护栏自身 `timeout` 的 124）⇒ **机器争用下的环境事件**（本会话全量 Release 编译 + 并行会话在别仓跑 `ctest -j`）⇒ **单独复跑该二进制 exit=0**（22 断言 / 11 用例全绿） | 环境事件 · 非代码缺陷 |
| 3 | **Debug 构建**下 `ChMemMappedRamSlave::describe()` abort（`ch_uint<AW>(~mask)` 在 `AW < 64` 时越界 ⇒ `CH_CHECK` 触发；Release 的 `-DNDEBUG` 下静默截断） | **既有缺陷**（非本批引入）⇒ 独立 work item（`include/ch-dev/ch_mem_mapped_ram_slave.h:165-172` 的窗口掩码构造） |

## 已用轮次

- **verifier 第 1 轮**（2026-12-31）⇒ 全部判据一次通过 · 无返工 · 无路由。
- **已用预算**：verifier 3 轮上限 ⇒ **余 2 轮**（无需使用）。
