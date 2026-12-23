# ch-riscv-soc-product-shape-2026-12

**ac_sharing**: full
**source_improvement**: ch-riscv-soc-product-shape-2026-12
**siblings**: []

## Why

- **R 形态的承重件缺失**：ADR-099 裁定 ch-riscv SoC = 闭合单芯片（RAM + 寄存器在片内），但仓内**没有任何 canonical MemMapped 从端设备**（事实 ①）⇒ ⇒ **没有这块砖，R 形态无法落地**，3 份 SoC improvement 全部悬空。
- **不是「AXI 从端换个协议就能用」**：L2 适配器一律「canonical 主端 ↔ 协议主端」（朝外），**没有**「canonical 主端 ↔ 协议从端」方向 ⇒ ⇒ `TcmAxiSlave` / `AxiDmaLiteRegs`（AXI 家族）**不可**被 MemMapped fabric 直接复用 ⇒ ⇒ 必须**新写原生 MemMapped 从端**（ADR-099 D4「为什么不用 `AxiDmaLiteRegs` / `TcmAxiSlave`」）。
- **「可复用」是用户的显式诉求**：用户 2026-12-23 提「可复用 IP 块」⇒ ADR-099 把「片上从端设备要可复用」落到**独立顶层库**（而非 `examples/` 侧），并要求**库内不含任何 SoC 专属语义** ⇒ ⇒ 落点是**库**，不是示例。
- **与既有库形态对称**：`ch-cpu`（主端侧）+ `ch-cache`（主端侧 cache）已交付 ⇒ 补上**从端侧**的 `ch-dev` ⇒ 三库对称（主端 / cache / 从端）。

