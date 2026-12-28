# ADR-102 —— NoC 多跳路由层（`include/noc/`）：协议中立单跳接口 + 通用 router（2D mesh XY 首期）

- **Status**: **Accepted**（2026-12-26 起草 · oracle → critic 双审完成（无 BLOCKER）· **2026-12-26 用户签批**）
- **Date**: 2026-12-26
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-101（定位与依赖方向 · **Accepted** 2026-12-26 · **本 ADR 附 dated 修订**：依赖边可判口径 + V9 门控降为集成验收）·
  ADR-092（三层分层 · D1:40-41「L1 不是多跳 NoC fabric」）· ADR-093 D4/D5（不造空钩子）· ADR-100（`ch-stream` 边界 · 已 Accepted）·
  ADR-087 D5 / ADR-042 D5（端口平铺具名）· ADR-008 D2（单时钟域）· ADR-088（手推期望 + 判别变异）
- **关联 change**: `openspec/changes/archive/2026-12-27-noc-routing-layer/`（已归档）
- **AC 映射**: V1→A1 · V2→A2 · V3→A3 · V4→A4 · V5→A5 · V6→A6 · V7→A7 · V8→A8 · V9→A9 · V10→A10 · V11→A11 · V12→A12 · V13→A13 · V14→A14
- **审稿指针**: `.rddf/reviews/ADR-102-noc-routing-layer.md`
- **超长自检**: 本 ADR **~325 行**（> 250 自检线）⇒ 判定为**决策文档**（非设计规格）⇒ 不拆分（拆分切断决策/判据/矩阵的可审性）⇒
  逐项推导与观测矩阵落实施 change 的 `design.md` / `tasks.md`。

---

## 1. 背景与问题

### 1.1 前置：ADR-101 D2 把详细设计挂到本 ADR

ADR-101（Accepted 2026-12-26）已把路由层定位钉死：`include/noc/`（ns `ch::noc`）· 独立目录（**不属** interconnect 三层）·
MUST NOT 直接 include `interconnect/proto/**` · **MUST NOT 提供 L1 已有的单跳交换**（V8）；留给本 ADR 的未决项 = 拓扑 ·
路由算法 · VC 分配 · 缓冲/credit · 通道依赖死锁 · 跨跳公平性 · 首期范围 · 单跳接口契约 · **PacketChannel M×S 单跳交换 owner**；
门控：**ADR-102 签批前 `noc/` 不得开工**（V9）。
⚠️ 本 ADR 携带对 ADR-101 的 **dated 修订**（2026-12-26 用户签批 · 无决策反转）：依赖边可判口径（`noc` 只依赖 canonical 类型 ·
删 `noc → ch-stream`）· `fabric V6 绿` + `legacy 移除` 降为 **noc 集成验收**前置（router 单元实现前置仅 = ADR-102 签批）。

### 1.2 现状（实测 2026-12-26）

| 事实 | 证据 |
|---|---|
| `include/noc/` 不存在 · 无路由算法/多跳能力 | ADR-092 D1:40「L1 不提供路由算法（路径计算/自适应/VC 分配）；L1 只做单跳静态译码交换，不是多跳 NoC fabric」· ADR-093 D5 同 |
| canonical PacketChannel 已有路由键 | `include/interconnect/canonical/packet_channel.h:28-32`（`dst`/`opcode`/`last` + `fields`/`extra`）；`DST_W` 默认 4；`kOpcodeWidth=4`（`fields.h:20`） |
| PacketChannel L1 引擎只有单通道 1 深 FIFO | `include/interconnect/core/packet_channel_core.h:34-38`（`build_one` = `chlib::stream_fifo<PayloadT,1>`）⇒ **无 M×S 单跳交换** |
| fabric 未建 | ADR-101 D1（`backlog: fabric-assembly-layer`） |
| `stream_fifo` 的 `ready` 由**寄存 count** 派生（不组合依赖下游 ready） | `include/chlib/stream.h:652`（`stream_fifo`）· `include/chlib/fifo.h:79,95,162`（`full_now=(count==DEPTH)`） |
| `stream_fifo` 默认 `pop.ready=1`（恒弹）· 必须恰调一次 `stream_fifo_connect_ready` | `include/chlib/stream.h:675,688-694,763-800` |
| `stream_fifo` 对 Bundle 走 `serialize` ⇒ **>64 位截断** | `include/chlib/stream.h:57-63,721-725` · `include/ch-cpu/core/payload_codec.h:4-8`（已登记） |
| 轮转指针让位 / 多拍 framing 锁先例 | `include/interconnect/core/mem_mapped_core.h:57-75`（`rr_pick`）· `:6,126,171-175,223-225,335`（`live-until-locked` · `present_na` · `last_fire`） |

### 1.3 缺口

1. 多跳路由层无库级落点 · 2. **协议中立单跳接口**契约未定 · 3. **PacketChannel M×S 单跳交换 owner** 未定 · 4. 多跳语义全套未定。

### 1.4 用户裁决 → **见 §6**（2026-12-26 两轮 · 本 ADR 的起草前提 + oracle 后二轮）

---

## 2. 决策

### 2.1 **D1** —— 层边界与依赖（可判口径）

- 落点 `include/noc/**` · ns `ch::noc` · 独立目录 · 公共聚合入口 `include/noc.h`。
- **允许依赖**：`include/interconnect/canonical/packet_channel.h` + `fields.h`（**仅** 类型）· `include/chlib/**` · `include/core/**` ·
  `include/bundle/stream_bundle.h`（**禁** `bundle/axi*`）· `include/utils/**`。
