---
name: ch-verif-dev-cache-scenarios-2026-12
priority: P1
source: "用户 2026-12-30 指示「决策定后对 ch-cache/ch-dev 补完整示例」· 缺口清单 `.rddf/reviews/ch-verif-stream-family-gap-and-adr-outline-2026-12.md` §4 · ADR-105 §6②（**独立 change** · 不计入 ADR-105 表 B 求和）"
phase: phase-6
category: test-infra
type: feature
状态: "✅ **已完成并归档**（2026-12-31 归档 · `openspec/changes/archive/2026-12-31-ch-verif-dev-cache-scenarios-2026-12/`）· 原记录：in_progress（builder 2026-12-30 实现 + 双后端全绿）"
状态依据: "builder 2026-12-30/31 实现（examples/ch-dev + examples/ch-cache · 双后端全绿 · 锚点已刷新）⇒ metis 第 1 轮 25 条逐条处置 ⇒ **2026-12-31 verifier 第 1 轮全绿**（验收报告 `.rddf/reviews/ch-verif-dev-cache-scenarios-2026-12-verify.md`）⇒ 归档（`--skip-specs`：无 spec 变更）"
created_at: 2026-12-30
evidence: "measured（2026-12-30 · `ctest --test-dir build -R 'test_ch_verif_(dev|cache)_scenario'` ⇒ 2 targets PASS · 双后端合计 130 + 80 断言 · `bash scripts/verify_ch_verif_oracle_whitelist.sh --self-test` ⇒ PASS · `bash scripts/verify_example_assertion_quality.sh` ⇒ PASS · `bash scripts/verify_product_lines.sh` ⇒ PASS）"
依赖: ADR-104
上游依赖: "无（**不依赖** ADR-105 的流族新能力 ⇒ 可与 `ch-verif-stream-family-2026-12` 并行）· **共享文件互斥清单**（与流族 change 并行时**后合入者统一刷新**，严禁两方各自改锚点数字）：`.github/workflows/ci.yml`（ch-verif marker EXPECT 表）· 根 `AGENTS.md`（五个锚点 + 快照表）· `.rddf/checks/product-lines.md`（派生物）· `.rddf/checks/runtime-budget-registry.tsv` · `scripts/verify_example_assertion_quality.sh`（C4 锚点）· `scripts/verify_ch_verif_oracle_whitelist.sh`（判据面）· `examples/.non-product-lines` · `examples/CMakeLists.txt` · `docs/architecture/ch-verif-traffic-library-contract.md` §10 · `include/ch-verif/AGENTS.md`"
roadmap_ref:
  project_id: 层次化父侧落点收口 + mem 端口实参跨层支持 + RV32I ISA 缺口 + PortPolicy 三档分化
  phase: phase-6
---

# Improvement: ch-dev / ch-cache 器件级完整业务场景（X1 示例 · 与 ADR-105 解耦）

**主题**: ch-dev RAM / RegBlock 与 ch-cache D-cache 的**器件级**业务场景（激励与期望同源 · 手推 · 双后端）

- **关联 ADR**: `docs/adr/ADR-104-ch-verif-traffic-library.md`（Accepted · ch-verif 三件套）·
  ADR-099（ch-dev 器件语义）· ADR-098（ch-cache 策略表）
- **与 ADR-105 的关系**: ⚠️ **解耦** —— 本批示例**只**用既有 `MemMappedDriver` / `MemMappedResponder`
  ⇒ **不依赖**流族新能力 ⇒ 归**独立 change**（ADR-105 §6② + 选项 21）⇒ **不计入** ADR-105 表 B 求和口径
  ⇒ ⇒ 载体引用一律写「**ADR-105 §6② X1（独立 change）· ADR-104 V7 + 缺口清单 §4**」
- **来源清单**: `.rddf/reviews/ch-verif-stream-family-gap-and-adr-outline-2026-12.md` §4（X1 候选 + §4.3 实施前置清单）

## 架构依据

