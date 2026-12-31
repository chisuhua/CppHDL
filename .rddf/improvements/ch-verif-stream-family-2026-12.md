---
name: ch-verif-stream-family-2026-12
priority: P1
source: "ADR-105（**Accepted** · 2026-12-31 用户签批 · 双审完成 · 0 BLOCKER）· 用户 2026-12-30 三项裁决（覆盖面按端口组性质划分 / 批准修订 ADR-104 :24 裁决④ / 排除单位 = 端口组性质）· 缺口清单 `.rddf/reviews/ch-verif-stream-family-gap-and-adr-outline-2026-12.md`"
phase: phase-6
category: test-infra
type: feature
状态: "✅ **已完成并归档**（2026-12-31 归档 · `openspec/changes/archive/2026-12-31-ch-verif-stream-family-2026-12/`）· 原记录：已立项（ADR-105 Accepted · 2026-12-31 用户签批 · metis 第 1 轮已处置 · change 已建）"
状态依据: "planner 2026-12-30 起草（依据 ADR-105 + 审稿记录 `.rddf/reviews/ADR-105-ch-verif-stream-family-traffic-generator.md` + 契约详文 §10）⇒ **2026-12-31 用户签批 ADR-105**（Status → Accepted）⇒ metis 第 1 轮 27 条已逐条处置（见 `## metis 结论`）⇒ **2026-12-31 立项**：change `openspec/changes/ch-verif-stream-family-2026-12/`（proposal + design + tasks + spec delta：`ch-verif-stream` 新能力 + `ch-verif` 的 `req-roles`/`req-oracle`/`req-dependency` 修改）⇒ ADR 元数据的 `关联 change` 与 `AC 映射` 已回填 ⇒ builder 2026-12-31 实施（流族库 + 5 双后端判据 + 编译负例 + 覆盖台账/护栏 + 裁决 C）⇒ critic 1 轮 `APPROVE_WITH_CONDITIONS`（0 BLOCKER · `.rddf/reviews/ch-verif-stream-family-2026-12-arch-review.md`）⇒ 用户 2026-12-31 裁决补齐 tasks 3.8（R-1..R-6）⇒ **2026-12-31 归档**（`openspec archive ch-verif-stream-family-2026-12 --yes` · 含 spec delta）"
created_at: 2026-12-30
evidence: "measured（2026-12-31 · 5 流族双后端 target PASS（verilator=RAN）· 全量 ctest 428/431（3 项为负载型 perf 断言）· V11 护栏全绿 · `openspec validate --specs` 70 passed / 0 failed）"
依赖: ADR-104, ADR-097, ADR-098, ADR-100, ADR-101
上游依赖: "无（**不依赖**任何未立项的 change）· 可与 `ch-verif-dev-cache-scenarios-2026-12` 并行 —— **共享文件互斥清单**（后合入者统一刷新，严禁两方各自改锚点数字）：`.github/workflows/ci.yml`（ch-verif marker EXPECT 表 + 新护栏调用）· 根 `AGENTS.md`（五个锚点 + 快照表 + 护栏索引行）· `.rddf/checks/product-lines.md`（派生物）· `.rddf/checks/runtime-budget-registry.tsv` · `.rddf/checks/guard-reachability.md`（新护栏登记）· `scripts/verify_ch_verif_oracle_whitelist.sh`（判据面扩展）· `scripts/verify_ch_verif_no_forbidden_dep.sh`（C1/C3 收紧）· `scripts/verify_example_assertion_quality.sh`（C4 锚点）· `examples/.non-product-lines` · `examples/CMakeLists.txt` · `docs/architecture/ch-verif-traffic-library-contract.md` §10 · `include/ch-verif/AGENTS.md` · `include/AGENTS.md` · `docs/architecture/generic-interconnect-architecture.md` §10"
roadmap_ref:
  project_id: 层次化父侧落点收口 + mem 端口实参跨层支持 + RV32I ISA 缺口 + PortPolicy 三档分化
  phase: phase-6
