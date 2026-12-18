---
name: generic-interconnect-architecture
priority: P1
source: >-
  ADR-092（Accepted · 2026-12-17）《通用可插拔互连：分层边界与协议无关规范事务模型》
  + ADR-093（Accepted · 2026-12-17）《协议适配器契约、能力描述与全协议接口覆盖边界》
  + 主题文档 `docs/architecture/generic-interconnect-architecture.md`
phase: phase-6
category: interconnect
type: feature
状态: implemented
状态依据: ADR-092/093 Accepted（oracle APPROVE · critic 复审 APPROVE，BLOCKER 闭合）· metis 第 1 轮 gap 分析已逐条处置（见文末）· planner 2026-12-17 批准（登记 `.rddf/improvement-approved.md`）· 2026-12-18 已由 change `generic-interconnect-architecture-2026-12` 实施并归档（验收记录 `.rddf/reviews/generic-interconnect-architecture-2026-12-verify.md`）
created_at: 2026-12-17
evidence: test:tests/test_interconnect_core.cpp
---

# Improvement: 通用可插拔互连架构（协议可插拔互连 + 自定义 NoC 接口）

- **关联 ADR**: `docs/adr/ADR-092-generic-interconnect-layering-and-canonical-model.md`（Accepted）·
  `docs/adr/ADR-093-protocol-adapter-contract-and-capability-matrix.md`（Accepted）
- **关联主题文档**: `docs/architecture/generic-interconnect-architecture.md`（当前态）
- **设计授权**: ADR-092/093 双审闭合（critic 复审 APPROVE · mergeable: yes）；本草案只做 AC 映射与实施切分，
  不重新裁决架构；细节以 ADR 段号为准（本文不重抄决策正文）。
- **术语**: 「首期 ≡ P0」；「三件套」= `XxxPorts` + `XxxAdapter` +（有模板消费者时的）`XxxTraits`；
  「映射变异」= 对适配器字段/路由/tie/last/缓冲做具名错改，且变异须先确认可编译、还原后重建目标。

## Why

- 现有 `stream-bus`（ADR-087/088）的 `EngineMS` 仅支持 AXI4 Full / AXI4-Lite 且硬编码 AXI4 字段，
  无法以低成本适配 AXI4-Stream / Wishbone / TileLink / CHI 等协议，也不支持自定义 NoC 接口协议。
- `chlib` 的 `ch_stream<T>` 及组合子（ADR-091）已是协议无关原语，但缺少「协议 ↔ 规范流」适配层与
  协议无关规范事务/包模型。
- ADR-092/093 已裁定：三层分层（L0 `ch_stream` → L1 协议无关 Fabric Core → L2 协议适配器）；
  三族规范 profile（StreamLink / MemMapped / PacketChannel）；能力不足编译期 fail-closed；
  CHI/TileLink-C 本期只做协议层接口适配并预留一致性引擎（显式 `opcode` 字段 + L3 扩展层）；
  新层独立并行、现有 `stream-bus` 保存不动。
- 用户裁决（2026-12-17）：能力清单 = 互联协议接口（不含路由算法/NoC 能力）；架构前期统筹所有拟支持协议，
  实施按关键决策点分期；CHI/TileLink-C 一致性引擎不做但预留；新层独立并行。

**核心卖点与可验证闭环**：新增协议只需加 L2 适配器、L1 Core 零改动；P0 的 PacketChannel pilot 即
**自定义 NoC 接口协议 pilot**（证明自定义协议 + `ExtraHeader` 接入时 Core 零感知）。

## What Changes

### 2.0 P0（首期 ≡ P0）分期子批（每批可构建/可验证）

