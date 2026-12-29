## MODIFIED Requirements

### Requirement: 三族规范 profile 与多拍 framing 不变量 MUST 被定义并保持

规范模型 MUST 为三类 profile 家族：MemMapped（`rd_req`/`rd_beat`/`wr_addr`/`wr_beat`/`wr_resp` 五条独立流，字段含 `addr`/`opcode`/`size`/`len`/`burst`/`id`/`data`/`resp`/`corrupt`/`last`/`wstrb`）、StreamLink（`ch_stream<LinkBeat>` + 可选 sideband；多拍/分帧 MUST 带 `TLAST`，无 `TLAST` 连续流为显式排除项）、PacketChannel（每通道独立 `payload` + 强制 `dst`/`opcode`/`last` + 可选 `ExtraHeader` 透传）。L1 MUST 保持 ADR-092 D3 的 framing 锁不变量 ①–⑨：命令面 live-until-locked · per-slave 串行门控（MUST NOT 用全局 `any_act`）· 写完成 = `wr_resp` 握手 / 读完成 = `rd_beat.last` 握手 · W 平面锁至 `wr_beat.last` · 错误应答保持型（写）/ 读 `len+1` 拍末拍 `last` · 无在途响应载荷清 0 · 同窗口复位 · 几何 `WindowDesc{base,size}` 保留为纯几何窗口；路由窗口表使用 `RoutedWindowDesc{base,size,target}` + `kErr`（`0xFFFF'FFFFu`），`WindowTable<Map,S,ADDR_W>` 允许窗口数 `N` ≠ 从口数 `S`，每窗 `target < S` 或 `target == kErr`，保留全表两两不重叠（跨 target 也判）；`decode` 将 `kErr` 与未命中地址统一映射到既有错误档 `S`（`MemMappedCore` 不变） · 仲裁指针让位防饿死。窗口描述符 MUST 落中立 `include/interconnect/window_desc.h` 且与 `include/axi4` 侧以共享一致性测试向量夹具双跑。

#### Scenario: 写事务保持至写响应握手
- **WHEN** 多拍写已完成 `wr_beat.last` 握手但 `wr_resp` 尚未握手
- **THEN** 写事务 active / 路由 / per-slave 仲裁指针 MUST 保持不释放
- **AND** stall 期 payload 与 select MUST 保持不变、多拍 MUST NOT 交织

#### Scenario: 未映射地址或运行期未支持 opcode 走显式 DECERR

- **WHEN** 使用非默认窗口映射实例发起未映射读或写，或线上收到运行期不支持的 opcode
- **THEN** 读 MUST 回 `len+1` 拍逐拍 `DecErr` 且末拍 `last`、ID 回显；写 MUST 收完末拍后置保持型 `wr_resp` `DecErr` 至握手

#### Scenario: 窗口守卫共享夹具双跑且单侧变异必红
- **WHEN** 同一组窗口向量夹具（合法 / 重叠 / 单窗非法 / 边界）双跑中立 helper 与 `include/axi4` 侧 helper
- **THEN** 两侧判定 MUST 一致；任一实现语义变异（如 `>=` 改 `>`）MUST 使共享夹具转红

### Requirement: 规范字段编码、适配器契约与能力不足 MUST 编译期 fail-closed

所有规范 bundle MUST 满足 ADR-091 D3.1（`bundle_base` + `CH_BUNDLE_FIELDS_T`，固定宽度叶子为 `ch_bool`/`ch_uint<N>`/嵌套 Bundle）。`opcode`/`resp`/`burst` MUST 以 `ch_uint<N>` 承载且编码/保留位 登记 `.rddf/checks/interconnect-canonical-fields.md`。适配器契约 MUST 为 `XxxPorts` + `XxxAdapter`（仅存在实际模板消费者时才定义 `ProtocolTraits`，MUST NOT 预造空 Trait / 空模板参数）；`XxxPorts` MUST 位于宿主 `__io` 且递归叶子全为 `ch_in`/`ch_out`，`rst_n` MUST 留在 wrapper 根级。能力不匹配 MUST 编译期拒收（`static_assert`/concepts），MUST NOT 静默降级或 tie。缺失字段/转接/生成/拒收/扩展头 处置 MUST 逐项登记 `.rddf/checks/interconnect-adapter-field-contracts.md`，每条 tie 绑定捕获测试名 且错 tie 变异 MUST 转红（禁止抽样）。隐式跨族连接 MUST 编译期拒绝。`ExtraHeader` MUST 固定宽度且 含反压/多拍条件下跨 Core 逐位不变。未实施协议 MUST NOT 创建占位适配器文件。 运行期错误拦截 MUST 由 L2 适配器承担（ADR-094 §6.4）：非法 burst / 窄传（`size != log2(DW/8)`，适用保留 `size` 端口的真实协议 L2）/ 单拍协议 slave 侧 `len != 0` / TL 非法参数 MUST 显式应答（`SlaveErr` 或 TL 线 `d_denied`）且 MUST NOT 发出总线事务；读回 `len+1` 拍且末拍 `last`、写收完 W 末拍后 保持型响应、ID 一律回显；写拒收 MUST 排空至 `wlast`。含状态 L2（W skid / FSM / 响应保持）MUST 以实参接收 `rst_n` 并同步 flush 清空（`WSkid` 签名必填、无默认值）。TL/CHI 的 `opcode` 命名空间 MUST 逐项显式映射且 表外 opcode 闭集拒收（禁止别名到已定义码）；PacketChannel（TL-C/CHI）不合成协议级错误包。

#### Scenario: 能力不足的配置编译失败

- **WHEN** 编译单拍协议请求 burst、WRAP、多 outstanding、无 TLAST 多拍、窗口重叠、非法路由窗口 target、超宽 `ExtraHeader` 或隐式跨族连接的负例 TU
- **THEN** 编译 MUST 失败且诊断含固定 `static_assert` 子串；对应正例 TU MUST 编译通过

#### Scenario: 缺失字段 tie 可追溯且变异必红
- **WHEN** 适配器缺少协议中不存在的固定字段（如 `id` / `wstrb` / `corrupt`）
- **THEN** 该 tie MUST 在字段契约表逐项登记并绑定捕获测试名
- **AND** 故意改错 tie 的变异 MUST 使对应捕获测试转红

#### Scenario: ExtraHeader 哨兵逐位透传
- **WHEN** 自定义协议 pilot 以 `ExtraHeader` 哨兵载荷经 Core 传输并注入反压与多拍
- **THEN** 哨兵字段 MUST 逐位保持不变且 Core 源码 MUST NOT 引用扩展字段名

#### Scenario: 运行期非法请求显式应答且不发总线事务
- **WHEN** 真实协议 L2 收到运行期非法请求（非法 burst / 窄传 / 单拍 `len != 0` / TL 非法参数）
- **THEN** L2 MUST 显式应答（`SlaveErr` 或 TL 线 `d_denied`），读 `len+1` 拍末拍 `last`、写收完 W 末拍后保持型，
  ID 回显，且 MUST NOT 向下游发出总线事务
- **AND** 写拒收 MUST 排空至 `wlast`（不遗留未消费 beat）；复位时含状态 L2 MUST 同步清空（去 flush 变异必红）

