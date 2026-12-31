# ch-verif-stream-family-2026-12

**ac_sharing**: full
**source_improvement**: ch-verif-stream-family-2026-12
**siblings**: [ch-verif-dev-cache-scenarios-2026-12]

## Why

- **现状**：ch-verif 只覆盖 canonical MemMapped 面（面类型**编译期绑定** ⇒ 非 MemMapped 面绑不上）⇒ `ch-cpu` 核 I/D 腿、bridge CPU 侧、fetch/data 外部访存腿、`ch-stream` mux **无法被业务场景驱动**。
- **用户诉求**（2026-12-30）：「能否用流量发生器构建**所有** ch-* Stream/Flow 接口逻辑模块的测试或示例」⇒ 缺口 = **协议/边界流面**（已按用户裁决③ 排除 `ch_flow` 族与核内级间 stage 流口）。
- **不做的代价**：每个新增流面器件都要**手写**一份逐拍驱动 + 期望 ⇒ 与「同一个发生器内核跨面族复用」的目标直接冲突。
- **用户真正要的闭环**（metis 指出）：**护栏先行 + 判据不恒绿 + 覆盖闭合可机判** ⇒ ⇒ 实施顺序 MUST 是「护栏收紧（红）→ 实现（绿）」，每步带**否定对照**。

> 完整推导见 `docs/adr/ADR-105-ch-verif-stream-family-traffic-generator.md`（Accepted · 2026-12-31 用户签批）+ `.rddf/reviews/ADR-105-ch-verif-stream-family-traffic-generator.md`（oracle 2 轮 + critic 1 轮审稿记录）。本节只留**本稿增量**。

## What Changes

**In Scope**:

- **新库头** `include/ch-verif/ch_verif_stream.h` ⇒ `ch::ch_verif::StreamProducer` · `StreamConsumer` · `StreamScoreboard`（**公开名固定** · 头名**刻意避开 `ch_stream` 子串** ⇒ 词法护栏不自撞）；traits = **纯端口叶映射**（不持 `Simulator&` · 不吃 codec）⇒ **依赖白名单逐字不变**；
- **两层不变量**：L1 通道局部（DUT 输出反压保持 / 源端自检保持）· L2 拓扑匹配（1:1 直通 / bridge / core+fetch+data / mux **四类**）⇒ **不在请求-响应通道上套「笔数相等」**；
- **纯值控制面脚本**：`StallScript`（只返回 ready 位 · 禁改 `valid`）· `SelectScript`（只返回整数 · 由测试侧 `MemMappedBfm` 子类在 `drive_phase()` 写入）⇒ 库内核**不读** `select`；
- **编译期守卫**：三物理维度误绑（面形状 / 角色方向 / 叶位宽）+ **固定 token**（`ch-verif-stream-face-shape` / `ch-verif-stream-role-dir` / `ch-verif-stream-leaf-width`）+ `if constexpr (valid)` 防级联 + 正例对照**显式实例化被测方法**；
- **判据用例**：表 B 五行（bridge CPU 侧 · core I/D 腿 · fetch · data · mux）各 ≥1 **DUT 侧负向夹具**（双后端必红）+ M1–M6 变异清单（固定 token · **子串匹配**）；
- **覆盖清单台账** `.rddf/checks/ch-verif-coverage.tsv`（四元组 · 载体禁通配/禁「同上」· 排除项带机判式重开谓词）+ 新护栏 `scripts/verify_ch_verif_coverage.sh`（`(类,端口组)` 划分守恒 · `--self-test` · `ci.yml` 两处调用 + `guard-reachability.md` 登记 + 可执行位）；
- **既有护栏面扩展**：期望白名单护栏的词法禁项（器件/面符号 · RNG · AXI-Lite 词 · `PacketChannelPayload` · 测试侧 codec 导出符号）+ C1 尖括号洞收紧 + C3 禁表（`ch-stream` / `bundle`）⇒ 词法禁项 MUST 落在**既有**脚本（已在 CI ⇒ 零新增调用点）；
- **ADR-104 Amends ①–④ 的正文改写**（落点 = 引文唯一匹配 · 实施者留 `grep -Fc == 1` 证据）；
- **描述同步面**：`include/AGENTS.md` · `docs/architecture/generic-interconnect-architecture.md` §10 · `include/ch-verif/AGENTS.md` · `ch_verif.h` · 契约详文 §10（**先量后改**，根 `AGENTS.md` 禁加散文）。