| 子批 | 内容 | 前置 | 出口判据 |
|---|---|---|---|
| **P0a** | 脚手架目录 `include/interconnect/{canonical,core,proto}/` + `window_desc.h` + `include/interconnect.h`；两张登记表（`interconnect-canonical-fields.md` / `interconnect-adapter-field-contracts.md`）schema 落地；护栏扩展设计与登记 | 无 | 空壳可编译（无占位适配器）；表 schema 自检；护栏投毒/自证脚本就位 |
| **P0b** | L1 Fabric Core（framing 锁 ①–⑨ + 静态译码 + 仲裁/缓冲/错误应答）+ **MemMapped pilot** | P0a | MemMapped 判据 A2a；编译负例 A3；Core `proto` 依赖为零（A1） |
| **P0c** | **StreamLink pilot**（AXI4-Stream 适配器 `proto/axi4_stream/`） | P0b | A2b 通过 + 第 2 个 L2 协议 `core/**` diff 为空 |
| **P0d** | **PacketChannel pilot = 自定义 NoC 协议 pilot**（合成协议 `proto/noC_demo/` 或等价名；`ExtraHeader` + ≥2 通道 + 反向通道） | P0c | A2c 通过（含 Core 零感知判据）；自定义协议只加 L2 |
| **P0e** | 宽 payload（>64）产物面 + 编译负例全集 + 窗口共享夹具/守卫 + 文档/登记/锚点/台账 | P0b–P0d | A3/A5/A6/A7/A9 全绿 |

- **P0 包装**：单 openspec change（多 commit，按 P0b→P0c→P0d 的 pilot 顺序提交，满足 A7「首个含 Core 的 pilot commit →
  后续新增第 2 个 L2 协议的 commit，`include/interconnect/core/**` diff 为空」）；commit 按路径显式 add。
- **P0 pilot 协议身份（阻塞项已钉死）**：
  - **MemMapped pilot** = 仓内**合成规范协议** `pilot_mem`（落 `proto/pilot_mem/`，**声明不是 AXI4**；只为证 profile + Core；
    行为判据按 AXI 式单拍/INCR、W 先于 AW、DECERR 等，不进 `A6`「已交付协议」字段契约表之外的特殊豁免 ——
    仍须有字段契约表，但矩阵状态标「pilot（合成协议）」）。既有 AXI4 Full/Lite 接入仍属 P2 非承诺。
  - **StreamLink pilot** = 真实 **AXI4-Stream** 适配器（`proto/axi4_stream/`）。
  - **PacketChannel pilot** = **自定义 NoC 协议 pilot**（合成自定义协议 `pilot_noc`，落 `proto/pilot_noc/`）：
    带 `ExtraHeader`、≥2 通道、反向通道；证明「新增自定义协议只加 L2 + 扩展头，Core 零感知」。
    **删除「自定义 NoC pilot（可选 P1）」— 自定义 NoC 由 P0d 兑现。**

### 2.1 P0 交付物（细节指向 ADR 段号）

- 规范字段表 `.rddf/checks/interconnect-canonical-fields.md`（schema：profile | stream | field | width | 是否必填 |
  编码/保留位 | 说明；`opcode`/`resp`/`burst` 编码与保留位宽、必填性）；
  适配器契约表 `.rddf/checks/interconnect-adapter-field-contracts.md`（schema：适配器/组件 | 协议 | 端口字段 | 方向 |
  处置（转接/tie/生成/拒收/扩展头）| 值 | 原因 | 错处置后果 | 捕获测试名 | 失效条件；含 `evidence:` front-matter）。
- L1 framing 锁与不变量按 ADR-092 D3 ①–⑨（命令面 live-until-locked · per-slave 串行门控（非全局 `any_act`）·
  写完成 = `wr_resp` 握手 / 读完成 = `rd_beat.last` · W 平面锁至 `wr_beat.last` · 错误应答保持型 / 读 `len+1` 拍 ·
  无在途载荷清 0 · 同窗口复位 · 窗口不重叠 + `N==S` · 仲裁指针让位防饿死）。
