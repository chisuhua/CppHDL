---
scope: 通用互连三族规范 profile（MemMapped / StreamLink / PacketChannel）的规范字段、枚举编码、保留位宽与必填性
rule: capability `generic-interconnect-contract` 的规范字段表（ADR-092 D2 · ADR-093 D2）；字段契约表引用本表但不重复其内容
evidence: probe:scripts/verify_interconnect_field_contracts.sh
---

# 通用互连规范字段登记表

> 唯一真相：规范字段名、枚举编码、保留位宽与必填性。`interconnect-adapter-field-contracts.md`
> 的协议专属字段名以本表的规范字段名为扣除集（协议无关性扫描黑名单派生）。

## 规范字段

| profile | stream | field | width | required | encoding/reserved | note |
|---|---|---|---|---|---|---|
| MemMapped | rd_req | addr | ADDR_W | yes | - | 地址（按首拍锁存路由） |
| MemMapped | rd_req | opcode | 4 | yes | 0=Get,1=PutFull,2=PutPartial,3=Hint,4=Arithmetic,5=Logical,6..15=保留 | 不透明规范值；语义映射只在 L2/字段表 |
| MemMapped | rd_req | size | 3 | yes | - | log2(每拍字节数) |
| MemMapped | rd_req | len | 8 | yes | - | beat 数减一（首期上限 255 ⇒ 256 拍） |
| MemMapped | rd_req | burst | 2 | yes | 0=INCR,1=FIXED,2=WRAP(编译期拒收),3=保留 | WRAP 首期不支持 |
| MemMapped | rd_req | id | IDW | yes | - | 响应必须回显 |
| MemMapped | rd_beat | data | DW | yes | - | 读数据 |
| MemMapped | rd_beat | resp | 3 | yes | 0=Okay,1=ExOkay,2=SlaveErr,3=DecErr,4=Retry,5=Denied,6..7=保留 | 响应码 |
| MemMapped | rd_beat | corrupt | 1 | yes | - | 独立 1 位（无该概念协议 L2 tie 0） |
| MemMapped | rd_beat | id | IDW | yes | - | 与请求 ID 一致 |
| MemMapped | rd_beat | last | 1 | yes | - | 末拍必填 |
| MemMapped | wr_addr | addr | ADDR_W | yes | - | 地址 |
| MemMapped | wr_addr | opcode | 4 | yes | 同 rd_req.opcode | 写方向命令 opcode |
| MemMapped | wr_addr | size | 3 | yes | - | log2(每拍字节数) |
| MemMapped | wr_addr | len | 8 | yes | - | beat 数减一 |
| MemMapped | wr_addr | burst | 2 | yes | 0=INCR,1=FIXED,2=WRAP(编译期拒收),3=保留 | - |
| MemMapped | wr_addr | id | IDW | yes | - | 响应必须回显 |
| MemMapped | wr_beat | data | DW | yes | - | 写数据 |
| MemMapped | wr_beat | wstrb | NB | yes | - | 字节使能（与 addr 低位对齐） |
| MemMapped | wr_beat | last | 1 | yes | - | 末拍必填 |
| MemMapped | wr_resp | resp | 3 | yes | 同 rd_beat.resp | 保持型至握手 |
| MemMapped | wr_resp | corrupt | 1 | yes | - | 独立 1 位 |
| MemMapped | wr_resp | id | IDW | yes | - | 与请求 ID 一致 |
| StreamLink | link | payload | DW | yes | - | 纯流；可选 sideband 由模板参数选择 |
| StreamLink | link | last | 1 | yes | - | 多拍/分帧 MUST 带 TLAST（无 TLAST 连续流为排除项） |
| StreamLink | link | keep | SW | optional | - | 可选 sideband（缺省由字段契约表登记 tie） |
| StreamLink | link | strb | SW | optional | - | 可选 sideband |
| StreamLink | link | user | 1 | optional | - | 可选 sideband |
| PacketChannel | channel | payload | C_W | yes | - | 每通道真实字段（CH_TL C/E 等） |
| PacketChannel | channel | dst | DSTW | yes | - | 路由键，L2 填充 |
| PacketChannel | channel | opcode | 4 | yes | 0..15 见 PacketChannel opcode 命名空间 | 一致性 opcode 预留载体（不透明） |
| PacketChannel | channel | last | 1 | yes | - | 强制规范字段 |
| PacketChannel | channel | extra_header | EH_W | optional | - | 固定宽度 Bundle（反压/多拍逐位透传） |
| ChCpu | a | addr | AW | yes | - | 字节地址（ch-cpu profile：A 通道请求） |
| ChCpu | a | size | 3 | yes | 常量 log2(SW)（SW=4 ⇒ 2） | 单拍每拍字节数 log2；adapter 生成 |
| ChCpu | a | len | 8 | yes | 常量 0 | 单拍（首期无突发）；adapter tie 0 |
| ChCpu | a | mask | SW | yes | 读全 1；写=实际字节道 | 与 DW.mask 同源同值 |
| ChCpu | a | tag | IDW | yes | 每腿 tag = n mod 2^IDW（初值 1；IDW=4 序列 1..15,0；0 为合法 tag；rst_n 不清零） | 事务标识；R.tag 必须回显 |
| ChCpu | a | opcode | 4 | yes | 0=Get,1=PutFull,2=PutPartial,3..15=表外闭集拒收 | CPU profile 自有 kChCpuOp*；不引用 fields.h kOp* |
| ChCpu | a | dst | 4 | yes | 生成 0 | core 级 master 无路由键 |
| ChCpu | a | last | 1 | yes | 常量 1 | 单拍 |
| ChCpu | dw | data | DW | yes | - | 写数据 |
| ChCpu | dw | mask | SW | yes | = A.mask | 写字节道 |
| ChCpu | dw | tag | IDW | yes | = A.tag | 与配对 A 同 tag |
| ChCpu | dw | opcode | 4 | yes | 同 A.opcode（1=PutFull / 2=PutPartial） | 与 A 同源 |
| ChCpu | dw | dst | 4 | yes | 生成 0 | - |
| ChCpu | dw | last | 1 | yes | 常量 1 | 单拍 |
| ChCpu | r | data | DW | yes | - | 读数据（写事务为 0） |
| ChCpu | r | mask | SW | yes | 读全 1 / 写为 0 | 读字节道 |
| ChCpu | r | status | 3 | yes | 0=Okay,2=SlaveErr,3=DecErr,5=Denied | 错误映射 |
| ChCpu | r | tag | IDW | yes | 回显请求 tag | - |
| ChCpu | r | bad | 1 | yes | bad = (status != Okay) | 由 status 派生（adapter 强制） |
| ChCpu | r | opcode | 4 | yes | 0=Get | master 读响应；slave 侧回显 A.opcode |
| ChCpu | r | dst | 4 | yes | 生成 0（slave 侧回显 A.dst） | - |
| ChCpu | r | last | 1 | yes | 常量 1 | 单拍 |

