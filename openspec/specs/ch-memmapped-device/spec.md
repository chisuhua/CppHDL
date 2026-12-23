# ch-memmapped-device Specification

## Purpose

定义 canonical MemMapped 家族**从端侧**片上设备库（`include/ch-dev/` · namespace `ch::ch_dev`）的契约 —— 提供与 `ch-cpu`（主端）/ `ch-cache`（cache）对称的第三类可复用 IP 库：协议无关、SoC 无关的片上 RAM 从端与寄存器块从端。

- **覆盖**：① **依赖边界**（只依赖 canonical / `window_desc.h` / core / chlib / bundle / utils，禁止依赖 `cpu/` `ch-cpu/` `ch-cache/` `axi4/` `interconnect/proto/`，反向同守）⇒ ⇒ ② **端口面与编译期守卫**（canonical 从端端口 + 根级 `rst_n`；宽度 / 容量-窗口一致 / 窗口合法性 / 寄存器表以固定诊断 token fail-closed）⇒ ⇒ ③ **事务语义**（4 字节银行无 RMW · 读 1 拍 · 写沿上提交 · 合计单 outstanding · 反压保持 · DecErr/SlaveErr 分层）⇒ ⇒ ④ **direct 写口与 `wr_obs` 写观测语义**（绝对地址 / 4B 对齐 / 不受 `rst_n` 影响 / 仅合法总线写产生观测）⇒ ⇒ ⑤ **寄存器块语义**（RO/RW/W1C / 保留位 / 读副作用握手拍 / 写副作用提交拍且 `wstrb != 0`）。
- **为什么存在**：闭合单芯片形态需要片上从端设备作为承重件（ADR-099 D4）；协议无关的可复用设备库必须与主端库在边界、事务契约与观测语义上统一口径，而不是散落在各 SoC 示例里。
- **边界**：本 capability **只管**设备库自身的语义与边界；**不**管辖 SoC 组合形态（拓扑 / 地址映射 / tohost 装配）⇒ **不**管辖具体协议适配器（L2）⇒ **不**管辖窄读 / 多 outstanding 等后续扩展项。

## Requirements

### Requirement: 片上从端设备库 MUST 独立且保持协议无关的依赖边界

设备库 MUST 位于 `include/ch-dev/`、namespace MUST 为 `ch::ch_dev`，并 MUST 只依赖
`include/interconnect/canonical/**`、`include/interconnect/window_desc.h`、`include/core/**`、
`include/chlib/**`、`include/bundle/**`、`include/utils/**`。库 MUST NOT include `cpu/**`、
`ch-cpu/**`、`ch-cache/**`、`axi4/**`、`interconnect/proto/**` 或 `include/interconnect.h`
聚合头，且 MUST NOT 含任何 SoC 专属语义（tohost 判定 / 装载窗口属装配层）。反向同守：
`include/ch-cpu/**` 与 `include/ch-cache/**` MUST NOT include `ch-dev/**`。依赖边界 MUST 有
常驻护栏（正反向 + `.d` 闭包 + 正反例投毒自证）。

#### Scenario: 禁止依赖 MUST 被常驻护栏拒绝

- **WHEN** `include/ch-dev/**`、`tests/test_ch_dev*.cpp` 或 `tests/compile_fail/ch_dev_*.cpp`
  出现对 `cpu/`、`ch-cpu/`、`ch-cache/`、`axi4/`、`interconnect/proto/` 或 `interconnect.h`
  的 include
- **THEN** 零依赖护栏 MUST 报红
- **AND** `include/ch-cpu/**` 或 `include/ch-cache/**` 出现 `ch-dev/` include 时护栏 MUST 同样报红
- **AND** 装配层同时 include `ch-dev/` 与 `ch-cpu/`、`ch-cache/` MUST 不触发报红

#### Scenario: 压缩依赖闭包 MUST 不含禁止路径

- **WHEN** 设备判据目标（`test_ch_dev`）完成编译产生 `.d` 依赖闭包
- **THEN** 闭包 MUST NOT 含 `include/cpu/`、`include/ch-cpu/`、`include/ch-cache/`、
  `include/axi4/`、`include/interconnect/proto/` 或 `include/interconnect.h`
- **AND** 违规时护栏 MUST 报红

### Requirement: 端口面与编译期守卫 MUST 在模板参数层静态约束

RAM 从端与寄存器块 MUST 复用 `canonical::MemMappedMasterPorts<AW, IDW, DW, SW>` 作为从端侧
端口结构体，复位 `ch_in<ch_bool> rst_n` MUST 为根级端口。全部 `ch_out` MUST 无条件驱动。
宽度（`DW == 32 && SW == 4`）、容量-窗口一致（`Words * (DW/8) == WindowSize`）、窗口合法性
（基线对齐 / 大小为 2 的幂 / 落入地址域）与寄存器表（偏移 4B 对齐且互不重叠）MUST 以固定
诊断 token 在编译期 fail-closed，并且每类约束 MUST 配负例 TU 与正例对照。

#### Scenario: 非法模板参数 MUST 触发固定诊断 token

- **WHEN** 取非法宽度、容量-窗口不一致、非法窗口或重叠/未对齐寄存器表实例化设备
- **THEN** 编译 MUST 失败且诊断 MUST 含 `ch_dev_width_violation`、
  `ch_dev_capacity_violation`、`ch_dev_window_violation` 或 `ch_dev_regspec_violation`
- **AND** 合法参数 MUST 可实例化编译通过（正例对照）

#### Scenario: 端口方向与根级复位 MUST 与 canonical 从端侧一致