**Out of Scope**:

- 协议层驱动器（AXI4-Lite 等 ⇒ ADR-104 §6② **不关闭**）· 随机化（§6③）· 功能覆盖率闭环选型（§6①）；
- `include/ch-cpu/**` · `include/ch-cache/**` · `include/ch-stream/**` · `include/core/**` · `src/**`（**零 diff**）；存量测试用例语义迁移（ADR-104 §6④）；
- 跨族桥接（ADR-098 D2 + `InterconnectCrossFamilyGuard` **不放开**）· bundle 多叶 `ch_stream<T>` 的直接绑定（须调用方 HDL 打包夹具转接 ⇒ **非目标**）；
- `ch_flow` 族（**显式排除** + 机判式重开谓词）· 核内级间 stage token 流口（**显式排除**）；
- **不**把 CPU-profile 编解码放进库（宿主 codec 在测试侧）· **不**改 `include/ch-cpu/**`。

## Capabilities

- **新增 capability**：`ch-verif-stream`（change-local delta · `added ch-verif-stream`）—— 边界流族的单通道角色 / 面语义 traits / 两层不变量 / 纯值控制面 / 覆盖台账：
- **Requirement: 流族单通道角色与面语义 traits（req-stream-roles）** —— 单通道 Producer/Consumer · traits = 纯端口叶映射 · 宿主 codec 在测试侧 · 编译期方向/位宽约束
- **Requirement: 流族记分板与两层不变量（req-stream-oracle）** —— 并列 `StreamScoreboard`（带通道句柄）· L1 通道局部 + L2 拓扑匹配四类 · drain+quiescence 判笔数 · 复位钩子豁免
- **Requirement: 流族控制面归属与纯值脚本（req-stream-control）** —— 库不读 `select` · 纯值脚本回调 · 期望纯函数 / 观测读 `ch_out` · stall 期 select 计划值不变
- **Requirement: 覆盖清单台账与机判护栏（req-coverage-ledger）** —— 四元组台账 + 精确集合相等 + `(类,端口组)` 划分守恒 + 词法禁项各有投毒负例
- **MODIFIED `ch-verif`**：`req-roles`（追加流族角色与 traits）· `req-oracle`（扫描面 + 逃逸防线）· `req-dependency`（白名单逐字不变 + 尖括号洞收紧 + 禁表）

## Impact

- **正面**：ch-cpu 核 I/D 腿、bridge CPU 侧、fetch/data 外部访存腿、ch-stream mux 从「无激励能力」变为**可由业务场景驱动**；覆盖面从形容词变成**可机判台账**；期望侧**不恒绿**（L1 DUT 保持判据 + L2 拓扑匹配 + DUT 侧负向夹具）。
- **负面**：新增公开面（3 个类 + 1 个头）· **新护栏脚本** + 既有护栏判据面扩展 ⇒ 收紧面**可能**误红既有写法（投毒自证必需）· **共享文件竞态**（与 X1 change 并行 ⇒ 已登记合并顺序）· 根 `AGENTS.md` 余量（当前 70,696 B / 上限 73,728 B ⇒ **先量后改**）。
- **风险**：traits 过度设计（⇒ 泛化上限 = 表 A/B 所需的最小抽象）· 白名单被绕过（⇒ 白名单逐字不变 + 尖括号洞 + 禁表 + sha256 不变）· 恒绿（⇒ 期望函数不持 `Simulator&` + 通道句柄 + DUT 侧负向夹具）。
- **不做**：不改任何硬件行为 ⇒ 对 RTL 产物面**零影响**。

## Acceptance