---

# Improvement: ch-verif 边界流族（单通道 Producer/Consumer + 面语义 traits + 并列记分板）

**主题**: ch-verif 第二族 —— 顶层**协议/边界流面**的通用流量内核（ADR-105）

- **关联 ADR**: `docs/adr/ADR-105-ch-verif-stream-family-traffic-generator.md`（**Accepted** · 2026-12-31 用户签批 · 0 BLOCKER）·
  ADR-104（Accepted · 父决策 · 被 Amends）· ADR-092 · ADR-097 · ADR-098 · ADR-100 · ADR-101
- **关联 change**: `openspec/changes/archive/2026-12-31-ch-verif-stream-family-2026-12/`（2026-12-31 立项 · 2026-12-31 归档 · 含 spec delta · `V# ↔ AC#` 映射见其 proposal.md）
- **契约详文**: `docs/architecture/ch-verif-traffic-library-contract.md` **§10**（边界流族 · **已实施 2026-12-31**）
- **审稿记录**: `.rddf/reviews/ADR-105-ch-verif-stream-family-traffic-generator.md`（oracle 2 轮 + critic 第 1 轮 `APPROVE_WITH_CONDITIONS` · **0 BLOCKER**）
- **来源清单**: `.rddf/reviews/ch-verif-stream-family-gap-and-adr-outline-2026-12.md`（材料 · 非决策记录）

## 架构依据

| 载体 | 内容 |
|---|---|
| `docs/adr/ADR-104-ch-verif-traffic-library.md` | 依赖白名单（§2.3）· 期望/观测双白名单（§2.4）· 一拍微步与记分板契约（§2.5）· §6②/§6③ **不关闭** · §6④ 不迁移存量 |
| `include/ch-cpu/core/{stream_ports.h,mem_bridge.h,pipeline_core.h,fetch_unit.h,data_unit.h,channel_profile.h,payload_codec.h}` | CPU-profile 边界流面（`a_in` / `r_out` / `i_a` / `i_r` / `d_a` / `d_dw` / `d_r` / `a_out` / `dw_out` / `r_in`）· payload = `PacketChannelPayload`（打包 · PA=60 / PDW=49 / PR=53 ≤ 64）· `ch_cpu_pack` 是**建 HDL 节点**的硬件算子（⇒ 禁入验证库）· 核与单元的 `opcode_err` **恒 0** |
| `include/ch-stream/ch_stream_mux.h` + ADR-100 | 裸 ready/valid 面 · `select` = 业务选路（**控制面归测试侧**）· stall 期 `select` MUST 稳定 · `N=3` 越界编码语义 · mux **无 `rst_n`** |
| `include/ch-verif/ch_verif_mem_mapped.h` | `MemMappedBfm` 相位接口（`drive_phase` / `sample_phase` / `update_phase` / `notify_reset`）· `MemMappedScheduler`（单调度器 · 复位期跳过 `update_phase`）· `detail::require_bindable`（`num_srcs()==0` + node id 在 `data_map()` + 同 Simulator 不重复绑）· 编译期误绑 token 先例 |

## 范围

**在范围**：`include/ch-verif/ch_verif_stream.h`（`StreamProducer` / `StreamConsumer` / `StreamScoreboard`）· 判据用例 + 编译负例 TU（+ 正例对照）· 覆盖台账 `.rddf/checks/ch-verif-coverage.tsv` + 新护栏 `scripts/verify_ch_verif_coverage.sh` · 既有护栏的判据面扩展（期望白名单护栏词法禁项 + 依赖护栏 C1 尖括号洞 + C3 禁表）· 描述同步面 · 计数锚点 + CI EXPECT 表。

