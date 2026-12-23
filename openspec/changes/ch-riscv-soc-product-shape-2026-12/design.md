# Design —— `ch-riscv-soc-product-shape-2026-12`

> **权威层级**：ADR-099（Accepted · 2026-12-23）**D4**（片上设备库 · 事务契约 · 编译期守卫 ·
> 依赖方向）与 **D7 ③⑥⑨⑩⑪⑰** 为**决策权威**；`.rddf/improvements/ch-riscv-soc-product-shape-2026-12.md`
> 的「架构依据 / metis 结论」为**实施前置**（已钉死，builder 不重开）。本文件把已钉死的决策
> 展开成**可实现的形态**（端口面 / 存储模型 / 状态机 / 寄存器策略模型 / 寄存器表 / 判据矩阵），
> 不改任何决策。

## 1. 交付物与依赖方向

| 文件 | 职责 |
|---|---|
| `include/ch-dev/ch_dev_common.h` | 内部公共头（库内互 include · 不计入 example-only 豁免）：`ilog2` / 窗口助手 / 编译期守卫 `ch_dev_*` 助手 / `RegAccess` / `RegEntry` / `ChRegSpec` / `ChDevBasicRegSpec` |
| `include/ch-dev/ch_mem_mapped_ram_slave.h` | `ChMemMappedRamSlave<AW,IDW,DW,SW,Words,WindowBase,WindowSize>` |
| `include/ch-dev/ch_mem_mapped_reg_block.h` | `ChMemMappedRegBlock<AW,IDW,DW,SW,RegSpec>` |
| `include/ch-dev/AGENTS.md` | 局部权威：边界 / 端口方向表 / 请求支持集 / 复位边界 / `wr_obs` 语义 / direct 写并发禁止 / 4 字节银行 / 字节序 / 字段契约表指针 |

- namespace `ch::ch_dev`（`ch-dev` = ch-**device** · ADR-099 D4）。
- **依赖方向（只允许）**：`include/interconnect/canonical/**` · `include/interconnect/window_desc.h` ·
  `include/core/**` · `include/chlib/**` · `include/bundle/**` · `include/utils/**`。
- **禁止**：`cpu/**` · `ch-cpu/**` · `ch-cache/**` · `axi4/**` · `interconnect/proto/**` ·
  `include/interconnect.h` 聚合头；字节道 helper **独立实现**（语义同型于 `include/axi4/byte_lane.h`
  但不依赖它）。**反向同守**：`include/ch-cpu/**` 与 `include/ch-cache/**` MUST NOT include `ch-dev/**`。
- **不含 SoC 专属语义**：tohost 命中判定 / 装载窗口 / `prog_*` 根端口属装配层（`examples/ch-riscv-soc-common/`）。

## 2. 端口面

### 2.1 `ChMemMappedRamSlave`

| 端口 | 类型 | 方向 | 说明 |
|---|---|---|---|
| `rst_n` | `ch_in<ch_bool>` | 根级 | 同步复位（低有效）；清控制状态，**不清 4 字节银行** |
| `up` | `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>` | 从端侧 | 收请求 / 发响应（`rd_req_*` in · `rd_beat_*` out · `wr_addr_*` in · `wr_beat_*` in · `wr_resp_*` out） |
| `direct_we` / `direct_addr` / `direct_data` | `ch_in<ch_bool>` / `ch_in<ch_uint<AW>>` / `ch_in<ch_uint<DW>>` | 根级 | 直接写口（绝对字节地址 · 4B 对齐 · 单拍脉冲） |
| `wr_obs_valid` / `wr_obs_addr` / `wr_obs_data` | `ch_out<ch_bool>` / `ch_out<ch_uint<AW>>` / `ch_out<ch_uint<DW>>` | 根级 | 总线写提交观测（单拍脉冲 · 绝对字节地址） |

### 2.2 `ChMemMappedRegBlock`

