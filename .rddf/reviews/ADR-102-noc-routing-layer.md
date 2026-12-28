# ADR-102 审稿记录 —— NoC 多跳路由层（`include/noc/`）

- **对象**: `docs/adr/ADR-102-noc-routing-layer.md`
- **审稿日期**: 2026-12-26
- **审稿链**: oracle（第 1 轮 REJECT → 修订 → 第 2 轮增量复审 REJECT → 定点修订）→ critic（arch 档）
- **前置**: ADR-101（Accepted 2026-12-26）D2 把 NoC 路由层详细设计挂到本 ADR
- **意图陈述（可判定）**：ADR-101 D2 留给 ADR-102 的 9 个未决项（拓扑 / 路由算法 / VC 分配 / 缓冲·credit / 通道依赖死锁 / 跨跳公平性 /
  首期范围 / 单跳接口契约 / PacketChannel M×S 单跳交换 owner）；用户 2026-12-26 已裁决 4 项 + 二轮 5 项（§6）。

---

## 0. 结论（最新）

- **oracle 第 1 轮（2026-12-26）**：**REJECT** —— 7 条阻断级（B1–B7）+ 4 条高严重度（H1–H4）。
- **修订 #1（2026-12-26）**：全文重写（§2 处置表）；按用户二轮裁决 A=方案 I · B=`DEPTH=2` · C=`W_total ≤ 64` · D1=两种形态 · D2=`Route::Ports`
  + 对 ADR-101 追加 dated 修订。
- **oracle 第 2 轮（增量复审）**：**REJECT** —— B3/B5 闭合、B2/B6 主干闭合；仍 3 组定点问题（R2-1 状态方程缺陷 / R2-2 契约缺口 / R2-3 接口残留）。
- **修订 #2（2026-12-26）**：按 §3 处置表定点修 7 项 + 顺手 3 项（见 §3）。
- **oracle 第 3 轮（增量复审 · 用户批准的预算例外）**：**REJECT** —— 仅剩 R2-2d 半套接口；R2-1/R2-3/R2-2a,b,c 已闭合。
- **修订 #3（2026-12-26）**：R2-2d 四方法绑定接口 + `LocalPortsView` + tie-off 归属拆分；顺手（D4 符号定义/`bit_select` · `kSelW` 显式 · 短路 static_assert）。
- **oracle 第 4 轮（极简收口复审 · 用户批准的预算例外）**：**APPROVE**（无 BLOCKER）—— R2-2d 闭合；前两轮阻断项全清零。2 条非阻断实施提示已记录（见 §5）。
- **critic（arch 档 · 第 1 轮）**：**APPROVE_WITH_CONDITIONS**（无 BLOCKER · mergeable=yes · scope_exceeded=false）；3 条 SHOULD_FIX + 2 条 NITS 已在转 Proposed 前定点采纳（见 §6）。

---

## 1. oracle 第 1 轮（REJECT）摘要

判定: **REJECT** · 审查域 = 未声明（默认其他审查 · 非治理面）

根因：**多处契约在 CppHDL 实际代码机制、图论模型或组合数学上自相矛盾**。

