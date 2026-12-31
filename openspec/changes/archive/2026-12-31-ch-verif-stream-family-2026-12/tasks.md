## Tasks

> TDD 5 步结构（红 → 绿 → 精化 → 变异 → 回归）· 每步 ≤ 2–5 分钟可执行。
> **顺序**：护栏先行（S0 红）→ 实现（绿）→ 台账（依赖用例名冻结）→ CI/锚点/文档 → 回归。
> 阶段划分见 `design.md` §1。

### 0. 准备

- [x] 0.1 读 ADR-105 D1–D6 与契约详文 §10 ⇒ 确认覆盖面 5 行 / 排除 3 类与本稿一致
- [x] 0.2 确认既有 `MemMappedBfm` 相位接口（`drive_phase`/`sample_phase`/`update_phase`/`notify_reset`）与 `MemMappedScheduler::step_once()` 的调用次序
- [x] 0.3 确认 `detail::require_bindable` 的三条校验与「只校验本角色驱动的 `ch_in` 叶」的用法
- [x] 0.4 确认 `ch_verif_pure_lib_tu.cpp` 的存在与 C3 `.d` 闭包的产出路径
- [x] 0.5 确认 `expect_compile_failure.cmake` 的现有判据（只 `MATCHES` ⇒ 不排除形状硬错误）

### 1. 红（护栏先落 · S0）

- [x] 1.1 依赖护栏：C1 尖括号洞收紧（项目库顶层前缀不再无条件豁免）**先落 ⇒ 投毒必红**
- [x] 1.2 依赖护栏：C3 禁表增 `/include/ch-stream/` + `/include/bundle/` **先落 ⇒ 投毒必红**
- [x] 1.3 依赖护栏：`--self-test` 增两条投毒负例（`<ch-stream/...>` · `<bundle/...>`）+ 一条正例（合法标准库头不误报）
- [x] 1.4 期望白名单护栏：词法禁项**宿主与词表**落进脚本（include 类保留字符串 / 符号类 / RNG / AXI-Lite / `PacketChannelPayload` / 测试侧 codec 导出符号）**先落 ⇒ 各自投毒必红**
- [x] 1.5 期望白名单护栏：`--self-test` 增 6 条投毒负例（每条禁项一条）+ 1 条正例（合法标识符不误报）
- [x] 1.6 新护栏骨架 `scripts/verify_ch_verif_coverage.sh`（台账空 ⇒ 报红）+ `--self-test` 投毒清单骨架
- [x] 1.7 诊断行检查：扩 `expect_compile_failure.cmake`（要求**静态断言诊断行**且排除形状硬错误）或新脚本 + 自测负例（硬错误但源码行含 token ⇒ 必须判失败）

### 2. 绿（库实现 · S1–S3）

- [x] 2.1 `include/ch-verif/ch_verif_stream.h` 骨架：`StreamProducer` / `StreamConsumer` + traits 纯端口叶映射
- [x] 2.2 编译期守卫：方向 + 位宽（`valid`/`ready` == 1 · payload == traits 宽且 ≤ 64）+ 三固定 token + `if constexpr (valid)` 防级联
- [x] 2.3 `ch_verif.h` 聚合新头 ⇒ 库侧有消费者 ⇒ **不**登记 `example-only-headers.tsv`
- [x] 2.4 `StreamScoreboard`：通道句柄（`const void*`）+ `expect(ch,…)` / `on_complete(expected_ch, observed_src_ch, …)`
- [x] 2.5 L1 判据：consumer 侧 DUT 输出反压保持 + producer 侧源端自检保持（**标注为 BFM 自检**）
- [x] 2.6 L2 判据：四类拓扑各自的期望来源与比对方式（1:1 / bridge / core+fetch+data / mux）
- [x] 2.7 复位 / pending / quiescence K（默认 4）/ idle 与 unexpected 语义
- [x] 2.8 纯值脚本：`StallScript`（只返回 ready 位）· `SelectScript`（只返回整数 · `PrevScriptState` 四字段）
- [x] 2.9 测试侧 `SelectDriver`（`MemMappedBfm` 子类 · `drive_phase()` 写 `select` · 注册进同一调度器）
- [x] 2.10 宿主 codec：`tests/ch_verif_stream_codec.h`（纯 `uint64_t`）+ `PA=60`/`PDW=49`/`PR=53` 的 `static_assert` 真值源