| 端口 | 类型 | 方向 | 说明 |
|---|---|---|---|
| `rst_n` | `ch_in<ch_bool>` | 根级 | 同步复位；清控制状态 + 寄存器复位到 `RegEntry::reset` + 清副作用计数 |
| `up` | `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>` | 从端侧 | 同型 canonical 从端侧接口 |
| `rd_se_valid` / `rd_se_addr` / `rd_se_count` | `ch_out<ch_bool>` / `ch_out<ch_uint<AW>>` / `ch_out<ch_uint<32>>` | 根级 | 读副作用脉冲（单拍）+ 地址 + 累计计数 |
| `wr_se_valid` / `wr_se_addr` / `wr_se_count` | `ch_out<ch_bool>` / `ch_out<ch_uint<AW>>` / `ch_out<ch_uint<32>>` | 根级 | 写副作用脉冲（单拍）+ 地址 + 累计计数 |

- 全部 `ch_out` **无条件驱动**（空闲路径亦有确定值）。
- 端口名与标识符逐字相同；嵌套 Ports 以 `up_` 前缀具名（同 `ChStream*Cache`）。

## 3. 存储模型（RAM slave · 4 字节银行）

| 量 | 值 / 公式 |
|---|---|
| 宽度 | `DW == 32 && SW == 4`（token `ch_dev_width_violation`） |
| 银行 | 4 × `ch_mem<ch_uint<8>, Words>`（`bank0..bank3`） |
| bank *i* | 每字第 *i* 个字节（小端 · byte0 = 最低地址） |
| 字行 | 窗口内字地址 = `addr[AW-1:2]`；相对字索引 = `addr[log2(WindowSize)-1:2]`（`kWordBits = log2(Words)`） |
| 字节序 | **小端**：`addr[1:0]` 为字的字节偏移；与 canonical `wstrb` 的「bit i ↔ byte i」一致 |
| 读 | 4 银行**并行 `sread`**（1 拍）→ 4 字节拼接成字（**读恒为全字** · 首期窄读 ⇒ `SlaveErr`） |
| 写 | 按 `wstrb[i]` 选银行写；`wstrb[i]==0` 的银行**不写**（`enable=0`）⇒ **无 RMW** · 邻字节天然保持 |
| 容量-窗口一致 | `Words * (DW/8) == WindowSize`（token `ch_dev_capacity_violation`） |
| 窗口合法 | `WindowBase` 按 `WindowSize` 对齐 · `WindowSize` 为 2 的幂 · `WindowBase + WindowSize ≤ 2^AW`（token `ch_dev_window_violation`） |

- **direct 写**与总线写共用每银行**单写口**（`enable`/地址/数据 mux）；同拍同址并发 ⇒
  **行为未定义 · 调用方 MUST NOT 依赖**（ADR-099 D4）⇒ 由 SoC 装配层保证不重叠（装载仅 `rst_n == 0`）。
- direct 写不受 `rst_n` 影响（复位期间仍可写）；direct 写**不产生** `wr_obs_*`。

## 4. 状态机（RAM slave · 合计单 outstanding）

状态编码（3 bit）：`kIdle=0` · `kRd=1` · `kRdErr=2` · `kWrBeat=3` · `kWrResp=4` ·
`kWrErrDrain=5` · `kWrErrResp=6`。

| 状态 | 含义 | 出口 |
|---|---|---|
| `kIdle` | 无在途事务 | 读/写请求接受（**读优先**：同拍同时 valid 时先接读） |
| `kRd` | 合法读应答（1 beat · `Okay`） | `rd_beat_valid & rd_beat_ready` ⇒ `kIdle`（反压下保持 valid+payload） |
| `kRdErr` | 非法读应答（`len+1` 拍 · `SlaveErr`） | 末拍（`rem == 0`）handshake ⇒ `kIdle`；否则 `rem--` |
| `kWrBeat` | 等合法写的数据拍 | `wr_beat` handshake：`last == 1` ⇒ 提交写 ⇒ `kWrResp`；`last != 1` ⇒ 不提交 ⇒ `kWrErrDrain` |
| `kWrResp` | 合法写应答（保持型 `Okay`） | `wr_resp_valid & wr_resp_ready` ⇒ `kIdle` |
| `kWrErrDrain` | 非法写排空 `wr_beat` 至 `last` | `wr_beat_valid & wr_beat_ready & last` ⇒ `kWrErrResp` |
| `kWrErrResp` | 非法写应答（保持型 `SlaveErr`） | `wr_resp_valid & wr_resp_ready` ⇒ `kIdle` |