- **禁止**：`interconnect/proto/**` · `interconnect/fabric/**` · `interconnect/core/**` · `canonical/{mem_mapped,stream_link}.h` ·
  `bundle/axi*` · `cpu/**` · `ch-cpu/**` · `ch-cache/**` · `ch-dev/**` · `ch-stream/**` · `axi4/**`。
- **反向同守**：既有库（`chlib` / `core` / `bundle` / `utils` / `interconnect/**` / `ch-*` / `cpu` / `axi4`）MUST NOT include `noc/**`
  （`include/noc.h` 聚合头不视为反向依赖）。
- **不重复单跳交换**：`noc/**` MUST NOT 提供「静态 `dst` → 端口的 M×S 单跳译码交换 **`Component`**」（owner = L1/fabric · D8）；
  router 内部的 DEG×DEG 交叉 + 基于 `Route` 策略的下一跳选择**不属于**该禁令（V4 白名单可判）。
- 单时钟域（ADR-008 D2）· 顶层端口**平铺具名**（ADR-042 D5）· 无 `unnamed_*`。

### 2.2 **D2** —— **协议中立单跳接口契约**

- **载荷** = `ch::interconnect::canonical::PacketChannelPayload<FieldsBundle, ExtraHeader, DST_W>`（ADR-092 D2c canonical profile）。
  - **首期**路由层**只读** `dst`（路由键）与 `last`（包尾）；`opcode` / `fields` / `extra` **逐位透传**（路由层 MUST NOT 解释）。
  - `dst` = **目标节点地址**（节点 id · 地址空间由拓扑描述符定）· **MUST NOT 改写 `dst`**。**调用方义务**：同包内所有 beat 的 `dst` MUST 相同
    （router 锁定头 beat 路由；违约 = 未定义）。
  - **`dst` 越界**（∉ `[0, W*H)`，含 `dst == W*H`）⇒ **队首逐 beat drain**：该输入不向任何输出口发请求（不占仲裁/锁），FIFO 队首被消费
    （下游同包 beat `dst` 相同 ⇒ 逐个 drain）；**不发错误应答**；源节点与中途节点行为一致。
- **端口面**（两类面 · 形状相同 = 每端口一对 `ch_stream<Payload>` + 平铺具名）：**link port**（router↔router）· **local port**
  （router ↔ 本地 endpoint / fabric 单跳交换）。「协议中立单跳接口」= 该形状，**不**指 router↔router 链路。
- **端口方向与类型**（`i ∈ [0,DEG)`）：`p{i}_in_valid` / `p{i}_in_payload` = `ch_in`；`p{i}_in_ready` = `ch_out`；
  `p{i}_out_valid` / `p{i}_out_payload` = `ch_out`；`p{i}_out_ready` = `ch_in`；`rst_n` = `ch_in<ch_bool>`。
  **方向语义**：`in` = 进入 router（邻居 `out` 或本地注入）· `out` = 离开 router（邻居 `in` 或本地弹出）。
  **`payload` 端口类型 = 打包 `ch_uint<W_total>`**（`W_total = get_bundle_width<Payload>()`）；首期 `static_assert(W_total <= 64)`。
- **`dst` 语义边界（local 口）**：eject 到 `p0_out` 时 `dst == 本节点`；endpoint / L2 回程前须把注入的 `dst` 设为目标节点（源身份走 `fields`/`extra`）；
  与 fabric 单跳交换的 `Map` 映射属 fabric 批次交付（不默认天然兼容）。
- **`in_ready` 活性契约**：`in_ready` 只由寄存 `count`（与 `rst_n`）派生，**不**依赖下游 `out_ready` 或输出口仲裁
  （结构断言：不被仲裁组合阻断）；HOL 阻塞期可为 0 多拍（与 D4 wormhole 固有代价一致），跨跳活性由 D5 前提 + D6 无环承载。

### 2.3 **D3** —— **通用 router + `Route` 策略 + pilot `Mesh2DXY`**

- **`Route` 策略接口**（编译期 · 两套模型并立 + 穷举等价）：
  - 常量：`kDEG`（下文 `DEG` 一律指 `Route::kDEG`）· `kLocalPort` · `kDropPort`（= `kDEG` · 合法下标 `[0,kDEG)` 之外）· `kDstWidth` · `kNodeCount`；
  - **宿主标量参考**（纯整数 `constexpr`）：`static constexpr unsigned route_port(uint32_t node_id, unsigned in_port, uint64_t dst)`
    （非法 `dst` ⇒ `kDropPort`）；
  - **硬件选择**：`kSelW` 为显式成员（`inline static constexpr unsigned kSelW = compute_idx_width(kDEG + 1);` · **声明在 `select_port` 之前**
    （返回类型 `ch_uint<kSelW>` 的先声明后使用要求））· `static ch_uint<kSelW> select_port(uint32_t node_id, unsigned in_port, ch_uint<kDstWidth> dst)` ——
    纯 `select` / `==` / 位选构造（**禁** `if (dst …)` 控制流与整数强转 · AGENTS 红线）；
  - **`Route::Ports`** = 按 `Payload` 实例化的具名端口结构体（平铺成员 `p{i}_in_valid` 等 · 不限定 `kDEG` 支持集 · ADR-100 形态 B 写法）+
    **绑定接口**（供 `NocRouterCore` 消费 · 覆盖全部 6 信号 × `[0,kDEG)`）：
    · `bind_in()` → `std::array<ch_stream<ch_uint<W_total>>, kDEG>`（`[i].payload/valid` 绑定到 `p{i}_in_payload / p{i}_in_valid` 的既有节点）；
    · `drive_in_ready(ready_arr)`（`<<=` 写回既有节点 `p{i}_in_ready`）；
    · `out_ready()` → `std::array<ch_bool, kDEG>`（只读 `p{i}_out_ready` 既有节点）；
    · `drive_out(valid_arr, payload_arr)`（`<<=` 写到既有节点 `p{i}_out_valid / p{i}_out_payload` · 含空闲清零 `select(out_valid, payload, 0)`）；
    · **约束**：上述方法操作 `io()` 端口成员的**原有节点** · 不得对端口视图调 `as_master()` / `operator=` 重绑（`bundle_base.h:304-308` · ADR-054 ready 纪律）。
  - `static_assert`：`kDropPort == kDEG` · `kLocalPort < kDEG` · `kDEG >= 2` ·
    `DST_W >= 1 && DST_W < 64 && kNodeCount <= (uint64_t{1} << DST_W)`（**短路 `&&` 序**：`DST_W >= 64` 时右侧移位不被求值）·
    Payload 为 bundle 且含 `dst`/`opcode`/`last`（concept · `packet_channel_core.h:28-32` 先例）· `DST_W` 由 trait 提取
    （`ch_width_v<decltype(declval<Payload>().dst)>`）== `Route::kDstWidth`。
