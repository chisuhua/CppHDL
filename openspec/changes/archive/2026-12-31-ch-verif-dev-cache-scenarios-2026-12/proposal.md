# ch-verif-dev-cache-scenarios-2026-12

**ac_sharing**: full
**source_improvement**: ch-verif-dev-cache-scenarios-2026-12
**siblings**: []

## Why

- **用户诉求（2026-12-30）**：「决策定后对 ch-cache / ch-dev 补**完整示例**」⇒ 现状只有**组件级**判据（`tests/test_ch_dev.cpp` · `tests/test_ch_cache.cpp`）与 **SoC 级**场景（`examples/ch-riscv-soc-common/tests/test_ch_verif_soc_scenario.cpp`）⇒ **器件级**完整场景缺失。
- **缺口的实际后果**：ch-dev RAM 的**字节道语义**（无 RMW · 邻字节保持）、RegBlock 的 **RO 写不改值 / 写副作用计数**、cache 的**写穿与命中合并**只在组件级用例里被断言 ⇒ 业务场景层（写后读回 + 错误路径族 + 可观测副作用）无载体。
- **对 ADR-104 V7 的贡献（收窄）**：贡献 V7 ①②③（**≥3 个具名 DUT** 的复用覆盖 + 分层错误期望真值表 + 每 DUT 错误路径族）；V7 ④（≥2 Driver 争用）与 ⑤（`len=1` 错误多拍 framing）**仍由既有载体**承载（`tests/test_ch_verif_scenario.cpp` · `tests/test_ch_verif_driver.cpp`）。
- **为什么与 ADR-105 解耦**：本批示例**只**用既有 `MemMappedDriver` / `MemMappedResponder` ⇒ **不依赖**流族新能力 ⇒ 归**独立 change**（ADR-105 §6② + 选项 21）⇒ **不计入** ADR-105 表 B 求和口径 ⇒ 两个 change 可并行（共享文件互斥清单见 improvement front-matter）。

## What Changes

**In Scope**:

- **两个新 examples 目录**（各 1 个 Catch2 判据 target）：
  - `examples/ch-dev/`：`test_ch_verif_dev_scenario`（RAM + RegBlock 器件场景）
  - `examples/ch-cache/`：`test_ch_verif_cache_scenario`（D-cache 器件场景）
- **器件真值表**（测试侧具名文件）：`examples/ch-dev/tests/ch_verif_dev_device_truth_table.h`（**激励与期望同源** + `id < 2^kIDW` 的 `static_assert` 守卫）；
- **期望纪律**：期望全部**手推**（禁抄仿真输出）⇒ 两后端一致 **≠** 正确；cache 场景的期望 = 预装载图案的**机械派生值**与手写字面量互为 `static_assert`（改图案忘改期望 ⇒ 编译期红）；
- **护栏面**：期望白名单护栏新增**判据 ④「扫描面逃逸防线」**（依赖触发 · 零误杀）；CI 的 ch-verif 双后端证据步改**逐 target** 核验（`-V` + 手钉 marker 下界 + 清单完整性 + 5 个 WARN-skip 文案大小写不敏感）；
- **登记面**：`examples/.non-product-lines`（两个新目录的非产品线归属）· 根 `AGENTS.md` **五个**计数锚点 + 非锚点快照表 · `.rddf/checks/product-lines.md`（派生物）· `.rddf/checks/runtime-budget-registry.tsv`（2 条新 ctest）· `scripts/verify_example_assertion_quality.sh` 的 C4 断言数锚点。

### 关键场景

