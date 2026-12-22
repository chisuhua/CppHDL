---
scope: 通用互连层各协议适配器的逐字段处置（转接 / tie / 生成 / 拒收 / 扩展头）与捕获测试绑定
rule: capability `generic-interconnect-contract` 的适配器字段契约（ADR-093 D2）；不允许未登记字段默默接常量
evidence: probe:scripts/verify_interconnect_field_contracts.sh
---

# 通用互连适配器字段契约登记表

> schema：`适配器/组件 | 协议 | 端口字段 | 方向 | 处置 | 值 | 原因 | 错处置后果 | 捕获测试名 | 失效条件`
> 处置枚举：转接 / tie / 生成 / 拒收 / 扩展头 / 丢弃。
> 每条 tie MUST 绑定捕获测试名；改错 tie 的变异 MUST 使对应捕获测试转红（禁止抽样）。
> 本表按实施子批（P0b/P0c/P0d/P1）逐协议登记；未实施的协议不建占位行/占位适配器文件。

> **core 级 master 类别（ADR-096 D2）**：本表「协议」列写成 `core:<name>` ⇒ 该协议是 **core 级
> master 端口面**（如 `core:ch_cpu`）⇒ **不建** `include/interconnect/proto/<name>/` 目录
> （`verify_interconnect_protocol_isolation.sh` R3 显式类别 + 自检投毒）。