- **`node_id` 是构造实参**（纯 C++ 常量 · 非硬件口）：`NocRouter(ch::Component *parent = nullptr, const std::string &name = "noc_router", uint32_t node_id = 0)`；
  非法判据 `node_id_ >= Route::kNodeCount` ⇒ `describe()` 抛 `CHFATAL_EXCEPTION`。
- **两种形态并存（用户裁决 D1）**：`NocRouterCore<Payload, Route>`（**helper · 非 `Component`**）承载全部逻辑；
  `NocRouter<Payload, Route>`（`ch::Component` 薄包装 · `__io(ch_in<ch_bool> rst_n{"rst_n"}; Route::Ports ports;)` · `describe()` 调 core）⇒
  **共用同一实现**，零重复。`rst_n` 直接写在 `__io` 首行 · **显式名 `{"rst_n"}`**（先例 `pipeline_core.h:36-40`；缺名 ⇒ `unnamed_input_*`）。
- **全驱动红线**：无数据拍 `p{i}_out_valid == 0` 且 `p{i}_out_payload == 0`（`select(out_valid, payload, 0)` · 每个 `ch_out` 无条件驱动）。
- **复位**：`rst_n` 低有效 · 时钟沿生效 · 复位清空 FIFO / 锁 / 指针（初值 0）· 复位期 `out_valid = 0`、`in_ready = 0`（同 `stream_fifo` flush 语义）·
  **中途复位 ⇒ 在途包丢弃**（不保证完成）。
- **pilot `Mesh2DXY<W, H>`**：`node_id(x,y) = y*W + x` · 地址空间 `[0, W*H)` · `kDstWidth = compute_idx_width(W*H)` · `kDEG = 5`：
  `0` = 本地口，`1..4` = `E / W / N / S`；**XY 维序**（`dst_x > x ⇒ E`；`< ⇒ W`；否则 `dst_y > y ⇒ N`；`< ⇒ S`；否则 = 本地口）·
  边界不 wrap · `dst == 本节点` ⇒ `kLocalPort`（loopback 合法）· `if constexpr (uint64_t(W)*H < (uint64_t{1} << DST_W))` 才生成
  `dst >= W*H` 比较（否则恒不越界 · 防字面量截断）· `W/H >= 1`（退化合法）。
- **mesh 两种形态（用户裁决 D1）**：`NocMesh2D<W, H, Payload>`（自包含 `ch::Component`：`__io` 含根 `rst_n{"rst_n"}` + 一个实现本地口视图接口的
  结构体成员；内部 `ch_module<NocRouter>` × `W*H` + 邻接 + `rst_n <<=`）与 `NocMesh2DBuilder<W, H, Payload>`（**helper** · 宿主自己声明本地端口面）
  ⇒ **共用同一装配实现**。**本地口视图接口**（`LocalPortsView` concept · 两形态共用）：对节点 `n ∈ [0, W*H)` 提供 `l{n}_in_*`（进 router）与
  `l{n}_out_*`（出 router）的绑定 / 驱动（语义同 D2 本地口方向 · `payload` 均为打包 `ch_uint<W_total>`）；`NocMesh2D` 的 `__io` 用实现该接口的
  结构体成员 · Builder 入口接收同一 concept 约束下的宿主端口视图引用 ⇒ 「共用同一实现」有真实类型落点。**端口命名模板**：`l{n}_in_valid` /
  `l{n}_in_payload` / `l{n}_in_ready` / `l{n}_out_valid` / `l{n}_out_payload` / `l{n}_out_ready`（`n = y*W+x`）·
  `NocMesh2D` 根端口数 = `6*W*H + 1`。邻接朝向：`E(1)↔W(2)`、`N(3)↔S(4)` 对端（A 的 E `out` ↔ 东邻的 W `in`，反向同理）。
- **tie-off 规则（两条互不重叠）**：① **`NocMesh2D`（Component 形态）**：全部 `W*H` 个本地口都映射到自身 `l{n}_*`
  （子 router `r[n]` 的 `p0_*` 与 `io().l{n}_*` 互 `<<=` 接线）⇒ **不存在常量 tie-off 的本地口** ⇒ 全部子 `ch_in` 有内部 driver ·
  根端口表严格 `6*W*H+1`；② **`NocMesh2DBuilder`（或测试夹具）有未接本地口的节点 `n`**：对**该子 router** 的 `p0_in_valid=0` ·
  `p0_in_payload=0` · `p0_out_ready=1`（真实位宽）常量 tie-off，且**不向宿主引出**该节点的 `l{n}_*`。
  边界方向口 tie-off（对子 router 的方向口 `p{b}_*` · 真实位宽）：`p{b}_in_valid=0` · `p{b}_in_payload=0` · `p{b}_out_ready=1` ·
  装配批 MUST 跑 `--emit-rtl --hierarchical` + Verilator `--lint-only`。