**不在范围**：协议层驱动器（AXI4-Lite 等 ⇒ ADR-104 §6② **不关闭**）· 随机化（§6③）· 功能覆盖率闭环选型（§6①）· `include/ch-cpu/**` · `include/ch-cache/**` · `include/ch-stream/**` · `include/core/**` · `src/**`（**零 diff**）· 存量测试用例语义迁移 · 跨族桥接（ADR-098 D2 + `InterconnectCrossFamilyGuard` 不放开）· `ch_flow` 族（显式排除 + 机判式重开谓词）· 核内级间 stage token 流口（显式排除）· bundle 多叶 `ch_stream<T>` 的直接绑定（须调用方 HDL 打包夹具转接 ⇒ **非目标**）.

## Why

- 现有流量库**只覆盖 canonical MemMapped 面**（面类型**编译期绑定** ⇒ 非 MemMapped 面绑不上）⇒ `ch-cpu` 核 I/D 腿、bridge CPU 侧、fetch/data 外部访存腿、`ch-stream` mux **无法被业务场景驱动**。
- 用户诉求（2026-12-30）：「能否用流量发生器构建**所有** ch-* Stream/Flow 接口逻辑模块的测试或示例」⇒ 缺口 = **协议/边界流面**（已按用户裁决③ 排除 Flow 与级间 stage 口）。
- 不做本项的代价：每个新增流面器件都要**手写**一份逐拍驱动 + 期望 ⇒ 与「同一个发生器内核跨面族复用」的目标直接冲突。
- 用户真正要的闭环**不是**「多写 5 组流族测试」，而是**护栏先行 + 判据不恒绿 + 覆盖闭合可机判** ⇒ ⇒ 实施顺序必须「护栏收紧（红）→ 实现（绿）」，且每步带**否定对照**（见 metis 结论 D1）。

## What Changes

| # | 改动 | 载体 |
|---|---|---|
| 1 | **单通道 `StreamProducer` / `StreamConsumer`**（traits = **纯端口叶映射**；traits 与期望纯函数**不持** `Simulator&`，角色类**持** `Simulator&`（沿用 `MemMappedBfm` 绑定惯例）· 不吃 codec） | `include/ch-verif/ch_verif_stream.h` |
| 2 | **并列 `StreamScoreboard`**（携带**通道句柄** · 不改既有 `Scoreboard` / `Scenario`） | 同上 |
| 3 | L1 通道局部不变量 + L2 拓扑匹配期望（1:1 / bridge / core+fetch+data / mux **四类**） | 同上 + 契约详文 §10 |
| 4 | 纯值脚本回调（`StallScript` 只返回 ready 位且禁改 `valid` · `SelectScript` 只返回整数值；由**测试侧**一个 `MemMappedBfm` 子类在 `drive_phase()` 内写 `select` 并注册进同一调度器） | 同上 |
| 5 | 编译期守卫（三物理维度误绑 · token `ch-verif-stream-face-shape` / `ch-verif-stream-role-dir` / `ch-verif-stream-leaf-width` · `if constexpr (valid)` 防级联 · 正例对照**显式实例化被测方法**） | 同上 + `tests/compile_fail/ch_verif_stream_{face,role,width}.cpp` + 正例对照 TU |
| 6 | 覆盖台账 + 新护栏（表 B 行集**精确集合相等** · 载体禁通配/禁「同上」· (类,端口组) **划分守恒** · `--self-test` 全项投毒 · `ci.yml` 两处调用 + `guard-reachability.md` 登记 + 可执行位） | `.rddf/checks/ch-verif-coverage.tsv` + `scripts/verify_ch_verif_coverage.sh` |
| 7 | 既有护栏判据面扩展（词法禁项落进 `verify_ch_verif_oracle_whitelist.sh`：**include 类**用「只剥注释、保留字符串」· **符号类**用「剥注释与字符串」· RNG / AXI-Lite / `PacketChannelPayload` / 测试侧 codec 导出符号 · 每条各配投毒负例）+ C1 尖括号洞 + C3 禁表（`ch-stream` / `bundle`） | `scripts/verify_ch_verif_*.sh` |
| 8 | 描述同步（`include/AGENTS.md` · `docs/architecture/generic-interconnect-architecture.md` §10 · `include/ch-verif/AGENTS.md` · `ch_verif.h` · 契约详文 §10 · 根 `AGENTS.md` **护栏索引行/计数**（**先量后改**，禁加散文）） | 治理面 |
| 9 | 登记面：CI `EXPECT` 表新增流族 `verilator_e2e` 目标与**手钉**下界 · 运行预算登记（新增 ctest）· 五个计数锚点 | `.github/workflows/ci.yml` · `.rddf/checks/runtime-budget-registry.tsv` · 根 `AGENTS.md` |
| 10 | **ADR-104 Amends ①–④ 的正文改写**（落点 = 引文唯一匹配；实施者留 `grep -Fc == 1` 证据） | `docs/adr/ADR-104-ch-verif-traffic-library.md` |