**请求合法性（设备侧 · 窗口内/外统一显式判定）**：

- 读合法 = `in_window` ∧ `aligned` (`addr[1:0]==0`) ∧ `opcode==Get` ∧ `size==log2(DW/8)==2` ∧
  `len==0` ∧ `burst==INCR`。
- 写合法（地址面）= `in_window` ∧ `aligned` ∧ `opcode∈{PutFull,PutPartial}` ∧ `size==2` ∧
  `len==0` ∧ `burst==INCR`；数据拍另要求 `last==1`。
- 合法 ⇒ 正常应答；**其余**（含窗口外地址 · 未对齐 · 非法 `size/len/burst/opcode` · `last!=1`）⇒
  显式 `SlaveErr`（**禁止低位截断别名**）：读 = `len+1` 拍 + 末拍 `last=1` + id 回显；写 = 排空
  `wr_beat` 至 `last` 后保持型 `wr_resp` `SlaveErr` + id 回显。
- **读延迟 = 1 拍**：接受拍把当前请求的相对字索引喂给 4 银行 `sread`，下一拍（`kRd`）输出拼接字。
- **写提交**：合法数据拍 handshake 的沿上按 `wstrb` 写 4 银行（沿上提交）。
- **反压保持**：`rd_beat_valid` / `wr_resp_valid` 由状态组合驱动（不依赖 `ready`）；`ready=0` 时
  payload 来源（锁存 id / 银行稳定输出 / `wr_resp` 锁存）不变 ⇒ 保持 `valid + payload`。
- **合计单 outstanding**：非 `kIdle` 时 `rd_req_ready = 0` 且 `wr_addr_ready = 0`（含另一方向与
  同方向第二笔）；回到 `kIdle` 后 `ready` 恢复可见。

**`wr_obs_*` 语义（钉死）**：

- `wr_obs_valid` = **提交拍（沿）寄存的单拍脉冲**；`wr_obs_addr` = 绝对字节地址（= 当次写地址）；
  `wr_obs_data` = 写数据整字。
- 仅「**已接受且已提交**」的合法写产生；非法写 / `SlaveErr` 写 **不产生**；`wstrb == 0` 的合法写
  **产生**（算已接受写）；direct 写 **不产生**。

**复位边界（钉死）**：`rst_n == 0` ⇒ 状态回 `kIdle`、全部锁存 / 待应答寄存器清零、
`rd_beat_valid = 0` / `wr_resp_valid = 0` / `wr_obs_valid = 0`；**4 个字节银行内容保持**（`ch_mem` 无复位）
且 direct 写在复位期间仍生效。

## 5. 寄存器块策略模型（`ChMemMappedRegBlock`）

### 5.1 `ChRegSpec` 策略类型（`ch_dev_common.h`）

```cpp
enum class RegAccess { RO, RW, W1C };
template <unsigned OFFSET, unsigned WIDTH, uint64_t RESET, RegAccess ACCESS,
          bool READ_SIDE_EFFECT = false, bool WRITE_SIDE_EFFECT = false>
struct RegEntry;
template <uint64_t WINDOW_BASE, unsigned WINDOW_SIZE, typename... Entries>
struct ChRegSpec { using entries = std::tuple<Entries...>; static constexpr WindowDesc window{...}; };
```

- 编译期守卫 `ch_dev_regspec_violation`：全部 `RegEntry::offset` 4B 对齐且两两不重叠；
  `ch_dev_window_violation`：RegSpec 窗口合法且落入 `AW`。
- `ChDevBasicRegSpec<WINDOW_BASE, WINDOW_SIZE>` = 四个 32-bit RW 寄存器（offset `0x00/0x04/0x08/0x0C`；
  对应示例语义 `src_addr`/`dst_addr`/`length`/`status`，**组件不绑定 DMA 语义**；`status` 带写副作用）。