| 编号 | 问题 |
|---|---|
| B1 | `Route::out_port(node, in_port, dst)` 标 `constexpr` 却读硬件 `dst`（`ch_uint::operator uint64_t` 对非常量节点 CHERROR 后返回 0；`if(dst…)` 建图期恒假）；缺 `node_id` 来源；`Payload` 无 `DST_W` 静态成员；`1u << DST_W` UB；`kDropPort=DEG` 在 2 幂 DEG 下被 `compute_idx_width(DEG)` 截成 0 |
| B2 | `stream_fifo<Payload,1>` 撞 >64 位 `serialize` 截断、默认 `pop.ready=1` 自排空、drop `in_ready` 恒 1 与 DEPTH=1 冲突、未披露 ≤50% 吞吐、端口 `payload` 类型未定 |
| B3 | D6 CDG 按字面把合法 XY 判成环（同节点 `2↔1`、`3↔4` 直通；`0→0` loopback 自环）；缺对端映射与 `dst` 全集枚举 |
| B4 | 首拍 stall 锁获取未定义（应 `present_na`）；「组合/时序皆可」放行组合环；锁释放未写 `last_fire`；未禁 chlib 仲裁黑盒 |
| B5 | D10 的扩展预留名不副实（自适应需 4 项真实变更；优先级需访问器；多 VC 两条路线不同；「多 VC=端口×VC 且语义契约不变」过度承诺） |
| B6 | 实质改写 Accepted ADR-101 的依赖边与 V9 顺序却自称「口径澄清」；`ch-stream` 零消费者 |
| B7 | `rst_n` 登记/转发、全量 tie-off、`NocMesh2D` 端口生成机制未闭合；`DEG` 任意 vs `p{i}_` 平铺成员矛盾 |
| H1 | 2 幂节点数下 `dst==W*H` 编码不出来（越界测试数学不可执行；`W*H==2^DST_W` 常量截成 0） |
| H2 | 公平公式 `K−1` 按字面为假（间歇第三者反例）；「跨跳」超范围 |
| H3 | V13 零 diff 黑名单漏 `core/chlib/bundle/utils`；`include/noc.h` 未登记公共面；V3 复用词表有偏差；D8 未来文件撞 `L1_CORE_ALLOWED`/`L1_FORBIDDEN` |
| H4 | toy Route 对称抓不到硬编码；`out_payload` 无效拍值 / 复位期值未定；缺产物顶层端口表断言；local 口 `dst` 值域契约；V12 缺负例 CTest 形态/锚点/`≤64` 门宽/TIMEOUT |

## 2. 修订 #1 处置表（2026-12-26）

| finding | 处置（ADR-102 落点） |
|---|---|
| B1 | D3：`Route` 双模型（`route_port(node_id,in_port,dst)` 纯标量 `constexpr` 参考 + 硬件选择表达式）；`kSelW=compute_idx_width(kDEG+1)`；`node_id` 构造实参；`DST_W` 由 trait 提取 + concept static_assert；`uint64_t` 位移；穷举等价 AC（V7） |
| B2 | D2/D4：端口类型/方向表；`payload` 打包 `ch_uint<W_total>`；FIFO 存打包位向量（`ch_uint` 恒等 pack）；`DEPTH=2`（裁决 B）；恰好一次 `stream_fifo_connect_ready`；drop 改「队首逐 beat drain」+ `in_ready` 活性契约；`W_total ≤ 64`（裁决 C） |
| B3 | D6：方向级 CDG 重写（`LinkIn`/`LocalIn`/`Eject`/`Drop` 四类顶点 + 对端映射公式 + 全 `dst` 枚举 + 边界口违规判红 + 活性前提） |
| B4 | D4：状态方程重写（§3 又再修）· 禁 chlib 仲裁黑盒 |
| B5 | D10：诚实接缝（自适应 4 项真实变更 · 优先级访问器契约 · 多 VC 两条路线 · 不写「语义契约不变」）+ toy 策略自证（V5） |
| B6 | 用户裁决 A = 方案 I：D1 删 `noc → ch-stream` 边 + 只依赖 canonical 类型；ADR-101 追加 dated 修订（D2 段 + V5/V9/V4/V8/D3 指针）；V14 门控表述对齐 |
| B7 | D3：`rst_n` 直写 `__io` 首行（带显式名）；`rst_n` 登记义务（registry / per-TEST-CASE / wrapper `<<` / 注释陷阱）；全量 tie-off 表（真实位宽）；`Route::Ports`（裁决 D2）；两形态 mesh（裁决 D1） |
| H1 | D3/V7：`if constexpr` 越界比较守卫；越界只在非 2 幂节点数测（3×2） |
| H2 | D5：公平契约改 `ΔC_o ≤ kDEG`（外部可观测）；正名 hop-local |
| H3 | V1/V2/V3/V4/V13：白名单化（V13）· `include/noc.h` 公共入口登记 · V2 加 `.d` 闭包与允许表收窄 · V3 拆两条 · D8 注 `L1_CORE_ALLOWED`/`L1_FORBIDDEN` |
| H4 | V5 非对称 toy Route + 变异；V8 无效拍 `out_payload=0` + 复位期 `out_valid=0`/`in_ready=0`；**V6 补产物顶层端口表断言**；V12 负例 CTest/锚点/`≤64` 门宽/TIMEOUT；D2 local 口 `dst` 语义 |