- **ADR-099 D4（权威）**：ch-riscv SoC 的产品形态 = **R**（闭合单芯片 + 1 个对外扩展窗口）⇒ `MemMappedCore<M=2,S=3>` 的 **s0 = 片上 RAM**、**s1 = 片上 MMIO 寄存器块**、**s2 = 对外扩展窗口** ⇒ ⇒ **片上从端设备是 R 形态的承重件**。
- **仓内事实（ADR-099 §1.2 ①）**：**仓内不存在任何 canonical MemMapped 家族的从端设备** —— `MemMappedSlavePorts` 全仓仅 3 处命中（类型定义 + cache 的 `down` + bridge 的 `fabric`，两者都**作主端**）⇒ **无任何组件实现「MemMapped 从端应答」** ⇒ ⇒ 本库是**该能力面的首次实现**。
- **ADR-099 D4 的依赖方向**：只可依赖 `include/interconnect/canonical/**` · `include/interconnect/window_desc.h` · `include/core/**` · `include/chlib/**` · `include/bundle/**` · `include/utils/**` ⇒ 与 `ch-cache`（ADR-098 D1）**同型**，且**不含** `interconnect/proto/**`（⇒ 协议无关）。
- **ADR-099 D4 的事务契约**：正常响应**反压保持** · **合计单 outstanding** · 错误分层（未映射/不支持 `opcode` ⇒ **Core 回 `DecErr` 不到设备**；设备窗口内 size/len/burst 非法 + 非法寄存器偏移 + 窗口外直驱 ⇒ **设备回 `SlaveErr`**）· 首期**只支持单拍全字** · `wr_obs_*` 语义 · 复位边界（控制状态清空 vs 字节银行内容保持）。
- **ADR-099 D4 的存储组织**：**4 字节银行**（4 × `ch_mem<ch_uint<8>, Words>`，bank *i* 存每字第 *i* 字节）+ 拼接 ⇒ 读**仍 1 拍**（4 银行并行 `sread`）· 写按 `wstrb[i]` 选银行 ⇒ **无 RMW** · 邻字节保持天然成立。
- **字节序（钉死 · metis P2-2）**：`bank i` = 每字的第 `i` 个字节（`i` = 0..3）· 字行选择 = `addr[AW-1:2]` · **字节偏移 = `addr[1:0]`** · 字节序 = **小端**（`addr[1:0] == 0` ⇒ 该字最低字节；与 canonical `wstrb` 的「bit i ↔ byte i（byte0 = 最低地址）」口径一致，见 `include/axi4/byte_lane.h` 的同型语义）· **跨字访问（非 4B 对齐）首期不支持**（总线侧 ⇒ `SlaveErr`；direct 侧 ⇒ 无效果）。
- **direct 写口契约（ADR-099 D4 的设备级细化 · metis P0-4）**：`direct_addr` = **绝对字节地址**（与 fabric / canonical **同一地址域**，基准 = `WindowBase`）· **MUST 4 字节对齐** · `direct_we` = **单拍脉冲**（拉高恰一拍 ⇒ 写一次）· **窗口外 / 未对齐 ⇒ 无效果**（不写、不报错、不产生副作用、**不产生 `wr_obs`**）· **不受 `rst_n` 影响**（装载期 `rst_n = 0` 仍可写）· **direct 写不产生 `wr_obs_*`**（`wr_obs` 只描述**总线写** ⇒ tohost 观测只认总线写 ⇒ **装载不误触发 tohost**）⇒ ⇒ 与 ADR-099 D5 的 `prog_*` 口径（绝对字节地址 / 4B 对齐 / 未对齐或窗口外无效果 / 仅 `rst_n == 0` 有效）**逐字一致** ⇒ ⇒ SoC 侧只需把 `prog_*` 接到 `direct_*`，语义无需二次翻译。
- **ADR-098 Amends ②③④⑤⑥ 的落地责任（metis P0-3 · 明确认领，避免悬空）**：**① + ⑦**（落点半句 + D6「允许」清单）由**本 change** 落地（只涉及 `include/ch-dev/**` 的落点与允许面）；**②（D3 拓扑句）+ ③（D2 组装顺序）+ ④（D3/V4 观察口）+ ⑤（V4/V5 端到端面）** 属 **SoC 组合面** ⇒ 由 **`ch-riscv-mini-soc-2026-12`** 落地（该 change 是共享 core 的 owner）；**⑥（ADR-077 D4′ SoC 级根枚举）** 与两个 SoC 根的登记同批 ⇒ 由 **`ch-riscv-mini-soc-2026-12`** 落地（full / multiprotocol 复用同一枚举与登记面）。⇒ ⇒ **本 change 的 A6 只要求 ①⑦ 两条**，其余 4 条**显式不在本 change 范围**且**已指派 owner**。
- **仓内事实（ADR-099 §1.2 ③）**：`ch_mem::write` **无字节掩码参数** ⇒ 字节银行是唯一既不改 `include/core/**`（冻结面）又不依赖上游写串行化的路径。
- **ADR-099 D4 的落点与登记债**：新建顶层库 `include/ch-dev/`（namespace `ch::ch_dev`；`ch-dev` = ch-**device** ⇒ 零命名撞名，`ch_mem` 原语在 `ch::core`）⇒ **修订 ADR-098 D3 的落点半句**（Amends ①）+ **修订 ADR-098 D6 的「允许」清单**（Amends ⑦）+ **登记 `verify_example_only_headers.sh` 豁免**（D7 ③）。

## What Changes

**In Scope**:

- `include/ch-dev/`（**新顶层库** · namespace `ch::ch_dev` · 无 `src/` 子目录）：
    - `ch_mem_mapped_ram_slave.h` —— `ChMemMappedRamSlave<AW,IDW,DW,SW,Words,WindowBase,WindowSize>`：canonical **从端侧**接口（`canonical::MemMappedMasterPorts`，与 `ChStream*Cache::up` 同型）+ 根级 `rst_n` + **直接写口**（`direct_we`/`direct_addr`/`direct_data`）+ **写观测口**（`wr_obs_valid`/`wr_obs_addr`/`wr_obs_data`）+ **4 字节银行**存储；
    - `ch_mem_mapped_reg_block.h` —— `ChMemMappedRegBlock<AW,IDW,DW,SW,RegSpec>`：同 canonical 接口；寄存器语义表由 `RegSpec` 策略类型提供（offset / width / reset / access(RO,RW,W1C) / **读副作用** / **写副作用** / 保留位）；首期 `RegSpec` = **可读写 + 可观测**寄存器组（`src_addr`/`dst_addr`/`length`/`status` 等）⇒ 组件**不绑定 DMA 语义**；⚠️ **SoC 内首期无 DMA 主端消费者** ⇒ 写副作用**仅在组件级可观测**；
    - `AGENTS.md` —— 边界 / 端口方向表 / 请求支持集 / 复位边界 / **`wr_obs` 语义** / **direct 写并发禁止** / 4 字节银行说明 / 字段契约表指针；