- **`rst_n` 登记义务**（实施 change · **两行**）：`input-port-required-registry.md` 增 `NocRouter` 行与 `NocMesh2D` 行，各配**真实实例化该类**的
  判别用例文件指针（`NocRouter` 用 `ch_device<NocRouter<...>>` · `NocMesh2D` 用 `ch_device<NocMesh2D<...>>`）·
  per-TEST-CASE 驱动 `rst_n` · wrapper 含 `rst_n <<` · 测试注释勿点名带 `rst_n` 的组件类名（AGENTS 陷阱）。

### 2.4 **D4** —— **wormhole + 输入 FIFO(2) + framing 锁 + 反压**（状态方程）

- **wormhole**（逐 beat 转发 + 输出口包级锁定 + 阻塞包的部分 beat 驻留于输入 FIFO；区别于整包驻留的 VCT）。
- **头 beat 先入输入 FIFO 再仲裁**（路由决策读 FIFO 队首 `dst`）；**头 beat 的 `dst` 决定路由并锁定**。
- **FIFO 存储 = 打包位向量**：`stream_fifo<ch_uint<W_total>, DEPTH=2>`（`ch_uint` 走恒等 pack ⇒ 避开 `serialize` >64 截断）；
  `dst` 用 `get_bundle_layout<Payload>()` 编译期偏移经 `bits` 提取 · `last` 用 `bit_select` 提取（`ch_bool`）。**`DEPTH=2`**
  （用户裁决 B · 满吞吐 1 beat/拍 · `ready` 仍由寄存 count 派生）。
- **符号定义**（`i ∈ [0,kDEG)`）：`fifo_valid[i] = f[i].pop_stream.valid`（= `!empty`）；`head_dst_of(i)` / `head_last_of(i)` = 从 `f[i]` 的 FIFO 队首 `pop_stream.payload` 按
  `get_bundle_layout<Payload>()` 偏移提取的 `dst` / `last`；`sel[i] = Route::select_port(node_id_, i, head_dst_of(i))`；
  `drop_head[i] = fifo_valid[i] & (sel[i] == Route::kDropPort)`。
- **ready 接线强制句**：每 FIFO 恰好调用一次 `stream_fifo_connect_ready(f[i], pop_en[i])`（**禁**其它语句再写 `pop_stream.ready`）·
  `io().p{i}_in_ready <<= f[i].push_stream.ready` · `p{o}_out_valid` **不组合依赖** `p{o}_out_ready` ⇒ 打断跨跳 ready 组合环。
  ⚠️ 既有 `stream_ready_ownership` 护栏**不覆盖** `include/noc/**` ⇒ 实施 change 扩发现器或建专属 ready 接线护栏（配自测）。
- **状态寄存器**（`rst_n=0` 同步清零 · 初值 0）：每输出口 `locked[o]` · `owner[o]` · `ptr[o]`（`ch_uint<32>` · 同 `mem_mapped_core.h:57`）；
  **grant 只读寄存态**（禁组合 `next` 直选）。
  - `req[o][i] = fifo_valid[i] & !drop_head[i] & (sel[i] == o)`；未锁时以 `ptr[o]` 起**组合扫描**第一个 `req=1` 得 `live_sel/live_valid`
    （跳过无请求口**不改写**寄存 `ptr`）；
  - **状态方程**（`locked/owner/ptr` 只在时钟沿按下列更新）：
    `cur_owner[o] = locked[o] ? owner[o] : live_sel[o]` · `sel_owner[o] = cur_owner[o]` ·
    `out_valid[o] = rst_n & (locked[o] ? fifo_valid[owner[o]] : live_valid[o])` ·
    `last_fire[o] = out_valid[o] & p{o}_out_ready & head_last_of(cur_owner[o])`（`last` 用 `bit_select` 取 `ch_bool`）·
    `next_locked[o] = !last_fire[o] & (locked[o] | out_valid[o])` · `next_owner[o] = cur_owner[o]` ·
    `next_ptr[o] = last_fire[o] ? ((cur_owner[o] + 1) % kDEG) : ptr[o]` ·
    `pop_en[i] = drop_head[i] | OR_o ( out_valid[o] & (sel_owner[o] == i) & p{o}_out_ready )`
  - 要点：单拍无 stall ⇒ `last_fire=1` 本拍完成（`next_locked=0` · 推进 `ptr`）· 任何多拍首拍（无论是否 stall）⇒ `next_locked=1` 锁定到 `last_fire` ·
    包内空泡（`locked=1, out_valid=0`）仍保持锁（`locked[o] | out_valid[o]`）· `pop_en` 只对「本拍真正在该输出口送出 beat 的输入」成立
    （败者**绝不**弹 FIFO）· 同一拍一个输入最多被一个输出口选中 ⇒ 不会跨口重复弹。
  - **禁用** chlib 既有仲裁黑盒充当整包仲裁：`round_robin_arbiter`（无 ready 入参 · 每拍推进）· `stream_arbiter_round_robin`
    （`no_lock` · 每次 `out_fire` 推进）· `transaction_lock`（首次 `out_fire` 即释放）—— 均不符「包级 live-until-last」。
- **死包**（`last` 永不到）⇒ 永久 HOL · **首期不做 watchdog**（调用方义务：每包 MUST 以 `last=1` 结束）。
- **单拍包**（头 beat 即 `last`）⇒ 授权占 1 拍 · **背靠背包** ⇒ 允许完成后下一拍直接授权下一包或实现自定固定空闲气泡；
  但 `locked/owner/ptr` 只能在时钟沿按上式更新，且有无气泡 `ΔC_o` 契约都成立（D5）。