**用户二轮裁决（2026-12-26）**：A = 方案 I · B = `DEPTH=2` · C = `W_total ≤ 64` · D1 = 两种形态都提供 · D2 = `Route::Ports`。

---

## 3. oracle 第 2 轮（增量复审 · REJECT）摘要与修订 #2 处置

判定: **REJECT** · 审查域 = 未声明（默认其他审查 · 非治理面）

**已闭合**：B3（CDG 图模型）· B5（D10 扩展机制）· B2/B6 主干。**仍阻断**（3 组）：

| 编号 | 问题 | 处置（修订 #2） |
|---|---|---|
| R2-1a | 只在 `present_na`（`out_ready=0`）置锁 ⇒ 零反压直通多拍包全程无锁，会被中途插入竞争者串包；包内空泡期 `out_valid=0` 也会掉锁；V8 抓不到这两场景 | D4 状态方程改为 `next_locked = !last_fire & (locked \| out_valid)`（含 `cur_owner`/`last_fire`/`next_owner`/`next_ptr`）；V8 补场景 ①无 stall 头拍直通后插入竞争者 ②包内空泡期竞争者持续请求（各配变异） |
| R2-1b | `pop_en[i]` 字面漏「本输入是胜者」门控 ⇒ 败者 FIFO 在 `out_ready=1` 时跟着弹出丢 beat；且缺输入→锁定输出的反查 | `pop_en[i] = drop_head[i] \| OR_o (out_valid[o] & (sel_owner[o]==i) & p{o}_out_ready)`；`sel_owner[o] = cur_owner[o]` |
| R2-1c | 残留「背靠背包 ⇒ 指针推进拍点由实现定（组合/时序皆可）」与寄存态冲突 | 删除该句；改为「`locked/owner/ptr` 只能在时钟沿按状态方程更新 · 有无气泡 `ΔC_o` 契约都成立」 |
| R2-2a | `__io(ch_in<ch_bool> rst_n; Route::Ports ports;)` 漏显式名 ⇒ `unnamed_input_*` | 改为 `ch_in<ch_bool> rst_n{"rst_n"};` |
| R2-2b | V6/V7 正文缺「产物顶层端口表 == 手推期望集」（此前只在处置表写过） | **V6 正文补产物端口表断言**（`NocRouter` ≥2 种 `kDEG` + `NocMesh2D` ≥1 非平凡几何 · 扁平+层次化 · 名字集+逐根位宽 == 手推期望集 · 无 `unnamed_*` · Verilator lint） |
| R2-2c | `NocMesh2D` Component 漏 `rst_n` 登记义务 | D3 改为**两行**：`NocRouter` + `NocMesh2D` 各配真实实例化用例指针 + per-TEST-CASE 驱动 + wrapper `rst_n <<` |
| R2-2d | 两种形态 + `Route::Ports` 缺本地口命名模板 / 绑定接口 | D3 补本地口命名模板 `l{n}_in_*`/`l{n}_out_*`（`n=y*W+x`）· 根端口数 `6*W*H+1` · Builder 端口视图约定 · `Route::Ports` 绑定接口（`bind()` 返回 `std::array<ch_stream<ch_uint<W_total>>, kDEG>` 视图 · `drive_ready(...)`）— **第 3 轮指出只补了 in 侧 → 第 4 轮修订见下** |
| R2-3a | `Route` 常量清单漏 `kDEG`；硬件选择缺方法名/签名 | D3 补 `kDEG`（`DEG` 一律指 `Route::kDEG`）· `static ch_uint<kSelW> select_port(uint32_t node_id, unsigned in_port, ch_uint<kDstWidth> dst)` |
| R2-3b | V7 负例 `W*H > 1<<DST_W` 无 `static_assert` 且对 `Mesh2DXY` 永不可触发；`kNodeCount` 无消费者 | D3 补 `static_assert(kNodeCount <= (1<<DST_W))` + `DST_W >= 1 && < 64` + `node_id_ >= Route::kNodeCount` 判据；V7 负例改：`kDstWidth≠DST_W` 1 TU + 自定义 `Route` 使 `kNodeCount > 2^DST_W` 1 TU |
| 顺手项 | ADR-101 D3/V8/V4 指针 · V1 两 TU 链接（`verify_header_odr` 只覆盖 `ch.hpp`）· V2 加 `include/noc.h` 扫描根 · V9 端点钉死（`C_o(t_fire) − C_o(t)` · `t` 拍不计 `t_fire`）· `last` 用 `bit_select` | 已全部落文 |