- **WHEN** 设备接收一笔规范 MemMapped 请求
- **THEN** 请求面（`rd_req_*` / `wr_addr_*` / `wr_beat_*`）MUST 为输入、应答面（`rd_beat_*` /
  `wr_resp_*`）MUST 为输出，与 `MemMappedMasterPorts` 的方向语义逐字一致
- **AND** `rst_n` MUST 为根级 `ch_in<ch_bool>` 而非 Ports 结构体成员

### Requirement: RAM 从端 MUST 以 4 字节银行实现无 RMW 读写与单 outstanding

RAM 从端 MUST 以 4 个 `ch_mem<ch_uint<8>, Words>` 字节银行存储，bank *i* 存每字第 *i* 字节，
小端字节序，字行 = `addr[AW-1:2]`。读 MUST 复用并行 `sread`（1 拍、读恒为全字）；写 MUST 按
`wstrb[i]` 选银行且 `wstrb == 0` 的银行不写（邻字节天然保持、无 RMW）；`rst_n == 0` MUST 清空
控制状态（含 `rd_beat_valid` / `wr_resp_valid`）而保持字节银行内容。读 / 写合计 MUST 至多
一笔在途（单 outstanding）；正常响应在 `ready == 0` 时 MUST 保持 `valid` + payload；请求合法性
之外的请求（含窗口外别名、未对齐、非法 `size/len/burst/opcode`、`last != 1`）MUST 显式回
`SlaveErr`（读 `len+1` 拍末拍 `last=1` 且 id 回显；写排空 `wr_beat` 至 `last` 后保持型
`wr_resp` 且 id 回显），MUST NOT 静默丢弃或低位截断别名。

#### Scenario: 部分写后邻字节保持且读 1 拍可观测

- **WHEN** 先整字写 `0xAABBCCDD`，再以 `wstrb = 0b0101` 写 `0x11223344`
- **THEN** 读回值 MUST 为 `0xAA22CC44`
- **AND** 读请求接受后下一拍 MUST 给出 1 beat（`last=1` · id 回显 · `resp=Okay`）的拼接字

#### Scenario: 窗口外地址 MUST 显式失败且不得低位截断别名

- **WHEN** 对 `WindowBase + WindowSize + k` 或低位截断后会落回窗口内的窗口外地址发起读/写
- **THEN** 设备 MUST 回 `SlaveErr` 且 MUST NOT 命中窗口内任一地址
- **AND** 被禁止的写 MUST NOT 改变任何字节银行内容、MUST NOT 产生写观测

#### Scenario: 写观测 MUST 只在已提交的总线写上产生

- **WHEN** 一笔合法总线写的数据拍提交
- **THEN** `wr_obs_valid` MUST 给出单拍脉冲，`wr_obs_addr` MUST 为绝对字节地址，
  `wr_obs_data` MUST 为该次写数据整字
- **AND** 非法写 / 错误应答的写 MUST NOT 产生观测
- **AND** `wstrb == 0` 的合法写 MUST 产生观测且不改动存储内容，响应仍 MUST 为 `Okay`

#### Scenario: 直接写口 MUST 不受复位影响且不产生写观测

- **WHEN** `rst_n == 0` 期间以 4B 对齐且落窗口内的地址拉高单拍 `direct_we`
- **THEN** 释放复位后总线读 MUST 读到该写入值
- **AND** direct 写窗口外或未对齐 MUST 无效果
- **AND** direct 写 MUST NOT 产生 `wr_obs_valid` 脉冲

#### Scenario: 合计单 outstanding MUST 挡住另一方向与同方向第二笔

- **WHEN** 任一读或写在途时另一方向或同方向再次发起请求
- **THEN** 对应 `ready` MUST 为 0，直到前一笔完成回到空闲后才恢复

### Requirement: 寄存器块 MUST 由策略类型驱动并显式实现访问属性与副作用时点

寄存器块 MUST 由 `RegSpec` 策略类型提供寄存器表（offset / width / reset / access /
read-side-effect / write-side-effect），组件 MUST NOT 绑定具体外设语义。RO 写 MUST 不改值且
响应 `Okay`；W1C MUST 写 1 清位、写 0 保持；保留位写 MUST 忽略且读 MUST 为 0；无命中偏移 MUST
回 `SlaveErr`。读副作用 MUST 在该次读的握手成功拍触发（重复读每次各触发一次，`rst_n == 0`
期间不触发）；写副作用 MUST 在提交拍触发且 `wstrb == 0` 的写不触发；副作用 MUST 以单拍脉冲 +
累计计数可观测。

#### Scenario: 访问属性与保留位 MUST 被显式区分

- **WHEN** 对 RO / RW / W1C 寄存器与保留位分别读写
- **THEN** RO 写 MUST 保持原值并回 `Okay`；W1C 写 1 MUST 清位、写 0 MUST 保持；保留位写 MUST
  被忽略且读回 MUST 为 0
- **AND** 非法偏移 MUST 回 `SlaveErr`

#### Scenario: 副作用触发时点与复位 MUST 可观测

- **WHEN** 对带读副作用的寄存器重复读，对带写副作用的寄存器以 `wstrb != 0` 与 `wstrb == 0`
  分别写，并在 `rst_n == 0` 期间保持读请求
- **THEN** 每次读握手成功 MUST 各触发一次并累加计数；`rst_n == 0` 期间 MUST NOT 触发
- **AND** 仅提交拍且 `wstrb != 0` 的写 MUST 触发写副作用（`wstrb == 0` MUST NOT 触发）