## Acceptance

> 判据形态 = ADR-105 §5 的 `V1`–`V12`（**总括**）；下表逐条给出**落地形态**（载体 + 命令 + 否定对照）。
> ⚠️ `V1`–`V12` 的**判据口径**以 ADR-105 §5 为准；本表是**实施侧落点**，不替代 ADR。

| V# | 可机判判据 | 载体 / 命令 | 否定对照（投毒） |
|---|---|---|---|
| V1 | 依赖白名单配置与 ADR-104 §2.3 **逐字相同**；C1 对 `<ch-stream/...>` / `<bundle/...>` 必红；C3 禁表含两者 | `bash scripts/verify_ch_verif_no_forbidden_dep.sh` + `--self-test` | 尖括号 include 投毒 ⇒ 必红 |
| V2 | 三类误绑**编译期**失败且诊断行**只**含指定 token（不含 `no member named` 等形状硬错误） | `tests/compile_fail/ch_verif_stream_*.cpp` + 正例对照 TU（CMake `foreach` + `-DTOKEN`） | 需扩 `expect_compile_failure.cmake`（只 `MATCHES` ⇒ 不拒绝形状硬错误）⇒ 新增专用检查 + 自测 |
| V3 | 库内无 `ch-stream/` `bundle/` `ch-cpu/` include；无 `.select` 成员访问；期望右值无 `get_port_value(` | `verify_ch_verif_oracle_whitelist.sh`（**include 类保留字符串** · 符号类剥字符串） | 各禁项一条投毒负例 |
| V4 | mux 数据面可驱动；`select` 由 `SelectScript` 给；stall 期 `select` 计划值不变；`N=3`+`select=3` ⇒ `out_valid=0` 且全部 `in{i}_ready=0` | 流族判据用例（根 `tests/test_ch_verif_stream_*.cpp`） | DUT 侧错接夹具（`select` 偏置 +1 / 交换进线） |
| V5 | 基线**先绿**且每通道握手计数 > 0；M1–M6 各命中**指定 token**（子串匹配）；表 B 每行 ≥1 个 **DUT 侧负向夹具** | 常驻负向单测（断言 token）+ 一次性变异证据（`.rddf/checks/ch-verif-verification-evidence.md`） | M1/M2 `stream-hold` · M3 `stream-xchan` · M4 `stream-reorder` · M5 `stream-count` · M6 `stream-value`（**两两互不包含**；**禁** `REQUIRE_THROWS_WITH` 全串相等） |
| V6 | 扫描面（① 递归 `tests/**/test_ch_verif_*.cpp` ∪ ② `examples/**/tests/test_ch_verif_*.cpp`）与**判据④ 逃逸防线**（依赖触发 · 豁免 ≠ 免检）**不回归** | `verify_ch_verif_oracle_whitelist.sh` + `--self-test`（**已在 X1 change 落地** ⇒ 本 change 只验证不回归） | 现有 6 例自证 |
| V7 | 双后端真实执行（`mark_verilator_ran()` 在全部断言之后）+ CI **逐 target** 核验 marker（**`-V`** + 手钉下界 + 清单完整性 + 5 个 WARN-skip 文案大小写不敏感） | 根 `tests/` 用 `add_dual_backend_test`；examples 用手工四件套（**禁**在 examples 调 `add_dual_backend_test`） | CI `EXPECT` 表新增流族目标 |
| V8 | 绑定前后**扁平 Verilog sha256 逐字节相同** + 注入 `ch_reg` 后必变（**不引入新的「节点集合」谓词** —— 沿用 ADR-104 V8 既有形态） | `tests/test_ch_verif_driver.cpp` 同款判据 | `ch_reg` 投毒 |
| V9 | 台账**表 B 行集**与 ADR-105 表 B **精确集合相等**（比较键 = 器件标识 + 通道组集合 + 角色组集合，**不比散文**）；每行载体 = 具体 `.cpp` + 具名 `TEST_CASE` | `scripts/verify_ch_verif_coverage.sh` | 行集多/少一行 · 载体不存在 · 用例不存在 · 通配 · 「同上」· 触发字段 `—` ⇒ 各必红 |
| V10 | (`__io` 所属类, 具名端口组) 清点集 **==** 表 A ∪ B ∪ C 登记集（**端口组算法见 change `design.md`**） | 同上 | 合成未登记类 / 新增 `include/ch-*` 目录 ⇒ 必红 |
| V11 | 既有护栏清单全绿 + 描述同步面完成 + **按实际变动**同步锚点 + 快照表 + `verify_agents_size` 实测（当前 **70,696 B** / 上限 73,728 B ⇒ 余量 3,032 B，**禁加散文**） | 护栏清单见 ADR-105 V11 | — |
| V12 | 库内无 RNG / AXI-Lite 通道词 / `PacketChannelPayload` 字样 / 测试侧 codec 支持头**具名导出符号**；ADR-104 §6②③ **按文本**逐字相同（**不按行号**）；change `proposal.md` 范围段显式列三项不做 | `verify_ch_verif_oracle_whitelist.sh` 词法禁项 + 文本比对 | 每条禁项一条投毒负例 |