- 护栏与登记（按 metis 修订，避免空转/冲突）：
  - **R8/stream-ready 扫描**：扩 `scripts/lib/stream_ready_ownership.py` 的扫描根/文件清单至 `include/interconnect/**`，
    并**新增发现规则**（按 `ch_stream` 形参的适配器/Core 函数发现，而非仅 `stream_*` 前缀）+ **非空计数断言（>0）**
    + 新目录投毒自证（ready 误用必红、还原复绿）。
  - **窗口守卫**：保留 `verify_axi_window_overlap_guard.sh` 现状作为 axi4 侧；**扩展其 G5 多根扫描 + fixtures/consumer 表**
    与 `include/interconnect/window_desc.h` 共享**同一组测试向量夹具**（落 `tests/`；合法/重叠/单窗非法/边界），
    双跑两侧 helper 判定一致 + 单侧语义变异（如 `>=`→`>`）必红。
  - **新护栏最小集合**（不是通配符）：`scripts/verify_interconnect_protocol_isolation.sh`（A1 协议无关性扫描，
    复用 `strip_comments_and_strings` + 精确词边界）、`scripts/verify_interconnect_field_contracts.sh`
    （两张登记表 schema/交叉引用/字段完整性）、`scripts/verify_interconnect_window_guard.sh`（或扩 G5 收敛后的等价入口）；
    均 `100755` + `--self-test`；`guard-reachability.md` 通过 `verify_guard_reachability.sh --render` 生成（禁手改）。
  - **不得**把 `include/interconnect/**` 组件登记进 `.rddf/checks/chlib-naming-honesty-registry.md`
    （`chlib_naming_honesty.py` R1 仅认 `include/chlib/*.h`，登记必红）。ADR-092 D3 该条须由 architect 做
    **dated 澄清/改道**（改立 `.rddf/checks/interconnect-naming-honesty-registry.md` 或免除）；P0 不修改 chlib 登记表。
- 文档同步：主题文档矩阵状态回填（含「pilot（合成协议）」/「未实施」状态）、`docs/CHANGELOG.md`、
  `docs/adr/ADR-092/093` 的「关联 change / AC 映射」回填、root `AGENTS.md` 目录结构/护栏索引/Test counts 快照、
  `include/AGENTS.md` 新增 `interconnect/`（+ 必要 `include/interconnect/AGENTS.md`）、
  `.rddf/checks/public-api-surface.md` += `include/interconnect.h`。

### 2.2 后续分期

- **P1（承诺清单，逐项验收）**：TileLink UL/UH 适配器（A/D，Get/Put，`a_mask` 必转接，`d_denied`/`d_corrupt`/
  `a_corrupt` 字段契约，`opcode` 预留 Hint/Arithmetic/Logical）· CHI 协议层包接口适配器（REQ/RSP/SNP/DAT，
  逐通道独立）· AHB-Lite / Avalon-MM / Wishbone pipelined 适配器。每协议交付判据沿用 A2/A3/A5/A6 的每协议条款。
- **P1 backlog（需触发，未触发前矩阵保持「未实施」）**：其它 AHB/Avalon 变体、额外自定义协议示例；
  触发条件 = 用户需求或具体产品接入。
- **P2（非承诺）**：评估既有 AXI4 Full/Lite 以薄包装适配器接入新层；若做须另立 ADR/change。
- **明确不做**：路由算法 / VC / credit / QoS / 多跳 NoC fabric；一致性协议引擎（仅预留）；CDC（ADR-008 D2）；
  修改现有 `stream-bus` / `include/axi4/**` / `include/chlib/**` 既有契约；首期延后：WRAP、AHB-Lite/Wishbone classic
  突发重建、多 outstanding/乱序、跨族桥接实现（仅保留「禁止隐式跨族连接」类型约束）、TL-XA 原子操作、
  AXIS 无 TLAST 连续流（排除项）、未实施协议占位文件/空 Trait/空模板参数（Zero-Debt 禁止）。

## Acceptance

> 手推表纪律：W 先于 AW 的 skid 缓冲深度/满时反压/释放拍点表，以及各 pilot 逐拍手推期望，均落
> `.rddf/reviews/<change>-verify.md`，**实现/仿真前提交**，独立推导（禁抄仿真输出），并配对应变异可证伪。

- [ ] **A1 [P0] L1 协议无关性**：`scripts/verify_interconnect_protocol_isolation.sh` 扫描
  `include/interconnect/core/**` + `canonical/**`（剥注释/字符串 + 精确词边界；黑名单 = 协议专属字段名，
  源 = `interconnect-adapter-field-contracts.md` − `interconnect-canonical-fields.md` 规范字段名 + 显式清单；
  L2 `proto/**` 豁免；**注释含协议名不得红**的反向自测）+ **mock 协议实例化测试**（仅用规范 profile 的测试 adapter，
  不 include 任何 `proto/**` 头）；`--self-test`（协议 token 必红、规范字段名/注释必绿）。