> ⚠️ 下表是**契约引用**（器件语义权威），**不表示本场景逐条覆盖** ⇒ 覆盖与否见 AC 表。

| 载体 | 契约（本场景是否覆盖见 AC） |
|---|---|
| `include/ch-dev/ch_mem_mapped_ram_slave.h` | RAM 从端：4 字节银行 · 小端（`wstrb` bit i ↔ byte i）· 无 RMW · 邻字节天然保持 · 窗口内 4B 对齐 + `size==2` + `len==0` + INCR + opcode∈{Get,PutFull,PutPartial} ⇒ 合法；其余 ⇒ 显式失败（读 = `len+1` 拍 `SlaveErr`）· `wr_obs_valid` = **单拍脉冲** · `wr_obs_addr`/`wr_obs_data` = 该次**合法**总线写的绝对地址 / **`wr_beat_data` 原值（未与旧行合并）** · 非法写 / direct 写不产生 |
| `include/ch-dev/ch_mem_mapped_reg_block.h` | `RegSpec` 驱动：`RO` 写不改值（响应仍 `Okay`）· `RW` 按 `wstrb` 字节道合并 · 写副作用 = 提交拍脉冲 + `wr_se_count` 累计（**`wstrb == 0` 的写不触发**）· 窗口内但未命中 `RegEntry::offset` ⇒ `SlaveErr` |
| `include/ch-cache/ch_stream_d_cache.h` + `include/ch-cache/AGENTS.md` | 策略表 P1–P9：命中 0 笔下游读 · 未命中 4 笔单拍读 + 整行原子提交 · 写穿（下游 1 笔写，**下游 id 恒 0**）· 命中按 `wstrb` 合并 · 窗口外 **1:1 旁路（不是错误路径）** |
| `include/ch-verif/ch_verif_mem_mapped.h` | `MemMappedDriver`（绑 `MemMappedMasterPorts`）· `MemMappedResponder`（绑 `MemMappedSlavePorts`）· `MemMappedScheduler`（一拍微步唯一推进者） |

## 范围

**在范围**：`examples/ch-dev/` + `examples/ch-cache/` 两个新 examples 目录（各 1 个 Catch2 判据 target）· 器件真值表（测试侧）· CMake 注册 + `.non-product-lines` 归属登记 · 五个计数锚点 + 快照表刷新 · C4 断言数锚点 · 派生物登记面刷新 · 运行预算登记。

**不在范围**：任何 `include/**` / `src/**` 改动（**零 diff**）· ADR-104 的任何决策 · 流族新能力（ADR-105）· 协议层驱动器 / 随机化 / 功能覆盖率闭环 · 存量测试迁移 · **`len != 0` 多拍错误 framing · 未对齐请求 · `wstrb == 0` 的 RAM 写 · `direct_*` 写口 · 复位在途 · 多 outstanding** —— 前三类与复位由**组件级判据**承载（`tests/test_ch_dev.cpp` · `tests/test_ch_cache.cpp` · `tests/test_ch_verif_driver.cpp`），本 change **不覆盖**（⇒ 「完整示例」= 业务主干 + 可观测副作用 + 读类错误路径，**不是**穷举所有边界）。

## Why

- 用户 2026-12-30 明确要求：「决策定后对 ch-cache / ch-dev 补**完整示例**」⇒ 现状只有**组件级**判据（`tests/test_ch_dev.cpp` · `tests/test_ch_cache.cpp`）与 **SoC 级**场景（`examples/ch-riscv-soc-common/tests/test_ch_verif_soc_scenario.cpp`）⇒ **器件级**完整场景缺失。
- 缺口的实际后果：ch-dev RAM 的**字节道语义**（无 RMW · 邻字节保持）、RegBlock 的 **RO 写不改值 / 写副作用计数**、cache 的**写穿与命中合并**只在组件级用例里被断言 ⇒ 业务场景层（写后读回 + 错误路径族 + 副作用观测）无载体。
- 对 ADR-104 V7 的贡献**收窄为**：贡献 V7 ①②③（**≥3 个具名 DUT** 的复用覆盖 + 分层错误期望真值表 + 每 DUT 错误路径族）；V7 ④（≥2 Driver 争用）与 ⑤（`len=1` 错误多拍 framing）**仍由既有载体**承载（`tests/test_ch_verif_scenario.cpp` · `tests/test_ch_verif_driver.cpp`）。

