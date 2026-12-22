# ch-cache-stream-semantics Specification

## Purpose

本 capability 管辖 stream-native cache 库（`include/ch-cache/**`，namespace `ch::ch_cache`）的
**行为契约** —— 面向通用互连 canonical MemMapped 双边、协议无关、可复用的 `ChStreamDCache`
与只读特化 `ChStreamICache`。

它规定：依赖边界与常驻护栏、端口面与根级复位、编译期宽度/几何/窗口守卫、读命中与整行原子
fill、write-through / write-no-allocate 写策略与写错误失效、窗口外 1:1 旁路、窗口内非法请求
显式失败、复位/流纪律与 stray 排空，以及承载这些契约的字段登记与双后端判据。

它不规定缓存一致性、写回、多 outstanding、乱序、burst fill 与预取，也不替代各协议适配器
（`include/interconnect/proto/**`）或 SoC 顶层装配契约。

## Requirements

### Requirement: stream-native cache 库 MUST 独立且保持协议无关的依赖边界

cache 库 MUST 位于 `include/ch-cache/`、namespace MUST 为 `ch::ch_cache`，并 MUST 只依赖
`include/interconnect/canonical/**`、`include/interconnect/window_desc.h`、`include/core/**`、
`include/chlib/**`、`include/bundle/**`、`include/utils/**`。库 MUST NOT include `cpu/**`、
`ch-cpu/**`、`interconnect/proto/**` 或 `include/interconnect.h` 聚合头，且 MUST NOT include
或复制旧 `include/cpu/cache/**`（该目录冻结）。反向同守：`include/ch-cpu/**` MUST NOT include
`ch-cache/**`（装配 SoC / 示例同时 include 两者合法）。依赖边界 MUST 有常驻护栏（含正反例
投毒自证与 `.d` 闭包检查）。

#### Scenario: 禁止依赖 MUST 被常驻护栏拒绝

- **WHEN** `include/ch-cache/**` 或 `tests/test_ch_cache*.cpp` 出现对 `cpu/`、`ch-cpu/`、
  `interconnect/proto/` 或 `interconnect.h` 的 include
- **THEN** 零依赖护栏 MUST 报红
- **AND** `include/ch-cpu/**` 出现 `ch-cache/` include 时护栏 MUST 同样报红
- **AND** 同一文件同时 include `ch-cache/` 与 `ch-cpu/` 的 SoC/示例 MUST 不触发报红

#### Scenario: 头文件 MUST 自包含且可独立消费

- **WHEN** 单独编译 `ch_cache_config.h` / `ch_stream_d_cache.h` / `ch_stream_i_cache.h`
- **THEN** 三个头 MUST 各自编译通过且无未声明依赖
- **AND** `include/ch-cache/AGENTS.md` MUST 存在并记录边界、端口方向表、策略表、位段公式、
  支持集与复位排空表

### Requirement: 组件端口面 MUST 复用 canonical MemMapped 双边结构体且复位根级声明

cache 组件 MUST 直接复用 `canonical::MemMappedMasterPorts<AW, IDW, DW, SW>`（上游，cache 作
从端）与 `canonical::MemMappedSlavePorts<AW, IDW, DW, SW>`（下游，cache 作主端）作为平铺端口
结构体，MUST NOT 新造平行 bundle 类型。复位端口 `ch_in<ch_bool> rst_n` MUST 为根级端口而非
Ports 结构体成员。全部 `ch_out` MUST 无条件驱动（未命中路径亦给出确定值）。

#### Scenario: 上游请求与下游响应字段 MUST 逐条完成转接或显式生成

- **WHEN** 组件接收一笔窗口内读或写请求
- **THEN** 字段处置 MUST 逐条登记在字段契约表中（转接 / 生成 / tie / 拒收），每条 MUST 绑定
  真实 Catch2 捕获测试名
- **AND** 下游请求标识 MUST 恒为 0（不依赖下游回显标识）
- **AND** 上游响应标识 MUST 由 cache 锁存的上游请求标识回填

#### Scenario: 宽度与几何 MUST 在编译期以固定 token 守卫

