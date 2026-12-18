# Design — generic-interconnect-architecture-2026-12

决策权威 = `docs/adr/ADR-092-generic-interconnect-layering-and-canonical-model.md` +
`docs/adr/ADR-093-protocol-adapter-contract-and-capability-matrix.md`（均 Accepted · 2026-12-17）
与主题文档 `docs/architecture/generic-interconnect-architecture.md`。本文件只记录实现落点、
手推模型、变异自证与验证链，不重新裁定 ADR 已定事项。

## 1. 落点总览（P0a–P0e）

| 子批 | 文件 | 说明 |
|---|---|---|
| P0a | `include/interconnect.h` | 公共聚合头：包含 `window_desc.h`、`canonical/**`、`core/**` 与已交付 pilot 适配器头 |
| P0a | `include/interconnect/window_desc.h` | 中立窗口描述符 + 不重叠 / `N==S` 静态守卫（与 `include/axi4` 侧共享向量夹具双跑） |
| P0a | `include/interconnect/canonical/fields.h` | 规范字段与 `resp`/`burst`/`opcode` 编码常量（`ch_uint<N>` 承载；不建 `enum class` 字段） |
| P0a | `.rddf/checks/interconnect-canonical-fields.md` | 规范字段 / 枚举编码 / 保留位 / 必填性登记表 |
| P0a | `.rddf/checks/interconnect-adapter-field-contracts.md` | 逐协议逐字段处置（转接/tie/生成/拒收/扩展头）+ 捕获测试名 |
| P0b | `include/interconnect/canonical/mem_mapped.h` | MemMapped 五条规范流 bundle（`rd_req`/`rd_beat`/`wr_addr`/`wr_beat`/`wr_resp`） |
| P0b | `include/interconnect/core/mem_mapped_core.h` | L1 协议无关 MemMapped Core：静态译码 + per-slave 串行 + framing 锁 + 仲裁 + 错误应答 |
| P0b | `include/interconnect/proto/pilot_mem/*.h` | 合成 MemMapped 协议 pilot（**非 AXI4**）：`pilot_mem` Ports/Adapter（含 W 先于 AW skid 缓冲） |
| P0b | `tests/test_interconnect_mem_mapped.cpp` | `pilot_mem` 行为判据（A2a / A1 mock / A3 部分） |
| P0c | `include/interconnect/canonical/stream_link.h` | StreamLink 规范 beat（`payload` + 可选 sideband） |
| P0c | `include/interconnect/proto/axi4_stream/*.h` | 真实 AXI4-Stream 适配器（`TLAST` 强制、可选 `keep/strb/user` 缺省） |
| P0c | `tests/test_interconnect_stream_link.cpp` | StreamLink pilot 判据（A2b） |
| P0d | `include/interconnect/canonical/packet_channel.h` | PacketChannel 每通道 payload + 强制 `dst`/`opcode`/`last` + `ExtraHeader` |
| P0d | `include/interconnect/core/packet_channel_core.h` | L1 协议无关 PacketChannel Core（按通道独立仲裁/缓冲，Core 只透传扩展头） |
| P0d | `include/interconnect/proto/pilot_noc/*.h` | 自定义 NoC 协议 pilot `pilot_noc`（≥2 通道 + 反向通道 + `ExtraHeader`） |
| P0d | `tests/test_interconnect_packet_channel.cpp` | PacketChannel / 自定义 NoC pilot 判据（A2c） |
| P0e | `tests/test_interconnect_dual.cpp` | 三族 pilot 双后端 parity（`DUAL_BACKEND_TEST_PAIR`） |
| P0e | `tests/compile_fail/interconnect_*.cpp` | 编译期拒收负例 TU（A3）+ 正例对照 |
| P0e | `tests/interconnect_window_vectors.h` | 窗口共享一致性向量夹具（双侧双跑） |
| P0e | `scripts/verify_interconnect_protocol_isolation.sh` + `scripts/lib/interconnect_protocol_isolation.py` | A1 协议无关性扫描（剥注释/字符串 + 精确词边界 + `--self-test`） |
| P0e | `scripts/verify_interconnect_field_contracts.sh` + `scripts/lib/interconnect_field_contracts.py` | A6 两张登记表 schema / 交叉引用 / 捕获测试名校验 |
| P0e | `scripts/verify_interconnect_window_guard.sh` | 共享窗口向量双跑 + 单侧语义变异自检（与 G5 口径对齐） |
| P0e | `scripts/lib/stream_ready_ownership.py` / `scripts/verify_axi_window_overlap_guard.sh` | 扫描面扩展 + 非空断言 + 投毒自证（见 §5） |
| P0e | `.rddf/checks/public-api-surface.md`、`tests/CMakeLists.txt`、`.github/workflows/ci.yml`、`.rddf/checks/guard-reachability.md`、根 `AGENTS.md`、`include/AGENTS.md`、`include/interconnect/AGENTS.md`、`docs/CHANGELOG.md`、主题文档、ADR-092/093 关联 change/AC 映射 | 登记 / 锚点 / 文档同步（见 §6） |