---

## 4. oracle 第 3 轮（增量复审 · 用户批准的预算例外）

判定: **REJECT** · 只剩 **R2-2d 半套接口**（其余全部闭合：R2-1 / R2-3 / R2-2a,b,c 均已核闭合）。

| 编号 | 问题 | 处置（修订 #3） |
|---|---|---|
| R2-2d-i | `Route::Ports` 绑定接口只覆盖每端口 `in` 那一条流（`bind()` + `drive_ready` 写 `in_ready`）⇒ core 拿不到 `out_ready` 读视图、也没有指定方法驱动 `out_valid/out_payload`（撞「每个 `ch_out` 无条件驱动」） | D3 接口改**三方法契约 + 约束**：`bind_in()` / `drive_in_ready(ready_arr)` / `out_ready()` / `drive_out(valid_arr, payload_arr)`（含空闲清零 `select(out_valid,payload,0)`）；约束：操作 `io()` 端口**原有节点** · 不得调 `as_master()` / `operator=` 重绑 |
| R2-2d-ii | Builder 的「端口视图类型由命名模板定」无 C++ 契约（命名模板只决定端口名字符串，决定不了类型） | D3 增 `LocalPortsView` concept（对节点 `n` 提供 `l{n}_in_*` / `l{n}_out_*` 绑定与驱动 · payload = 打包 `ch_uint<W_total>`）；`NocMesh2D` 的 `__io` 用具实现该接口的结构体成员 · Builder 入口接收同 concept 约束的宿主端口视图引用 |
| R2-2d-iii | tie-off 归属歧义（`p0_*` 是子 router 端口 vs `NocMesh2D` 的 `l{n}_*` 端口） | D3 tie-off 拆成**两条互不重叠规则**：① `NocMesh2D` 全部 `W*H` 本地口映射到 `l{n}_*`（无本地口 tie-off · 根端口表严格 `6*W*H+1`）② Builder / 夹具未接本地口节点：对该**子 router** `p0_in_valid=0`/`p0_in_payload=0`/`p0_out_ready=1` tie-off 且不向宿主引出 `l{n}_*`；边界方向口 tie-off 不变（对子 router 方向口） |
| 顺手 1 | D4 缺 `sel[i]` / `drop_head[i]` / `head_dst_of(i)` / `head_last_of(i)` 定义；`dst`/`last` 提取措辞不统一 | D4 增「符号定义」一条（4 定义）；`dst` 用 `bits` · `last` 用 `bit_select` 统一 |
| 顺手 2 | `kSelW` 未写成显式成员；`DST_W` 范围与 `kNodeCount` 断言应短路序 | D3 增 `inline static constexpr unsigned kSelW = compute_idx_width(kDEG + 1);`（在 `select_port` 之前）+ `static_assert(DST_W >= 1 && DST_W < 64 && kNodeCount <= (uint64_t{1} << DST_W))`（短路 `&&`） |

## 5. oracle 第 4 轮（极简收口复审 · 用户批准的预算例外 · 只核 R2-2d 补丁）

判定: **APPROVE**（无 BLOCKER）· 审查域 = 未声明（默认其他审查 · 非治理面）