- [ ] **A2a [P0] MemMapped pilot (`pilot_mem`)**：单拍 + INCR 多拍；≥2 master 争用同一 slave + 中途反压（不交织、
  stall 期 payload/select 不变、per-slave 串行非 `any_act`、仲裁指针让位 + 有限拍内**每 master 至少获授权 1 次**）；
  读写同 slave 独立并存；写完成 = `wr_resp` 握手（非 `wr_beat.last`）/ 读完成 = `rd_beat.last` 后释放；
  W 先于 AW 的 L2 skid 缓冲（默认深度 1、可配；满时拉低输入 ready；`wr_addr` 接受后按序释放；手推成表）；
  未映射地址 DECERR（**必须用非默认窗口映射实例化**：读 `len+1` 拍末拍 `last`、ID 回显、写保持型 `wr_resp`）；
  **运行期未支持 opcode** 同样走 DECERR 路径；无在途响应载荷清 0（串线激励）；同窗口复位；
  `size`/窄传输字节道与 `wstrb`；缺失字段 tie（按表）；逐拍手推期望 + 双后端 parity + 映射变异必红。
- [ ] **A2b [P0] StreamLink pilot（AXI4-Stream）**：握手/反压/TLAST 末拍；无 TLAST 连续流编译期拒收/显式排除；
  可选 sideband 缺省；stall 期 payload 不变；双后端 parity + 变异。
- [ ] **A2c [P0] PacketChannel pilot（自定义 NoC `pilot_noc`）**：≥2 通道独立（≥1 最少字段通道）；
  正向阻塞时反向通道在有限拍内独立推进（死锁自由）；单通道长期 stall 不拖死其它通道；
  `ExtraHeader` 哨兵在反压/多拍下逐位不变；**Core 零感知**（Core 源码不引用 `ExtraHeader`/自定义字段，且新增该协议
  时 `include/interconnect/core/**` diff 为空）；双后端 parity + 变异。
- [ ] **A2d [P0] 宽 payload**：内部 <64 / =64 / >64；顶层 >64 拆分/重组（`stream_width_adapter` 只用于无内联头纯数据 beat）；
  双后端观测口拆法明确；产物面用例（`--emit-rtl` + Verilator lint，含 `WIDTHEXPAND` 捕获）+ 无条件必跑。
- [ ] **A3 [P0] 编译期拒收负例 TU（具名清单 + 正例对照）**：单拍协议请求 burst；编译期禁用 opcode；
  WRAP；多 outstanding；隐式跨族连接（ADR-093 V8）；窗口重叠；`N!=S`；超宽 `ExtraHeader`；
  `XxxPorts` 脱离宿主 `__io` / `rst_n` 放进 `XxxPorts`。每类固定 `static_assert` 诊断子串 + 正例 TU +
  compile-fail harness（复用 `tests/chlib/compile_fail/` 方式）注册进 `tests/CMakeLists.txt`。
- [ ] **A4 [P0] 既有回归零变化**：基线 = change 开工时 `main` HEAD SHA（记入 change proposal/tasks）；
  `git diff --stat <base>...HEAD -- include/chlib include/core include/bundle include/axi4 src examples/stream-*` 为空；
  既有回归命令清单通过：`ctest --test-dir build -L base` + `ctest --test-dir build -L verilator_e2e` +
  `bash scripts/run_all_samples.sh`（+ 改动触及的护栏脚本）。既有测试源**只许新增不允许改**。
- [ ] **A5 [P0] 规范字段/表示与预留**：规范 bundle 满足 ADR-091 D3.1；`opcode`/`resp`/`burst` 等以 `ch_uint<N>` 承载且
  编码/保留位登记 `interconnect-canonical-fields.md`（含 MemMapped 命令流 + PacketChannel 的 `opcode`）；
  `ExtraHeader` 固定宽度、反压/多拍下逐位透传；**不得出现无消费者空 Trait/空模板参数**（结构检查 + 评审）；
  L1/Core 无一致性状态机（banned-token/结构扫描 + 反例投毒）。
