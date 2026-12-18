# ADR-094 审稿报告

- ADR: `docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md`
- 日期: 2026-12-18
- 角色: architect

## oracle（第 1 轮 + 增量闭合复核）

- **第 1 轮**：REJECT（F-01 BLOCKER + F-02～F-07 HIGH + F-08～F-10 MEDIUM + F-11 LOW）。要点：
  - F-01（BLOCKER）：`examples/interconnect` 纳入 `CH_TRACKED_EXAMPLE_TARGETS` 却不登记任何落选/覆盖表 ⇒ 触发
    `verify_examples_rtl_sim_coverage.sh` ① CI 红（落点归 ADR-095）。
  - F-02：TL-C/CHI 的 L1 PacketChannel 仅逐通道 1 深度 FIFO，且 `core/**` 不变 ⇒ 需钉死「点对点独立通道链路」拓扑边界。
  - F-03：AXI4 Full/Lite 端口面（标准 AMBA vs 旧 4-bit len/`wid`/硬编码 size=3）、运行期 WRAP 无防线、同族跨协议未约束。
  - F-04：APB/AHB-Lite 共享/两相总线需 L2 汇合串行化 + FSM + 响应保持；`size` tie。
  - F-05：含状态 L2 的 `rst_n` flush 纪律（`PilotMemAdapter::WSkid` 先例未传 flush）与中途复位用例。
  - F-06：TL/CHI 字段映射硬缺口（opcode 编号不同、`a_mask` 无载体、TL-UH 多拍换算、CHI `last`、PacketChannel opcode 命名空间、flit 宽度）。
  - F-07：`interconnect_protocol_isolation.py` 的 `PROTO_ALLOWED` 硬编码白名单需派生化 + 空占位投毒。
  - F-08：`.non-product-lines` / 四锚点 / AGENTS 体积上限 / 计数注释；F-09：emit-only smoke 机器入口与 `rtl_emit/cli.h`；
  - F-10：文档同步清单与 V3 自相矛盾；F-11：捕获测试落点、禁 TEST_CASE、分批 commit、`rst_n` 入参形态。
- **修订后增量复核**：F-01～F-11 **全部 CLOSED**，无新 BLOCKER。
  - `判定: APPROVE`（ADR-094）
  - `判定: APPROVE`（ADR-095）
- 非阻塞措辞（2 项）已顺手对齐：ADR-095 标题/背景改标准 emit-rtl；V5 增 `WSkid` 修正的 `tests/**` 例外。

## critic（第 1 轮 + 闭合复审）

- **第 1 轮（arch 档）**：REJECT（mergeable: no · scope_exceeded: false）
  - **BLOCKER**：ADR-094 `prot` 处置自相矛盾（D1 写含 3-bit prot 但 tie/丢弃；D2 Full 行归入排除、Lite 行写可选）
    ⇒ 无法判定 Ports 是否携带及透传/tie 口径。
  - SHOULD_FIX 1：取代/修订落盘清单分散在 D4/V1/V7，需集中可勾选。
  - SHOULD_FIX 2：`WSkid` 复位修正缺可验收边界（接口兼容、受影响范围、用例/变异落点）。
  - SHOULD_FIX 3：emit-only smoke 载体写成二选一，未钉死单一入口/CI 挂点。
  - SHOULD_FIX 4：未写运行时预算登记口径（`runtime-budget-registry.tsv`）。
  - NIT：D2b 字段表格式沿用既有 schema；审稿指针/AC 映射待回填。
- **修订处置**：
  1. BLOCKER：D1/D2 统一为「Full/Lite 均含 3-bit `awprot/arprot`；canonical 无 prot ⇒ L2 统一丢弃（字段契约表登记 +
     捕获测试）；`cache/qos/region/lock` 不属首期 Ports、排除」。
  2. SF1：V7 改为逐项可勾选的取代/修订落盘清单（ADR-092 D1 addendum / ADR-093 D3 addendum / theme doc 头部+§4+§8 /
     `docs/architecture/README.md`）。
  3. SF2：D3 补修正边界：`WSkid(MP &p, ch_bool rst_n)`、受影响范围、call site、回归用例（`tests/test_interconnect_mem_mapped.cpp`）
     + 去 flush 变异必红登记。
  4. SF3：ADR-095 钉死唯一载体 `scripts/verify_examples_interconnect_emit.sh`（含 `--self-test`），挂 `ci.yml` +
     `guard-reachability.md` 双向登记。
  5. SF4：ADR-095 D2 增运行时预算条（默认 `TIMEOUT_SECONDS`；超默认预算 MUST 登记 `guard-example` 行，ADR-085 D4 口径）。
  6. NIT：D2b 补 schema 沿用句；审稿指针/关联 change 已回填。