- **R2-2d 闭合**：`Route::Ports` 四方法覆盖 `{in_valid,in_payload,in_ready,out_valid,out_payload,out_ready} × [0,kDEG)` 且方向与 D2 表一致；`drive_*` 用 `<<=` 写既有节点 + 禁 `as_master()`/`operator=` 重绑约束到位；`LocalPortsView` 给两形态共用同一实现提供真实类型落点；tie-off 归属与 `6*W*H+1` 根端口表自洽。
- **顺手项闭合**：D4 符号定义补齐（`head_dst_of`/`head_last_of`/`sel[i]`/`drop_head[i]`，`drop_head` 带 `fifo_valid` 门控）；`kSelW` 显式声明在 `select_port` 之前；`DST_W >= 1 && DST_W < 64 && kNodeCount <= (uint64_t{1} << DST_W)` 用短路 `&&`。
- **前两轮阻断项**（B1–B7、H1–H4、R2-1、R2-2、R2-3）全部清零；用户两轮裁决 A/B/C/D1/D2 在文本中保持完整、无回退。
- **非阻断实施提示（记录给 change，无需再改 ADR 正文）**：
  1. `NocMesh2D` 接线时**只以 `ch_in` 为 `<<=` 左侧目标**：子 `ch_in` 由父 `ch_in` 驱动（`child.p0_in_valid <<= io().l{n}_in_valid` 等），父 `ch_out` 由子 `ch_out` 驱动，`io().l{n}_out_ready`（父 `ch_in`）驱动 `child.p0_out_ready`；**切勿对父根 `io().l*_in_valid` 等 `ch_in` 做 `<<=`**（会让根端口从扁平端口表消失 ⇒ 根端口数跌破 `6*W*H+1`，V6 抓红）。
  2. 实施写 `static_assert` 时把 `kNodeCount` 写全为 `Route::kNodeCount`（断言位于 `NocRouter` 类内时避免非静态作用域查找失败）；`drive_out` 内部做空闲清零一次即可，core 传原始 `payload` 或已清零值结果等价。

## 6. critic（arch 档 · 第 1 轮）

判定: **APPROVE_WITH_CONDITIONS** · mergeable: **yes** · scope_exceeded: **false** · 无 BLOCKER

**审查范围**：ADR-102 全文（325 行）· ADR-101 dated 修订 diff · 审稿记录 4 轮 · 对照承重证据锚点的实测源码
（`packet_channel.h:23-32` / `packet_channel_core.h:26-38` / `stream.h:57-63,688-694,721-752,763-800` /
`fifo.h:72-158` / `interconnect_protocol_isolation.py:55-62` / ADR-092 D1:38-45）。

**焦点结论**：
- ADR-101 dated 修订 = 走了修订流程的实质精化（dated 块 + 用户签批 + §6 裁决 A / 审稿记录对账 + 分层决策本体逐字未动）⇒ 非越权改写，不成立 BLOCKER 1。
- D8 owner=L1 与 ADR-092/093 边界一致（ADR-092 D1:40 明文 L1 只做单跳静态译码交换；`L1_FORBIDDEN` 实测含 `router/routing/flit`）。
- D2 端口表 / D3 绑定接口 / D4 状态方程三处互洽（`next_locked` 覆盖无 stall 直通与包内空泡；`pop_en` 门控防败者弹 FIFO；背靠背推进 `ptr` 与 `ΔC_o ≤ kDEG` 一致；`stream_fifo` show-ahead 队首读与 D4 吻合）。

**SHOULD_FIX（3 条 · 已定点采纳）**：
| 编号 | finding | 处置 |
|---|---|---|
| S1 | D2:80-81 `in_ready` 活性措辞在 wormhole HOL 下字面不成立 | D2 改写：只保留「只由寄存 count 派生、不被仲裁组合阻断」结构断言；HOL 阻塞期可为 0 多拍，跨跳活性由 D5 前提 + D6 无环承载 |
| S2 | D2:70-71 `dst` 越界 drain 契约无对应 V 判据 | V7 补越界 drain 判据（3×2 `dst=W*H` / `2^DST_W-1` · 逐 beat drain · 不占仲裁/锁 · 并发合法包不受扰动 + 变异） |
| S3 | V13 零 diff 清单漏 `include/utils/**`（D1 允许依赖） | V13 清单补 `include/utils/**` |