### 5.2 组件行为

- 地址译码：`in_window` + `aligned` 后再与各 `RegEntry::offset` 比对；**无命中** ⇒ 非法偏移 ⇒ `SlaveErr`。
- RO：写不改值；响应仍 `Okay`。
- RW：按 `wstrb` 字节道合并后按 `WIDTH` 掩码（保留位忽略、读回 0）。
- W1C：写 1 清位、写 0 保持（仅 `wstrb` 使能的字节道生效）。
- **读副作用**（`RegEntry::read_side_effect`）：触发时点 = 该次读的 **`rd_req` 握手成功拍**
  （`rd_req_valid & rd_req_ready`）；重复读每次各触发一次；`rst_n == 0` 期间不接受读 ⇒ 不触发。
  观测 = `rd_se_valid` 单拍脉冲 + `rd_se_addr` + `rd_se_count` 累计计数。
- **写副作用**（`RegEntry::write_side_effect`）：触发时点 = 该次写的**提交拍**（合法 `wr_beat`
  `handshake` 且 `last==1`）；`wstrb == 0` 的写**不触发**；非法写 / 错误应答不触发。
  观测 = `wr_se_valid` 单拍脉冲 + `wr_se_addr` + `wr_se_count` 累计计数。
- 复位：`kIdle` + 全部寄存器恢复 `RegEntry::reset & mask` + 副作用计数清零。
- 读/写响应形状与错误分层同 RAM slave（`kRd` / `kRdErr` / `kWrBeat` / `kWrResp` /
  `kWrErrDrain` / `kWrErrResp`）。

## 6. 编译期守卫（固定 token ↔ 约束）

| 约束类 | 断言 | 固定 token |
|---|---|---|
| 宽度 | `DW == 32 && SW == 4`（RAM + RegBlock） | `ch_dev_width_violation` |
| 容量-窗口一致 | `Words * (DW/8) == WindowSize`（RAM） | `ch_dev_capacity_violation` |
| 窗口合法性 | `WindowBase` 按 `WindowSize` 对齐 · `WindowSize` 2 的幂 · `WindowBase+WindowSize ≤ 2^AW` | `ch_dev_window_violation` |
| 寄存器表 | `RegSpec` 偏移 4B 对齐且互不重叠 | `ch_dev_regspec_violation` |

⇒ 每类配**负例 TU + 正例对照**（`tests/compile_fail/ch_dev_*` ⇒ ctest `base` 目标）。

## 7. 判据矩阵（`tests/test_ch_dev.cpp` · 双后端 `verilator_e2e`）

> 手推期望（禁抄仿真输出）。核心判据走 `DUAL_BACKEND_TEST_PAIR`；单后端辅助（编译期 / 计数）不占 pair。