## 2. 规范 profile

### 2.1 字段与宽度（P0 参数化实例）

规范 bundle 均为 `bundle_base` + `CH_BUNDLE_FIELDS_T`（ADR-091 D3.1），叶子为 `ch_bool` /
`ch_uint<N>` / 嵌套 Bundle，固定宽度。`opcode` / `resp` / `burst` 一律 `ch_uint<N>`；不使用
`enum class` 作 Bundle 叶子。编解码常量（`ch_uint` 字面量）定义于 `canonical/fields.h`，登记于
`.rddf/checks/interconnect-canonical-fields.md`：

- `opcode` 宽度 **4**（`Get=0`、`PutFull=1`、`PutPartial=2`、`Hint=3`、`Arithmetic=4`、`Logical=5`；
  `6..15` 保留）；
- `resp` 宽度 **3**（`Okay=0`、`ExOkay=1`、`SlaveErr=2`、`DecErr=3`、`Retry=4`、`Denied=5`；
  `6..7` 保留）；
- `burst` 宽度 **2**（`INCR=0`、`FIXED=1`；`WRAP=2` 编译期拒收；`3` 保留）；
- `corrupt` 为独立 1 位。

MemMapped 五个 bundle（`AW` 地址位宽、`DW` 数据位宽、`IDW` ID 位宽、`SW` 字节道位宽默认 `DW/8`）：
`rd_req{addr, opcode, size, len, burst, id}`、`rd_beat{data, resp, corrupt, id, last}`、
`wr_addr{addr, opcode, size, len, burst, id}`、`wr_beat{data, wstrb, last}`、
`wr_resp{resp, corrupt, id}`。`size` 为 log2(每拍字节数)（3 位 `ch_uint<3>`），`len` 为 beat 数减一
（`ch_uint<8>`，上限策略固定 256 拍）。

StreamLink：`LinkBeat<DW, Sideband>` = `payload`（`ch_uint<DW>`）+ 模板可选 sideband
（`last/keep/strb/user`，默认全 false ⇒ 只有 `payload`）；多拍/分帧必须实例化 `TLAST`，否则在
`StaticLinkTraits` 处编译期拒收（`static_assert` 固定 token）。无 `TLAST` 的连续流列入排除项。

PacketChannel：`PacketPayload<FieldsBundle, ExtraHeader, DW>` 强制规范字段 `dst`（`ch_uint<DSTW>`）、
`opcode`（`ch_uint<4>`）、`last`（`ch_bool`）+ 每通道真实字段 + 可选 `ExtraHeader`（固定宽度 Bundle）。
每通道独立 `ch_stream<Payload_c>`；`ExtraHeader` 经 Core 逐位透传。

### 2.2 L1 协议无关 Core（MemMapped）

`MemMappedCore<M, S, AW, IDW, DW, SW, Map>` 为类模板 helper（非 `Component`，ADR-087 D5 先例），
提供 `build(m, s, map, rst_n)`，`m`/`s` 为规范 bundle 端口结构体的指针数组（`__io` 成员，端口结构体
递归叶子全 `ch_in/ch_out`，`rst_n` 留在 wrapper 根级）。端口面：