- **全双工独立**：`p{i}_in_*` 与 `p{i}_out_*` 独立（无共享 FIFO/仲裁/反压链）⇒ 上游阻塞不得阻塞反方向。

### 2.5 **D5** —— **hop-local 逐跳公平性**：每输出口 round-robin（外部可观测契约）

- 每输出口**独立** RR · **指针规则**：`last_fire` 沿后 `ptr[o]=(cur_owner[o]+1)%kDEG` · 指针指向无请求口时**组合扫描让位**（不改写 `ptr`）。
- **公平契约（外部可观测 · 无需内部探针）**：设 `C_o(t)` = 输出 `o` 在 `t` 拍**之前**（不含 `t` 拍）累计完成整包数（`out_valid & out_ready & last`）；
  对自 `t` 起**持续在 FIFO 队首请求输出 `o`** 的输入 `i` ⇒ 到其头 beat 在 `p{o}_out` 首次握手拍 `t_fire` 为止
  `ΔC_o = C_o(t_fire) − C_o(t) ≤ kDEG`（前提：窗口内其它完成包有限 · `out_ready` 非永久 0）。
- 标题语义 = **hop-local RR**：**不承诺**端到端带宽公平；跨跳进展由 D6 无环 + `last` 有限 + 源 `valid` 保持 + 本地弹出 `out_ready` 最终为 1 保证。

### 2.6 **D6** —— **通道依赖死锁**：方向级 CDG（有向通道缓冲资源图）无环

- **顶点**：`LinkIn(n,i)`（节点 `n` 的方向输入口 i ≠ `kLocalPort` 的接收缓冲）· `LocalIn(n)`（本地注入 FIFO）· `Eject(n)` 与 `Drop(n)`（汇 · 出度 0）。
- **边**（对每输入资源 `u=(n,i)`（含 local）、遍历全部可编码 `dst ∈ [0, 2^DST_W)`，令 `o = route_port(n,i,d)`）：
  `o == kDropPort` ⇒ `u → Drop(n)`；`o == kLocalPort` ⇒ `u → Eject(n)`（`LocalIn → Eject` 非自环）；`o` 为方向口且邻居 `n_next` 存在 ⇒
  `u → LinkIn(n_next, opp(o))`（`opp`: E↔W · N↔S）；`o` 为无邻居的边界口 ⇒ **策略违规判红**（`Mesh2DXY` 须穷举证明合法 `dst` 永不到边界口）。
- **无环 ⇒ 无死锁**（单 VC · 配合 D5 的活性前提）。非 2D mesh 拓扑 = 未来各自证明。

### 2.7 **D7** —— **VC 分配**：首期**单 VC**

每条链路 = 一条 `ch_stream<Payload>` ⇒ 1 个虚通道 · **无 VC id 字段**（不预留空字段 · ADR-093 D4）· 不做 VC 分配/选择（D10）。

### 2.8 **D8** —— **PacketChannel M×S 单跳交换 owner**（ADR-101 D2 挂起项）

- **owner = L1（`include/interconnect/core/**`）** 新增 PacketChannel M×S 单跳交换 helper（协议无关 · 静态 `dst` 译码 + per-port 仲裁）；
  由 **fabric 的 PacketChannel profile** 装配成 Component（ADR-101 D1）。**noc MUST NOT 实现它**（ADR-101 V8）。
- **实施归 fabric 的 PacketChannel 批次**（ADR-101 V10）；ADR-102 只定 owner。⚠️ 该批次新建 core 文件须登记
  `scripts/lib/interconnect_protocol_isolation.py` 的 `L1_CORE_ALLOWED` 白名单，且标识符不得含 `router`/`routing`/`flit`（`L1_FORBIDDEN`）。

### 2.9 **D9** —— **首期范围**（明确不做）

**首期 = 单 VC + 确定性路由（维序 / 路由函数）+ hop-local RR + wormhole + 输入 FIFO(2) + ready/valid 反压 + 2D mesh（pilot）**。
**不做**：多 VC · 自适应路由 · credit · QoS/优先级 · 无序交付 · CDC（ADR-008 D2）· 非 mesh 拓扑（ring/tree/torus/wrap）· 多播/广播 ·
end-to-end 应答/重传 · 多本地口 · `W_total > 64` · 内部观测/debug 计数端口。

### 2.10 **D10** —— **扩展机制**（诚实接缝 · 避免架构债）

- **不造空模板参数 / 空 Trait / 未使用字段**（ADR-093 D4）⇒ 首期真实接缝：
  1. **`Route` 策略模板**（D3）—— 换拓扑/路由函数不改 router 主体；
  2. **请求生成**（输入 → 目标/drop）与**输出授权矩阵**解耦（每输出最多一个输入胜者）；
  3. **`Payload` 模板参数**（`FieldsBundle`/`ExtraHeader`）—— 规范字段不动。
- **未来能力的真实变更面（如实列出，非「加模板参即可」）**：
  - **自适应路由**：需 ① 下游可用性硬件输入（`avail_mask`）② 候选掩码策略接口 ③ per-input 所选目标输出口**寄存锁存**（防单输入多输出同时授予）
    ④ 两级匹配/分配 ⇒ 不是本稿策略模板可承载；
  - **优先级/QoS**：策略 hook / trait 从头 beat 提取（**不**固定 `ExtraHeader` 字段名）· 头 beat 锁存优先级 · 仅**包间**仲裁（包内不抢占）⇒
    读 `extra` **须修订 D2**（新 ADR / dated addendum）；
  - **多 VC 两条路线**：① **多平面展开**（每 VC 独立链路 · 不共享带宽）② **共享链路经典 VC**（ingress 每 VC 缓冲 + VC 分配 + egress VC 复用 +
    每 VC 独立死锁证明）⇒ 代价不同，需新 ADR 选型；**不写「多 VC = 端口×VC 且语义契约不变」**。