- **GIVEN** 一个 `ChMemMappedRamSlave`（独立夹具实例 · `up` = canonical 从端侧）· **WHEN** 整字写 `0x11223344` → 读回 → **字节道部分写**（`wstrb=0b0010` · `data=0x0000AA00`）→ 读回 · **THEN** 读回值 == 手推期望（`0x11223344` → `0x1122AA44`）· 窗口外读 / 窄读（`size=1`）/ **窗口外写** ⇒ `kRespSlaveErr`（错误拍恒 1 · data 恒 0）· **写提交观测**（`wr_obs_valid` 脉冲 + 地址 + 总线 `wr_beat_data` 原值）**仅 2 个合法写产生**（窗口外写**不产生**）。
- **GIVEN** 一个 `ChMemMappedRegBlock`（`RegSpec` = RW / **RO** / 写副作用三档）· **WHEN** RW 写→读回 · RO 写 `0xFFFFFFFF`→读回 · 两次副作用写 · 一次 `wstrb=0` 的副作用写 · **THEN** RW 读回 == 手推值 · RO 读回 == **复位值**（写不改值）· `wr_se_count` == **2**（`wstrb=0` 的写**不触发**）· 未映射偏移 / 窗口外读 ⇒ `kRespSlaveErr`。
- **GIVEN** 一个 `ChStreamDCache`（**同实例在线**：`up` = Driver · `down` = Responder）· **WHEN** 冷读 → 温读 → 整字写 → 字节道部分写 → 窗口外读 · **THEN** 冷 miss **4 笔**下游单拍读（行基址 + 0/4/8/12）· 温命中 **0 笔** · 写穿**下游恰好 1 笔写**（addr/data/wstrb 正确 + **下游 id 恒 0**）· 命中行按 `wstrb` 合并（部分写后读回 `0x1234AA78`）· 窗口外 = **1:1 旁路**（**不是**错误路径）且下游读 +1。

**Out of Scope**:

- 任何 `include/**` / `src/**` 改动（**零 diff**）· ADR-104 / ADR-105 的任何决策 · 流族新能力（ADR-105）；
- 协议层驱动器 / 随机化 / 功能覆盖率闭环选型（ADR-104 §6①②③ **不关闭**）；
- 存量测试用例语义迁移（ADR-104 §6④）；
- **`len != 0` 多拍错误 framing · 未对齐请求 · `wstrb == 0` 的 RAM 写 · `direct_*` 写口 · 复位在途 · 多 outstanding** ⇒ 由**组件级判据**承载（`tests/test_ch_dev.cpp` · `tests/test_ch_cache.cpp` · `tests/test_ch_verif_driver.cpp`）⇒ 本 change **不覆盖**（⇒「完整示例」= 业务主干 + 可观测副作用 + 读类错误路径，**不是**穷举所有边界）。

## Capabilities

- **不新增 capability**：本 change 是**测试侧交付**（examples 判据 + 护栏 + 登记面）⇒ 主 spec **零 delta** ⇒ 归档用 `openspec archive --skip-specs`。

## Impact

- **正面**：ch-dev / ch-cache 获得**器件级**业务场景（写后读回 + 字节道语义 + 副作用观测 + 读类错误路径）⇒ ch-verif 三件套的「跨器件复用」在**业务层**得到证据。
- **负面**：新增 2 个 ctest target（带 `verilator_e2e` 标签 ⇒ CI 墙钟 **+3 个 verilator half**）· 五个计数锚点 + 快照表 + 派生物登记面 + 运行预算登记 + C4 锚点刷新。
- **风险**：**共享文件竞态**（与流族 change 并行时同改 `ci.yml` / `AGENTS.md` / 两个护栏）⇒ 已登记**后合入者统一刷新**（见 improvement front-matter `上游依赖`）。
- **不做**：不改任何硬件行为 ⇒ 对既有 RTL 产物面**零影响**。

## Acceptance

> 判据与 `.rddf/improvements/ch-verif-dev-cache-scenarios-2026-12.md` 的 AC-1..AC-8 **一一对应**；全部于 2026-12-30/31 落地并复跑。