## 枚举编码 / 保留位汇总

| enum | width | defined | reserved | note |
|---|---|---|---|---|
| opcode | 4 | 0=Get, 1=PutFull, 2=PutPartial, 3=Hint, 4=Arithmetic, 5=Logical | 6..15 | 首期仅 Get/PutFull/PutPartial 实现；其余保留 |
| resp | 3 | 0=Okay, 1=ExOkay, 2=SlaveErr, 3=DecErr, 4=Retry, 5=Denied | 6..7 | `corrupt` 为独立 1 位 |
| burst | 2 | 0=INCR, 1=FIXED | 2=WRAP（编译期拒收）, 3 | 首期仅 INCR/FIXED |

## PacketChannel opcode 命名空间（按协议/通道）

> ADR-094 §6.1（G1）：canonical `opcode` 仍为 4-bit（`kOpcodeWidth=4`）；本小节只登记
> **PacketChannel（TL-C / CHI）协议层**的按通道编码映射（**不另立第二个登记表文件、
> 不改主表 `CANON_COLS`、不产生重复 `(profile, stream, field)` 键**）。
> 表外 `canonical opcode` = **闭集拒收**（L2 显式拒收，禁止别名到已定义 4-bit 码）。
> 声明：这只是**协议层包操作码**，不含一致性引擎语义（内容性/一致性语义不在本期）。
> 来源：TileLink 1.8/1.9 标准 A/B/C/D/E 通道 opcode；CHI Issue E（ARM IHI0050）opcode 表。
> 主表 `opcode 6..15 保留` 汇总行**仅限 MemMapped**；`fields.h` 的 `kOp*` 常量亦仅用于 MemMapped。