- **扩展点自证**：非 mesh **toy** `Route` 策略（`DEG=3` 非 5 · `kLocalPort=2` 非 0 · 方向口索引置换 · `node_id ≠ 0` · 覆盖返回 `kDropPort`）⇒
  switch 策略后编译/行为正确（V5）。

### 2.11 **D11** —— 与既有 / legacy 的关系

- **不改** ADR-092 / ADR-093 / ADR-100 / ADR-101 的**决策内容**（对 ADR-101 只做 §1.1 的 dated 修订 · 用户 2026-12-26 签批）。
- **legacy**（`EngineMS` / `AxiInterconnect4x4` / `AxiLiteMatrix2x2`）无多跳需求 ⇒ 非本 ADR 继任关系（ADR-101 D4）⇒ **零耦合**。
- 一致性协议引擎仍在 L3 预留（ADR-093 D4）。

---

## 3. 选项对比表

| 选项 | 结论 | 理由 |
|---|---|---|
| **① 通用 router（`Route` 策略）+ 2D mesh XY + wormhole + 单 VC + RR + 输入 FIFO(2)** | ✅ **采纳** | 用户裁决 1/2/4；拓扑无关可扩展；XY 维序单 VC 无环；`DEPTH=2` 满吞吐且断环 |
| ② 只做 2D mesh 硬编码 XY | ❌ | 几何写死 ⇒ 换拓扑重做 router（架构债） |
| ③ 通用 router + 源路由（每包带路径） | ❌（留档） | 需路径字段/游标更新语义，与 D2「`dst` 不改写、只读 `dst/last`」冲突 ⇒ 首期不做 |
| ④ 首期只定接口契约（不选拓扑/算法） | ❌ | 无可判交付 ⇒ 空 ADR；用户要首期定 XY |
| ⑤ store-and-forward 整包缓冲 | ❌ | 缓冲在每输入通道队列 · 需按「最大包长 × 输入路数」配整包容量 + 整包驻留时延；用户已裁决 wormhole |
| ⑥ credit 流控 | ❌ | 首期 ready/valid 够（寄存 count 派生 ready 已能单时钟反压）；credit 控制面复杂 |
| ⑦ wormhole + 2 VC + 转向模型 | ❌ | XY 维序单 VC 无环（VC 非必需）+ 违背用户裁决 2 |
| ⑧ 单跳交换 owner = noc | ❌ | 撞 ADR-101 V8 + `core/` helper-only 纪律 |
| **⑨ 单跳交换 owner = L1（core helper）+ fabric 装配** | ✅ **采纳** | 同 `MemMappedCore` helper 风格；fabric per-profile 装配；noc 只做多跳 |
| ⑩ 输入 FIFO `DEPTH=1` | ❌ | `full` 看寄存 count 不看同拍 pop ⇒ 稳态 ≤50% 吞吐（用户裁决 B 取 2） |
| ⑪ 首期支持 `W_total > 64` | ❌ | `serialize` 64 位截断 + VerilatorBackend 顶层 >64 口拒收 ⇒ 首期 `≤64`（用户裁决 C） |
| ⑫ mesh 只做一种形态（Component 或 helper） | ❌ | 用户裁决 D1：两种都提供（共用同一装配实现） |

---

## 4. 后果 / 代价

- **正面**: ① 多跳层有库级落点 + 单跳接口契约钉死；② 首期最小可行（XY + 单 VC + wormhole + RR）· 判据可机判（方向级 CDG / framing / `ΔC_o`）；
  ③ 两种形态（Component + helper）共用一份逻辑 · 扩展接缝显式；④ 单跳交换 owner 明确（L1/fabric）· 无重复实现。
- **负面**: ① **wormhole + 单 VC ⇒ head-of-line blocking**（一包锁输出口到 `last` · 同输出口其它输入等待 —— 固有代价）；
  ② XY 确定性路由不感知拥塞；③ 通用 router 的 `Route` 双模型（标量参考 + 硬件表达式）+ `Route::Ports` ⇒ 实现复杂度高于硬编码 mesh；
  ④ 首期 `W_total ≤ 64` ⇒ 不支持大 `fields` payload（已知限制）；⑤ 多 VC/自适应/优先级「预留不实现」⇒ 未来须新 ADR/change。
- **风险**: ① 架构债（预留变空钩子）⇒ 不造空模板参/空 Trait · 诚实接缝（D10）· toy 策略自证（V5）；② 死锁 ⇒ 方向级 CDG 可机判（V10）；
  ③ `dst` 越界静默丢弃 ⇒ 契约明写 + 判据；④ 端口表示 vs `DEG` 可变 ⇒ `Route::Ports`（策略自带具名结构体）；
  ⑤ `Route` 双模型漂移 ⇒ 穷举等价 AC（D3 · V7）；⑥ fabric / 单跳交换未建 ⇒ 门控 + D8 owner + 夹具（V14）。
- **回滚路径**: 本 ADR **零物理改动**；`include/noc/**` 若已建 ⇒ 删该目录；撤回对 ADR-101 的 dated 修订（恢复原文）；fabric / legacy 零变化。

---

## 5. Verification（本 ADR 的前瞻判据 · 由实施 change 的 AC 引用并细化 · AC 编号映射立项后回填）

