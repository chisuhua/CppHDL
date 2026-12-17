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

## 枚举编码 / 保留位汇总

| enum | width | defined | reserved | note |
|---|---|---|---|---|
| opcode | 4 | 0=Get, 1=PutFull, 2=PutPartial, 3=Hint, 4=Arithmetic, 5=Logical | 6..15 | 首期仅 Get/PutFull/PutPartial 实现；其余保留 |
| resp | 3 | 0=Okay, 1=ExOkay, 2=SlaveErr, 3=DecErr, 4=Retry, 5=Denied | 6..7 | `corrupt` 为独立 1 位 |
| burst | 2 | 0=INCR, 1=FIXED | 2=WRAP（编译期拒收）, 3 | 首期仅 INCR/FIXED |