## What Changes

| # | 改动 | 文件 |
|---|---|---|
| 1 | ch-dev 场景：RAM（整字写→读回 · **字节道部分写**→读回 · 窗口外读 / 窄读 / **窗口外写**三条错误路径）+ **写提交观测脉冲（仅合法写）**；RegBlock（`RW` 写→读回 · **`RO` 写不改值**→读回 · 写副作用**两次累计**（计数 2）· `wstrb=0` **不触发** · 未映射偏移 / 窗口外两条错误路径） | `examples/ch-dev/tests/test_ch_verif_dev_scenario.cpp` + `examples/ch-dev/tests/ch_verif_dev_device_truth_table.h` |
| 2 | ch-cache 场景：冷 miss（**4 笔**下游单拍读）→ 温命中（**0 笔**）→ 写穿（**下游 1 笔写**：addr/data/wstrb/**id 恒 0**）+ 命中整字合并 → **字节道部分写**（合并选道）→ 窗口外 **1:1 旁路**（1 笔下游读） | `examples/ch-cache/tests/test_ch_verif_cache_scenario.cpp` |
| 3 | 两个 examples 目录的 CMake 注册（`add_executable` 与源**同行** + `set_tests_properties` 四件套：`LABELS "base;verilator_e2e"` + `RESOURCE_LOCK "verilator_backend"` + PATH env + `TIMEOUT 600`） | `examples/{ch-dev,ch-cache}/CMakeLists.txt` + `examples/CMakeLists.txt` |
| 4 | 非产品线归属显式否认（新目录无 `.rddf-line.yaml` ⇒ 必须登记，否则产品线元护栏 C2/C3 红） | `examples/.non-product-lines` |
| 5 | 五个计数锚点 + 快照表刷新（只原地改数字）+ 派生物登记面刷新 | 根 `AGENTS.md` · `.rddf/checks/product-lines.md` |
| 6 | C4 断言数下限锚点（护栏：examples 测试源的可执行断言数下限） | `scripts/verify_example_assertion_quality.sh` |
| 7 | 运行预算登记（2 条新 ctest target） | `.rddf/checks/runtime-budget-registry.tsv` |
| 8 | CI ch-verif marker 证据步：新增两个 target 的**手钉** marker 下界（dev=2 · cache=1） | `.github/workflows/ci.yml` |

## Acceptance

| # | 判据（可机判） | 载体 / 命令 | 证据（2026-12-30） |
|---|---|---|---|
| AC-1 | 两个新 target **双后端**全绿 | `ctest --test-dir build -R 'test_ch_verif_(dev\|cache)_scenario'` | PASS · 双后端**合计** 130 + 80 断言（每后端 65 / 40） |
| AC-2 | **期望与激励同源**：ch-dev = 一张器件真值表同时生成两者；cache = 预装载图案为唯一激励源，期望**手推字面量**与图案的**机械派生值**互为 `static_assert`（改图案忘改期望 ⇒ **编译期**红） | `ch_verif_dev_device_truth_table.h` · `test_ch_verif_cache_scenario.cpp` 的 `word_at` + `static_assert` | 编译通过 |
| AC-3 | 期望**全部手推**（禁抄仿真输出）⇒ 两后端一致 **≠** 正确 | 期望 = 字面量常量表；护栏判据②（`get_port_value` 禁入期望右值） | 见下方「勘误」 |
| AC-4 | 错误路径：RAM = 窗口外读 / 窄读 / **窗口外写**；RegBlock = 未映射偏移 / 窗口外；**cache 本 change 不含错误路径**（窗口外 = 1:1 旁路，**不是**错误）⇒ cache 的错误路径由 `tests/test_ch_cache.cpp`（写命中 corrupt 失效 / 读 miss `SlaveErr`）承载 | 场景内 `REQUIRE(resp == kRespSlaveErr)` | PASS |
| AC-5 | 期望来源白名单 + 登记注释集合规：每个**测试块**（`TEST_CASE` 或 `DUAL_BACKEND_TEST_PAIR`）含 `@expect-source:` / `@observe:`；来源 ∈ {`hand-derived`, `preloaded-pattern`} | `scripts/verify_ch_verif_oracle_whitelist.sh`（判据 ①②④） | `--self-test` PASS · 主判据 OK |
| AC-6 | 归属守恒 + 断言质量 + 计数锚点 + 产品线登记面 | `verify_example_test_wiring.sh` · `verify_example_assertion_quality.sh` · `verify_test_counts.sh` · `verify_product_lines.sh` | 全绿 |
| AC-7 | CI 证据步**逐 target** 核验 marker（下界手钉 + 清单完整性 ⇒ 新 target 漏挂即红） | `.github/workflows/ci.yml` 的 ch-verif marker 步 | 已改（dev=2 · cache=1） |
| AC-8 | 生产面**零 diff**（`include/**` · `src/**` 不被本 change 触碰）⇒ 依赖护栏 / 字段契约护栏不受影响 | `git diff --stat <base> -- include src` 为空 · `verify_ch_dev_no_forbidden_dep.sh` · `verify_ch_cache_no_cpu_dep.sh` | 零 diff（本 change 只动 `examples/**` + 护栏 + 登记面） |

### 勘误（实现期发现 · 证据面）

| # | 现象 | 定位 | 处置 |
|---|---|---|---|
| E-1 | 首版期望值把「小端 byte1 = 0xAA」写成 `0x00AA0000`（实为 byte2）⇒ 读回得 `0x11220044` | `ch_verif_dev_device_truth_table.h` 的字节道常量 | 改为 `0x0000'AA00` + 期望 `0x1122'AA44`（**DUT 行为原本正确 · 是期望错**）⇒ 反向印证「手推期望」纪律的必要性 |
| E-2 | 首版 `id` 用到 21 / 17，而 `kIDW = 4` ⇒ **运行期截断**（`id-echo` 期望 21 实得 5） | 同上 | 改为 RAM 1..7 / 寄存器块 7..15，并加 `static_assert(ids_fit(rows, kIDW))` **编译期**钉死 |
| E-3 | cache 场景首版只从上游断言写应答 ⇒ 「写穿」**无下游证据** | `test_ch_verif_cache_scenario.cpp` | 新增 `DownWriteSpy`（逐拍采样 `down.wr_addr_*` / `down.wr_beat_*`）⇒ 断言 1 笔写 + addr/data/wstrb + **下游 id 恒 0** |
| E-4 | cache 首版期望字面量与图案**两处独立** ⇒ 改图案忘改期望会静默错 | 同上 | 期望改 `constexpr word_at(图案, off)` 机械派生 **且**与手写字面量互为 `static_assert`（单一激励源 + 交叉校验） |
| E-5 | 真值表头名与既有 `examples/ch-riscv-soc-common/tests/ch_verif_dev_truth_table.h` **同名** ⇒ 未来 include 目录叠加时静默取错头 | — | 改名 `ch_verif_dev_device_truth_table.h` |

## Capabilities

| # | 能力 | 验收载体 |
|---|---|---|
| CAP-1 | ch-dev 器件级业务场景（RAM + RegBlock） | `examples/ch-dev/tests/test_ch_verif_dev_scenario.cpp`（AC-1/AC-4） |
| CAP-2 | ch-cache 器件级业务场景（冷 miss / 温命中 / 写穿 / 部分写 / 旁路） | `examples/ch-cache/tests/test_ch_verif_cache_scenario.cpp`（AC-1/AC-2） |
| CAP-3 | 器件真值表（测试侧具名文件 · 激励与期望同源 · `id` 编译期守卫） | `ch_verif_dev_device_truth_table.h`（AC-2/AC-3） |
| CAP-4 | 非产品线归属登记 + 计数锚点 + 运行预算登记 | `examples/.non-product-lines` · 根 `AGENTS.md` · `runtime-budget-registry.tsv`（AC-6） |
| CAP-5 | 边界流族场景（ch-cpu 核 I/D 腿 · mux） | ❌ **非目标**（ADR-105 流族 change） |

## Impact

- **新增公开面**：无（**不碰** `include/**` · `src/**`）⇒ 无 API 面变更、无 `example-only-headers.tsv` 登记需求（AC-8）。
- **锚点**：根 `AGENTS.md` 五个锚点 + 快照表 + `.rddf/checks/product-lines.md`（派生物）+ `runtime-budget-registry.tsv` ⇒ **共享文件互斥**（清单见 front-matter `上游依赖`）。
- **CI 墙钟**：新增 **3 个 verilator half**（dev 2 个 pair · cache 1 个 pair）⇒ 每个 half 一次 verilator 编译（暖缓存 ~3 s / 冷缓存未实测 ⇒ 预算按既有 `TIMEOUT 600` 保守取用）。
- **既有判据零回归**：AC-8 的可执行形态（`git diff --stat -- include src` 为空 + 两个依赖护栏绿）。

## metis 结论

- **第 1 轮（2026-12-30 · planner 主会话）已逐条处置**（metis 输出为**材料**，判定与处置由 planner 落盘）：

| # | 严重度 | finding | 处置 |
|---|---|---|---|
| M1 | BLOCKER | 「事后补记」：状态/证据字段与 AC 表自相矛盾（AC 从实现倒推） | ✅ `evidence` 改 `measured` + 命令/日期；AC 表拆「可机判判据」与「证据」两列；删「待补」自指占位 |
| M2 | BLOCKER | 「支撑 ADR-104 V7」说过头（V7④⑤ 未覆盖） | ✅ Why 收窄为「贡献 V7 ①②③ 的器件载体面；V7④⑤ 仍由既有载体承载」+ 点名既有文件 |
| M3 | BLOCKER | 「完整示例」的边界未声明 | ✅ 「不在范围」显式列出 `len!=0` / 未对齐 / `wstrb=0` 的 RAM 写 / `direct_*` / 复位在途 / 多 outstanding **不由本批覆盖** + 承载文件 |
| M4 | BLOCKER | cache 的「同源表」失真（期望与图案两处独立） | ✅ 实现改 `word_at()` 机械派生 + `static_assert` 交叉校验；AC-2 分写 ch-dev / cache 两类 |
| M5 | BLOCKER | cache「写穿」无下游写观测 | ✅ 实现新增 `DownWriteSpy`（addr/data/wstrb/**id 恒 0** 逐拍断言） |
| M6 | BLOCKER | What Changes 漏项 + 影响面描述失真 | ✅ 补第 7/8 行（运行预算 + CI EXPECT 表）；Impact 改「+3 verilator half」 |
| M7 | BLOCKER | 上游引用不一致（稿说 ADR-104，实现写 ADR-105 D1 行号） | ✅ 全量统一为「ADR-105 §6② X1（独立 change）· ADR-104 V7 + 缺口清单 §4」（实现注释 + C4 锚点描述 + 本稿） |
| M8 | SHOULD_FIX | `wr_obs_data` 语义歧义（「整字数据」vs 总线原值） | ✅ 契约引用改「`wr_beat_data` 原值（未与旧行合并）」；期望侧另有读回合并断言 |
| M9 | SHOULD_FIX | AC-4 对 cache 的说法**事实错误**（窗口外是旁路非错误） | ✅ AC-4 分写三类器件 + 给出 cache 错误路径的实际承载文件 |
| M10 | SHOULD_FIX | RAM `wr_obs_valid` 脉冲未判 / 非法写不产生未测 / `direct_we` 恒 0 | ✅ 实现新增 `RamWrObsSpy`（逐拍脉冲计数）+ 表中新增「窗口外写」行 ⇒ 断言「2 个脉冲 · 非法写不产生」；`direct_*` 写入「不在范围」 |
| M11 | SHOULD_FIX | RegBlock 副作用判据偏弱（未验累计 / 未验 `wstrb=0` 不触发 / 未验脉冲） | ✅ 表中新增「第二次副作用写（计数 2）」与「`wstrb=0` 写（不触发）」两行 ⇒ 断言计数 == 2 |
| M12 | SHOULD_FIX | `id < 2^kIDW` 无机器检查 + 注释值域写错 | ✅ 真值表加 `static_assert(ids_fit(rows, kIDW))` ×2 + 注释改正（RAM 1..7 / 寄存器块 7..15） |
| M13 | SHOULD_FIX | cache `wstrb` 合并选道未真测 | ✅ 新增部分写行（`wstrb=0b0010` + `0x0000AA00` ⇒ 读回 `0x1234AA78`） |
| M14 | SHOULD_FIX | RAM / RegBlock **写**错误路径缺失 | ✅ RAM 补「窗口外写」（保持型 `SlaveErr`）；RegBlock 写错误路径列入「不在范围」（由 `tests/test_ch_dev.cpp` 承载） |
| M15 | SHOULD_FIX | 「同实例并发」措辞不符（事务是顺序的） | ✅ 实现注释 + 稿改为「同实例在线（顺序事务）」 |
| M16 | SHOULD_FIX | AC-3 把轶事写进判据表 | ✅ 轶事移入「勘误」小节（E-1..E-5），AC 表只留可复跑判据 |
| M17 | SHOULD_FIX | Capabilities 只有空状态词 | ✅ 每行补验收载体（文件 + AC 编号）；CAP-5 标「非目标」 |
| M18 | SHOULD_FIX | Impact「零回归」不可核 | ✅ 改为 AC-8 的可执行形态（`git diff --stat -- include src` 空 + 两个依赖护栏绿） |
| M19 | SHOULD_FIX | 快照表 `non-perf` +14 的既有漂移未说明 | ✅ 根 `AGENTS.md` 锚点注释写明「含**既有**漂移」；本稿 What Changes #5 说明「只原地改数字 + 吸收既有漂移」 |
| M20 | SHOULD_FIX | 架构依据列了本场景未覆盖的语义（易误读为已覆盖） | ✅ 表头加「⚠️ 契约引用（**不表示本场景逐条覆盖**）」+ 覆盖与否指向 AC 表 |
| M21 | SHOULD_FIX | AC-6 缺 `verify_product_lines.sh` / What Changes 漏 ci.yml | ✅ AC-6 补该护栏；What Changes 补第 8 行（CI EXPECT 表） |
| M22 | SHOULD_FIX | 护栏判据②对常量命名 `k*` 近似空转 | ✅ AC-5 如实写明「② 覆盖 `exp*`/`oracle*` 命名变量 ⇒ 本批期望为 `k*` 常量 ⇒ ② **无命中**，主防线是 D4 的「期望函数不持 `Simulator&`」+ AC-2 的 `static_assert` 交叉校验」 |
| M23 | NITS | 真值表头名与既有同名 | ✅ 改名 `ch_verif_dev_device_truth_table.h`（E-5） |
| M24 | NITS | 「每个 `TEST_CASE`」措辞 | ✅ 改「每个**测试块**（`TEST_CASE` 或 `DUAL_BACKEND_TEST_PAIR`）」 |
| M25 | NITS | 断言数口径歧义（双后端合计 vs 每后端） | ✅ AC-1 写明「双后端**合计** 130 + 80（每后端 65 / 40）」；C4 锚点是**静态 `REQUIRE` 计数下限**（17 / 40） |
