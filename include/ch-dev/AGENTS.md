# include/ch-dev — 片上从端设备库（ADR-099 D4）

独立、协议无关、SoC 无关的 canonical MemMapped 从端设备库（namespace `ch::ch_dev`）：
`ChMemMappedRamSlave`（4 字节银行 RAM 从端）与 `ChMemMappedRegBlock`（`RegSpec` 驱动寄存器块）。

- 设计权威：`docs/adr/ADR-099-ch-riscv-soc-product-shape-and-onchip-devices.md` D4 / D7 ③⑥⑨⑩⑪⑰
- 实施形态：`openspec/changes/archive/2026-12-24-ch-riscv-soc-product-shape-2026-12/design.md`（§3 存储 / §4 FSM / §5 寄存器模型）
- 常驻护栏：`scripts/verify_ch_dev_no_forbidden_dep.sh`（零禁止依赖 · 正反向 + `.d` 闭包 + `--self-test`）
- 判据用例：`tests/test_ch_dev.cpp`（双后端 · 手推期望）+ `tests/compile_fail/ch_dev_*`（4 负例 + 正例对照）

## 边界

- **只允许依赖**：`include/interconnect/canonical/**` · `include/interconnect/window_desc.h` ·
  `include/core/**` · `include/chlib/**` · `include/bundle/**` · `include/utils/**`。
- **禁止 include**：`cpu/**` · `ch-cpu/**` · `ch-cache/**` · `axi4/**` ·
  `interconnect/proto/**` · `include/interconnect.h` 聚合头。
- **反向同守**：`include/ch-cpu/**` 与 `include/ch-cache/**` MUST NOT include `ch-dev/**`。
- **不含 SoC 专属语义**：tohost 命中判定 / 装载窗口 / `prog_*` 根端口属装配层
  （`examples/ch-riscv-soc-common/`）。

## 文件

| 文件 | 职责 |
|---|---|
| `ch_dev_common.h` | 内部公共头（库内互 include · 不计 example-only 豁免）：几何/窗口助手 + `RegAccess` / `RegEntry` / `ChRegSpec` / `ChDevBasicRegSpec` |
| `ch_mem_mapped_ram_slave.h` | `ChMemMappedRamSlave<AW,IDW,DW,SW,Words,WindowBase,WindowSize>` |
| `ch_mem_mapped_reg_block.h` | `ChMemMappedRegBlock<AW,IDW,DW,SW,RegSpec>` |

## 端口方向表

### RAM 从端

| 端口 | 方向 | 说明 |
|---|---|---|
| `rst_n` | `ch_in<ch_bool>`（根级） | 同步复位（低有效） |
| `up` = `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>` | 从端侧 | 收请求 / 发响应（`rd_req_*` in · `rd_beat_*` out · `wr_addr_*` in · `wr_beat_*` in · `wr_resp_*` out） |
| `direct_we` / `direct_addr` / `direct_data` | 根级 in | 直接写口（绝对字节地址 · 4B 对齐 · 单拍脉冲 · 不受 `rst_n` 影响） |
| `wr_obs_valid` / `wr_obs_addr` / `wr_obs_data` | 根级 out | 总线写提交观测（单拍脉冲 · 绝对字节地址） |

### 寄存器块

| 端口 | 方向 | 说明 |
|---|---|---|
| `rst_n` | `ch_in<ch_bool>`（根级） | 同步复位（低有效） |
| `up` | 从端侧 | 同上（canonical 从端侧接口） |
| `rd_se_valid` / `rd_se_addr` / `rd_se_count` | 根级 out | 读副作用脉冲 + 地址 + 累计计数 |
| `wr_se_valid` / `wr_se_addr` / `wr_se_count` | 根级 out | 写副作用脉冲 + 地址 + 累计计数 |

## 4 字节银行 / 字节序

- 存储 = 4 × `ch_mem<ch_uint<8>, Words>`（bank0..bank3）；**bank i = 每字第 i 字节**。
- **字节序 = 小端**：`addr[1:0]` 为字节偏移；`wstrb` bit i ↔ byte i。
- 字行 = `addr[AW-1:2]`；相对字索引 = `addr[log2(WindowSize)-1:2]`。
- 读 = 4 银行**并行 `sread`**（读 1 拍 · 读恒为全字 · 首期窄读 ⇒ `SlaveErr`）；写 = 按 `wstrb[i]` 选银行
  （`enable=0` 的银行不写）⇒ **无 RMW** · 邻字节天然保持。

