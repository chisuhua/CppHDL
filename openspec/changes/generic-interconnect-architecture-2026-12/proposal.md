# generic-interconnect-architecture-2026-12

<!-- touched-components: -->
**ac_sharing**: full
**source_improvement**: generic-interconnect-architecture
**siblings**: []
**decision_authority**: ADR-092（Accepted · 2026-12-17）· ADR-093（Accepted · 2026-12-17）
**decision_ref**: `docs/adr/ADR-092-generic-interconnect-layering-and-canonical-model.md` · `docs/adr/ADR-093-protocol-adapter-contract-and-capability-matrix.md`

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

**In Scope**（首期 ≡ P0 · 独立并行新层 · 不改既有 stream-bus）：

- **P0a 脚手架**：`include/interconnect/{canonical,core,proto}/` + `window_desc.h` + 聚合头
  `include/interconnect.h`；两张登记表 schema（`interconnect-canonical-fields.md` /
  `interconnect-adapter-field-contracts.md`）；护栏扩展设计与登记；空壳可编译（无占位适配器）。
- **P0b L1 Fabric Core + MemMapped 合成 pilot `pilot_mem`**：framing 锁 ①–⑨、静态译码、仲裁/缓冲、
  错误应答；单拍 + INCR 多拍、W 先于 AW skid 缓冲、DECERR / 运行期未支持 opcode、公平性、双后端 parity +
  映射变异；编译负例 A3；Core `proto` 依赖为零（A1）。
- **P0c StreamLink pilot（真实 AXI4-Stream `proto/axi4_stream/`）**：握手/反压、TLAST 末拍、无 TLAST
  连续流编译期拒收/显式排除、可选 sideband 缺省；双后端 parity + 变异；第 2 个 L2 协议 `core/**` diff 为空。
- **P0d PacketChannel pilot = 自定义 NoC 协议 pilot `pilot_noc`**：`ExtraHeader` 透传、≥2 通道、反向通道；
  正向阻塞时反向通道独立推进；**Core 零感知**（Core 源码不引用扩展字段且新增该协议 `core/**` diff 为空）。
- **P0e 收口**：宽 payload（内部 <64/=64/>64 · 顶层拆分/重组与产物面 Verilator lint）；编译负例全集；
  窗口共享夹具/守卫（与 `include/axi4` 侧双跑一致 + 单侧语义变异必红）；文档/登记/锚点/台账；
  护栏扩展（R8/stream-ready 扩面 + 非空/投毒/还原；`verify_interconnect_*.sh` 双向登记）。

**Out of Scope**（本 change 不做）：

- 路由算法 / VC / credit / QoS / 多跳 NoC fabric；
- 一致性协议引擎（CHI / TileLink-C 本期仅协议层包接口适配，只预留显式 `opcode` 字段与 L3 扩展层边界）；
- CDC（ADR-008 D2）；修改既有 `stream-bus` / `include/axi4/**` / `include/chlib/**` / `include/core/**` /
  `include/bundle/**` / `src/**` 既有契约；
- P1 承诺清单（TileLink UL/UH、CHI 协议层、AHB-Lite/Avalon-MM/Wishbone pipelined）与 P2 非承诺项
  （既有 AXI4 Full/Lite 接入新层）；
- WRAP、AHB-Lite/Wishbone classic 突发重建、多 outstanding/乱序、跨族桥接实现（仅保留「禁止隐式跨族连接」类型约束）、
  TL-XA 原子操作、TL-UH Hint/Arithmetic/Logical 实现（仅 opcode 预留）、AXIS 无 TLAST 连续流；
- 未实施协议占位文件 / 空 Trait / 空模板参数（Zero-Debt 禁止）。

**P0 pilot 协议身份（已钉死）**：

- **MemMapped pilot** = 仓内**合成规范协议** `pilot_mem`（落 `proto/pilot_mem/`，**声明不是 AXI4**；仍须有
  字段契约表，矩阵状态标「pilot（合成协议）」）；
- **StreamLink pilot** = 真实 **AXI4-Stream** 适配器（`proto/axi4_stream/`）；
- **PacketChannel pilot** = **自定义 NoC 协议 pilot**（合成自定义协议 `pilot_noc`，落 `proto/pilot_noc/`），
  带 `ExtraHeader`、≥2 通道、反向通道；证明「新增自定义协议只加 L2 + 扩展头，Core 零感知」。