- [ ] **A6 [P0] 登记表与矩阵完整性**：两张表存在、schema 齐全、`evidence:` front-matter 过 `verify_ledger_evidence.sh`、
  交叉引用不重复；`id`/`wstrb`/`corrupt`/`opcode` 等缺失字段 tie 逐项登记、每条绑定捕获测试名、改错 tie 变异必红（禁止抽样）；
  主题文档 §4 矩阵逐列核对：profile/通道/多拍分帧/ID-outstanding/响应错误（含 `d_denied`/`d_corrupt`/`a_mask`/
  A 通道 `a_corrupt`）/状态/排除项；TL UL/UH=A/D、TL-C=A–E；AXIS TLAST 强制 + 无 TLAST 排除 + `TID/TDEST` 可选；
  Wishbone classic/pipelined 分列；自定义 NoC 归三族；未实施项标「未实施」；未实施协议无占位文件。
- [ ] **A7 [P0] 护栏与 Core 稳定性**：首个含 Core 的 pilot 落地 commit → 后续新增第 2 个 L2 协议的 commit，
  `include/interconnect/core/**` diff 为空（同 change 按 pilot 分批 commit）；R8/stream-ready 扩展非空计数 > 0 +
  投毒必红 + 还原复绿 + 旧面不退化；窗口守卫 G5 多根/fixtures 双向一致 + 共享夹具双跑 + 单侧语义变异必红；
  每条 `verify_interconnect_*.sh --self-test` 正反双面、`100755`；`ci.yml` + `guard-reachability`（`--render`）
  双向登记；顶层端口平铺/单时钟域结构检查（递归 `__io` 叶子仅 `ch_in/ch_out`、单 clk/rst、无 CDC 构造）。
- [ ] **A8 [P0] 边界与零债务**：L1/L2 无路由算法（change AC 冻结的静态译码白名单 + 禁止项清单；
  Core 无路径计算/自适应/VC 分配）；自定义 NoC pilot 的 Core 零感知机械判据；未实施协议无占位 adapter/空 Trait/空模板参数；
  ADR-082 不适用裁定已记录。
- [ ] **A9 [P0] 公共面与文档/构建登记**：`include/interconnect.h` 聚合全部新公开头（可达性检查）+ 不进
  `header_self_contained_exempt.txt`；`.rddf/checks/public-api-surface.md` += `include/interconnect.h`；
  `tests/CMakeLists.txt` 注册（`LABELS "base"`、双后端 `add_dual_backend_test`、TIMEOUT/预算登记规则）；
  锚点同步（`CTEST_TOTAL`/`VERILATOR_E2E_TOTAL`/`DUAL_BACKEND_PARITY_TOTAL`/`_PAIRS`/root AGENTS 结构+护栏索引+
  Test counts 快照；lib 测试计历史遗留 `riscv-mini` 分组）；`verify_port_naming` / `verify_input_port_required_registry`
  （新增带 `rst_n` wrapper 须登记）/ `verify_rst_n_wiring` 通过；openspec 新 capability spec 经 change ADDED delta
  （`## Purpose` 归档后通道）；roadmap feature fragment（如 `feat-generic-interconnect`）+ AUTO 块重生成；
  `docs/CHANGELOG.md`、主题文档状态、ADR-092/093 AC 映射/关联 change 回填；improvement 索引状态同步。

## Capabilities

- 新增 capability `generic-interconnect-contract`（umbrella，单 spec 内按 Requirement 分节：
  ① L1/Core 协议无关性与互连不变量 ② 三族规范 profile 字段/语义 ③ 适配器契约与协议接口矩阵 ④ 一致性边界与
  `opcode` 预留）；spec 落点 `openspec/specs/generic-interconnect-contract/spec.md`，经本 change 的 ADDED delta 产生。
- 复用既有 capability：`chlib-stream-semantics`（L0 不改）· `dual-backend-test-coverage`（pilot parity 贡献
  `verilator_e2e` 与锚点）· `axi-interconnect-routing`（不变量参考，不改）。
- 新护栏/共享夹具/登记表的行为归属进本 capability（避免只出现在 Impact）。
- P2 若迁入 AXI 适配器另立 capability/ADR。

## Impact

- **新增**：`include/interconnect/{canonical,core,proto,window_desc.h}` + `include/interconnect.h`；
  新 adapter（`proto/pilot_mem`、`proto/axi4_stream`、`proto/pilot_noc`）；
  `tests/` 下 interconnect pilot/负例/共享窗口夹具；`scripts/verify_interconnect_{protocol_isolation,field_contracts,window_guard}.sh`
  + 解析器；`.rddf/checks/interconnect-{canonical-fields,adapter-field-contracts}.md`。