> 判据 = ADR-105 §5 的 `V1`–`V12`（**逐条对应**）；change AC 编号与 `V#` 的映射在本节末给出（**同时**回填 ADR 元数据的 AC 映射）。

- [ ] **V1（依赖白名单逐字不变 + 收紧到位）**：正向白名单配置与 ADR-104 §2.3 **逐字相同**；C1 对 `<ch-stream/...>` / `<bundle/...>` **判红**；C3 禁表含两者；C1/C2/C3 全绿 + `--self-test` 投毒必红 / 还原复绿
- [ ] **V2（误绑编译期失败 · 三物理维度 + 固定 token）**：三类负例各 ≥1 compile-fail TU（面形状 / 角色方向 / 叶位宽）+ 固定 token + `if constexpr` 防级联 + 正例**显式实例化被测方法**；诊断行匹配 MUST 排除形状硬错误（`no member named` / `no matching constructor`）
- [ ] **V3（表 B 行 1–4 可驱动 + 可 grep 不变量）**：bridge CPU 侧（含 `fabric` 侧 `MemMappedResponder` 夹具）/ 核 I/D 腿 / fetch / data 可驱动；期望来自协议不变量或预装载/手推图案；grep 不变量（**只剥注释、保留字符串**）：① 无 `ch-stream/` `bundle/` `ch-cpu/` include ② 无 `.select` 成员访问 ③ 期望右值不含 `get_port_value(`
- [ ] **V4（B5 mux 可驱动 + 控制面归测试侧 + 越界语义）**：mux 数据面可驱动；`select` 由 `SelectScript` 给；stall 脚本只返回 ready 位且不持 `sim`、禁改 `valid`；stall 期 `select` 计划值不变；`N=3`+`select=3` ⇒ `out_valid=0` 且全部 `in{i}_ready=0`；路由期望用 producer 的 C++ 模型值算出并与 DUT `out_*` 同拍比对
- [ ] **V5（两层不变量 + 变异清单 + DUT 侧负向夹具）**：**基线先绿且每通道握手计数 > 0**；**表 B 每行** ≥1 个 DUT 侧负向夹具（双后端必红）；M1–M6 命中**指定 token**（`stream-hold` / `stream-xchan` / `stream-reorder` / `stream-count` / `stream-value`，两两互不包含）且用**子串匹配**（**禁** `REQUIRE_THROWS_WITH` 全串相等）
- [ ] **V6（扫描面 + 逃逸防线 + 正例对照）**：① 递归 `tests/**/test_ch_verif_*.cpp` ∪ ② `examples/**/tests/test_ch_verif_*.cpp`；ch-verif 测试逃出扫描面 ⇒ 必红（依赖触发）；豁免文件 MUST 含 0 个测试宏；普通测试 ⇒ 绿
- [ ] **V7（双后端真实执行 + 手推锚点 + CI 逐 target 核验）**：按域分别注册（根 `tests/` 用 `add_dual_backend_test` · examples 手工四件套，**禁**在 examples 调 `add_dual_backend_test`）；verilator 半在**全部断言之后**调 `mark_verilator_ran()`；CI 逐 target（**`-V`** + 手钉下界 + 清单完整性 + 5 个 WARN-skip 文案大小写不敏感）；禁以 `current_kind()` 改变激励/期望
- [ ] **V8（不恒绿 + 不产生硬件节点）**：绑定前后**扁平 Verilog sha256 逐字节相同** + `ch_reg` 投毒必变（**不**引入新的「节点集合」谓词）；库内无业务魔数 / 器件符号 / 硬件形态符号
- [ ] **V9（覆盖面闭合 + 台账精确相等 + 载体真实）**：台账**表 B 行集**与 ADR-105 表 B **精确集合相等**（比较键 = 器件标识 + 通道组集合 + 角色组集合，**不比散文**）；每行载体 = 具体 `.cpp` + 具名 `TEST_CASE`（禁通配 / 禁「同上」）；排除项带类别 + 理由 + 机判式重开谓词 + 基线快照（**禁空占位**）；**实跑**放 `ci.yml` 的 build 之后
- [ ] **V10（覆盖面不被静默扩大 · (类,端口组) 划分守恒）**：清点集 **==** 表 A ∪ B ∪ C 登记集（精确相等）⇒ 新增 ch-* 目录 / 缺失登记的类或端口组 / 别名未归一 ⇒ 必红；**禁**「N 个 `__io`」式模糊计数；护栏 + `--self-test` + `ci.yml` 两处调用 + 可达性登记
- [ ] **V11（既有护栏不回归 + 文档/台账同步 + 按实变同步锚点）**：护栏清单全绿；描述同步面完成；**按实际变动**同步受影响锚点 + 根 `AGENTS.md` 非锚点快照表**原地改数字**；`verify_agents_size` 实测 ≤ 73,728 B（**先量后改**）
- [ ] **V12（不关闭 ADR-104 §6②/§6③ · 机判三条）**：① 库内无 RNG / AXI-Lite 通道词 / `PacketChannelPayload` 字样 / 测试侧 codec 导出符号（各有投毒负例）② ADR-104 §6②/§6③ 两行**按文本**逐字相同（**不按行号**）③ change `proposal.md` 范围段显式列「不做 AXI4-Lite 协议驱动器 · 不做库内随机化发生器 · 不做功能覆盖率闭环选型」