## Capabilities

| # | 能力 | 验收载体 |
|---|---|---|
| CAP-1 | 单通道 Producer / Consumer（面 traits 注入 · 编译期守卫） | `include/ch-verif/ch_verif_stream.h`（AC-V1/V2/V3） |
| CAP-2 | 并列 `StreamScoreboard`（L1 + L2 两层不变量 · 通道句柄） | 同上（AC-V5/V9） |
| CAP-3 | 纯值控制面脚本（stall / select · 测试侧 `MemMappedBfm` 写入 `select`） | 同上（AC-V4） |
| CAP-4 | 覆盖台账 + 机判护栏 + 词法禁项 | `.rddf/checks/ch-verif-coverage.tsv` + 两个护栏脚本（AC-V1/V3/V9/V10/V12） |
| CAP-5 | 跨族复用（bundle 多叶打包夹具转接） | ❌ **非目标（后续）** —— 本批**不**放开跨族桥接（ADR-098 D2） |

## Impact

- **新增公开面**：`ch::ch_verif::StreamProducer` / `StreamConsumer` / `StreamScoreboard` + 头 `ch_verif_stream.h` ⇒ **不登记** `example-only-headers.tsv`（经 `ch_verif.h` 有库侧消费者）。
- **依赖面**：**白名单逐字不变**（只收紧 C1 尖括号洞 + C3 禁表）⇒ 不新增硬件子系统依赖。
- **CI 墙钟**：新护栏的主判据 + `--self-test`；流族 `verilator_e2e` 目标各一次 verilator 编译（预算按 `runtime-budget-registry.tsv` 登记）。
- **根 `AGENTS.md`**：护栏索引行 + 计数（**先量后改**；当前 70,696 B / 上限 73,728 B）。
- **共享文件**：见 front-matter `上游依赖` 的互斥清单 ⇒ 与 X1 change 并行时**后合入者统一刷新**。