- **组件级判据**：`tests/test_ch_dev.cpp`（**双后端** `verilator_e2e`）· 编译负例 TU（4 个固定 token × 正例对照）；
- **护栏**（新建 · 唯一 owner）：`scripts/verify_ch_dev_no_forbidden_dep.sh`（**正反向** + 库头/测试/编译负例/`.d` 闭包扫描面 + `--self-test` 正反例投毒）⇒ 登记 `ci.yml` / `.rddf/checks/guard-reachability.md` / 根 `AGENTS.md §护栏索引`；
- **登记面**：`.rddf/checks/example-only-headers.tsv` 增 `include/ch-dev/**` **实际叶子头**（库侧零消费者者）· `scripts/verify_example_only_headers.sh` 的 `EXPECTED` 锚点 = 登记表**实际条目数** · `.rddf/checks/interconnect-adapter-field-contracts.md` 增 `core:ch_dev` 类别行（10 列全非空 + 捕获测试名 + 改错必红变异）· `scripts/lib/interconnect_field_contracts.py` 扫描面扩到 `tests/test_ch_dev*.cpp` + `--self-test` · `.rddf/checks/input-port-required-registry.md` 增 2 个设备行（`rst_n` + 驱动用例指针）· `scripts/verify_rst_n_wiring.sh` 的组件清单同步；
- **文档**：`include/AGENTS.md` 目录说明同步 + `docs/architecture/generic-interconnect-architecture.md` 的 §2 分层图补「设备层（`include/ch-dev/**`）」+ Primary ADRs 列表加 ADR-099；
- **已签批 ADR 的 dated 修订**（ADR-099 Amends ① 与 ⑦ 落在 ADR-098 的部分）：「不建 `include/` 新库目录」限定为「**SoC 组装层**」+ D6「允许」清单增 `include/ch-dev/**` ⇒ **本 change 只落 ① 与 ⑦ 两条**（其余 5 条属 SoC 组合面 ⇒ 归回写）；

**Out of Scope**:

- **SoC 组合形态的一切**（共享 core 的 S=3 拓扑 / `ip_block`·`soc_core` 拆分 / cache 接缝模板参数 / `prog_*` 根端口 / tohost 根端口 / 根自有观测口 / 端到端改走片上 RAM / RTL 产品面）⇒ **归 3 份既有 improvement 的回写**（ADR-099 D7 ⑱）；
- `include/ch-cpu/**` · `include/ch-cache/**` · `include/cpu/**` · `include/axi4/**` · `include/interconnect/**` · `include/core/**` · `src/**` 的**改动**（本 change 只**新增** `include/ch-dev/**`；字节道 helper **独立实现**，语义同型于 `include/axi4/byte_lane.h` 但**不依赖**它）；
- 协议适配器（L2）· `pilot_noc` · 自定义 NoC 协议；
- 窄读支持（首期窄读一律 `SlaveErr`；泛化路径已登记为后续项）；
- 中断 / MRET / CLINT · 一致性 / 多 outstanding / 写回 · CDC；
- `examples/**` 的任何改动（SoC 装配面属回写）。

## Capabilities

- **新增**：`ch-memmapped-device` —— canonical MemMapped 从端设备契约（RAM slave + 寄存器块 · 协议无关 · SoC 无关 · 4 字节银行无 RMW · 合计单 outstanding · DecErr/SlaveErr 分层 · 复位边界）。经 change spec delta（ADDED）新增。
- **复用/不改**：`generic-interconnect-contract`（canonical profile + `MemMappedCore` + L1/L2 · **不改**）· `ch-cpu-stream-native`（核 · 不改）· `ch-cache-stream-semantics`（cache 语义 · 不改，仅端口型对标）· `ch-riscv-soc-mini` / `ch-riscv-soc-full`（下游消费方）。

## Impact