- **WHEN** 模板参数取非法宽度、非 2 的幂容量/相联度/行长、写掩码宽度不匹配或窗口非法
- **THEN** 编译 MUST 失败且诊断包含对应的固定守卫 token
  （`ch_cache_width_violation` / `ch_cache_cap_pow2_violation` / `ch_cache_assoc_violation` /
  `ch_cache_line_violation` / `ch_cache_strb_width_violation` / `ch_cache_window_violation`）
- **AND** 合法几何模板 MUST 可实例化编译通过（正例对照）

### Requirement: 读路径 MUST 以事务计数与整行原子提交实现真实缓存语义

窗口内 `Get` 命中 MUST 以 0 笔下游读返回行内所选字；未命中 MUST 以
`BEATS_PER_LINE = LINE_SIZE / (DW/8)` 笔单拍下游读（`opcode=Get`、`size=log2(DW/8)`、`len=0`、
`burst=INCR`、地址自行基址起每字递增）填充整行。填充开始 MUST 将选中 victim 置为无效；整行
MUST 在临时缓冲累计且仅在所有 beat 成功后一次性提交（写标签、写整行、置有效位、翻转替换
指针）。任一拍异常 MUST 中止后续 beat、不提交并保持 victim 无效。替换 MUST 优先无效 way
（way0 优先），两路均有效时使用 1-bit 指针（复位值 0，每次提交后翻转）。

#### Scenario: 冷 miss 与温命中 MUST 以事务计数可区分

- **WHEN** 对冷地址发起窗口内读并完成应答，随后对同址再次发起读
- **THEN** 冷 miss MUST 恰好发出 `BEATS_PER_LINE` 笔下游 `rd_req`，各笔地址、opcode、size、
  len、burst 与 id MUST 与固定编码一致
- **AND** 温命中 MUST 发出 0 笔下游读且返回的数据与阶段 id 一致

#### Scenario: fill 失败 MUST 不提交任何部分行

- **WHEN** fill 的某一拍下游返回非 Okay 状态或损坏标志
- **THEN** cache MUST 停止后续 beat、MUST NOT 提交缓冲数据，且 victim 保持无效
- **AND** 后续同址读 MUST 重新触发一次完整 fill，MUST NOT 温命中旧值或新旧混合行

### Requirement: 写路径 MUST 采用 write-through 且错误时失效命中行

窗口内写（`PutFull` / `PutPartial`）MUST 发一笔下游 `wr_addr`（`len=0`、`burst=INCR`、
`id=0`，opcode 保持上游）与一笔下游 `wr_beat`（数据与 `wstrb` 保持上游、`last=1`），并 MUST
等待下游 `wr_resp` 后原样上送其状态与损坏标志（标识回填锁存值）。仅当 `resp == Okay` 且
`!corrupt` 时写命中行 MUST 按 `wstrb` 合并所选字节道（未选道保持原值）；写 miss MUST NOT
分配或挤占驻留行。写命中遇非 Okay 或损坏 MUST 失效该命中行。

#### Scenario: 写命中合并后读回 MUST 温命中新值

- **WHEN** 对已驻留行内某字发起部分字节道写且下游响应为 Okay 且无损坏
- **THEN** 下游 MUST 恰好看到一笔 `wr_addr` 与一笔 `wr_beat`
- **AND** 随后读回该字 MUST 温命中（0 笔下游读）且未选道保持原值，同行未写字的读回值不变

#### Scenario: 写错误 MUST 使命中行失效

- **WHEN** 写命中遇到下游非 Okay 状态或损坏标志
- **THEN** 上游 MUST 原样收到该错误响应且标识回填
- **AND** 错误后重读同址 MUST 产生新的 fill（MUST NOT 温命中旧值）

#### Scenario: 写 miss MUST NOT 分配

- **WHEN** 对窗口内未驻留地址发起写
- **THEN** 写请求 MUST 照常 write-through 并上送响应
- **AND** cache MUST NOT 因该写填充或挤占任何行（后续读该地址仍产生 fill）

### Requirement: 非法请求与非支持形态 MUST 显式失败而非静默丢弃