**P0 包装**：单 openspec change、多 commit，按 P0b→P0c→P0d 的 pilot 顺序提交（满足 A7「首个含 Core 的 pilot
commit → 后续新增第 2 个 L2 协议的 commit，`include/interconnect/core/**` diff 为空」）；commit 按路径显式 add。

## Capabilities

- 新增 capability **`generic-interconnect-contract`**（umbrella，单 spec 内按 Requirement 分节：
  ① L1/Core 协议无关性与互连不变量 ② 三族规范 profile 字段/语义 ③ 适配器契约与协议接口矩阵
  ④ 一致性边界与 `opcode` 预留）；spec 落点 `openspec/specs/generic-interconnect-contract/spec.md`，
  经本 change 的 ADDED delta 产生。
- 复用既有 capability：`chlib-stream-semantics`（L0 不改）· `dual-backend-test-coverage`（pilot parity 贡献
  `verilator_e2e` 与锚点）· `axi-interconnect-routing`（不变量参考，不改）。
- 新护栏/共享夹具/登记表的行为归属进本 capability（避免只出现在 Impact）。
- P2 若迁入 AXI 适配器另立 capability/ADR。

## Impact

- **新增**：`include/interconnect/{canonical,core,proto}` + `include/interconnect/window_desc.h` +
  `include/interconnect.h`；新 adapter（`proto/pilot_mem`、`proto/axi4_stream`、`proto/pilot_noc`）；
  `tests/` 下 interconnect pilot / 负例 / 共享窗口夹具；`scripts/verify_interconnect_{protocol_isolation,field_contracts,window_guard}.sh`
  + 解析器；`.rddf/checks/interconnect-{canonical-fields,adapter-field-contracts}.md`。
- **修改**：`scripts/lib/stream_ready_ownership.py`（扫描根+新发现规则+非空断言+自测）、
  `scripts/verify_axi_window_overlap_guard.sh`（G5 多根/fixtures；或收敛到新守卫并双向登记）、
  `tests/CMakeLists.txt`、`.github/workflows/ci.yml`、`.rddf/checks/guard-reachability.md`（`--render`）、
  `.rddf/checks/public-api-surface.md`、root `AGENTS.md`（目录/护栏索引/Test counts 快照/锚点）、
  `include/AGENTS.md`（+ `include/interconnect/AGENTS.md` 如需）、`docs/architecture/generic-interconnect-architecture.md`、
  `docs/CHANGELOG.md`、ADR-092/093 的关联 change/AC 映射、`.rddf/improvement-suggestions.md` 状态。
  **不修改** `.rddf/checks/chlib-naming-honesty-registry.md`（ADR-092 D3 已于 2026-12-17 dated 澄清）。
- **零改动**：`include/axi4/**`、`include/chlib/**`、`include/core/**`、`include/bundle/**`、`src/**`、
  `examples/stream-*`（A4 基线 diff 为空）；现有 `stream-bus` 产品线不动。
- **回滚**：删除 `include/interconnect/**` 与新脚本/夹具/登记表条目；撤回所有 Impact 修改点（含锚点、
  public-api-surface、CMake、ci.yml、guard-reachability、docs/CHANGELOG、openspec delta、roadmap fragment/AUTO 块、
  improvement 状态）；既有面零改动 ⇒ 无行为回滚风险。

## 用户可见变更

- 新增公开头 `include/interconnect.h`（聚合 `include/interconnect/canonical/**`、`core/**`、`window_desc.h` 与
  三个 pilot 适配器头）；新增 capability `generic-interconnect-contract`；新增登记表两张与护栏脚本。
- 既有公开 API / 行为零变化（stream-bus、chlib、axi4、core 全部不动）。

## 验证

- 逐条 AC 见下；判据载体 = `tests/` 下 interconnect 测试源 + `scripts/verify_interconnect_*.sh` +
  护栏自检 + 既有回归命令清单（A4）；手推表落 `.rddf/reviews/<change>-verify.md`（实现/仿真前提交）。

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