| profile | channel | canonical_opcode | width | protocol_opcode | 协议语义 | 状态 |
|---|---|---|---|---|---|---|
| TL-C | A | 0 | 4 | 0x0 | PutFullData | 已定义 |
| TL-C | A | 1 | 4 | 0x1 | PutPartialData | 已定义 |
| TL-C | A | 2 | 4 | 0x2 | ArithmeticData | 已定义 |
| TL-C | A | 3 | 4 | 0x3 | LogicalData | 已定义 |
| TL-C | A | 4 | 4 | 0x4 | Get | 已定义 |
| TL-C | A | 5 | 4 | 0x5 | Hint | 已定义 |
| TL-C | A | 6 | 4 | 0x6 | AcquireBlock | 已定义 |
| TL-C | A | 7 | 4 | 0x7 | AcquirePerm | 已定义 |
| TL-C | B | 6 | 4 | 0x6 | Probe(Block) | 已定义 |
| TL-C | B | 7 | 4 | 0x7 | ProbePerm | 已定义 |
| TL-C | C | 4 | 4 | 0x4 | ProbeAck | 已定义 |
| TL-C | C | 5 | 4 | 0x5 | ProbeAckData | 已定义 |
| TL-C | C | 6 | 4 | 0x6 | Release | 已定义 |
| TL-C | C | 7 | 4 | 0x7 | ReleaseData | 已定义 |
| TL-C | D | 0 | 4 | 0x0 | AccessAck | 已定义 |
| TL-C | D | 1 | 4 | 0x1 | AccessAckData | 已定义 |
| TL-C | D | 2 | 4 | 0x2 | HintAck | 已定义 |
| TL-C | D | 4 | 4 | 0x4 | Grant | 已定义 |
| TL-C | D | 5 | 4 | 0x5 | GrantData | 已定义 |
| TL-C | D | 6 | 4 | 0x6 | ReleaseAck | 已定义 |
| TL-C | E | 0 | 4 | - | （协议无 opcode 字段，仅 sink/valid/ready） | tie 0 |
| CHI | REQ | 0 | 4 | 0x04 | ReadNoSnp | 已定义 |
| CHI | REQ | 1 | 4 | 0x03 | ReadOnce | 已定义 |
| CHI | REQ | 2 | 4 | 0x01 | ReadShared | 已定义 |
| CHI | REQ | 3 | 4 | 0x07 | ReadUnique | 已定义 |
| CHI | REQ | 4 | 4 | 0x08 | CleanShared | 已定义 |
| CHI | REQ | 5 | 4 | 0x09 | CleanInvalid | 已定义 |
| CHI | REQ | 6 | 4 | 0x0A | MakeInvalid | 已定义 |
| CHI | REQ | 7 | 4 | 0x0B | CleanUnique | 已定义 |
| CHI | REQ | 8 | 4 | 0x0C | MakeUnique | 已定义 |
| CHI | REQ | 9 | 4 | 0x0D | Evict | 已定义 |
| CHI | REQ | 10 | 4 | 0x1D | WriteNoSnpFull | 已定义 |
| CHI | REQ | 11 | 4 | 0x1C | WriteNoSnpPtl | 已定义 |
| CHI | REQ | 12 | 4 | 0x19 | WriteUniqueFull | 已定义 |
| CHI | REQ | 13 | 4 | 0x18 | WriteUniquePtl | 已定义 |
| CHI | REQ | 14 | 4 | 0x1B | WriteBackFull | 已定义 |
| CHI | REQ | 15 | 4 | 0x1A | WriteBackPtl | 已定义 |
| CHI | RSP | 0 | 4 | 0x04 | Comp | 已定义 |
| CHI | RSP | 1 | 4 | 0x02 | CompAck | 已定义 |
| CHI | RSP | 2 | 4 | 0x05 | CompDBIDResp | 已定义 |
| CHI | RSP | 3 | 4 | 0x06 | DBIDResp | 已定义 |
| CHI | RSP | 4 | 4 | 0x03 | RetryAck | 已定义 |
| CHI | RSP | 5 | 4 | 0x07 | PCrdGrant | 已定义 |
| CHI | RSP | 6 | 4 | 0x08 | ReadReceipt | 已定义 |
| CHI | RSP | 7 | 4 | 0x01 | SnpResp | 已定义 |
| CHI | RSP | 8 | 4 | 0x0B | RespSepData | 已定义 |
| CHI | RSP | 9 | 4 | 0x0E | DBIDRespOrd | 已定义 |
| CHI | SNP | 0 | 4 | 0x01 | SnpShared | 已定义 |
| CHI | SNP | 1 | 4 | 0x02 | SnpClean | 已定义 |
| CHI | SNP | 2 | 4 | 0x03 | SnpOnce | 已定义 |
| CHI | SNP | 3 | 4 | 0x04 | SnpNotSharedDirty | 已定义 |
| CHI | SNP | 4 | 4 | 0x07 | SnpUnique | 已定义 |
| CHI | SNP | 5 | 4 | 0x08 | SnpCleanShared | 已定义 |
| CHI | SNP | 6 | 4 | 0x09 | SnpCleanInvalid | 已定义 |
| CHI | SNP | 7 | 4 | 0x0A | SnpMakeInvalid | 已定义 |
| CHI | SNP | 8 | 4 | 0x10 | SnpQuery | 已定义 |
| CHI | SNP | 9 | 4 | 0x11 | SnpSharedFwd | 已定义 |
| CHI | SNP | 10 | 4 | 0x12 | SnpCleanFwd | 已定义 |
| CHI | SNP | 11 | 4 | 0x13 | SnpOnceFwd | 已定义 |
| CHI | SNP | 12 | 4 | 0x14 | SnpNotSharedDirtyFwd | 已定义 |
| CHI | SNP | 13 | 4 | 0x17 | SnpUniqueFwd | 已定义 |
| CHI | DAT | 0 | 4 | 0x04 | CompData | 已定义 |
| CHI | DAT | 1 | 4 | 0x01 | SnpRespData | 已定义 |
| CHI | DAT | 2 | 4 | 0x02 | CopyBackWrData | 已定义 |
| CHI | DAT | 3 | 4 | 0x03 | NonCopyBackWrData | 已定义 |
| CHI | DAT | 4 | 4 | 0x05 | SnpRespDataPtl | 已定义 |
| CHI | DAT | 5 | 4 | 0x06 | SnpRespDataFwded | 已定义 |
| CHI | DAT | 6 | 4 | 0x0B | DataSepResp | 已定义 |
| CHI | DAT | 7 | 4 | 0x0C | NCBWrDataCompAck | 已定义 |
| CHI | DAT | 8 | 4 | 0x07 | WriteDataCancel | 已定义 |