窗口内支持集 MUST 为 `opcode ∈ {Get, PutFull, PutPartial}`、`size == log2(DW/8)`、`len == 0`、
`burst == INCR`。窗口内不支持形态的读 MUST 以 `len+1` 拍 `SlaveErr` 应答（末拍 `last=1`、标识
回显）、MUST NOT 发下游读；不支持形态的写 MUST 先排空上游 `wr_beat` 至末拍，再以保持型
`SlaveErr` `wr_resp` 应答（标识回显）、MUST NOT 发下游写。只读 I 腿收到任何写请求 MUST 按同一
写拒收形态处理（排空后保持型 `SlaveErr`、标识回显、零下游写）。

#### Scenario: 非法窗口内请求 MUST 显式失败且零下游事务

- **WHEN** cache 收到窗口内 `len != 0`、`size != log2(DW/8)`、非支持 opcode 或非 INCR 的请求
- **THEN** 请求 MUST 被拒收并按上述失败形态应答（含标识回显与末拍标志）
- **AND** cache MUST 不产生任何下游读或写事务

#### Scenario: I 腿写请求 MUST 被拒收且绝不向下游写

- **WHEN** 只读 cache 实例收到写地址与写数据
- **THEN** cache MUST 收下地址并排空写数据至末拍
- **AND** cache MUST 返回保持型 `SlaveErr` 写响应（标识回显）且 MUST NOT 发出任何下游写

### Requirement: 窗口外请求 MUST 逐字段 1:1 旁路且不改变缓存状态

缓存窗口 MUST 为单个静态 `interconnect::WindowDesc`，并 MUST 在编译期断言其合法、可容纳于
地址宽度且尺寸不小于行长；cache 窗口 MUST 为 fabric 窗口表中某窗口的子集或相等（提供
constexpr 断言助手供装配方使用）。窗口外请求 MUST 透明旁路：请求与响应字段（`addr` 含低两位、
`size`、`opcode`、`id`、`burst`、`len`、`wstrb` 及响应状态/损坏/标识）MUST 逐字保留，MUST NOT
改写或校验；窗口外响应 MUST 原样返回且 MUST NOT 缓存。旁路 MUST NOT 改变任何缓存行或有效位。

#### Scenario: 窗口外读写旁路 MUST 保留非规范字段

- **WHEN** 窗口外地址发起读或写，且请求带非支持集 `size`、低两位非零或非规范字段
- **THEN** 下游 MUST 收到与上游逐字相同的请求字段，且响应 MUST 原样回上游
- **AND** 已有窗口内驻留行在旁路后 MUST 仍温命中（0 笔下游读）

### Requirement: 复位、stray 排空与反压 MUST 保持流纪律

根级 `rst_n = 0` MUST 同步清空状态机、有效位向量、替换指针、填充缓冲与全部锁存字段，且期间
上游读应答与写响应 `valid` MUST 为 0。有效位 MUST 存放在可复位存储（`ch_reg` 位向量）中，
MUST NOT 放进无复位的 `ch_mem`。空闲期间的上下游 stray 响应 MUST 按 `ready` 排空丢弃、MUST
NOT 上送且 MUST NOT 卡死下游。组件 MUST 为单 outstanding（读/写合计至多一笔在途）。反压期间
应答负载 MUST 保持稳定，且 `valid` MUST NOT 组合依赖 `ready`。

#### Scenario: 中途复位 MUST 清空在途与有效位

- **WHEN** fill、旁路或写事务进行中施加 `rst_n = 0`
- **THEN** 状态机、有效位、替换指针与在途锁存 MUST 全部清空，且上游响应 `valid` MUST 为低
- **AND** 复位释放后此前已缓存地址 MUST 产生冷 fill（不得温命中）

#### Scenario: 无在途时 stray 响应 MUST 被排空且不上送

- **WHEN** 空闲状态下下游发来读 beat 或写响应
- **THEN** cache MUST 拉高对应 ready 排空该响应且 MUST NOT 在上游产生任何响应 `valid`

#### Scenario: `valid` MUST 不组合依赖 `ready`

- **WHEN** 检查驱动上游响应 `valid` 的组合扇入节点
- **THEN** 扇入 MUST 不含任何来自 ready 信号的组合依赖（遇寄存器/存储节点停止，输入端口穿透
  其驱动）
- **AND** 反压时响应负载 MUST 逐字段保持不变