- **修改**：`scripts/lib/stream_ready_ownership.py`（扫描根+新发现规则+非空断言+自测）、
  `scripts/verify_axi_window_overlap_guard.sh`（G5 多根/fixtures；或收敛到新守卫并双向登记）、
  `tests/CMakeLists.txt`、`.github/workflows/ci.yml`、`.rddf/checks/guard-reachability.md`（`--render`）、
  `.rddf/checks/public-api-surface.md`、root `AGENTS.md`（目录/护栏索引/Test counts 快照/锚点）、
  `include/AGENTS.md`（+ `include/interconnect/AGENTS.md` 如需）、`docs/architecture/generic-interconnect-architecture.md`、
  `docs/CHANGELOG.md`、ADR-092/093 的关联 change/AC 映射、`.rddf/improvement-suggestions.md` 状态。
  **不修改** `.rddf/checks/chlib-naming-honesty-registry.md`（见 §2.1 冲突说明；待 architect dated 澄清）。
- **零改动**：`include/axi4/**`、`include/chlib/**`、`include/core/**`、`include/bundle/**`、`src/**`、
  `examples/stream-*`（A4 基线 diff 为空）；现有 `stream-bus` 产品线不动。
- **回滚**：删除 `include/interconnect/**` 与新脚本/夹具/登记表条目；撤回所有 Impact 修改点（含锚点、public-api-surface、
  CMake、ci.yml、guard-reachability、docs/CHANGELOG、openspec delta、roadmap fragment/AUTO 块、improvement 状态）；
  既有面零改动 ⇒ 无行为回滚风险。
- **待 architect dated 澄清**：ADR-092 D3 的「`chlib-naming-honesty-registry` 登记」与 `chlib_naming_honesty.py` R1
  （仅认 `include/chlib/*.h`）冲突 ⇒ 计划改立 interconnect 专用登记或免除，需 architect 记录。

## metis 结论（第 1 轮 · 已吸收）

按 metis 6 节输出逐条处置：
- **阻塞项 1–9** 全部落文：pilot 身份与目录钉死（`pilot_mem` 合成 ≠ AXI4、`axi4_stream` 真实、`pilot_noc` 自定义 NoC
  由 P0d 兑现、删除「可选 P1」）；补 ADR-093 V8 跨族负例与 V5 空 Trait/一致性机判；移除 chlib naming registry 修改并标注
  dated 澄清待办；A4 基线/命令/路径钉死；P0 拆 P0a–P0e 子批表；A2 拆 A2a–A2d 补全 DECERR/运行期 opcode/stall/
  per-slave/读写并存/释放/清 0/复位/公平/反压/反向通道/宽 payload 手推纪律；A6 补 schema/evidence/tie 变异/矩阵逐列；
  A5/A9 补 public-api-surface/聚合头/CMake/锚点/guard-render/openspec/Purpose/roadmap/AUTO/端口护栏；
  护栏行为 AC（非空/投毒/注释不误报/还原/双向登记/共享夹具双跑变异）。
- **高影响项 10–13** 吸收：首期≡P0 与每 A 标 [P0]；P1 拆承诺清单与 backlog 触发；术语定义；A1 扫描复用
  `strip_comments_and_strings` + 黑名单派生规则 + 注释反例；A7/A8 提交序列与机械判据；A4/A9 零债务/回滚清单补全。
- **中影响项 14–18** 吸收：Capability umbrella 的 Requirement 分节与 spec 通道；正文不重抄 ADR（指向段号）；
  边界测试条目并入 A2/A3；与既有 ADR 不冲突声明 + ADR-082 裁定引用 + chlib registry 冲突登记；frontmatter 增
  `状态依据` 与 metis 结论段。
- 未处置/待决：ADR-092 D3 的 chlib naming registry 措辞需 architect dated 澄清（已登记 §5）；
  P0 pilot 用合成协议命名（`pilot_mem`/`pilot_noc`）为 planner 切分决定，已声明不影响 ADR-092 的 P2 非承诺。