## 请求支持集

`opcode ∈ {Get, PutFull, PutPartial}` · `size == log2(DW/8) == 2` · `len == 0` · `burst == INCR` ·
`last == 1` · 窗口内且 4B 对齐（寄存器块另需命中某 `RegEntry::offset`）。**其余** ⇒ 显式失败：
读 = `len+1` 拍 `SlaveErr`（末拍 `last=1` · id 回显 · data=0）；写 = 排空 `wr_beat` 至 `last` 后
保持型 `wr_resp` `SlaveErr`（id 回显）。**禁止低位截断别名**（窗口外地址 MUST 显式失败）。

## `wr_obs` 语义

- `wr_obs_valid` = **总线写提交拍**寄存的单拍脉冲；`wr_obs_addr` = 绝对字节地址；
  `wr_obs_data` = 该次写数据整字。
- **仅「已接受且已提交」的合法总线写**产生；非法写 / 错误应答的写 **不产生**；
  `wstrb == 0` 的合法写 **产生**（算已接受写）；**direct 写不产生**（⇒ 装载不误触发 tohost）。

## 复位边界

- `rst_n == 0` ⇒ 清空**控制状态**（FSM 回 `kIdle` · 全部锁存 / 待应答寄存器清零 ·
  `rd_beat_valid` / `wr_resp_valid` / `wr_obs_valid` = 0；寄存器块另恢复 `RegEntry::reset` 与
  清副作用计数）。
- **4 个字节银行内容保持**（`ch_mem` 无复位）；**direct 写在复位期间仍生效**。

## direct 写并发禁止

- `direct_*` 写口 × 总线写：**同一拍写同一地址 = 行为未定义，调用方 MUST NOT 依赖**
  （4 银行写口 mux 取 direct 优先，仅为确定输出；不承诺任何并发结果）。
- **SoC 装配层 MUST 保证二者不重叠**（装载仅在 `rst_n == 0`；`rst_n == 1` 时 `prog_we` 无效果）。

## 寄存器访问属性 / 副作用时点

- `RO`：写不改值 · 响应仍 `Okay`。`RW`：按 `wstrb` 字节道合并后按 `width` 掩码。
  `W1C`：写 1 清位 · 写 0 保持。保留位：写忽略 · 读 0。
- 读副作用（`RegEntry::read_side_effect`）：触发时点 = 该次读的 **`rd_req` 握手成功拍**；
  重复读每次各触发一次；`rst_n == 0` 期间不接受读 ⇒ 不触发。
- 写副作用（`RegEntry::write_side_effect`）：触发时点 = 该次写的**提交拍**；`wstrb == 0` 的写不触发。

## 字段契约表

逐字段处置登记在 `.rddf/checks/interconnect-adapter-field-contracts.md` 的 **`core:ch_dev`** 行
（10 列全非空 + 捕获测试名）。`scripts/lib/interconnect_field_contracts.py` 扫描面含
`tests/test_ch_dev*.cpp`。

## 护栏 / 登记对应

| 义务 | 载体 |
|---|---|
| 零禁止依赖（正反向 + `.d` 闭包 + 正反例投毒） | `scripts/verify_ch_dev_no_forbidden_dep.sh`（主 + `--self-test`）⇒ `ci.yml` · `.rddf/checks/guard-reachability.md` · 根 `AGENTS.md §护栏索引` |
| example-only 豁免 | `.rddf/checks/example-only-headers.tsv` + `scripts/verify_example_only_headers.sh` `EXPECTED` |
| 字段契约 | `.rddf/checks/interconnect-adapter-field-contracts.md`（`core:ch_dev`）+ `scripts/lib/interconnect_field_contracts.py` |
| `rst_n` 必需端口 | `.rddf/checks/input-port-required-registry.md`（`ChMemMappedRamSlave` / `ChMemMappedRegBlock` 行） |
| 计数锚点 | 根 `AGENTS.md` 的 `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` |