### 3. 精化（表 B 逐行 · S4）

- [x] 3.1 行 1 bridge CPU 侧：`a_in`/`dw.dw_in`/`r_out` + **`fabric` 侧 `MemMappedResponder` 夹具**（否则 `r_out` 永不到来 ⇒ 超时）
- [x] 3.2 行 1 夹具：`kWriteCapable=false` 变体**只**绑 `a_in`/`r_out`（**无** `dw_in`）
- [x] 3.3 行 2 core I/D 腿：`i_a`/`i_r`/`d_a`/`d_dw`/`d_r` + TB 响应计划 + 真实观测口（**禁**套 bridge 的 `opcode_err` 公式）
- [x] 3.4 行 3 fetch：`a_out`/`r_in`（**禁**绑不存在的 `dw_out`）
- [x] 3.5 行 4 data：`a_out`/`dw_out`/`r_in`
- [x] 3.6 行 5 mux：`N ∈ {2,3,4,8}` 的 `in{i}_*`/`out_*` + `T=ch_bool` smoke + **`N=3` + `select=3` 越界用例**（`out_valid=0` 且全部 `in{i}_ready=0`）
- [x] 3.7 表 B 每行 ≥1 个 **DUT 侧负向夹具**（mux `select` 偏置 +1 / 交换 `in0/in1` 进线 · bridge 响应 `tag` 错一位 · core `i_r` 的 `tag` 回错 · fetch/data 的 `r_in` 反压保持被破坏）⇒ 双后端**必红**
- [x] 3.8 复位 / 空闲 / 超时用例 R-1..R-6（design.md §11）
- [x] 3.9 每个用例的 `@expect-source:` + `@observe:`（DUT **输出**端口名）+ 逐 `TEST_CASE` 驱动 `rst_n` + 注释**不写**带 `rst_n` 的类名

### 4. 编译负例与正例对照（S5）

- [x] 4.1 负例 TU：面形状（token `ch-verif-stream-face-shape`）
- [x] 4.2 负例 TU：角色方向（token `ch-verif-stream-role-dir`）
- [x] 4.3 负例 TU：叶位宽（token `ch-verif-stream-leaf-width`）
- [x] 4.4 诊断行检查接入（排除形状硬错误）+ 三条负例实跑**必红**且 token 命中
- [x] 4.5 正例对照 TU（**显式实例化被测方法体** ⇒ 成员体真被编译）+ 编译通过
- [x] 4.6 CMake `foreach` 注册（`-DTOKEN`）+ `CTEST_TOTAL` 增量记账

### 5. 变异（M1–M6 · V5）

- [x] 5.1 **基线先绿** + 每通道握手计数 > 0（否则坏记分板也能「转红」通过）
- [x] 5.2 M1（producer 在 `ready==0` 期间改 payload）⇒ token `stream-hold`
- [x] 5.3 M2（producer 在 `ready==0` 期间撤 `valid`）⇒ token `stream-hold`
- [x] 5.4 M3（scoreboard 合成单测：`observed_src_ch = B` 而 `expected_ch = A`）⇒ token `stream-xchan`
- [x] 5.5 M4（scoreboard 合成单测：提交序 `[a,b]` + 观测完成序 `[b,a]`）⇒ token `stream-reorder`
- [x] 5.6 M5（已真实握手但记分板漏记第 K 笔）⇒ token `stream-count`
- [x] 5.7 M6（`submit(P)` 之后篡改发往 DUT 的 payload）⇒ token `stream-value`
- [x] 5.8 每条用**子串匹配**（`REQUIRE_THAT(e.what(), Catch::Matchers::ContainsSubstring(token))`）⇒ **禁** `REQUIRE_THROWS_WITH`（本仓 Catch2 v3.7 该重载走 `Equals` 全串相等）
- [x] 5.9 每条**先确认仍能编译**；还原后**重建**（二进制也是状态）
- [x] 5.10 变异证据落 `.rddf/checks/ch-verif-verification-evidence.md`（**一次性**变异 ≠ 常驻测试）

### 6. 台账与护栏（S6–S7）