- [x] **AC-1（双后端全绿）**：两个新 target 在 interpreter + verilator **两后端**各跑一遍同一 C++ 场景 ⇒ 全绿（双后端**合计** 130 + 80 断言 · 每后端 65 / 40）。
- [x] **AC-2（期望与激励同源）**：ch-dev = 一张器件真值表同时生成两者；cache = 预装载图案为唯一激励源，期望**手推字面量**与图案的**机械派生值**互为 `static_assert`（改图案忘改期望 ⇒ **编译期**红）。
- [x] **AC-3（期望全部手推）**：期望 = 字面量常量表 ⇒ 禁抄仿真输出（护栏判据② 对 `exp*`/`oracle*` 命名变量无命中 ⇒ 本批主防线 = AC-2 的 `static_assert` 交叉校验 + 「期望函数不持 `Simulator&`」纪律）。
- [x] **AC-4（错误路径族）**：RAM = 窗口外读 / 窄读 / **窗口外写**；RegBlock = 未映射偏移 / 窗口外；**cache 本 change 不含错误路径**（窗口外 = 1:1 旁路，**不是**错误）⇒ cache 错误路径由 `tests/test_ch_cache.cpp` 承载。
- [x] **AC-5（期望来源 + 登记注释集）**：每个**测试块**（`TEST_CASE` 或 `DUAL_BACKEND_TEST_PAIR`）含 `@expect-source:` / `@observe:`；来源 ∈ {`hand-derived`, `preloaded-pattern`}；护栏判据①②④ 绿（含 `--self-test` PASS + 主判据 OK）。
- [x] **AC-6（守恒 + 质量 + 锚点 + 登记面）**：`verify_example_test_wiring.sh`（C2 锚点 44 == 实测 44）· `verify_example_assertion_quality.sh`（C4 下限 17 / 40）· `verify_test_counts.sh`（五个锚点逐项一致）· `verify_product_lines.sh`（派生物新鲜度）全绿。
- [x] **AC-7（CI 逐 target marker 核验）**：证据步改为逐 target（`-V` + 手钉下界 dev=2 / cache=1 + 清单完整性 + 5 个 WARN-skip 文案大小写不敏感）。
- [x] **AC-8（生产面零 diff）**：`include/**` · `src/**` 未被本 change 触碰 ⇒ `verify_ch_dev_no_forbidden_dep.sh` · `verify_ch_cache_no_cpu_dep.sh` 绿。

### 勘误（实现期发现 · 已闭合）

| # | 现象 | 定位 | 处置 |
|---|---|---|---|
| E-1 | 期望把「小端 byte1 = 0xAA」写成 `0x00AA0000`（实为 byte2）⇒ 读回 `0x11220044` | 真值表字节道常量 | 改 `0x0000'AA00` + 期望 `0x1122'AA44`（**DUT 原本正确 · 期望错**） |
| E-2 | `id` 用到 21 / 17，而 `kIDW=4` ⇒ **运行期截断**（期望 21 实得 5） | 同上 | 改 1..15 + `static_assert(ids_fit(rows, kIDW))` **编译期**钉死 |
| E-3 | cache 只从上游断言写应答 ⇒ 「写穿」**无下游证据** | cache 场景 | 新增 `DownWriteSpy`（逐拍采样 `down.wr_addr_*` / `wr_beat_*`）⇒ 1 笔写 + addr/data/wstrb + **id 恒 0** |
| E-4 | cache 期望字面量与图案**两处独立** ⇒ 改图案忘改期望会静默错 | 同上 | 期望改 `constexpr word_at(图案, off)` 机械派生 **且**与手写字面量互为 `static_assert` |
| E-5 | 真值表头名与既有 `ch_verif_dev_truth_table.h` **同名** | — | 改名 `ch_verif_dev_device_truth_table.h` |

## 用户可见变更

- **无公开 API 变更**（`include/**` · `src/**` 零 diff；不新增/改动任何库头或导出符号）。
- **测试侧新增**：两个 Catch2 判据 target（`test_ch_verif_dev_scenario` · `test_ch_verif_cache_scenario`）⇒ `ctest -L base -R 'test_ch_verif_(dev|cache)_scenario'` 可见；带 `verilator_e2e` 标签 ⇒ 双后端 CI job 也会跑。
- **护栏面新增**：期望白名单护栏的**判据 ④**（扫描面逃逸防线）⇒ 未来任何含 ch-verif 依赖却落在扫描面外的测试会被**判红**（此前是静默漏检）。
- **CI 面**：ch-verif 双后端证据步改逐 target 核验 ⇒ 新增 ch-verif 场景 target 必须登记手钉 marker 下界，否则 CI 判红。