### V# ↔ AC# 映射（**回填 ADR 元数据用**）

| ADR-105 V# | 本 change AC# | 载体（task 落点） |
|---|---|---|
| V1 | AC-1 | `scripts/verify_ch_verif_no_forbidden_dep.sh`（尖括号洞 + 禁表） |
| V2 | AC-2 | `tests/compile_fail/ch_verif_stream_*.cpp` + 正例对照 |
| V3 | AC-3 | `tests/test_ch_verif_stream_*.cpp`（表 B 行 1–4） |
| V4 | AC-4 | `tests/test_ch_verif_stream_mux.cpp`（B5 行） |
| V5 | AC-5 | 同上 + `.rddf/checks/ch-verif-verification-evidence.md` |
| V6 | AC-6 | `scripts/verify_ch_verif_oracle_whitelist.sh`（判据 ④） |
| V7 | AC-7 | `tests/CMakeLists.txt` + `.github/workflows/ci.yml` |
| V8 | AC-8 | `tests/test_ch_verif_driver.cpp` 同款 sha256 判据 |
| V9 | AC-9 | `.rddf/checks/ch-verif-coverage.tsv` + `scripts/verify_ch_verif_coverage.sh` |
| V10 | AC-10 | 同上（清点域） |
| V11 | AC-11 | 护栏清单 + 描述同步面 |
| V12 | AC-12 | 词法禁项 + ADR-104 文本比对 + proposal 范围段 |

## 用户可见变更

- **新增公开 API**：`ch::ch_verif::StreamProducer` · `StreamConsumer` · `StreamScoreboard`（头 `include/ch-verif/ch_verif_stream.h`）⇒ 库**非 synthesizable** · 不产生硬件节点 · 不进 RTL 产物面。
- **新增测试侧护栏**：`.rddf/checks/ch-verif-coverage.tsv`（覆盖清单台账）· `scripts/verify_ch_verif_coverage.sh`（机判护栏）。
- **既有护栏口径收紧**：期望白名单护栏（扫描面递归 + 逃逸防线 + 词法禁项）· 依赖边界护栏（C1 尖括号洞 + C3 禁表）⇒ **可能**让既有写法转红（故各有投毒负例）。
- **文档面**：ADR-105 签批收口 + ADR-104 的 Amends ①–④ 正文改写（**只改** :24 裁决④ / §2.2 标题 / §2.2「三件套」条 / §2.6 末条 ⇒ §6②③ 零 diff）· 契约详文 §10 · 库族分类表描述同步。
- **计数锚点**：新增用例 ⇒ `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES`（若测试落 examples）逐项同步（**只原地改数字**）。