- [x] **V1 目录 / 命名 / 文档 / 公共面**：`include/noc/**` + `include/noc.h`（聚合入口）+ `include/noc/AGENTS.md` 存在；ns `ch::noc`；不带 `ch-` 前缀；
      公开 API 活账登记（`public-api-surface.md`「登记清单」+ 新增公开符号表）· 若 `noc.h` 库侧零消费者则登记 `example-only-headers.tsv` + `EXPECTED`；
      `verify_header_self_contained` / `verify_header_odr`（⚠️ 只覆盖 `ch.hpp` 闭包 ⇒ 另加**两独立 TU 同 include `noc.h` 链接成功**）/
      安装树（仅 `-I<prefix>/include/cpp-hdl`）仓外消费编译 + 发射；`CHANGELOG.md`；
      实施 change 核对 `verify_port_naming` / `verify_component_naming` / `verify_hierarchical_port_naming` 词表。
      ⇒ 2026-12-28：安装树仓外消费的长期载体 = `tests/fixtures/noc_consumer/noc_consumer_tu.cpp` +
      `scripts/verify_downstream_consumer.sh` R8（仅单一 `-I` + 链接 + 运行 ⇒ `RESULT: PASS`；`--self-test` M3b 投毒删安装树 `noc.h` ⇒ R8 必红）。
- [x] **V2 依赖边界（正反 + `.d` 闭包）**：`include/noc/**` **与 `include/noc.h`** 直接 include 与 `.d` 闭包 MUST NOT 含 `interconnect/proto/**` · `interconnect/fabric/**` ·
      `interconnect/core/**` · `canonical/{mem_mapped,stream_link}.h` · `bundle/axi*` · `cpu/**` · `ch-cpu/**` · `ch-cache/**` · `ch-dev/**` ·
      `ch-stream/**` · `axi4/**`；**反向**：既有库 MUST NOT include `noc/**`；护栏 + `--self-test`，登记 `ci.yml` / `guard-reachability.md` / 根 `AGENTS.md §护栏索引`。
- [x] **V3 协议中立（两条）**：① 头文件 / 依赖白名单扫描（**不**复用含全三族豁免词与 `L1_FORBIDDEN` 的 L1 扫描逻辑）；② **行为不透明性**：
      全部 16 个 `opcode` × 非零 `fields`/`extra` 哨兵 · 多拍 + 反压下逐拍逐位与源 beat 一致；变异（让 `opcode`/`fields` 某 bit 参与选路或改值 ⇒ 判红）。
- [x] **V4 不重复单跳交换（可机判）**：公开 `Component` 白名单（首期 `NocRouter` · `NocMesh2D`）· 禁公开静态 `dst→端口` M×S 交换 `Component`；
      反向判据证明 `NocRouter` 多跳路由在位；`--self-test` 投毒新增一个公开单跳交换类必红。
- [x] **V5 通用 router 可插拔（含自证 + 变异）**：router 主体不硬编码 mesh 几何/坐标；**非对称 toy `Route`**（`DEG=3` · `kLocalPort=2` ·
      方向口索引置换 · `node_id ≠ 0` · 覆盖 `kDropPort`）可插拔且行为正确；变异：硬编码 `kLocalPort=0` / `E=1,W=2` 端口序 / mesh 坐标除法 ⇒ 判红。
- [x] **V6 单跳接口契约 + 产物端口表**：端口方向按 D2 表（`ch_in`/`ch_out`）· 平铺具名 · 无 `unnamed_*` · `payload` = 打包 `ch_uint<W_total>`；
      `static_assert(W_total <= 64)` 有负例 TU；`dst` 不改写；`opcode`/`fields`/`extra` 透传；
      **产物端口表断言**：对 `NocRouter`（≥2 种 `kDEG` 的 `Route` · 含 toy）与 `NocMesh2D`（≥1 个非平凡 `W×H`）·
      扁平 `--emit-rtl` 与层次化 `--emit-rtl --hierarchical` 的**顶层端口名字集 + 逐根位宽 == 手推期望集**（含 `rst_n` · 精确 `p{i}_...` / 本地口名 ·
      无 `unnamed_*`）+ Verilator `--lint-only`（`Route::Ports` 带 `::` 不匹配 `port_naming.py` 结构体正则 ⇒ 产物端口表是唯一可靠护栏）。
- [x] **V7 2D mesh XY + 边界 + `Route` 穷举等价**：`node_id(x,y)=y*W+x`；XY 维序；**边界不 wrap**（tie-off 全量表 · 真实位宽 ·
      `--emit-rtl --hierarchical` + Verilator `--lint-only`）；**越界只在非 2 幂节点数测**（如 `3×2`: `dst=W*H=6`、`2^DST_W-1=7`）；2 幂节点数测
      全编码合法且 `route_port` 不返回边界口；`dst==本节点` loopback；`W=1`/`H=1`/`1×1` 退化；**`dst` 越界 drain**（3×2 下 `dst=W*H`
      与 `2^DST_W-1`：队首逐 beat drain · 不向任何输出口发请求 · 不占仲裁/锁 · 不发错误应答 · 期间并发的合法包路由/锁行为不受扰动 ·
      变异：让越界 beat 参与仲裁 ⇒ 必红）；**穷举等价**：全部 `dst ∈ [0, 2^DST_W)` 硬件
      `select_port` 选择 == `route_port`（手算）；`static_assert` 负例 TU：`kDstWidth ≠ Payload DST_W` 1 个 TU · **自定义 `Route` 使
      `kNodeCount > 2^DST_W`** 1 个 TU（`Mesh2DXY` 数学上恒满足 ⇒ 不用它测负例）。