- **改动面**：`include/ch-dev/**`（新）· `tests/test_ch_dev.cpp` + `tests/compile_fail/ch_dev_*`（新）· `scripts/verify_ch_dev_no_forbidden_dep.sh`（新）· `scripts/verify_example_only_headers.sh`（锚点）· `scripts/lib/interconnect_field_contracts.py`（扫描面）· `scripts/verify_rst_n_wiring.sh`（组件清单）· `.rddf/checks/{example-only-headers.tsv, interconnect-adapter-field-contracts.md, input-port-required-registry.md}` · `include/AGENTS.md` · `docs/architecture/generic-interconnect-architecture.md` · `docs/adr/ADR-098-*.md`（Amends ①⑦ 两条 dated）· 根 `AGENTS.md` 计数锚点 + 护栏索引。
- **保护面零改动**：`include/{cpu,axi4,interconnect,ch-cpu,ch-cache,chlib,core,bundle,utils}/**` · `src/**` · 既有 examples · ADR-092..097 正文。
- **风险**：① **字节银行拼接错误**（4 银行索引 / 字内偏移）⇒ A2 的邻字节保持用例兜底 ② **`wr_obs` 时点错**（在提交前脉冲 ⇒ tohost 事件丢）⇒ A2 提交拍用例 ③ **合计单 outstanding 的吞吐代价**（I 读 / D 写在设备处串行化 ⇒ 性能非目标，ADR-098 D6 已声明）④ **豁免登记口径错**（写成通配行 ⇒ 护栏判红）⇒ A5 逐路径登记 ⑤ **direct 写并发被误用**（SoC 侧 MUST 保证不重叠 ⇒ 归下游 3 份 improvement 的 A4 判据）⑥ **字段契约表缺行** ⇒ 扫描面扩展 + `--self-test` ⑦ **`ch-dev` 被误当 SoC 组件**（含 SoC 语义）⇒ A1 的依赖方向 + A6 的 AGENTS.md 口径。
- **依赖**：上游 = **无**（纯新增库）；下游 = `ch-riscv-mini-soc-2026-12` · `ch-riscv-full-soc-2026-12` · `ch-riscv-soc-multiprotocol-2026-12`（**本 change MUST 先于三者**）；ADR-099（Accepted）为设计权威。

## 用户可见变更

- **新增公开库目录 `include/ch-dev/`（namespace `ch::ch_dev`）**：两个公开组件模板
  `ChMemMappedRamSlave<AW,IDW,DW,SW,Words,WindowBase,WindowSize>`（canonical MemMapped 从端 RAM ·
  4 字节银行无 RMW · direct 写口 · `wr_obs` 写观测）与
  `ChMemMappedRegBlock<AW,IDW,DW,SW,RegSpec>`（`RegSpec` 策略驱动寄存器块），以及公共策略模型
  `RegAccess` / `RegEntry` / `ChRegSpec` / `ChDevBasicRegSpec`（`ch_dev_common.h` 为内部公共头）。
- **新增 capability（主 spec）**：新增 `openspec/specs/ch-memmapped-device/spec.md`
  （`## ADDED Requirements`）⇒ `openspec list --specs` 的 capability 集合 **+1**；既有 spec **逐字未改**。
- **无既有行为变化**：`include/{cpu,axi4,interconnect,ch-cpu,ch-cache,chlib,core,bundle,utils}/**`、
  `src/**`、既有 examples **零 diff**；ADR-092..097 正文零 diff（ADR-098 仅 Amends ①⑦ dated 修订）。
- **测试 / 登记 / 文档面**：新增 `tests/test_ch_dev.cpp`（19 个双后端 pair 共 38 用例）+ 4 个编译负例 TU +
  1 个正例对照 ⇒ `tests/CMakeLists.txt` 新增 6 个 ctest 条目；新增 `scripts/verify_ch_dev_no_forbidden_dep.sh`
  并登记 `ci.yml` / `.rddf/checks/guard-reachability.md` / 根 `AGENTS.md §护栏索引`；
  `.rddf/checks/example-only-headers.tsv` 增 `ch-dev` 两个叶子头（并补登记 23 个既有漏登头 ⇒ `EXPECTED` 69）；
  字段契约表增 `core:ch_dev` 行；`rst_n` 登记表增两设备行；计数锚点同步。

## Acceptance