**NITS（2 条 · 已定点采纳）**：
| 编号 | finding | 处置 |
|---|---|---|
| N1 | Status 行携带审稿轮次流水 | 改为 `**Proposed**（2026-12-26 · 双审闭合 · 待用户签批）` |
| N2 | D4 符号定义漏 `fifo_valid[i]` | D4 补 `fifo_valid[i] = f[i].pop_stream.valid`（= `!empty`） |

**验证建议（非签批前置 · 交实施 change / verifier 实跑）**：V8 三场景 + 变现实跑；补 drop/drain 判据实测；
跨跳 ready 环建图期负证；V1 两独立 TU 链接实际编译；`Route::Ports` 在 ≥2 种 kDEG（含 toy DEG=3）下扁平+层次化产物端口表 + Verilator lint。

**预算**：critic 1/2 轮（无 BLOCKER ⇒ 不触发复审）。

## 7. 收口（2026-12-26）

- **用户签批**：2026-12-26 用户确认将 ADR-102 签批为 **Accepted**；ADR-102 `Status` 已由 `Proposed` 转 `Accepted`。
- **双审闭合**：oracle 第 4 轮 APPROVE + critic 第 1 轮 APPROVE_WITH_CONDITIONS（无 BLOCKER）；SHOULD_FIX/NITS 已定点采纳（§6）。
- **关联 change**：`backlog: noc-routing-layer`（待立项 · ADR-102 已签批 ⇒ 可立项）；`AC 映射` 待立项后回填。
- **门控**：`noc/` 开工前置 = ADR-102 签批（ADR-101 V9 dated 修订）—— 已满足；`fabric V6 绿` + `legacy 移除` 仍为 noc 集成验收前置。
- **提交**：`a5bd752f`（Proposed 态 + 审稿记录）；签批收口随本记录同批提交。


## 2026-12-28 治理对齐批复审（oracle 第 6 轮 + critic 第 1 轮）

- **批次**：`adr-092-102-governance-alignment-2026-12`（主审账本 = `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §7–§8）。
- **oracle（arch 档 · 第 6 轮 · 用户 2026-12-28 明确批准）**：判定 **REJECT**（6 BLOCKER B1–B6 + 6 SHOULD_FIX + 文档卫生项）⇒ 已同批处置（账本 §6.2）。
- **critic（arch 档 · 第 1 轮）**：**APPROVE_WITH_CONDITIONS**（`mergeable: yes` · `scope_exceeded: true` · **0 BLOCKER** · 2 SHOULD_FIX（均范围外，登记 backlog）+ 2 NIT）⇒ 判定与处置见账本 §8。
- **本 ADR 本批落笔**：14 条 checkbox 收口 + AC 映射字段行。

---

## 2026-12-28 治理后续批复审（oracle 第 1 轮 + critic 第 1 轮 · 本批）

- **批次**：`governance_tasks` 落地批（同日 follow-up；台账 = `.rddf/reviews/adr-092-102-governance-followup-2026-12-28.md`）· 上承复跑报告 `adr-092-102-acceptance-recheck-2026-12-28.md` §6.2 / §8.2。
- **oracle（arch 档 · 本批第 1 轮）**：判定 **APPROVE**（R8 的 noc 发射 TU 与 V1「安装树仓外消费编译 + 发射」一致 · 例外集与 AC 归属无矛盾）。
- **critic（arch, plan, build 档 · 本批第 1 轮）**：**APPROVE**（`mergeable: yes` · `scope_exceeded: false` · 0 BLOCKER · 0 SHOULD_FIX · 1 NIT（`verify_downstream_consumer.sh:236` 报错路径指向已删 `$WORK` —— 记录，不阻断））。
- **本 ADR 本批落笔**：V1 行尾补安装树长期载体指针（`tests/fixtures/noc_consumer/noc_consumer_tu.cpp` + `scripts/verify_downstream_consumer.sh` R8；`--self-test` M3b 投毒删安装树 `noc.h` ⇒ R8 必红）。