- [x] 6.1 `(类,端口组)` 提取算法落 `design.md` §2（**已落**）+ 逐类登记既有 **26** 个 `__io` 类（表 A 覆盖 / 表 C 排除，**禁**「N 个」式计数）
- [x] 6.2 台账 `.rddf/checks/ch-verif-coverage.tsv`（列见 design.md §9；载体 = 具体 `.cpp` + 具名 `TEST_CASE`；**禁**通配 / 禁「同上」；排除项带类别 + 理由 + 机判式重开谓词 + 基线快照）
- [x] 6.3 护栏 `scripts/verify_ch_verif_coverage.sh`：台账行集 **==** 表 B 行集（精确集合相等 · 比较键见 design.md §9）+ 清点集 **==** 覆盖 ∪ 排除登记集
- [x] 6.4 `--self-test` 全项投毒（行集多/少一行 · 载体不存在 · 用例不存在 · 通配 · 「同上」· 触发字段空 · 未登记类 · 新增目录 · C2 谓词投毒放 `include/bundle/` 下）⇒ 各必红
- [x] 6.5 可执行位 + `ci.yml` 两处调用（静态检查 + build 后实跑 `ctest --test-dir build --output-on-failure --no-tests=error -R "^<target>$"`）+ `guard-reachability.md` 登记

### 7. CI / 锚点 / 文档（S8）

- [x] 7.1 CI `EXPECT` 表新增全部流族 `verilator_e2e` 目标与**手钉** marker 下界（清单完整性检查 ⇒ 漏登记即红）
- [x] 7.2 五个计数锚点 + 根 `AGENTS.md` 非锚点快照表**只原地改数字**（`verify_agents_size` 实测 ≤ 73,728 B ⇒ **先量后改**）
- [x] 7.3 ADR-104 **Amends ①–④** 的正文改写（:24 裁决④ · §2.2 标题 · §2.2「三件套」条 · §2.6 末条）⇒ 实施时校验 **5 条引文 `grep -Fc == 1`** 并留存证据；**§6②③ 零 diff**
- [x] 7.4 描述同步：`include/AGENTS.md` · `docs/architecture/generic-interconnect-architecture.md` §10 · `include/ch-verif/AGENTS.md` · `ch_verif.h` · 契约详文 §10
- [x] 7.5 ADR-105 元数据回填：`关联 change` 路径 + `AC 映射`（V# ↔ AC#）
- [x] 7.6 运行预算登记（新增 ctest）+ 台账登记面刷新（派生物）

### 8. 回归与工程（S9）

- [x] 8.1 **全量重建**后跑 `ctest`（禁只重建被点名 target ⇒ 旧二进制假绿）
- [x] 8.2 ADR-105 V11 的**全护栏清单**逐条跑 + 记录命令与退出码
- [x] 8.3 `verify_agents_size` 实测 + `verify_test_counts` + `verify_dual_backend_parity` + `verify_docs_links`
- [x] 8.4 `verify_openspec_delta`（本 change 的 delta 自检）+ `openspec validate --strict` 不因本 change **新增**红
- [x] 8.5 遗留清扫（TODO / FIXME / 临时日志 / 被 skip 的测试 / 未替换的 mock / 半截实现 / 死常量）

### 9. 审稿与归档

- [x] 9.1 对抗审稿（critic · `review_profile: build`）⇒ 逐条处置 + BLOCKER 全闭 + 复审确认
- [x] 9.2 归档（`openspec archive ch-verif-stream-family-2026-12 --yes`（**有** spec delta ⇒ **禁** `--skip-specs`））
- [x] 9.3 归档后：主 spec 合并核对（`ch-verif` 的 MODIFIED 段落逐字合入 + `ch-verif-stream` 能力新建）+ 锚点/台账终态核对
  - 实测：主 spec `openspec/specs/ch-verif/spec.md` 合入 7 个 Requirement 块（3 MODIFIED + 4 ADDED）逐字一致；
    **未**新建独立 `ch-verif-stream` 能力目录（delta 落点 = `specs/ch-verif/spec.md` ⇒ 归档合入 ch-verif 能力）；
    `openspec validate --specs` → 70 passed / 0 failed；锚点/台账/护栏复跑全 rc=0。