- master 侧：5 条规范流（`rd_req`/`rd_beat` 反向；`wr_addr`/`wr_beat` 正向；`wr_resp` 反向）；
- slave 侧：5 条规范流（方向对称）。

Core 行为（对应 ADR-092 D3 ①–⑨）：

1. **静态译码**：`Map::decode(addr)` 给出 slave idx 或 `S`（未映射）；ALU 无路由算法（仅比较地址
   窗口范围）。
2. **命令面 live-until-locked**：对每个 slave 的 `wr_addr`/`rd_req` 命令输出，空闲拍用当拍 live
   grant；一旦命令 `valid` 被呈现而未握手（`valid & !ready`），锁存选中 master 与命令载荷直到握手；
   无组合环。
3. **per-slave 串行门控 + 独立读写**：每 slave 维护 `wr_act`/`wr_route` 与 `rd_act`/`rd_route`；
   读写各自独立仲裁与在途（同一 slave 可同时一读一写），不共用全局锁。
4. **仲裁**：每条 slave 每方向一个 round-robin 指针（二进制 idx），仅在对应事务完成时推进；
   请求 master 全部无请求时应让位（指针不阻塞其它请求者）；每拍至多一个 master 获授权；
   有限拍内（≤ M 个授权轮次）每请求者至少获授权 1 次。
5. **W 平面路由锁**：`wr_beat` 按 `wr_route` 反查；锁保持至 `wr_beat.last` 握手（之后写事务仍保持
   直至 `wr_resp` 握手）。
6. **读完成**：`rd_beat.last` 握手后才释放 `rd_act`/`rd_route`；写完成 = `wr_resp` 握手后才释放
   `wr_act`/`wr_route` 并推进对应 slave 写指针。
7. **错误应答**：未映射地址或运行期不支持的 `opcode`（不在 `Core` 编译期配置的受支持集合内）走
   显式 DECERR：读回 `len+1` 拍 `resp=DecErr`、末拍 `last=1`、`id` 回显（不震颤 slave）；
   写收完 `wr_beat.last` 后置保持型 `wr_resp` `DecErr`（`id` 回显）至握手。错误事务不占
   `act/route/ptr`。
8. **空闲响应载荷清 0**：无在途响应时 `rd_beat`/`wr_resp` 对应方向输出载荷为 0（含 `data`/`resp`/
   `corrupt`/`id`/`last`），避免跨 master 串线。
9. **同窗口复位**：`rst_n` 低有效；复位清 `act/route/ptr/锁存/错误状态`；skid 缓冲同窗复位；
   复位后不产生旧事务的幻影响应。
10. **窗口守卫**：`Map` 经 `window_desc.h` 的 `WindowTable` 静态校验：窗口不重叠、`N==S`
    （`static_assert` 固定 token），`N!=S` / 重叠编译拒收。

### 2.3 L2 pilot 适配器

- **`pilot_mem`（合成 MemMapped 协议，非 AXI4）**：`PilotMemPorts`（宿主 `__io`）+ `PilotMemAdapter`
  + `PilotMemTraits`（仅当模板消费者需要时）。端口模拟 AXI 式通道：`aw`/`w`/`b`/`ar`/`r`
  （字段与规范流不同名，证明映射由 L2 完成）。**W 先于 AW skid 缓冲**：默认深度 1、可配
  （模板参数 `W_SKID_DEPTH>=1`，上限策略登记字段契约表）；W 先到 ⇒ 入缓冲；缓冲满 ⇒ 拉低输入
  `wready`；缓冲拍仅在 `wr_addr` 被 L1 接受后按序释放；深度/满时反压拍/释放拍点手推成表落
  `.rddf/reviews/generic-interconnect-architecture-2026-12-verify.md`（实现/仿真前提交，禁抄仿真）。