> 单一权威 = ADR-099 D4 + D7 ③⑥⑨⑩⑪ + 本节；每条须有工具证据（命令 + 输出摘要），禁凭 AC 文本推断。

- [ ] **A1 库边界与依赖方向**：`include/ch-dev/**` 存在且 namespace = `ch::ch_dev`；剥注释后只 include `interconnect/canonical/**` · `interconnect/window_desc.h` · `core/**` · `chlib/**` · `bundle/**` · `utils/**`，**无** `cpu/` · `ch-cpu/` · `ch-cache/` · `axi4/` · `interconnect/proto/` · `interconnect.h`；**反向（对称两条）**：`include/ch-cpu/**` MUST NOT include `include/ch-dev/**` **且** `include/ch-cache/**` MUST NOT include `include/ch-dev/**`（metis P1-4：反向规则须对称，否则 `ch-cache` 侧留后门）；`scripts/verify_ch_dev_no_forbidden_dep.sh`（主 + `--self-test`：投毒 `ch-dev` include `ch-cache/` ⇒ 红 · 投毒 `ch-cpu` include `ch-dev/` ⇒ 红 · 投毒 `ch-dev` include `axi4/` ⇒ 红）绿，且登记 `ci.yml` / `.rddf/checks/guard-reachability.md` / 根 `AGENTS.md §护栏索引`；**保护面零 diff**（`include/{cpu,axi4,interconnect,ch-cpu,ch-cache,chlib,core,bundle,utils}/**` + `src/**`）。
- [ ] **A2 `ChMemMappedRamSlave` 组件级判据**：ctest target **`test_ch_dev`**（双后端 · `verilator_e2e`）覆盖 —— **读 1 拍**（4 银行并行 `sread`）· **写沿上提交** · **`wstrb` 部分写后邻字节保持**（4 银行选择的判别力用例）· `wstrb == 0` ⇒ 值不变且响应仍 `Okay` **且不推进任何副作用** · **直接写口**写入可被总线读到 · **direct 写不受 `rst_n` 影响**（`rst_n = 0` 期间写入 ⇒ 释放后可读到）· **direct 写窗口外 / 未对齐 ⇒ 无效果且无 `wr_obs`** · **direct 写不产生 `wr_obs`**（⇒ tohost 不会被装载误触发）· **写观测口**（绝对地址 + 提交拍脉冲；`wstrb == 0` **产生**、非法写 / 错误应答的写 **不产生**）· **正常响应反压保持**（`rd_beat`/`wr_resp` 在 `ready = 0` 时保持 `valid` + payload ⇒ 用例显式拉低 `ready` ≥2 拍）· **合计单 outstanding**（**三向各一例**：I 读在途时 D 写 `ready = 0` · D 写在途时 I 读 `ready = 0` · **同方向第二笔 `ready = 0`**；且 `ready` 在前一笔完成后**恢复为 1**）· **错误分层**：不支持 `opcode` ⇒ **Core 回 `DecErr`**（**判据 = 设备侧请求/提交计数不变** ⇒ 证明「请求没到设备」）· 设备窗口内 `size`/`len`/`burst` 非法 ⇒ 设备 `SlaveErr`，且**响应形状可观测**（读 = `len+1` 拍 + 末拍 `last = 1` + **id 回显**；写 = **排空 `wr_beat` 至 `last`** + 保持型 `wr_resp` + **id 回显**）· **窗口外别名反例**（用 `WindowBase + WindowSize + k` 与「低位截断后会落回窗口内」的地址各一例 ⇒ 断言**显式失败且不命中窗口内任一地址** ⇒ 禁止低位截断别名）· `rst_n = 0` ⇒ 控制状态清空且 `rd_beat_valid`/`wr_resp_valid` = 0 **且 4 个字节银行内容保持**。
- [ ] **A3 `ChMemMappedRegBlock` 组件级判据**：寄存器偏移映射 · 复位值 · RO/RW/W1C 属性（**W1C：写 1 清位、写 0 保持**；**RO 写 ⇒ 值不变且响应仍 `Okay`**；**保留位写 ⇒ 忽略、读 ⇒ 0**）· **读副作用**（**触发时点 = 该次读的 `valid` 握手成功拍**；重复读每次各触发一次；`rst_n = 0` 期间的读**不触发**）· **写副作用**（触发时点 = 该次写的提交拍；`wstrb == 0` 的写**不触发**）各自有例 · 非法偏移 ⇒ `SlaveErr` · `src_addr`/`dst_addr`/`length`/`status` 可读写（写副作用 = **组件级可观测计数**）。
- [ ] **A4 编译期守卫（token ↔ 约束映射 · 每类至少 1 负例 TU + 1 正例对照）**：

  | 约束类 | 断言内容 | 固定 token |
  |---|---|---|
  | 宽度 | `DW == 32 && SW == 4` | `ch_dev_width_violation` |
  | 容量-窗口一致 | `Words * (DW/8) == WindowSize` | `ch_dev_capacity_violation` |
  | 窗口合法性 | `WindowBase` 按 `WindowSize` 对齐 · `WindowSize` 为 2 的幂 · `WindowBase + WindowSize ≤ 2^AW` | `ch_dev_window_violation` |
  | 寄存器表 | `RegSpec` 的寄存器偏移 4B 对齐且互不重叠 | `ch_dev_regspec_violation` |

  ⇒ 4 类约束 ↔ 4 个 token **一一对应**（metis P1-2：原 ADR 文本列了 5 类约束但只给 4 个 token ⇒ 本稿显式建表）。
