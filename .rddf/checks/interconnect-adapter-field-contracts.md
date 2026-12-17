---
scope: 通用互连层各协议适配器的逐字段处置（转接 / tie / 生成 / 拒收 / 扩展头）与捕获测试绑定
rule: capability `generic-interconnect-contract` 的适配器字段契约（ADR-093 D2）；不允许未登记字段默默接常量
evidence: probe:scripts/verify_interconnect_field_contracts.sh
---

# 通用互连适配器字段契约登记表

> schema：`适配器/组件 | 协议 | 端口字段 | 方向 | 处置 | 值 | 原因 | 错处置后果 | 捕获测试名 | 失效条件`
> 处置枚举：转接 / tie / 生成 / 拒收 / 扩展头。
> 每条 tie MUST 绑定捕获测试名；改错 tie 的变异 MUST 使对应捕获测试转红（禁止抽样）。
> 本表按实施子批（P0b/P0c/P0d/P1）逐协议登记；未实施的协议不建占位行/占位适配器文件。

| 适配器/组件 | 协议 | 端口字段 | 方向 | 处置 | 值 | 原因 | 错处置后果 | 捕获测试名 | 失效条件 |
|---|---|---|---|---|---|---|---|---|---|
| PilotMemAdapter.master | pilot_mem | rd_req.burst（rd_cmd 无 burst 字段） | in | tie | 0（INCR） | 协议无 burst 概念；canonical 要求固定枚举 | 错 tie 为 WRAP/2 ⇒ slave rd_cmd_kind != 0 被观测 | pilot_mem - read path mapped | 协议新增 burst 字段时改转接 |
| PilotMemAdapter.master | pilot_mem | wr_addr.burst（wr_cmd 无 burst 字段） | in | tie | 0（INCR） | 协议无 burst 概念；canonical 要求固定枚举 | 错 tie 为 2 ⇒ slave wr_cmd_kind != 0 被观测 | pilot_mem - W-before-AW skid depth 1 table | 协议新增 burst 字段时改转接 |
| Axi4StreamAdapter.sink | axi4_stream | stream_link.keep（HAS_KEEP=false） | in | tie | all-ones（SW 位） | 可选 sideband 缺省 | 错 tie 0 ⇒ dbg_keep != 0xF | axi4_stream - pass-through handshake/backpressure/TLAST + sideband defaults | HAS_KEEP=true 时改转接 |
| Axi4StreamAdapter.sink | axi4_stream | stream_link.strb（HAS_STRB=false） | in | tie | all-ones（SW 位） | 可选 sideband 缺省 | 错 tie 0 ⇒ dbg_strb != 0xF | axi4_stream - pass-through handshake/backpressure/TLAST + sideband defaults | HAS_STRB=true 时改转接 |
| Axi4StreamAdapter.sink | axi4_stream | stream_link.user（HAS_USER=false） | in | tie | 0 | 可选 sideband 缺省 | 错 tie 1 ⇒ dbg_user != 0 | axi4_stream - pass-through handshake/backpressure/TLAST + sideband defaults | HAS_USER=true 时改转接 |
| PilotNocAdapter | pilot_noc | ch0_extra（ExtraHeader.sentinel） | in/out | 扩展头 | 8 位哨兵逐位透传 | 自定义协议扩展头（Core 零感知，仅 L2 映射） | 错接/翻转哨兵位 ⇒ slave ch0_extra 不匹配 | pilot_noc - ExtraHeader sentinel under backpressure/multibeat | 扩展头宽度/字段变更须同步字段契约表 |