- **`axi4_stream`（真实 AXI4-Stream）**：`Axi4StreamPorts`（`tdata`/`tvalid`/`tready`/`tlast` + 可选
  `tkeep`/`tstrb`/`tuser`）+ `Axi4StreamAdapter`：无 TLAST 多拍在配置层编译期拒收；可选 sideband
  缺省 tie；映射到 StreamLink 规范 beat。
- **`pilot_noc`（自定义 NoC 协议）**：`PilotNocPorts` + `PilotNocAdapter`（`ExtraHeader` = 8 位哨兵
  Bundle）；频道 = `fwd`（请求/数据）与 `rev`（反向响应），`fwd` 两条独立通道（ch0/ch1）+ `rev` 一条
  最少字段通道；各通道独立 `ch_stream<Payload_c>`，反向通道在正向阻塞时独立推进。Core 只解释
  `dst`/`opcode`/`last` 并逐位透传 `ExtraHeader`。

## 3. 关键手推模型

- **W-before-AW**（默认 `W_SKID_DEPTH=1`）：缓冲空时 `wready=1`；第 1 拍 W 写入缓冲但
  `wr_addr` 未到 ⇒ 缓冲满 ⇒ 后续 `wready=0`；`wr_addr` 被 L1 接受（命令握手）后，L1 当拍/下一拍
  按序取走缓冲 W；释放拍点与反压拍写入 `.rddf/reviews/...-verify.md` 表，并配「去掉缓冲 / 深度改为
  2 / 延迟释放 1 拍」等变异验证表项可被仿真区分。
- **公平仲裁**：round-robin 指针仅在完成/授权推进；对「指针指向无请求 master」的情形按「下一有效
  请求者」跳过（让位）；手推上界：`M` 个持续请求者中任一在至多 `M` 次授权内获授权（同拍仅一个
  授予）。
- **DECERR**：未映射（用非默认窗口映射实例化，例如表内只映射 slave 0 的 `0x1000..0x1FFF`，访问
  `0x2000` 未映射）与运行期不支持 opcode（`opcode=6` 保留值）两种触发；读 `len+1` 拍、末拍
  `last=1`、`id` 回显；写保持型 `wr_resp`（直到 `ready=1`）。
- **复位**：在途事务（读已发 `rd_req`、写已发 `wr_addr`/`wr_beat` 或等 `wr_resp`）中途 `rst_n=0`
  后清 all，重新开始新事务不产生旧响应。

## 4. 护栏与登记表

两张登记表（`.rddf/checks/`，均带 `evidence:` front-matter）：

- `interconnect-canonical-fields.md`：schema `profile | stream | field | width | 是否必填 | 编码/保留位 | 说明`；
- `interconnect-adapter-field-contracts.md`：schema `适配器/组件 | 协议 | 端口字段 | 方向 | 处置 |
  值 | 原因 | 错处置后果 | 捕获测试名 | 失效条件`；每条 tie 绑定捕获测试名；错 tie 变异必红（禁止抽样）。

护栏最小集合（均 `100755` + `--self-test`，`ci.yml` 与 `guard-reachability.md` 双向登记）：

1. `verify_interconnect_protocol_isolation.sh`（+ `lib/interconnect_protocol_isolation.py`）：扫描
   `include/interconnect/core/**` + `canonical/**`；复用 `strip_comments_and_strings` + 精确词边界；
   黑名单 = 字段契约表协议专属字段名 − 规范字段名 + 显式清单（`lib` 内可审阅数据）；L2 `proto/**`
   豁免；`--self-test`：注入协议 token 必红、注入规范字段名/注释必绿；
2. `verify_interconnect_field_contracts.sh`（+ `lib/interconnect_field_contracts.py`）：两表 schema、
   交叉引用、捕获测试名文件/用例存在、`verify_ledger_evidence` 兼容 `evidence:`；
3. `verify_interconnect_window_guard.sh`：共享窗口向量夹具（`tests/interconnect_window_vectors.h`）
   双跑中立 helper 与 `include/axi4` 侧 helper（通过既有 G5 发现根），一致 + 单侧语义变异必红；