- [ ] **A5 登记与豁免**：`.rddf/checks/example-only-headers.tsv` 增 **`include/ch-dev/ch_mem_mapped_ram_slave.h`** 与 **`include/ch-dev/ch_mem_mapped_reg_block.h`**（**实际叶子头路径 · 逐条列出**；`AGENTS.md` 非 `.h` ⇒ **不计入**；库内互 include 的头不算违规）· `scripts/verify_example_only_headers.sh` 的 `EXPECTED` = **44 + 2 = 46**（**具体数**；若实施时新增/合并了叶子头则按实际数同步并在提交说明写明）· **主检查与 `--self-test` 都跑**且绿；`.rddf/checks/interconnect-adapter-field-contracts.md` 增 `core:ch_dev` 行（10 列全非空 + 捕获测试名 + **改错必红变异须落到真实测试钩子**（不是只写在表里））· `scripts/lib/interconnect_field_contracts.py` 扫描面扩到 `tests/test_ch_dev*.cpp` + `--self-test` 绿；`.rddf/checks/input-port-required-registry.md` 增 2 个设备行 + `scripts/verify_rst_n_wiring.sh` 组件清单同步（用 `sim.set_input_value` 驱动 `rst_n`；测试注释不写带 `rst_n` 组件类名）。
- [ ] **A6 文档与已签批 ADR 的同步**：`include/ch-dev/AGENTS.md` 存在**且内容可 grep 检查**（MUST 命中以下段落标题/关键字：`direct 写并发禁止` · `复位边界` · `wr_obs` 语义 · `4 字节银行` · `字节序` · `字段契约表` 指针）· `include/AGENTS.md` 目录说明同步 · `docs/architecture/generic-interconnect-architecture.md` 的 §2 分层图 + Primary ADRs 列表同步 · **ADR-098 的 Amends ① 与 ⑦ 两条 dated 修订落地**（含实质变更者**不得**标「无决策变更」）· **Amends ②③④⑤（→ `ch-riscv-mini-soc-2026-12`）与 ⑥（→ `ch-riscv-mini-soc-2026-12`）显式不在本 change 范围**（已指派 owner，见「架构依据」）· **ADR-092..097 正文零 diff**。
- [ ] **A7 双后端与计数锚点**：`test_ch_dev` 为双后端（interpreter + verilator · `verilator_e2e` 标签）· 根 `AGENTS.md` 的 `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` 按实增同步 · `scripts/verify_test_counts.sh` 绿。
- [ ] **A8 回归与构建**：全量构建 0 error / 0 warning（并发度取 `scripts/build-budget.sh` token，不写死 `-jN`；重构建 `nice -n 10`）· `ctest --output-on-failure` 全绿（含既有 `test_ch_cache` / `test_ch_cpu_mem_bridge` 零回归）· 全部改动护栏跑 `--self-test` 绿。