| 适配器/组件 | 协议 | 端口字段 | 方向 | 处置 | 值 | 原因 | 错处置后果 | 捕获测试名 | 失效条件 |
|---|---|---|---|---|---|---|---|---|---|
| PilotMemAdapter.master | pilot_mem | rd_req.burst（rd_cmd 无 burst 字段） | in | tie | 0（INCR） | 协议无 burst 概念；canonical 要求固定枚举 | 错 tie 为 WRAP/2 ⇒ slave rd_cmd_kind != 0 被观测 | pilot_mem - read path mapped | 协议新增 burst 字段时改转接 |
| PilotMemAdapter.master | pilot_mem | wr_addr.burst（wr_cmd 无 burst 字段） | in | tie | 0（INCR） | 协议无 burst 概念；canonical 要求固定枚举 | 错 tie 为 2 ⇒ slave wr_cmd_kind != 0 被观测 | pilot_mem - W-before-AW skid depth 1 table | 协议新增 burst 字段时改转接 |
| Axi4StreamAdapter.sink | axi4_stream | stream_link.keep（HAS_KEEP=false） | in | tie | all-ones（SW 位） | 可选 sideband 缺省 | 错 tie 0 ⇒ dbg_keep != 0xF | axi4_stream - pass-through handshake/backpressure/TLAST + sideband defaults | HAS_KEEP=true 时改转接 |
| Axi4StreamAdapter.sink | axi4_stream | stream_link.strb（HAS_STRB=false） | in | tie | all-ones（SW 位） | 可选 sideband 缺省 | 错 tie 0 ⇒ dbg_strb != 0xF | axi4_stream - pass-through handshake/backpressure/TLAST + sideband defaults | HAS_STRB=true 时改转接 |
| Axi4StreamAdapter.sink | axi4_stream | stream_link.user（HAS_USER=false） | in | tie | 0 | 可选 sideband 缺省 | 错 tie 1 ⇒ dbg_user != 0 | axi4_stream - pass-through handshake/backpressure/TLAST + sideband defaults | HAS_USER=true 时改转接 |
| PilotNocAdapter | pilot_noc | ch0_extra（ExtraHeader.sentinel） | in/out | 扩展头 | 8 位哨兵逐位透传 | 自定义协议扩展头（Core 零感知，仅 L2 映射） | 错接/翻转哨兵位 ⇒ slave ch0_extra 不匹配 | pilot_noc - ExtraHeader sentinel under backpressure/multibeat | 扩展头宽度/字段变更须同步字段契约表 |
| Axi4FullAdapter.master | axi4_full | rd_req.addr/len/size/burst/id（araddr/arlen/arsize/arburst/arid） | in | 转接 | - | AXI4 Full 标准 AMBA 字段直通 canonical | 错接 ⇒ 地址/拍数/ID 不匹配 | axi4_full - single beat read/write + id echo + tie opcode | 端口改名/宽度变更时同步 |
| Axi4FullAdapter.master | axi4_full | wr_addr.addr/len/size/burst/id（awaddr/awlen/awsize/awburst/awid） | in | 转接 | - | AXI4 Full 标准 AMBA 字段直通 canonical | 错接 ⇒ 写地址/拍数/ID 不匹配 | axi4_full - INCR/FIXED multibeat read/write + wstrb | 端口改名/宽度变更时同步 |
| Axi4FullAdapter.master | axi4_full | rd_req.opcode | in | 生成 | 0（Get） | AXI4 无 opcode 字段；读固定 canon Get | 错生成 PutFull ⇒ opcode 观测非 0 | axi4_full - single beat read/write + id echo + tie opcode | 协议新增读 opcode 时改转接 |
| Axi4FullAdapter.master | axi4_full | wr_addr.opcode | in | 生成 | 1（PutFull） | AXI4 无 opcode 字段；写固定 canon PutFull | 错生成 Get ⇒ 写 opcode 观测非 1 | axi4_full - single beat read/write + id echo + tie opcode | 协议新增写 opcode 时改转接 |
| Axi4FullAdapter.master | axi4_full | awprot/arprot | in | 丢弃 | - | canonical 无 prot 字段（ADR-094 D1） | 不得改语义（静默照抄到别处即违约） | axi4_full - single beat read/write + id echo + tie opcode | canonical 新增 prot 字段时改为转接 |
| Axi4FullAdapter.master | axi4_full | wdata/wstrb/wlast/wvalid | in | 转接 | - | W 通道经 WSkid 队列进 canonical wr_beat（W 可先于 AW） | 错接 ⇒ 写数据/wstrb/末拍错误 | axi4_full - W-before-AW skid + backpressure + reset flush | W 语义/深度变更时同步 |
| Axi4FullAdapter.master | axi4_full | rdata/rresp/rlast/rvalid/rid | out | 转接 | - | canonical rd_beat → AXI R；resp 2-bit 直通（4/5→SlaveErr） | 错接 ⇒ 读数据/响应/末拍/ID 错 | axi4_full - INCR/FIXED multibeat read/write + wstrb | 响应编码表变更时同步 |
| Axi4FullAdapter.master | axi4_full | bresp/bvalid/bid | out | 转接 | - | canonical wr_resp → AXI B；resp 2-bit 直通 | 错接 ⇒ 写响应/ID 错 | axi4_full - single beat read/write + id echo + tie opcode | 响应编码表变更时同步 |
| Axi4FullAdapter.master | axi4_full | awburst/arburst ∉ {INCR,FIXED} | in | 拒收 | 读 len+1 拍 SlaveErr / 写排空后保持型 wr_resp SlaveErr | ADR-094 §6.4 G4 运行期非法 burst（含 WRAP） | 错放行 ⇒ 总线事务被发出 / 无 SlaveErr | axi4_full - runtime WRAP/illegal burst SlaveErr read/write | 支持 WRAP 时改转接 |
| Axi4FullAdapter.master | axi4_full | awsize/arsize != 全宽（log2(DW/8)） | in | 拒收 | 同型 SlaveErr（ID 回显） | ADR-094 §6.3 G3 窄传首期显式不支持 | 错放行 ⇒ 窄传被当全宽错写 | axi4_full - narrow size SlaveErr read/write | 支持窄传时改转接 |
| Axi4FullAdapter.slave | axi4_full | awprot/arprot | out | tie | 0（3'b000） | canonical 无 prot ⇒ 输出 tie 0（字段契约表登记） | 错 tie 非 0 ⇒ arprot/awprot 观测非 0 | axi4_full - single beat read/write + id echo + tie opcode | canonical 新增 prot 字段时改转接 |
| Axi4FullAdapter.slave | axi4_full | rd_beat.corrupt/wr_resp.corrupt | in | tie | 0 | AXI4 无 corrupt 位 | 错 tie 1 ⇒ corrupt 观测为 1 | axi4_full - slave side narrow size SlaveErr + prot tie 0 | 协议新增 corrupt 位时改转接 |
| Axi4FullAdapter.slave | axi4_full | araddr/arlen/arsize/arburst/arid/awaddr/awlen/awsize/awburst/awid/wdata/wstrb/wlast/wvalid/rid/rdata/rresp/rlast/rvalid/bid/bresp/bvalid | in/out | 转接 | - | canonical slave 信号 ↔ AXI4 五通道 | 错接 ⇒ 从端读写错误 | axi4_full - slave side narrow size SlaveErr + prot tie 0 | 端口改名时同步 |
| Axi4FullAdapter.slave | axi4_full | awsize/arsize != 全宽（log2(DW/8)） | in | 拒收 | 同型 SlaveErr（ID 回显） | ADR-094 §6.3 G3 适用适配器 | 错放行 ⇒ 窄传被静默截断 | axi4_full - slave side narrow size SlaveErr + prot tie 0 | 支持窄传时改转接 |
| Axi4LiteAdapter.master | axi4_lite | rd_req.opcode / wr_addr.opcode | in | 生成 | 0（Get）/ 1（PutFull） | AXI4-Lite 无 opcode；读=Get 写=PutFull | 错生成 ⇒ 写被当读/读被当写 | axi4_lite - single beat read/write + tie len/burst/id/last | 协议新增 opcode 时改转接 |
| Axi4LiteAdapter.master | axi4_lite | rd_req.len / wr_addr.len | in | tie | 0 | AXI4-Lite 单拍无 len | 错 tie 非 0 ⇒ 被当多拍 | axi4_lite - single beat read/write + tie len/burst/id/last | 支持多拍时改转接 |
| Axi4LiteAdapter.master | axi4_lite | rd_req.burst / wr_addr.burst | in | tie | 0（INCR） | AXI4-Lite 无 burst | 错 tie WRAP/FIXED ⇒ burst 观测不符 | axi4_lite - single beat read/write + tie len/burst/id/last | 支持 burst 时改转接 |
| Axi4LiteAdapter.master | axi4_lite | rd_req.id / wr_addr.id | in | tie | 0 | AXI4-Lite 无 id | 错 tie 非 0 ⇒ id 观测非 0 | axi4_lite - single beat read/write + tie len/burst/id/last | 协议新增 id 时改转接 |
| Axi4LiteAdapter.master | axi4_lite | rd_req.size / wr_addr.size | in | 转接 | - | awsize/arsize 转接（不硬编码 size=3） | 硬编码 size=3 ⇒ arsize 观测不符 | axi4_lite - size transfer + narrow SlaveErr read/write | 端口改名时同步 |
| Axi4LiteAdapter.master | axi4_lite | awprot/arprot | in | 丢弃 | - | canonical 无 prot 字段 | 不得改语义 | axi4_lite - prot drop (master) + tie 0 (slave) + W-before-AW | canonical 新增 prot 时改转接 |
| Axi4LiteAdapter.master | axi4_lite | awsize/arsize != 全宽（log2(DW/8)） | in | 拒收 | 同型 SlaveErr（ID=0 回显） | ADR-094 §6.3 G3 | 错放行 ⇒ 窄传被当全宽 | axi4_lite - size transfer + narrow SlaveErr read/write | 支持窄传时改转接 |
| Axi4LiteAdapter.slave | axi4_lite | rd_beat.id / wr_resp.id | in | tie | 0 | AXI4-Lite 无 id ⇒ 回显 0 | 错 tie 非 0 ⇒ id 观测非 0 | axi4_lite - single beat read/write + tie len/burst/id/last | 协议新增 id 时改转接 |
| Axi4LiteAdapter.slave | axi4_lite | rd_beat.last | in | tie | 1 | 单拍 ⇒ last 恒 1 | 错 tie 0 ⇒ 末拍标志错误 | axi4_lite - single beat read/write + tie len/burst/id/last | 支持多拍时改转接 |
| Axi4LiteAdapter.slave | axi4_lite | rd_beat.corrupt / wr_resp.corrupt | in | tie | 0 | AXI4-Lite 无 corrupt | 错 tie 1 ⇒ corrupt 观测为 1 | axi4_lite - prot drop (master) + tie 0 (slave) + W-before-AW | 协议新增 corrupt 时改转接 |
| Axi4LiteAdapter.slave | axi4_lite | awprot/arprot | out | tie | 0（3'b000） | canonical 无 prot ⇒ 输出 tie 0 | 错 tie 非 0 ⇒ prot 观测非 0 | axi4_lite - prot drop (master) + tie 0 (slave) + W-before-AW | canonical 新增 prot 时改转接 |
| Axi4LiteAdapter.slave | axi4_lite | rd_req.len / wr_addr.len != 0 | in | 拒收 | 同型 SlaveErr | 单拍协议 slave 侧显式报错（§6.4 G4） | 错放行 ⇒ 静默截断为单拍 | axi4_lite - slave side len!=0 SlaveErr + reset flush | 支持多拍时改转接 |
| Axi4LiteAdapter.slave | axi4_lite | rd_req.size / wr_addr.size != 全宽（log2(DW/8)） | in | 拒收 | 同型 SlaveErr | ADR-094 §6.3 G3 | 错放行 ⇒ 窄传被静默截断 | axi4_lite - slave side len!=0 SlaveErr + reset flush | 支持窄传时改转接 |
| ApbAdapter.master | apb | rd_req.opcode / wr_addr.opcode | in | 生成 | 0（Get）/ 1（PutFull） | APB 无 opcode；PWRITE 决定读/写 | 错生成 ⇒ 读写方向错 | apb - setup/access two-phase read/write + pstrb/wstrb | 协议新增 opcode 时改转接 |
| ApbAdapter.master | apb | rd_req.size / wr_addr.size | in | tie | log2(DW/8) | APB 无 size 端口 | 错 tie ⇒ 请求 size 观测不符 | apb - setup/access two-phase read/write + pstrb/wstrb | 协议新增 size 时改转接 |
| ApbAdapter.master | apb | rd_req.len / wr_addr.len | in | tie | 0 | APB 单拍 | 错 tie 非 0 ⇒ 被当多拍 | apb - setup/access two-phase read/write + pstrb/wstrb | 支持多拍时改转接 |
| ApbAdapter.master | apb | rd_req.burst / wr_addr.burst | in | tie | 0（INCR） | APB 无 burst | 错 tie ⇒ burst 观测不符 | apb - setup/access two-phase read/write + pstrb/wstrb | 支持 burst 时改转接 |
| ApbAdapter.master | apb | rd_req.id / wr_addr.id | in | tie | 0 | APB 无 ID | 错 tie 非 0 ⇒ id 观测非 0 | apb - setup/access two-phase read/write + pstrb/wstrb | 协议新增 id 时改转接 |
| ApbAdapter.master | apb | pslverr → resp | out | 转接 | PSLVERR=1 ⇒ SlaveErr，否则 Okay | APB 仅 1 位错误标志 | 漏转 ⇒ PSLVERR 被吞 | apb - shared bus serialization + response hold + PSLVERR->SlaveErr | 响应编码变更时同步 |
| ApbAdapter.slave | apb | wr_beat.wstrb ↔ pstrb | in | 转接 | - | 字节选通转接 | 错接 ⇒ 写字节使能错 | apb - setup/access two-phase read/write + pstrb/wstrb | 字段改名时同步 |
| ApbAdapter.slave | apb | rd_beat.corrupt / wr_resp.corrupt | in | tie | 0 | APB 无 corrupt 概念 | 错 tie 1 ⇒ corrupt 观测为 1 | apb - shared bus serialization + response hold + PSLVERR->SlaveErr | 协议新增 corrupt 时改转接 |
| ApbAdapter.slave | apb | rd_beat.last | in | tie | 1 | 单拍 ⇒ last 恒 1 | 错 tie 0 ⇒ 末拍标志错误 | apb - shared bus serialization + response hold + PSLVERR->SlaveErr | 支持多拍时改转接 |
| ApbAdapter.slave | apb | rd_beat.id / wr_resp.id | in | 转接 | 回显 canonical 请求 ID（L2 记录；APB 无 ID 线） | APB 协议无 ID；L2 记录 canonical 请求 ID 并在响应回显 | 错回显 ⇒ canonical 侧 ID 不匹配 | apb - shared bus serialization + response hold + PSLVERR->SlaveErr | 协议新增 ID 时改转接 |
| ApbAdapter.slave | apb | prdata/pslverr → rd_beat/wr_resp 保持 | out | 生成 | 寄存保持至 canonical 握手 | APB 响应无背压；L2 寄存保持至 canonical 握手 | 不保持 ⇒ canonical 握手前丢响应 | apb - shared bus serialization + response hold + PSLVERR->SlaveErr | 协议增加响应背压时改转接 |
| ApbAdapter.slave | apb | 读/写汇合串行化（共享总线） | in | 生成 | 读优先、逐事务串行 | APB 单总线；L1 读写独立输出 MUST 串行化 | 不串行 ⇒ 同拍冲突/总线错乱 | apb - shared bus serialization + response hold + PSLVERR->SlaveErr | 协议支持独立读写通道时改转接 |
| ApbAdapter.slave | apb | rd_req.len / wr_addr.len != 0 | in | 拒收 | 同型 SlaveErr | 单拍协议 slave 侧显式报错（§6.4 G4） | 错放行 ⇒ 静默截断 | apb - slave side len!=0 SlaveErr | 支持多拍时改转接 |
| WishboneClassicAdapter.master | wishbone_classic | adr/we/stb/cyc/wdata/sel | in | 转接 | - | WB classic 单拍请求字段直通 canonical（`sel↔wstrb`） | 错接 ⇒ 地址/方向/字节使能错 | wishbone_classic - read/write ack + sel/wstrb + size/id tie | 端口改名时同步 |
| WishboneClassicAdapter.master | wishbone_classic | rd_req.opcode / wr_addr.opcode | in | 生成 | Get(0) / PutFull(1) | WB 无 opcode；we 选读/写 | 错生成 ⇒ 读写方向错 | wishbone_classic - read/write ack + sel/wstrb + size/id tie | 协议新增 opcode 时改转接 |
| WishboneClassicAdapter.master | wishbone_classic | rd_req.size / wr_addr.size | in | tie | log2(DW/8) | WB 无 size 端口 | 错 tie ⇒ size 观测不符 | wishbone_classic - read/write ack + sel/wstrb + size/id tie | 协议新增 size 时改转接 |
| WishboneClassicAdapter.master | wishbone_classic | rd_req.len / wr_addr.len / burst / id | in | tie | 0 / INCR / 0 | 单拍无 burst/ID（cti/bte 排除） | 错 tie ⇒ len/burst/id 观测不符 | wishbone_classic - read/write ack + sel/wstrb + size/id tie | 支持突发/ID 时改转接 |
| WishboneClassicAdapter.master | wishbone_classic | ack/err/rty → resp | out | 转接 | ack=Okay / err=SlaveErr / rty=Retry | WB classic 三位响应到 canonical resp | 漏转 ⇒ err/rty 被吞 | wishbone_classic - err/rty response mapping | 响应编码变更时同步 |
| WishboneClassicAdapter.slave | wishbone_classic | rd_beat.corrupt / wr_resp.corrupt | in | tie | 0 | WB 无 corrupt 概念 | 错 tie 1 ⇒ corrupt 观测为 1 | wishbone_classic - read/write ack + sel/wstrb + size/id tie | 协议新增 corrupt 时改转接 |
| WishboneClassicAdapter.slave | wishbone_classic | rd_beat.last | in | tie | 1 | 单拍 ⇒ last 恒 1 | 错 tie 0 ⇒ 末拍标志错误 | wishbone_classic - read/write ack + sel/wstrb + size/id tie | 支持多拍时改转接 |
| WishboneClassicAdapter.slave | wishbone_classic | rd_beat.id / wr_resp.id | in | tie | 0 | WB 无 ID ⇒ 回显 0 | 错 tie 非 0 ⇒ id 观测非 0 | wishbone_classic - read/write ack + sel/wstrb + size/id tie | 协议新增 ID 时改转接 |
| WishboneClassicAdapter.slave | wishbone_classic | rd_req.len / wr_addr.len != 0 | in | 拒收 | 同型 SlaveErr | 单拍协议 slave 侧显式报错（§6.4 G4） | 错放行 ⇒ 静默截断 | wishbone_classic - slave side len!=0 SlaveErr | 支持多拍时改转接 |
| WishbonePipelinedAdapter.master | wishbone_pipelined | stall | out | 生成 | busy=(st!=IDLE) | 单 outstanding：忙时告知 master 暂停 | 错生成 ⇒ 多 outstanding 冲突 | wishbone_pipelined - read/write ack + stall backpressure | 支持流水深度时改转接 |
| WishbonePipelinedAdapter.master | wishbone_pipelined | ack/err → resp | out | 转接 | ack=Okay / err=SlaveErr | WB pipelined 无 rty | 漏转 ⇒ err 被吞 | wishbone_pipelined - err mapping + slave len!=0 SlaveErr | 响应编码变更时同步 |
| WishbonePipelinedAdapter.master | wishbone_pipelined | rd_req.len / wr_addr.len / burst / id | in | tie | 0 / INCR / 0 | 单拍按序；无 ID | 错 tie ⇒ len/burst/id 观测不符 | wishbone_pipelined - read/write ack + stall backpressure | 支持突发/ID 时改转接 |
| WishbonePipelinedAdapter.slave | wishbone_pipelined | rd_beat.corrupt / wr_resp.corrupt | in | tie | 0 | WB 无 corrupt 概念 | 错 tie 1 ⇒ corrupt 观测为 1 | wishbone_pipelined - read/write ack + stall backpressure | 协议新增 corrupt 时改转接 |
| WishbonePipelinedAdapter.slave | wishbone_pipelined | rd_beat.last | in | tie | 1 | 单拍 ⇒ last 恒 1 | 错 tie 0 ⇒ 末拍标志错误 | wishbone_pipelined - read/write ack + stall backpressure | 支持多拍时改转接 |
| WishbonePipelinedAdapter.slave | wishbone_pipelined | rd_req.len / wr_addr.len != 0 | in | 拒收 | 同型 SlaveErr | 单拍协议 slave 侧显式报错 | 错放行 ⇒ 静默截断 | wishbone_pipelined - err mapping + slave len!=0 SlaveErr | 支持多拍时改转接 |
| AhbLiteAdapter.master | ahb_lite | haddr/hwrite/hsize/hwdata | in | 转接 | - | AHB-Lite 地址相锁存 + 数据相采样；`hsize↔size` 转接 | 错接 ⇒ 地址/大小/写数据错 | ahb_lite - two-phase read/write + hready wait states + hsize transfer | 端口改名时同步 |
| AhbLiteAdapter.master | ahb_lite | hprot | in | 丢弃 | - | canonical 无 prot 字段 | 不得改语义 | ahb_lite - two-phase read/write + hready wait states + hsize transfer | canonical 新增 prot 时改转接 |
| AhbLiteAdapter.master | ahb_lite | htrans != NONSEQ / hburst != SINGLE / hsize != log2 | in | 拒收 | hresp=1（ERROR） | ADR-094 D2 首期仅单拍 NONSEQ/SINGLE | 错放行 ⇒ 非法传输被静默接受 | ahb_lite - illegal htrans/hburst/hsize error response | 支持突发时改转接 |
| AhbLiteAdapter.master | ahb_lite | rd_req.opcode / wr_addr.opcode / burst / id | in | tie | Get / PutFull / INCR / 0 | AHB 无 opcode/burst/ID | 错 tie ⇒ opcode/burst/id 观测不符 | ahb_lite - two-phase read/write + hready wait states + hsize transfer | 协议新增字段时改转接 |
| AhbLiteAdapter.master | ahb_lite | hrdata/hresp/hready | out | 生成 | hresp = (resp != Okay) | 读数据/响应/反压保持在数据相 | 错生成 ⇒ 主端采样错 | ahb_lite - two-phase read/write + hready wait states + hsize transfer | 响应编码变更时同步 |
| AhbLiteAdapter.slave | ahb_lite | rd_req.len / wr_addr.len != 0 或 size != log2 | in | 拒收 | 同型 SlaveErr | 单拍协议 + §6.3 窄传规则 | 错放行 ⇒ 静默截断 | ahb_lite - slave len!=0/narrow SlaveErr | 支持多拍/窄传时改转接 |
| AhbLiteAdapter.slave | ahb_lite | rd_beat.corrupt / wr_resp.corrupt | in | tie | 0 | AHB 无 corrupt 位（hresp 为单比特） | 错 tie 1 ⇒ corrupt 观测为 1 | ahb_lite - two-phase read/write + hready wait states + hsize transfer | 协议新增 corrupt 时改转接 |
| AhbLiteAdapter.slave | ahb_lite | rd_beat.id / wr_resp.id | in | tie | 0 | AHB 无 ID | 错 tie 非 0 ⇒ id 观测非 0 | ahb_lite - two-phase read/write + hready wait states + hsize transfer | 协议新增 ID 时改转接 |
| AhbLiteAdapter.slave | ahb_lite | htrans/hburst/hprot | out | tie | HTRANS=NONSEQ / HBURST=SINGLE / HPROT=0 | 单拍；prot 无 canonical 源 | 错 tie ⇒ 从端拒绝/走突发 | ahb_lite - two-phase read/write + hready wait states + hsize transfer | 支持突发时改转接 |
| AhbLiteAdapter.slave | ahb_lite | wr_beat.wstrb | in | 丢弃 | - | AHB-Lite 无写字节选通（整字写） | 不得改语义 | ahb_lite - two-phase read/write + hready wait states + hsize transfer | 协议新增字节选通时改转接 |
| AvalonMmAdapter.master | avalon_mm | address/read/write/writedata/byteenable | in | 转接 | - | Avalon-MM 单拍请求字段直通 canonical（`byteenable↔wstrb`） | 错接 ⇒ 地址/方向/字节使能错 | avalon_mm - read/write waitrequest + byteenable -> wstrb + response | 端口改名时同步 |
| AvalonMmAdapter.master | avalon_mm | waitrequest | out | 生成 | 忙时/写完成前=1；读接受拍=0；写完成拍=0 | Avalon-MM 反压 + 写响应随接受返回 | 错生成 ⇒ 主端重复接受/早采 | avalon_mm - read/write waitrequest + byteenable -> wstrb + response | 协议时序变更时同步 |
| AvalonMmAdapter.master | avalon_mm | readdatavalid/readdata | out | 生成 | 读响应单拍脉冲 | Avalon-MM 读响应独立脉冲 | 错生成 ⇒ 主端读数据错 | avalon_mm - read/write waitrequest + byteenable -> wstrb + response | 协议时序变更时同步 |
| AvalonMmAdapter.master | avalon_mm | response → resp | out/in | 转接 | 0=Okay / 3=DecErr / 其余=SlaveErr；反向 Okay→0 / DecErr→3 / 其余→2 | Avalon-MM 2-bit response 与 canonical 3-bit resp 显式映射 | 漏转 ⇒ 错误码失真 | avalon_mm - read/write waitrequest + byteenable -> wstrb + response | 响应编码变更时同步 |
| AvalonMmAdapter.master | avalon_mm | rd_req.len / wr_addr.len / burst / id | in | tie | 0 / INCR / 0 | 单拍无 burst/ID；size tie log2(DW/8) | 错 tie ⇒ len/burst/id 观测不符 | avalon_mm - read/write waitrequest + byteenable -> wstrb + response | 支持突发/ID 时改转接 |
| AvalonMmAdapter.slave | avalon_mm | rd_beat.corrupt / wr_resp.corrupt | in | tie | 0 | Avalon-MM 无 corrupt 概念 | 错 tie 1 ⇒ corrupt 观测为 1 | avalon_mm - read/write waitrequest + byteenable -> wstrb + response | 协议新增 corrupt 时改转接 |
| AvalonMmAdapter.slave | avalon_mm | rd_beat.last | in | tie | 1 | 单拍 ⇒ last 恒 1 | 错 tie 0 ⇒ 末拍标志错误 | avalon_mm - read/write waitrequest + byteenable -> wstrb + response | 支持多拍时改转接 |
| AvalonMmAdapter.slave | avalon_mm | rd_req.len / wr_addr.len != 0 | in | 拒收 | 同型 SlaveErr | 单拍协议 slave 侧显式报错 | 错放行 ⇒ 静默截断 | avalon_mm - slave len!=0 SlaveErr | 支持多拍时改转接 |
| TileLinkUlAdapter.master | tilelink_ul | a_opcode（4=Get→Get 0；0=PutFull→PutFull 1；1=PutPartial→PutPartial 2） | in | 转接 | 显式映射表（禁止直连按值透传） | ADR-094 D2b(1) 显式 opcode 映射 | 直连 ⇒ Get 被当 Put | tilelink_ul - opcode map Get/Put + a_mask + d_denied + subword | 协议 opcode 表变更时同步 |
| TileLinkUlAdapter.master | tilelink_ul | a_mask | in | 转接 | Put 方向→wstrb；Get 方向丢弃 | D2b(2) a_mask 分象限 | 错接 ⇒ 字节使能错 | tilelink_ul - opcode map Get/Put + a_mask + d_denied + subword | 协议变更时同步 |
| TileLinkUlAdapter.master | tilelink_ul | a_size（<log2 子字 ⇒ len=0；>log2 单拍拒收） | in | 转接 | 子字 len=0；>log2 ⇒ Denied | §6.3 子字访问 + TL-UL 单拍 | 负移位/多拍 ⇒ 数据错/越界 | tilelink_ul - opcode map Get/Put + a_mask + d_denied + subword | 支持多拍改用 TL-UH |
| TileLinkUlAdapter.master | tilelink_ul | 表外 a_opcode / 非对齐 / 超宽 a_size | in | 拒收 | d_denied=1（Denied） | §6.1 闭集拒收 + §6.4 | 错放行 ⇒ 越界访问/别名错误 | tilelink_ul - invalid opcode/size/unaligned Denied | 协议扩展时改转接 |
| TileLinkUlAdapter.master | tilelink_ul | a_source ↔ id / d_source 回显 | in/out | 转接 | - | TL source ID 与 canonical id 互转 | 错接 ⇒ 响应 ID 不匹配 | tilelink_ul - opcode map Get/Put + a_mask + d_denied + subword | 端口改名时同步 |
| TileLinkUlAdapter.master | tilelink_ul | d_opcode / d_param / d_size | out | 生成 | 读=AccessAckData(1)/写=AccessAck(0)；param=0；size=log2(DW/8) | TL D 通道最小响应编码 | 错生成 ⇒ 主端协议错 | tilelink_ul - opcode map Get/Put + a_mask + d_denied + subword | 协议变更时同步 |
| TileLinkUlAdapter.master | tilelink_ul | d_denied / d_corrupt | out | 生成 | non-Okay ⇒ d_denied=1；corrupt 透传 | 错误映射 | 错生成 ⇒ 错误被吞 | tilelink_ul - invalid opcode/size/unaligned Denied | 协议变更时同步 |
| TileLinkUlAdapter.master | tilelink_ul | a_corrupt | in | 丢弃 | - | canonical 无 a_corrupt 写字段 | 不得改语义 | tilelink_ul - opcode map Get/Put + a_mask + d_denied + subword | canonical 新增字段时改转接 |
| TileLinkUlAdapter.slave | tilelink_ul | a_size（由 canonical size 生成）/ a_mask（Get 由 addr+size 生成；Put 由 wstrb 转接） | out | 生成 | 读/写 size=log2；mask 见生成规则 | D2b(2) slave_out 职责 | 错生成 ⇒ 从端字节错 | tilelink_ul - opcode map Get/Put + a_mask + d_denied + subword | 协议变更时同步 |
| TileLinkUlAdapter.slave | tilelink_ul | rd_req.len != 0 或 size != log2 | in | 拒收 | Denied（TL 线 d_denied=1） | 单拍协议 + §6.4 | 错放行 ⇒ 静默截断 | tilelink_ul - slave side len!=0/narrow Denied | 支持多拍改用 TL-UH |
| TileLinkUlAdapter.slave | tilelink_ul | d_denied → resp Denied / d_corrupt → corrupt | in | 转接 | d_denied=1 ⇒ Denied(5) | §6.4 TL 错误映射 | 错接 ⇒ 错误码失真 | tilelink_ul - invalid opcode/size/unaligned Denied | 协议变更时同步 |
| TileLinkUhAdapter.master | tilelink_uh | a_size ↔ size+len 换算（多拍；先判 a_size<size 子字，禁负移位） | in | 转接 | size=log2(DW/8)；len=(1<<(a_size-size))-1；子字 len=0；越界 kMaxBeats ⇒ Denied | ADR-094 D2b(3) / §6.3 | 负移位/越界 ⇒ 数据错 | tilelink_uh - multibeat a_size<->size+len + alignment | 协议变更时同步 |
| TileLinkUhAdapter.master | tilelink_uh | a_mask（Put→wstrb；Get 丢弃） | in | 转接 | 同 TL-UL | D2b(2) a_mask 分象限 | 错接 ⇒ 字节使能错 | tilelink_uh - invalid params Denied + a_mask direction | 协议变更时同步 |
| TileLinkUhAdapter.master | tilelink_uh | 非对齐 / 超 kMaxBeats / 表外 opcode | in | 拒收 | d_denied=1（Denied） | §6.1 / §6.4 | 错放行 ⇒ 越界访问 | tilelink_uh - invalid params Denied + a_mask direction | 协议扩展时改转接 |
| TileLinkUhAdapter.master | tilelink_uh | d_denied / d_corrupt / d_source 回显 | out | 生成 | non-Okay ⇒ d_denied=1；corrupt 透传；source=请求 source | §6.4 TL 错误/ID 映射 | 错生成 ⇒ 错误/ID 失真 | tilelink_uh - multibeat a_size<->size+len + alignment | 协议变更时同步 |
| TileLinkUhAdapter.slave | tilelink_uh | a_size（由 canonical size+len 反推）/ a_mask（Get 生成；Put 转接 wstrb） | out | 生成 | len 2^k-1 ⇒ a_size=log2+k | D2b(3) 反换算 | 错生成 ⇒ 从端长度错 | tilelink_uh - slave side multi-beat response + narrow Denied | 协议变更时同步 |
| TileLinkUhAdapter.slave | tilelink_uh | rd_req.size / wr_addr.size != log2 或 len 非 2^k-1 | in | 拒收 | Denied（d_denied=1） | §6.3 / §6.4 不可表示参数 | 错放行 ⇒ 长度/宽度错 | tilelink_uh - slave side multi-beat response + narrow Denied | 协议变更时同步 |
| TileLinkUhAdapter.slave | tilelink_uh | d_denied → Denied / d_corrupt → corrupt | in | 转接 | d_denied=1 ⇒ Denied(5) | §6.4 TL 错误映射 | 错接 ⇒ 错误码失真 | tilelink_uh - invalid params Denied + a_mask direction | 协议变更时同步 |
| TileLinkCAdapter.master | tilelink_c | A/B/C/D opcode 命名空间（§6.1 表；按通道显式映射 + 闭集拒收） | in/out | 转接 | TL A 0..7 / B 6,7 / C 4..7 / D 0,1,2,4,5,6 | ADR-094 §6.1：逐值显式映射，禁止按值直连；表外 opcode ⇒ valid 不转发 + `opcode_err` | 直连/别名 ⇒ 错误 opcode 进入核心或别名 | tilelink_c - opcode map + dst const + last gen + E tie 0 | §6.1 表变更时同步 |
| TileLinkCAdapter.master | tilelink_c | E 通道 opcode（规范字段） | in | tie | 0 | TL-C E 协议无 opcode 字段（仅 sink/valid/ready） | 错 tie 非 0 ⇒ E 包 opcode 观测错 | tilelink_c - opcode map + dst const + last gen + E tie 0 | 协议新增 opcode 时改转接 |
| TileLinkCAdapter.master | tilelink_c | dst（canonical 路由键） | in/out | 生成 | 对端常量 0（DST_W=4） | TL-C 无原生 dst ⇒ L2 按点对点填常量 | 错填 ⇒ 路由键错（首期点对点） | tilelink_c - opcode map + dst const + last gen + E tie 0 | 多节点路由时改生成规则 |
| TileLinkCAdapter.master | tilelink_c | last（canonical 强制字段） | in/out | 生成 | 入口 last=1；出口剥离 | TL-C 通道无 last 字段（单拍包） | 错值 ⇒ PacketChannel payload 违约 | tilelink_c - opcode map + dst const + last gen + E tie 0 | 支持多拍包时改生成规则 |
| TileLinkCAdapter.master | tilelink_c | 表外 opcode 闭集拒收观测口（opcode_err） | out | 生成 | valid & !ok 拍级观测 | §6.1 闭集拒收（禁止别名） | 观测口缺失 ⇒ 拒收不可见 | tilelink_c - closed-set opcode reject (opcode_err) + channel independence | 协议扩展时同步 |
| TileLinkCAdapter.slave | tilelink_c | A/C/D opcode 命名空间（规范→协议） | in/out | 转接 | 同 master 反向显式映射 | §6.1 逐值显式映射 + 闭集 | 错映 ⇒ 线侧 opcode 错 | tilelink_c - opcode map + dst const + last gen + E tie 0 | §6.1 表变更时同步 |
| TileLinkCAdapter.slave | tilelink_c | 各通道字段（a_param/size/source/address/mask/data/corrupt 等） | in/out | 转接 | - | TL-C 通道视图字段逐项直通 PacketChannel fields | 错接 ⇒ 通道载荷错 | tilelink_c - opcode map + dst const + last gen + E tie 0 | 端口改名时同步 |
| TileLinkCAdapter.master | tilelink_c | 通道独立性（A/C/E 正向 vs B/D 反向各自缓冲） | in/out | 生成 | 每通道独立 PacketChannelCore | ADR-094 D4：点对点独立通道链路 | 共享缓冲 ⇒ 正向阻塞拖死反向 | tilelink_c - closed-set opcode reject (opcode_err) + channel independence | 拓扑变更时同步 |
| ChiAdapter.master | chi | REQ/RSP/SNP/DAT opcode 命名空间（§6.1 CHI 数值表；显式映射 + 闭集拒收） | in/out | 转接 | REQ 7-bit / RSP 5-bit / SNP 5-bit / DAT 4-bit ↔ canonical 4-bit | ADR-094 §6.1；表外 opcode ⇒ valid 不转发 + `opcode_err` | 直连/别名 ⇒ 错误 opcode 进入核心 | chi - opcode map + dst=TgtID + last gen + req/rsp/dat/snp channels | §6.1 表变更时同步 |
| ChiAdapter.master | chi | dst（= TgtID，DST_W=7） | in/out | 转接 | 四通道统一 dst = TgtID | ADR-094 §6.1：TgtID 为目的路由键 | 错填 SrcID ⇒ 包路由回自己 | chi - opcode map + dst=TgtID + last gen + req/rsp/dat/snp channels | 协议字段变更时同步 |
| ChiAdapter.master | chi | last（canonical 强制字段） | in/out | 生成 | 入口生成 last=1；出口剥离 | CHI 通道无 last 字段（单 flit 包；首期 flit 顶层 ≤64） | 错值 ⇒ PacketChannel payload 违约 | chi - opcode map + dst=TgtID + last gen + req/rsp/dat/snp channels | 多 flit 包时改生成规则 |
| ChiAdapter.master | chi | 各通道字段（txnid/srcid/size/address/data） | in/out | 转接 | - | CHI 通道视图字段逐项直通 PacketChannel fields | 错接 ⇒ 通道载荷错 | chi - opcode map + dst=TgtID + last gen + req/rsp/dat/snp channels | 端口改名时同步 |
| ChiAdapter.master | chi | 表外 opcode 闭集拒收观测口（opcode_err） | out | 生成 | valid & !ok 拍级观测 | §6.1 闭集拒收 | 观测口缺失 ⇒ 拒收不可见 | chi - closed-set opcode reject + channel independence | 协议扩展时同步 |
| ChiAdapter.slave | chi | REQ/SNP/RSP/DAT opcode 反向命名空间映射 | in/out | 转接 | 同 master 反向显式映射 | §6.1 逐值显式映射 + 闭集 | 错映 ⇒ 线侧 opcode 错 | chi - opcode map + dst=TgtID + last gen + req/rsp/dat/snp channels | §6.1 表变更时同步 |
| ChiAdapter.slave | chi | dst（canonical ↔ TgtID） | in/out | 转接 | dst = TgtID | ADR-094 §6.1 | 错接 ⇒ 目标错 | chi - opcode map + dst=TgtID + last gen + req/rsp/dat/snp channels | 协议字段变更时同步 |
| ChiAdapter.master | chi | 通道独立性（REQ/SNP 正向 vs RSP/DAT 反向各自缓冲） | in/out | 生成 | 每通道独立 PacketChannelCore | ADR-094 D4：点对点独立通道链路 | 共享缓冲 ⇒ 正向阻塞拖死反向 | chi - closed-set opcode reject + channel independence | 拓扑变更时同步 |
| ChCpuAdapter.master | core:ch_cpu | rd_req.opcode（表外 3..15） | in | 拒收 | a.valid=0 / dw.valid=0 + 返回 reject 信号（使用组件本地消费） | D2 闭集拒收（不合成错误应答包）；R5 不等 R | 错放行 ⇒ 表外 opcode 发起总线事务 | ch-cpu V2 adapter 字段契约 | 支持更多 opcode 时改转接 |
| ChCpuAdapter.master | core:ch_cpu | rd_req.opcode（合法集 0/1/2） | in | 转接 | kChCpuOpGet=0 / kChCpuOpPutFull=1 / kChCpuOpPutPartial=2 | CPU profile 自有编码（不引用 fields.h kOp*） | 错接 kOp* 常量 ⇒ 编码漂移 | ch-cpu V2 adapter: opcode 判定 | profile opcode 变更时同步 |
| ChCpuAdapter.master | core:ch_cpu | wr_addr.opcode / wr_beat.opcode（payload opcode） | in | 生成 | = A.opcode（DW 与 A 同源） | 写数据通道无独立 opcode | 错生成 ⇒ DW 与 A 判定不一致 | ch-cpu V2 adapter 字段契约 | 写入 opcode 独立编码时改转接 |
| ChCpuAdapter.master | core:ch_cpu | rd_req.last / wr_beat.last | in | 生成 | 1 | 单拍首期 | 错 tie 0 ⇒ 末拍标志错 | ch-cpu V2 adapter 字段契约 | 支持多拍时改转接 |
| ChCpuAdapter.master | core:ch_cpu | rd_req.len / wr_addr.len | in | tie | 0 | 单拍（首期无突发） | 错 tie 非 0 ⇒ 被当多拍 | ch-cpu V2 adapter 字段契约 | 支持突发时改转接 |
| ChCpuAdapter.master | core:ch_cpu | rd_req.size / wr_addr.size | in | 生成 | log2(SW)（SW=4 ⇒ 2） | CPU profile size 常量 | 错生成 ⇒ 从端按错宽度解码 | ch-cpu V2 adapter 字段契约 | 支持变宽事务时改转接 |
| ChCpuAdapter.master | core:ch_cpu | dst | in | 生成 | 0 | core 级 master 无路由键 | 错填非 0 ⇒ dst 观测不符 | ch-cpu V2 adapter 字段契约 | 引入路由键时改转接 |
| ChCpuAdapter.master | core:ch_cpu | rd_beat.bad / wr_resp.bad | out | 生成 | bad = (status != Okay) | D2 真值表（由 status 派生，不信任标量 r_bad） | 错转发 r_bad ⇒ status!=0 时 bad=0 | ch-cpu V2 adapter 字段契约 | 响应编码变更时同步 |
| ChCpuAdapter.master | core:ch_cpu | rd_beat.status / wr_resp.status | out | 转接 | - | R.status → 标量 r_status（DecErr/SlaveErr/Denied 原码） | 错接 ⇒ 错误响应被当 Okay | ch-cpu V2 adapter 字段契约 | 响应编码变更时同步 |
| ChCpuAdapter.master | core:ch_cpu | rd_beat.mask / wr_resp.mask | out | 转接 | - | R.mask → 标量 r_mask | 错接 ⇒ 读字节道不符 | ch-cpu V2 adapter 字段契约 | 字段改名时同步 |
| ChCpuAdapter.slave | core:ch_cpu | rd_req.opcode / wr_addr.opcode（表外） | in | 拒收 | 返回 reject 信号（使用组件门控 a_ready/dw_ready/r_valid 丢弃 + 观测口） | D2 从端闭集拒收（不合成错误应答包） | 错放行 ⇒ 表外 opcode 被 respond | ch-cpu V2 adapter 字段契约 | 支持更多 opcode 时改转接 |
| ChCpuAdapter.slave | core:ch_cpu | rd_beat.bad | in | 生成 | bad = (status != Okay) | D2 真值表（由 status 派生） | 错转发 r_bad ⇒ status!=0 时 bad=0 | ch-cpu V2 adapter 字段契约 | 响应编码变更时同步 |
| ChCpuAdapter.slave | core:ch_cpu | rd_beat.opcode / dst | out | 转接 | = A.opcode / A.dst | R 回显请求 opcode/dst（单 outstanding 同拍） | 错回显 ⇒ 观测不符 | ch-cpu V2 adapter 字段契约 | 字段改名时同步 |
| ChCpuAdapter.slave | core:ch_cpu | rd_beat.last | out | 生成 | 1 | 单拍响应 | 错 tie 0 ⇒ 末拍标志错 | ch-cpu V2 adapter 字段契约 | 支持多拍时改转接 |
| ChCpuAdapter.slave | core:ch_cpu | rd_req.len != 0 / rd_req.last != 1（A 非法帧） | in | 拒收 | `slave_forward_out` 返回 reject + `s.a_valid`/`s.dw_valid` 门控为 0（不发起/不接受事务；不合成错误应答包） | D5 L1 闭集拒收（不静默截断） | 错放行 ⇒ 非法帧被当单拍事务发起 | ch-cpu V3 adapter 闭集拒收 | 支持突发时改转接 |
| ChCpuAdapter.slave | core:ch_cpu | wr_beat.last != 1（DW 非法帧） | in | 拒收 | 同上（`slave_forward_out` reject） | D5 L1 单拍 DW last 恒 1 | 错放行 ⇒ 非法 DW 被接受 | ch-cpu V3 adapter 闭集拒收 | 支持突发时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | rd_req.opcode | in | 生成 | 0（canonical kOpGet） | 读方向在 canonical 侧固定为 Get（CPU profile 无读 opcode 字段） | 错生成 ⇒ 读被当写 | ch-cpu mem bridge: mapping table field-wise | canonical 新增读 opcode 时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | rd_req.addr | in | 转接 | - | A.addr 字节地址直通 | 错接 ⇒ 地址错 | ch-cpu mem bridge: mapping table field-wise | 端口改名时同步 |
| ChCpuMemBridge.slave | core:ch_cpu | rd_req.size | in | 转接 | - | A.size 直通（生产侧恒 log2(SW)） | 错接 ⇒ 从端按错宽度解码 | ch-cpu mem bridge: mapping table field-wise | 支持变宽事务时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | rd_req.len | in | tie | 0 | 单拍（首期无突发） | 错 tie 非 0 ⇒ 被当多拍 | ch-cpu mem bridge: mapping table field-wise | 支持突发时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | rd_req.burst | in | tie | 0（kBurstIncr） | 单拍固定 INCR | 错 tie ⇒ burst 观测不符 | ch-cpu mem bridge: mapping table field-wise | 支持 FIXED 时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | rd_req.id | in | 转接 | - | 桥锁存的 CPU 请求 tag（非当拍 A.tag） | 错接 ⇒ 无 ID 协议失配死锁 | ch-cpu mem bridge: mapping table field-wise | 支持多 outstanding 时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | rd_beat.data | in | 转接 | - | canonical rd_beat → R.data | 错接 ⇒ 读数据错 | ch-cpu mem bridge: mapping table field-wise | 字段改名时同步 |
| ChCpuMemBridge.slave | core:ch_cpu | rd_beat.resp / rd_beat.corrupt | in | 生成 | norm(resp, corrupt)：Okay 且 corrupt ⇒ SlaveErr，其余原样 | D2 真值表（corrupt 不得被吞） | 错生成 ⇒ corrupt 读数据被判 Okay | ch-cpu mem bridge: norm() truth table | resp 编码变更时同步 |
| ChCpuMemBridge.slave | core:ch_cpu | rd_beat.last != 1 | in | 拒收 | 显式失败应答：R.status=SlaveErr · R.bad=1 · R.data=0 · 锁存 tag + opcode_err 单拍脉冲 | 单拍协议 ⇒ 末拍恒 1（不静默拼接） | 错放行 ⇒ 多拍被当单拍静默拼接 | ch-cpu mem bridge: rd_beat.last!=1 | 支持多拍时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | rd_beat.id | in | 丢弃 | - | 下游 id **不得**透传给 CPU（无 ID 协议恒 0 ⇒ 失配死锁） | 错转发 ⇒ R.tag 失配 | ch-cpu mem bridge: IDW=1 tag wrap variant keeps tag backfill | 支持 ID 回显时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | wr_addr.opcode | in | 生成 | 1（kOpPutFull）/ 2（kOpPutPartial）（显式映射，禁按值透传） | CPU profile 写 opcode → canonical 写 opcode | 错生成 ⇒ 写方向错 | ch-cpu mem bridge: mapping table field-wise | canonical 写 opcode 变更时同步 |
| ChCpuMemBridge.slave | core:ch_cpu | wr_addr.addr / wr_addr.size | in | 转接 | - | A.addr / A.size 直通 | 错接 ⇒ 写地址或宽度错 | ch-cpu mem bridge: mapping table field-wise | 字段改名时同步 |
| ChCpuMemBridge.slave | core:ch_cpu | wr_addr.len | in | tie | 0 | 单拍 | 错 tie 非 0 ⇒ 被当多拍 | ch-cpu mem bridge: mapping table field-wise | 支持突发时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | wr_addr.burst | in | tie | 0（kBurstIncr） | 单拍固定 INCR | 错 tie ⇒ burst 观测不符 | ch-cpu mem bridge: mapping table field-wise | 支持 FIXED 时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | wr_addr.id | in | 转接 | - | 桥锁存的 CPU 请求 tag | 错接 ⇒ 无 ID 协议失配死锁 | ch-cpu mem bridge: mapping table field-wise | 支持多 outstanding 时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | wr_beat.data / wr_beat.wstrb | in | 转接 | - | DW.data / DW.mask（字节道掩码） | 错接 ⇒ 写数据或字节道错 | ch-cpu mem bridge: mapping table field-wise | 字段改名时同步 |
| ChCpuMemBridge.slave | core:ch_cpu | wr_beat.last | in | tie | 1 | 单拍 ⇒ 末拍恒 1 | 错 tie 0 ⇒ 末拍标志错 | ch-cpu mem bridge: mapping table field-wise | 支持多拍时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | wr_resp.resp / wr_resp.corrupt | in | 生成 | norm(resp, corrupt) 同读侧 | D2 真值表 | 错生成 ⇒ corrupt 写响应被判 Okay | ch-cpu mem bridge: norm() truth table | resp 编码变更时同步 |
| ChCpuMemBridge.slave | core:ch_cpu | wr_resp.id | in | 丢弃 | - | 同 rd_beat.id（不透传） | 错转发 ⇒ R.tag 失配 | ch-cpu mem bridge: IDW=1 tag wrap variant keeps tag backfill | 支持 ID 回显时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | R.mask（读 / 写） | out | 生成 | 读 = 全 1 / 写 = 0 | D2 真值表（读全字节道 · 写无读字节道） | 错 ⇒ 字节道掩码不符 | ch-cpu mem bridge: mapping table field-wise | 字段改名时同步 |
| ChCpuMemBridge.slave | core:ch_cpu | R.dst / R.opcode / R.last | out | 生成 | 0 / 0 / 1 | CPU profile 响应无路由键 · 无子 opcode · 单拍末拍恒 1 | 错 ⇒ dst/opcode/last 观测不符 | ch-cpu mem bridge: mapping table field-wise | 字段改名时同步 |
| ChCpuMemBridge.slave | core:ch_cpu | R.tag | out | 生成 | 桥锁存的 CPU 请求 tag（回填，不取下游 id） | 无 ID 协议恒回 0 ⇒ 必须回填否则失配死锁 | 错 ⇒ R.tag 与请求不符 | ch-cpu mem bridge: IDW=1 tag wrap variant keeps tag backfill | 支持 ID 回显时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | R.bad | out | 生成 | bad = (status != Okay) | D2 真值表（由 status 派生） | 错 ⇒ status 非 Okay 时 bad=0 | ch-cpu mem bridge: norm() truth table | 响应编码变更时同步 |
| ChCpuMemBridge.slave | core:ch_cpu | A.opcode（表外 3..15）/ A.len != 0 / A.last != 1 | in | 拒收 | 本地消费（不发起事务 · 不等 R · 不合成错误应答包）+ opcode_err 寄存单拍脉冲 | ADR-096 D7 R5 闭集拒收 | 错放行 ⇒ 表外 opcode 或非法帧被发起 | ch-cpu mem bridge: illegal opcode / len!=0 / last!=1 | 支持更多 opcode / 突发时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | A.mask（读非全 1）/ A.mask ≠ DW.mask / PutFull 且 DW.mask 非全 1 | in | 拒收 | 同上（本地消费 + opcode_err 脉冲；配对 DW 丢弃） | mask-opcode 自洽性（ADR-098 D2 映射表） | 错放行 ⇒ 窄写被当全宽 | ch-cpu mem bridge: mask consistency | 支持部分读时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | DW（孤儿：异 tag / 槽占又来 / 读在途） | in | 丢弃 | 丢弃 + opcode_err 寄存单拍脉冲（DW 恒被消费 ⇒ 不制造假握手死锁） | CPU profile 的 DW 必与同 tag 的 A 配对 | 错保留 ⇒ 配对错乱（写数据错） | ch-cpu mem bridge: orphan DW cases | CPU profile 允许乱序 DW 时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | I 腿（kWriteCapable=false）写通道 | out | tie | wr_addr_valid = 0 · wr_beat_valid = 0 · payload 常量 0 | I 腿只读（不暴露 DW 输入） | 错 ⇒ I 腿发出写事务 | ch-cpu mem bridge: read-only leg (kWriteCapable=false) rejects writes | I 腿支持写时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | DW.last != 1（非法帧） | in | 拒收 | 丢弃该写数据 + opcode_err 寄存单拍脉冲（不发起事务） | 单拍 ⇒ 写数据末拍恒 1（不静默截断） | 错放行 ⇒ 多拍写数据被当单拍截断 | ch-cpu mem bridge: DW last!=1 is rejected | 支持多拍时改转接 |
| ChCpuMemBridge.slave | core:ch_cpu | rd_beat_ready / wr_resp_ready | out | 生成 | 仅在「可捕获（kWaitR）」或「空闲排空（kIdle）」时为 1，其余拍恒 0 | 组合应答从端的响应不得被销毁（fabric 保持 valid） | 错放行 ⇒ 响应被销毁 ⇒ 桥在 kWaitR 无超时死等 | ch-cpu mem bridge: write response in the last wr_beat handshake cycle is not lost | 支持多 outstanding 时改转接 |
| ChStreamDCache | core:ch_cache | rd_req.addr / opcode / size / len / burst / id | in | 转接 | 窗口判定 / 位段拆分（tag·index·offset·word） | 上游读请求直通判定；命中 / miss / 旁路 / 非法 分流依据 | 错接 ⇒ 命中/miss 判定错位 | cold miss issues exactly BEATS_PER_LINE downstream reads | 端口改名时同步 |
| ChStreamDCache | core:ch_cache | wr_addr.addr / opcode / size / len / burst / id | in | 转接 | 合法性判定 / 写命中目标 / 旁路透传 | 上游写请求字段直通（write-through · 旁路 · 非法写判定） | 错接 ⇒ 写穿地址或 opcode 错 | write-through issues one wr_addr | 端口改名时同步 |
| ChStreamDCache | core:ch_cache | down.rd_req.{opcode,size,len,burst,id}（fill 自发） | out | 生成 | Get / log2(DW/8)=2 / 0 / INCR / 0 | cache 自发单拍填充读固定编码（design §6 P2 / §8） | 错生成 ⇒ 下游观测参数不符 | cold miss issues exactly BEATS_PER_LINE downstream reads | 支持 burst fill 时改转接 |
| ChStreamDCache | core:ch_cache | down.wr_addr.{size,len,burst,id}（写穿自发） | out | 生成 | log2(DW/8)=2 / 0 / INCR / 0 | 写穿单拍固定编码 · 下游 id 恒 0（design §6 P3 / §8） | 错生成 ⇒ 下游观测参数不符 | write-through issues one wr_addr | 引入多拍/下游 ID 时改转接 |
| ChStreamDCache | core:ch_cache | down.wr_beat.{data,wstrb}（写穿自发） | out | 转接 | 上游 wr_beat 锁存值 | 写穿转发上游写数据 / 掩码（last=1 生成） | 错接 ⇒ 写数据或字节道错 | write hit merges wstrb lanes and read-after-write hits | 写缓存策略变更时同步 |
| ChStreamDCache | core:ch_cache | down.{rd_req,wr_addr}.{addr,opcode,size,len,burst,id} + wr_beat.{data,wstrb,last}（窗口外旁路） | in/out | 转接 | 上游字段逐字透传 | design §6 P7：1:1 原样透传 · 不改写不校验 | 错改写 ⇒ 旁路字段观测不符 | out-of-window request bypasses 1:1 without allocation | 旁路语义变更时同步 |
| ChStreamDCache | core:ch_cache | up.rd_beat.{resp,corrupt} / up.wr_resp.{resp,corrupt} | out | 转接 | 下游响应原样（命中=Okay · 错误原样 · 非法=SlaveErr） | cache 不重写响应码（design §8） | 错改写 ⇒ 响应码不符 | write error invalidates the hit line | 响应编码变更时同步 |
| ChStreamDCache | core:ch_cache | up.rd_beat.id / up.wr_resp.id | out | 生成 | 锁存的上游请求 id（旁路写透传下游 id） | design §8 上游 id 锁存回填 | 错填 0 ⇒ id 回显不符 | write-through issues one wr_addr | 单 outstanding 语义变更时同步 |
| ChStreamDCache | core:ch_cache | rd_req.{len!=0 / size!=log2(DW/8) / opcode∉{Get} / burst!=INCR}（窗口内） | in | 拒收 | len+1 拍 SlaveErr · 末拍 last=1 · id 回显 · 零下游读 | ADR-094 §6.4 显式失败（design §6 P8） | 错放行 ⇒ 非法读被当合法 miss/命中 | illegal in-window request fails explicitly | 支持集变更时改转接 |
| ChStreamDCache | core:ch_cache | wr_addr.{len!=0 / size!=log2(DW/8) / opcode∉{PutFull,PutPartial} / burst!=INCR}（窗口内） | in | 拒收 | 排空 wr_beat 至 last 后保持型 wr_resp SlaveErr · id 回显 · 零下游写 | ADR-094 §6.4 显式失败（design §6 P8） | 错放行 ⇒ 非法写被当写穿 | illegal in-window request fails explicitly | 支持集变更时改转接 |
| ChStreamICache | core:ch_cache | wr_addr / wr_beat（任何写请求） | in | 拒收 | 收 wr_addr + 排空 wr_beat 至 last ⇒ 保持型 wr_resp SlaveErr · id 回显 · 零下游写 | design §6 P9：I-cache 只读特化 | 错放行 ⇒ 下游被写 / 无 SlaveErr | i-cache: write request is rejected with SlaveErr | 支持 I 腿写时改转接 |
| ChStreamDCache | core:ch_cache | 窗口外 DecErr（下游 rd_beat / wr_resp resp） | in/out | 转接 | 原样透传（DecErr 不缓存） | design §10：窗口外 DecErr 原样返回不缓存 | 错改写 ⇒ DecErr 被吞 | out-of-window request bypasses 1:1 without allocation | 响应编码变更时同步 |
| ChStreamDCache | core:ch_cache | 空闲 stray rd_beat / wr_resp | in | 丢弃 | ready 排空 · 不上送 | design §8：无在途时 stray 响应按 ready 排空丢弃 | 错上送 ⇒ 无在途时出现陈旧响应 | stray downstream response is drained and never forwarded | 引入响应缓冲时改转接 |
| ChStreamDCache | core:ch_cache | up.rd_beat.last / up.wr_resp.last | out | 生成 | 1（单拍） | 单拍协议（首期无 burst 响应） | 错生成 0 ⇒ 末拍标志错误 | cold miss issues exactly BEATS_PER_LINE downstream reads | 支持多拍响应时改转接 |
| ChStreamDCache | core:ch_cache | down.wr_resp.ready / down.rd_beat.ready | out | 生成 | 写穿=wr_resp_phase · 旁路=透传 · 空闲排空=1 | 流控信号生成（含 stray 排空） | 错生成 ⇒ 下游卡死 / 响应丢失 | stray downstream response is drained and never forwarded | 流控语义变更时同步 |