## metis 结论

- **第 1 轮（2026-12-30 · planner 主会话）已逐条处置**（metis 输出为**材料**，判定与处置由 planner 落盘）。**本 change 尚未立项** ⇒ 多数处置 = 「**立项前必须补齐**」（落 change 的 `design.md` / `tasks.md`），而非本稿改写。

| # | 严重度 | finding | 处置 |
|---|---|---|---|
| N1 | BLOCKER | AC-1 把验收整体推回 ADR（`载体 = ADR-105 §5`）⇒ 无独立可执行判据 | ✅ AC 改为**逐 V 表**（判据 / 载体 / 命令 / 否定对照），`V1`–`V12` 降为总括 |
| N2 | BLOCKER | `(类,端口组)` 粒度与**提取算法**未定义 ⇒ AC-3/V10 必红或恒绿 | ⏳ **立项前必须补齐**：change `design.md` 写死（枚举对象 = `include/ch-*/**` 的 `__io` 块 · 组名 = 顶层成员名并对已知 bundle 展开叶集合 · 类名去模板实参 + `ChStreamICache→ChStreamDCache` · 条件特化取并/取代表 · **逐类登记**既有 26 个 `__io` 类，禁「N 个」） |
| N3 | BLOCKER | V2 完全缺落地形态（token / TU / CMake / 诊断行判据） | ⏳ **立项前必须补齐**：三 token 原文 + `foreach` 注册 + **扩 `expect_compile_failure.cmake`**（拒绝形状硬错误诊断）+ 自测负例（V2 行已登记） |
| N4 | BLOCKER | V1 缺独立判据（白名单逐字比对 / C1 尖括号 / C3 禁表落地） | ⏳ **立项前必须补齐**（V1 行已登记） |
| N5 | SHOULD_FIX | 「不持 `Simulator&`」作用域有二义 | ✅ 写死：**traits 与期望纯函数**不持；**角色类持** `Simulator&` |
| N6 | SHOULD_FIX | `PrevScriptState` / cycle 归属 / `select` 写入落点未定 | ⏳ **立项前必须补齐**（`SelectDriver` 子类在 `drive_phase()` 写 `select` + `register_bfm`；`PrevScriptState` 字段清单；cycle 由 BFM 本地计数） |
| N7 | SHOULD_FIX | M1–M6（一次性变异）与 DUT 侧负向夹具（常驻）混淆 | ✅ AC-V5 行拆「常驻负向单测」与「一次性变异证据（写 `.rddf/checks/ch-verif-verification-evidence.md`）」 |
| N8 | SHOULD_FIX | AC-6「节点集合」是新谓词（ADR-104 V8 先例只有扁平 Verilog sha256） | ✅ V8 行改「**不引入**新的「节点集合」谓词 ⇒ 沿用 ADR-104 V8 既有形态」 |
| N9 | SHOULD_FIX | 「行集精确集合相等」未定义**行键**（散文改动会误红） | ✅ V9 行写死比较键（器件标识 + 通道组集合 + 角色组集合，**不比散文**） |
| N10 | SHOULD_FIX | AC-4「每族」计数单位不明 | ✅ 改「**表 B 每行（B1–B5）**各 ≥1 个 DUT 侧负向夹具，逐行列具名 `TEST_CASE`」 |
| N11 | SHOULD_FIX | 词法禁项的**宿主与词表**缺 | ⏳ **立项前必须补齐**（落 `verify_ch_verif_oracle_whitelist.sh` 的哪条判据 + include 类保留字符串 / 符号类剥字符串 + 全词表 + 每条投毒负例） |
| N12 | SHOULD_FIX | AC-7 相对 V12 缩水 | ⏳ V12 行补齐（测试侧 codec 导出符号禁项 · 按文本不按行号 · proposal 范围段三项禁止） |
| N13 | SHOULD_FIX | V4 / V5 / V6 / V9 / V10 的操作性缺项 | ⏳ 逐条落进 change `tasks.md`（V4 行已登记；其余见 V 行） |
| N14 | SHOULD_FIX | 复位 / 清空 / 超时 / 期望队空收到握手 / quiescence 的 K 值 等边界未定 | ⏳ **立项前必须补齐**（写进 change `design.md` + 各自用例） |
| N15 | SHOULD_FIX | 反压 `ready` 的驱动归属 + 绑定校验 + `idle()` 语义 | ⏳ **立项前必须补齐**（每个通道一个角色对象 · `ready` 默认 1 · `drive_phase` 唯一写点 · 「期望为空收到握手 ⇒ 抛 unexpected」先于 `idle()`） |
| N16 | SHOULD_FIX | mux 特化边界（`N` / `T` / `select` 位宽 / 无 `rst_n` ⇒ 不调 `set_reset_source`） | ⏳ **立项前必须补齐**（写进 design.md + 具名用例） |
| N17 | SHOULD_FIX | traits 注入与宿主 codec 归属未落 | ⏳ **立项前必须补齐**（测试侧纯 `uint64_t` codec 头路径+名字 · PA=60/PDW=49/PR=53 的 `static_assert` 真值源；该文件名/导出符号入 V12① 禁项表） |
| N18 | SHOULD_FIX | 新测试文件踩既有护栏的坑（命名 / `@expect-source` / `rst_n` 逐用例驱动 + 注释不写类名 / 豁免文件 0 宏 / ODR inline） | ⏳ 落成 change 的**显式 task**（含 `rst_n` 纪律） |
| N19 | SHOULD_FIX | 计数锚点与 CI 连带项（`EXPECT` 表 + 快照） | ✅ What Changes #9 + V7 行 |
| N20 | SHOULD_FIX | ADR-104 Amends ①–④ 的**落地归属**未定 | ✅ What Changes #10（实施者留 `grep -Fc == 1` 证据） |
| N21 | SHOULD_FIX | 「共享文件互斥」清单不全 | ✅ front-matter `上游依赖` 扩为**逐文件清单** |
| N22 | SHOULD_FIX | 缺「验证命令清单」 | ✅ AC 表逐行给命令 |
| N23 | SHOULD_FIX | 实施顺序 / 任务粒度（DAG） | ⏳ **立项前必须补齐**（护栏收紧 + 自测 → 头/角色/traits → scoreboard → 表 B 逐行夹具 → 编译负例 + 正例对照 → 词法禁项 → 台账（依赖用例名冻结）→ CI/锚点/文档 → 回归全护栏；≈ 25–35 个 2–5 分钟 task） |
| N24 | NITS | 「覆盖清单台账」与功能覆盖率台账混读 | ✅ 统一称「**覆盖清单台账（纯登记）**」+ 显式注明 ≠ ADR-104 §6① |
| N25 | NITS | Capabilities 表状态词空洞 + CAP-5 制造「部分交付」假象 | ✅ 每行补验收载体；CAP-5 标「非目标（后续）」 |
| N26 | NITS | 测试载体位置未定（根 `tests/` vs `examples/`） | ✅ **定为根 `tests/test_ch_verif_stream_*.cpp`**（`add_dual_backend_test`）+ `tests/compile_fail/ch_verif_stream_*.cpp` + 正例对照 ⇒ 不新增 examples 目录 ⇒ 不触发 `.non-product-lines` / `EXAMPLES_TEST_SOURCES` / C4 三处登记 |
| N27 | NITS | 「用户要的闭环 = 护栏先行」未进 What Changes 顺序 | ✅ Why 补该句 + What Changes #6/#7 标注「**先落**（护栏收紧 → 实现）」 |