| AC | 用例要点 |
|---|---|
| A2 读/写基础 | 读 1 拍（接受后下一拍 `rd_beat_valid=1` · 1 beat `last=1` · id 回显）；写沿上提交 |
| A2 wstrb | 部分写后邻字节保持（4 银行选择判别力）；`wstrb == 0` ⇒ 值不变 · `Okay` · 仍产生 `wr_obs` |
| A2 direct | 写入可被总线读到；`rst_n=0` 期间 direct 写仍生效；direct 窗口外 / 未对齐无效果且无 `wr_obs`；direct 不产生 `wr_obs` |
| A2 wr_obs | 地址 + 数据 + 提交拍脉冲；非法写 / 错误应答不产生 |
| A2 反压 | `rd_beat` / `wr_resp` ready 拉低 ≥2 拍保持 `valid` + payload |
| A2 单 outstanding | I 读在途 ⇒ D 写 `ready=0`；D 写在途 ⇒ I 读 `ready=0`；同方向第二笔 `ready=0`；完成后 `ready` 恢复 |
| A2 错误分层 | 不支持 opcode ⇒ Core `DecErr` 且设备侧请求/提交计数不变（Core+设备装配 harness）；非法 `size/len/burst` ⇒ 设备 `SlaveErr`（读 `len+1` 拍 · 末拍 `last=1` · id 回显；写排空 `wr_beat` 至 `last` + 保持型 `wr_resp` + id 回显）；窗口外别名反例（`WindowBase+WindowSize+k` 与低位截断会落回窗口内者）⇒ 显式失败且不命中窗口内地址 |
| A2 复位 | `rst_n=0` ⇒ 控制状态清空 · `rd_beat_valid`/`wr_resp_valid=0` · 字节银行内容保持 |
| A3 RegBlock | 偏移映射 / 复位值；RO / RW / W1C（写 1 清 · 写 0 保持）；RO 写不变且 `Okay`；保留位写忽略读 0；非法偏移 ⇒ `SlaveErr`；`src_addr`/`dst_addr`/`length`/`status` 读写；读副作用（握手拍 / 重复读 / 复位期间不触发）；写副作用（提交拍；`wstrb==0` 不触发）；`write_side_effect` 计数可观测 |
| A4 | 4 类约束各 1 负例 TU + 1 正例对照 |
| A5 | 登记面同步（见 §8） |
| A6 | 文档 / ADR-098 Amends ①⑦ dated / ADR-092..097 零 diff |
| A7 | 双后端 + 计数锚点 |
| A8 | 全量构建 0 error/0 warning + ctest 全绿 + 改动护栏 `--self-test` 绿 |

**Core+设备 harness（仅 A2 错误分层用例）**：组件内实例化
`MemMappedCore<1,1,32,4,32,4,Map>` + `ChMemMappedRamSlave`（`ch_module` 连线），并在 harness
内以 `ch_reg<ch_uint<32>>` 统计设备侧 `up.rd_req_valid&ready` / `up.wr_addr_valid&ready` 握手次数
（暴露为根输出）；发送 `opcode` 不在默认掩码的读 ⇒ 断言 Core 回 `DecErr` 且两计数不变。

## 8. 护栏 / 登记对应（D7 ③⑥⑨⑩⑪⑰ + Amends ①⑦）

| 义务 | 载体 |
|---|---|
| 零禁止依赖（正反向 + `.d` 闭包 + 正反例投毒） | `scripts/verify_ch_dev_no_forbidden_dep.sh`（主 + `--self-test`）⇒ `ci.yml` · `.rddf/checks/guard-reachability.md` · 根 `AGENTS.md §护栏索引` |
| example-only 豁免 | `.rddf/checks/example-only-headers.tsv` 增 `include/ch-dev/ch_mem_mapped_ram_slave.h` 与 `include/ch-dev/ch_mem_mapped_reg_block.h`（内部 `ch_dev_common.h` 有库侧消费者 ⇒ 不登记）· `scripts/verify_example_only_headers.sh` `EXPECTED` 44 → **46** |
| 字段契约 | `.rddf/checks/interconnect-adapter-field-contracts.md` 增 `core:ch_dev` 行（10 列全非空 + 捕获测试名 + 改错必红变异）；`scripts/lib/interconnect_field_contracts.py` 扫描面扩 `tests/test_ch_dev*.cpp` + `--self-test` |
| `rst_n` 必需端口 | `.rddf/checks/input-port-required-registry.md` 增 `ChMemMappedRamSlave` / `ChMemMappedRegBlock` 行 + 用例指针 |
| 计数锚点 | 根 `AGENTS.md` `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` |
| 文档 | `include/ch-dev/AGENTS.md` · `include/AGENTS.md` 目录说明 · `docs/architecture/generic-interconnect-architecture.md` §2 + Primary ADRs |
| ADR dated | `docs/adr/ADR-098-*.md` **Amends ① 与 ⑦**（含实质变更者不标「无决策变更」） |

## 9. 已知边界

- 首期只支持单拍全字（`size == 2` · `len == 0` · `burst == INCR`）；窄读 / burst ⇒ `SlaveErr`。
- `ch-dev` 不含 tohost / 装载窗口语义（装配层）。
- direct 写 × 总线写同拍同址 = 未定义（调用方不得依赖）。