- **闭合复审（第 2 轮）**：**未执行** —— critic subagent 返回 `Model unavailable: opencode/iceman-contributor-free`
  （调用失败不重试，按降级路径处理）。

## 降级自检（architect 内置清单，代替 critic 闭合复审）

⚠️ 未启用 critic 闭合复审（原因：network/model unavailable）—— 已用内置自检清单代替；不将「不可用」当作通过。

**architect 产出形态契约 · 必备四要素**
1. 元数据（Status/Date/Author/Parent/关联 change/AC 映射/审稿指针）：齐（关联 change 为 backlog 占位；AC 映射待立项回填）。
2. 选项对比表 ≥3 行（含结论+理由）：齐（D1/D2 两决策共 14 行）。
3. 独立「后果 / 代价」章（正面/负面风险/回滚）：齐。
4. Verification 前瞻可勾选判据：齐（V1–V7）。

**arch 档审稿判据摘要**
- BLOCKER 四类：① 与已签批 ADR 冲突未走取代流程 → ADR-092 D1 部分取代与 ADR-093 D3 新增 APB 均按 addendum 流程声明并在 V7
  逐项勾选；② 缺备选/取舍/回滚 → 已备；③ 文档内自相矛盾 → 已统一 `prot` 口径（本轮修订）；④ 未决写已决 → 无（待立项项明示
  backlog/待回填）。
- SHOULD_FIX 六类：决策陈述未稀释（正文 ~190 行且决策/后果/备选足够）；无过程日志（Status 仅留审稿结果一行）；有独立后果章；
  Verification 为前瞻判据；元数据头未膨胀；单决策主题（协议范围与能力边界，D2b/D3/D4 为其落点）。
- 结论：自检通过；ADR Status 转 **Proposed**（待用户签批），并在 Metadata 注明 critic 闭合复审降级情况。

## 2026-12-18 dated addenda（G1–G4）审稿补记

- **背景**：planner 立项 `interconnect-real-protocol-adapters-and-examples` 时 metis 第 1 轮发现 4 项实施前置（G1 TL-C/CHI opcode/dst/schema；G2 `WSkid` 必填；G3 窄传；G4 运行期非法应答形态），由 architect 以 ADR-094 §6 / D2b / D2 表修订 + ADR-095 V5 修正承接。
- **oracle 第 1 轮**：REJECT（AF-01～AF-07：窄传范围与 TL/pilot_mem 冲突、`a_mask` 四象限职责写反、G4 缺 L2 落点/防死锁/ID 回显、CHI `dst` 填错与 `DST_W`、表外 opcode 三选一、schema 细节/TL-C E tie/R5 可选、AHB-Lite HSIZE 冲突）。
- **已修订**：D2 表（AXI4-Lite `awsize/arsize` 转接 + AHB-Lite `HSIZE/HTRANS/HBURST/HPROT`）、D2b(1)(2)(3)(5)、§6.1（TL/CHI opcode 表、闭集拒收、dst=`TgtID`、DST_W、schema 细化 + R5 MUST）、§6.3（窄传适配器范围、`pilot_mem` 豁免、TL 子字访问/禁负移位）、§6.4（L2 落点 + 三条防死锁不变量 + 回显请求 id + TL `Denied` 行）。
- **oracle 增量复核**：AF-01～AF-07 **全 CLOSED**、无新 BLOCKER；`判定: APPROVE`。（非阻断簿记：improvement AC-4 Lite size 措辞/ADR V4 交叉引用/`HPROT` 字段表登记，随 planner/builder 正文同步。）
- **critic 审稿**：**未执行** —— subagent 返回 `Model unavailable: opencode/iceman-contributor-free`（调用失败不重试，按降级路径处理）。
- **降级自检（architect 内置清单，代替 critic）**：
  - 必备四要素：元数据（含 dated addenda 指针）/选项对比表（既有 D1–D4 表 + D2b 映射契约）/独立后果章（既有 §4）/Verification（既有 V1–V7，§6 交叉引用）齐备。
  - arch 档 BLOCKER 四类：无未走流程的冲突（ADR-092/093 既有句已在 §1/§4 记载取代/修订）；有备选/取舍/回滚；无文档内自相矛盾（D2 表/D2b/§6 已对齐，oracle 复核确认）；无未决写成已决（闭集拒收已拍板）。
  - SHOULD_FIX 六类：无稀释/过程日志/缺后果章/实测日志替代判据/元数据膨胀/多独立决策混入（§6 为同一修订主题 G1–G4）。
  - 结论：自检通过；addenda 已在 oracle APPROVE + 降级自检下生效，ADR 保持 **Accepted**。