4. `scripts/lib/stream_ready_ownership.py` 扫描面扩至 `include/interconnect/**` + 新增发现规则
   （按 `ch_stream` 形参的适配器/Core 函数发现，不仅 `stream_*` 前缀）+ 非空计数 > 0 断言 + 新目录
   投毒自证；
5. 既有 `verify_axi_window_overlap_guard.sh` 的 G5 发现根按 ADR-092 D3 扩至 `include/interconnect/**`
   （与 `verify_interconnect_window_guard.sh` 共享夹具/消费表，或收敛为等价入口）。

**不修改** `.rddf/checks/chlib-naming-honesty-registry.md`（ADR-092 D3 2026-12-17 dated 澄清）。

## 5. 编译期拒收与负例 TU（A3）

`tests/compile_fail/` 具名负例（每例固定 `static_assert` token + 正例对照 TU）：
单拍协议请求 burst、编译期禁用 opcode、WRAP、多 outstanding、隐式跨族连接、窗口重叠、`N!=S`、
无 TLAST 多拍（按协议归属）、超宽 `ExtraHeader`、`XxxPorts` 脱离宿主 `__io` / `rst_n` 放进
`XxxPorts`。Compile-fail harness 复用 `tests/chlib/compile_fail/expect_compile_failure.cmake` 方式
注册进 `tests/CMakeLists.txt`（`LABELS "base"`）。

## 6. 宽 payload、构建与锚点

- 内部 payload <64 / =64 / >64；顶层 >64 位按 `stream_width_adapter` 仅用于**无内联头的纯数据 beat**
  （先 pack 会碎头/丢 framing）；顶层拆分/重组的双后端观测口拆法写入测试与 design 记录；产物面用例
  （`--emit-rtl` + Verilator lint）必须被 `ctest` 无条件执行（双后端）。
- `tests/CMakeLists.txt` 新增 ctest target（`LABELS "base"`，双后端测试用 `add_dual_backend_test`
  并继承 `verilator_e2e` / `RESOURCE_LOCK`，`TIMEOUT` 默认 180s，超时按预算登记
  `.rddf/checks/runtime-budget-registry.tsv`）。
- 锚点同步（before→after 在实现完成时复算并记录）：`CTEST_TOTAL`（lib 组）· `VERILATOR_E2E_TOTAL`
  （lib 组）· `DUAL_BACKEND_PARITY_TOTAL` / `_PAIRS`（lib 测试计入历史遗留 `riscv-mini` 分组）·
  root `AGENTS.md` 的 Test counts 快照与 non-perf 行；本 change 不新增 examples main()（该行不变）。
- 文档/登记：`.rddf/checks/public-api-surface.md` += `include/interconnect.h`；`include/AGENTS.md`
  新增 `interconnect/` 行 + `include/interconnect/AGENTS.md`；`docs/CHANGELOG.md`；主题文档矩阵状态
  回填（含「pilot（合成协议）」/「未实施」）；ADR-092/093 关联 change/AC 映射；roadmap feature
  fragment `feat-generic-interconnect` 已由 planner 登记；`docs/architecture/README.md` 已登记。

## 7. 边界与零债务

- 明确不做：路由算法/VC/credit/QoS/多跳 fabric；一致性协议引擎；CDC；修改既有 `stream-bus` /
  `include/chlib/**` / `include/axi4/**` / `include/core/**` / `include/bundle/**` / `src/**`；
  WRAP；AHB-Lite/Wishbone classic 突发重建；多 outstanding/乱序；跨族桥接实现；TL-XA；
  AXIS 无 TLAST 连续流；未实施协议占位文件 / 空 Trait / 空模板参数。
- 无占位 adapter 文件；未用字段由 profile 类型决定（不存在而非 tie）；允许 tie 只在字段契约表登记。
- 顶层端口平铺（ADR-042 D5）：`__io` 递归叶子仅 `ch_in/ch_out`；单时钟域（ADR-008 D2）。
- ADR-082 不适用裁定已在 ADR-092 D1 记录（本层协议无关、不改 AXI4 从口面）。