- [x] **V8 wormhole 锁 / 全驱动 / 复位（状态方程 + 判别变异）**：状态方程按 D4（`cur_owner`/`sel_owner`/`out_valid`/`last_fire`/`next_locked`/
      `next_owner`/`next_ptr`/`pop_en`）· `out_valid` 不组合依赖 `out_ready`；单拍包 / 背靠背包；全双工独立（上游阻塞不阻塞反方向）；
      无效拍 `out_valid=0` 且 `out_payload=0`；复位清空 + 中途复位丢包 + 复位期 `out_valid=0`/`in_ready=0`；mesh 建图期无组合环；
      **判别场景（缺一不可）**：① **无 stall 头拍直通后插入竞争者**（`ptr` 起点与当前胜者之间夹新竞争者口 · 头拍 `out_ready=1` 直接握手 ⇒ body 期间
      仍连续发完原包 · `ptr` 到 `last_fire` 才变；变异：仅 `present_na` 置锁 ⇒ 必红）② **包内空泡期竞争者持续请求**（已锁包中间 `fifo_valid=0` 若干拍
      ⇒ `locked` 保持 · `owner` 不变；变异：以 `out_valid==0` 清锁 ⇒ 必红）③ **败者不弹 FIFO**（≥2 输入同争一输出 · `out_ready` 恒 1 ·
      逐包逐拍比对输入接收集合 == 输出交付集合；变异：`pop_en` 去掉 `sel_owner==i` 门控 ⇒ 必红）；
      另配：released-too-early / re-arbitrate-mid-packet / last 后不释放 / 反转方向阻塞 / 无效 payload 非 0 各自转红。
- [x] **V9 hop-local 公平性**：`ptr` 在 `last_fire` 推进（用 `cur_owner`）· 无请求时组合扫描让位不写 `ptr`；`ΔC_o = C_o(t_fire) − C_o(t) ≤ kDEG`
      （端点按 D5 定义 · 含间歇第三者 + 在途锁包）；判别变异（不推进指针 ⇒ 饿死 · 指针每拍空转 ⇒ 各自判红）。
- [x] **V10 死锁自由（可机判）**：方向级 CDG（`LinkIn`/`LocalIn`/`Eject`/`Drop` · 含对端映射）无环；活性前提记录；`--self-test` 投毒（含环转向策略 ⇒ 判红）。
- [x] **V11 首期范围边界**：多 VC / 自适应 / credit / QoS / 无序 / CDC / 非 mesh 拓扑 / 多播 / 重传 / 多本地口 / `W_total>64` 不属首期
      （可机判：无对应设施/字段）· 扩展点不造空模板参数/空 Trait/未使用字段（ADR-093 D4）。
- [x] **V12 capability + 判据 + 锚点**：新 capability spec（名立项时定 · 建议 `noc-routing-layer`）覆盖 D2/D4–D7/D9；双后端 parity
      （`DUAL_BACKEND_TEST_PAIR` · 带 `verilator_e2e` 标签）+ 手推期望（禁抄仿真输出）+ 判别变异；每个负例独立 CTest（1 SRC + 1 TOKEN）+ 正例对照 1；
      VerilatorBackend 用例顶层口宽 ≤ 64；同步根 `AGENTS.md §NOTES` 的 CI 锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*`）
      + 非锚点快照；多 mesh 几何集中少量测试二进制并设 TIMEOUT / runtime-budget 登记。
- [x] **V13 既有面零影响（白名单）**：**允许**新增 `include/noc/**` · `include/noc.h` · `tests/**`（含 `tests/CMakeLists.txt` · compile_fail）·
      指定护栏脚本 · 登记表 / `ci.yml` / 根与 `include/AGENTS.md` / `CHANGELOG.md`；**显式零 diff**：`include/core/**` ·
      `include/chlib/**` · `include/bundle/**` · `include/utils/**` · `include/interconnect/**` · `include/ch-stream/**` · `include/{axi4,cpu,ch-cpu,ch-cache,ch-dev}/**` · `src/**`
      （D8 的 M×S helper 属 fabric 批次，不在本 change）；依赖栈无环（ADR-101 V5 复判）。
- [x] **V14 门控与夹具**：`noc/` 开工前置 = ADR-102 签批（ADR-101 V9 dated 修订：router 单元实现不需 `fabric V6 绿`）；`fabric` 未建时夹具 =
      TB 直驱 `p0_in` / 观测 `p0_out`（其余口全量 tie-off：非被测 `p{i}_in_valid=0` · payload 0 · `out_ready` 显式值）；
      本地口 ⇄ fabric 单跳交换的端到端判据 = **集成验收**门（fabric PacketChannel 批次回填）。

---

## 6. 用户裁决

### 2026-12-26（起草前提）

1. ✅ **拓扑 / 路由** = 通用 router（`Route` 策略）+ pilot 2D mesh 维序（XY 确定性）。
2. ✅ **流控 / 缓冲 / 死锁** = wormhole + 单 VC + round-robin。
3. ✅ **PacketChannel M×S 单跳交换 owner** = fabric / L1（`interconnect/core` helper）；**noc 只做多跳**。
4. ✅ **首期范围** = 单 VC + 确定性路由 + round-robin 公平；**明确不做**：多 VC · 自适应 · credit · QoS/优先级 · 无序交付 · CDC。
   **+ 架构须有灵活扩展机制，为后续多 VC / 自适应 / 优先级 预留，避免架构债**（D10）。

### 2026-12-26（oracle 第 1 轮后）

- ✅ **裁决 A** = 方案 I：物理去耦（`noc` 只依赖 canonical 类型 · 删 `noc → ch-stream` 边）+ ADR-101 dated 修订（V9 降为集成验收门）。
- ✅ **裁决 B** = 输入 FIFO **`DEPTH=2`**（满吞吐 1 beat/拍）。
- ✅ **裁决 C** = 首期 **`W_total ≤ 64`**（`static_assert` 拒收 >64）。
- ✅ **裁决 D1** = **两种形态都提供**（`NocRouterCore` helper + `NocRouter` Component · `NocMesh2DBuilder` + `NocMesh2D`）。
- ✅ **裁决 D2** = 端口面由拓扑策略提供具名结构体（`Route::Ports`）。
