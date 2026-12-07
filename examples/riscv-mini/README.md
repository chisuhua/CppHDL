# `examples/riscv-mini/` —— **riscv-mini 产品线 · IP 级**（RV32I 核复合体）

> 本目录是 `riscv-mini` 产品线的 **IP 级**（核复合体）。
> 兄弟目录 `examples/riscv-soc/` = 同一线的 **SoC 级**（两级顶层 · `ADR-077 D1`）。
> 产品线的唯一真相 = `.rddf-line.yaml`（marker）；本文件是面向使用者的散文视图，
> 端口契约与集成语义的**权威**见 `AGENTS.md`（含 **53 端口契约表**）。

## 这是什么

一个 **RV32I 5 级流水线核**（`Rv32iCoreTop`）连同它的 I/D-TCM、MMIO 主设备，装配成
**可替换的核 IP**（53 端口）。微架构组件本身住在库层 `include/cpu/**`，本目录只留
**核 IP 顶层装配** 与示例/测试（`ADR-046`）。

- 取指 / 数据：TCM **直连**（区别于 `riscv-full` 线的 AXI4-full 总线取指）。
- 外设：核侧 **AXI4-Lite MMIO 主口**（19 根 `axil_*`）；MMIO 请求**不进 D-L1**（pre-cache 分流）。
- 观测：核级判据走顶层 `ch_out`（`dbg_*` / `obs_*`）。

> ⚠️ **「riscv-mini 完成」的定义** = 官方 riscv-tests 的 `rv32ui-p-*` 套件（40 个）
> 全过，且在**两层**上成立：**核级**（本仓这份 C++ 解释器）与**交付物级**
> （`--emit-rtl` 产出的 Verilog 经 verilator 仿真）。资产 / 排除项 / 复现 =
> `tests/riscv-tests/PROVENANCE.md`（单一真相）。

## 模块拓扑（IP 级 · 核复合体 `Rv32iCoreTop`）

```
                ┌──────────────────────────── Rv32iCoreTop ────────────────────────────┐
  I 侧（取指 · TCM 直连 · 无外部总线）
  ┌──────────────────────────────────────────────────────────────────────────────────────┐
  │ Rv32iPipeline ──instr_addr(字节)──► InstrTCM(字索引) ──instr_data / ready──► pipeline │
  │ prog_we / prog_addr / prog_data ────────────────► InstrTCM.write_en / write_addr / data│
  └──────────────────────────────────────────────────────────────────────────────────────┘
  D 侧（数据 · 按地址 addr_in_mmio 分流）
  ┌──────────────────────────────────────────────────────────────────────────────────────┐
  │ pipeline.data_addr / data_req / data_write_data / data_strbe                          │
  │    ├─ addr ∉ MMIO 段 ─► DCacheSync(D-L1 · write-through) ─AXI4 full─► TcmAxiSlave ─► DataTCM │
  │    └─ addr ∈ MMIO 段 ─► AxilMmioMaster ────────────────AXI4-Lite───► axil_* (19) ──► SoC Lite 互联 │
  │ 回流水线: data_read_data ◄─ select(rd_path_mmio, mmio.prdata, dcache.rdata)            │
  │           data_ready     ◄─ (!req) | select(addr_in_mmio, mmio.ready, dcache.ready)    │
  │ ⚠️ DataTCM 初值 = dtcm_init（.data 段）；prog_* 只写 InstrTCM                          │
  └──────────────────────────────────────────────────────────────────────────────────────┘
  观测 obs_* (11) / 诊断 dbg_* (17) ◄── 由 pipeline 引出（`obs_data_rdata` 取自 DataTCM 直读口）──► 核级判据
  复位: pipeline.rst = ext_rst · dslave.rst_n = !ext_rst · mmio_master.rst = ext_rst
                └────────────────────────────────────────────────────────────────────────────┘
```

关键结构性质：

- **取指（I 侧）**：`pipeline.instr_addr`(字节) → `InstrTCM`（字索引 · **组合直读 · 零反压**）
  → `instr_data/ready` 回送 pipeline。`prog_*` 写 **InstrTCM**（装载口）。
  这是 mini 线与 full 线的**结构性差异**（后者走 AXI4-full + I-L1 + 共口 mux，**无** TCM 直连）。
- **数据（D 侧，按地址分流）**：pipeline 的 `data_addr/data_req/...` 按 `addr_in_mmio` 分流：
  · **∉ MMIO 段** → `DCacheSync`（write-through）→ AXI4-full → `TcmAxiSlave` → `DataTCM`（字地址由从口换算）；
  · **∈ MMIO 段** → `AxilMmioMaster` → `axil_*`（19 根）。
  读数据/就绪经 `select` 回流水线（`data_read_data` / `data_ready`）。
- **MMIO 旁路**：`dcache.req = data_req & !addr_in_mmio` ⇒ MMIO 请求**不进 D-L1**，
  ⇒ MMIO store 不向 D-TCM 发别名写（否则会**静默污染** D-TCM）。
- **固件装载**：`prog_*` **只**接 InstrTCM；`.data` 段走 `dtcm_init` 构造参数（`ch_mem::init_data`）。

### 核端口面分解（53 = 框架 2 + 核自有 51）

| 组 | 根数 | 说明 |
|---|---:|---|
| 框架 | 2 | `default_clock` / `default_reset` |
| `ext_rst` + `prog_*` | 4 | 核自有复位（高有效）+ 固件装载口（`prog_we/addr/data`） |
| `obs_*` / `dbg_*` | 28 | 观测（地址 / 写事件 / 性能计数）+ 诊断（ID/EX-MEM/WB / 分支 / 非法原因） |
| `axil_*` | 19 | AXI4-Lite MMIO 主口（11 输出 + 8 输入） |

> 完整 **53 行端口契约表** + IP 集成契约以 `AGENTS.md` 为单一真相源，由
> `scripts/verify_riscv_soc_core_ports.sh` 解析校验。改核端口前必读。

## 目录结构

```
examples/riscv-mini/
├── src/
│   ├── rv32i_core_top.h     # 核 IP 顶层（pipeline + I-TCM + D-TCM + MMIO master）
│   ├── axil_mmio_master.h   # 核侧 AXI4-Lite 主设备
│   └── rv32i_fw_demo.h      # 带 .data 的示例固件（手推编码）
├── tb_rv32i_soc.cpp         # 激励驱动 + 发射入口（三/多模式）
├── tb_rv32i_soc.sv          # 独立 Verilog TB（手写 · 24 条判据）
├── tb_rv32i_official.sv     # 交付物级 TB（官方套件 · 镜像无关）
├── rv32i_phase{1,2,3}_test.cpp  # 早期 ISA 组件验证
├── tests/                   # 26 个 CTest 条目（含官方套件 4 组）
├── RUNNING-ELF.md           # 跑自定义 RV32I ELF 固件的用户指南
└── AGENTS.md                # 权威：端口契约表 / IP 集成契约 / 测试接线
```

## 构建与运行

```bash
# 构建核心 target
cmake --build build --target tb_rv32i_soc -j$(nproc)

# ① 验证模式（解释器路径 · 24 条手推判据）
build/examples/riscv-mini/tb_rv32i_soc
#   ⇒ RESULT: checks=24 fails=0

# ② 扁平 RTL 产物
build/examples/riscv-mini/tb_rv32i_soc --emit-rtl --out out/flat --emit-hygiene

# ③ 层次化 RTL 产物（8 module · 顶层端口表与扁平同源）
build/examples/riscv-mini/tb_rv32i_soc --emit-rtl --hierarchical --out out/hier --emit-hygiene

# ④ 带固件初值的扁平产物（TCM 的 initial 块）
build/examples/riscv-mini/tb_rv32i_soc --emit-rtl --firmware-init --out out/fw --emit-hygiene

# ⑤ 一条命令跑通（生成 → lint → 编译 → 运行 ⇒ RESULT: checks=24 fails=0）
bash scripts/rv32i_rtl_sim_env.sh
```

⚠️ **fail-closed**：默认模式收到未知参数 ⇒ exit 2；发射模式缺 `--out` ⇒ exit 2。

## 测试集

> 完整知识入口 = `docs/riscv-mini/test-architecture.md`（资产地图 / 完整清单 / 判据纪律 /
> 护栏矩阵 / 锚点）。下面是接线速查。

### 跑法

```bash
# 改了 src/** 或 include/** 后，跑 ctest 前 MUST 全量重建（否则可能跑旧二进制）
cmake --build build -j$(nproc)

# 本目录的 26 个条目（按子目录跑，避免命中根 tests/ 的别名条目）
ctest --test-dir build/examples/riscv-mini --output-on-failure

# 官方 riscv-tests 套件（40 个 rv32ui-p-* · 4 个条目 · 核级解释器）
ctest --test-dir build -R test_rv32i_official_suite --output-on-failure

# 双后端（需 verilator ⇒ 串行）
ctest --test-dir build -L verilator_e2e --output-on-failure

# 官方套件的交付物级门禁（RTL 产物 → verilator 仿真 · 需真 verilator）
bash scripts/verify_rv32i_official_rtl.sh --full      # 全量（≈10 min）
bash scripts/verify_rv32i_official_rtl.sh --subset 8  # 抽样（PR 快通道）
```

### 分类（24 源 → 26 条目）

| 类别 | 代表条目 | 说明 |
|---|---|---|
| **核级端到端** | `test_rv32i_core_mmio` · `test_rv32i_stall_integrity` · `test_rv32i_csr_instructions` · `test_rv32i_trap_entry` | DUT = `Rv32iCoreTop`（自带 I/D-TCM） |
| **官方套件** | `test_rv32i_official_suite_g1..g4` | 40 个 `rv32ui-p-*`（每组 10 个 · 4 个独立二进制） |
| **双后端 parity** 🔷 | `test_rv32i_soc_dual_parity` · `test_rv32i_hier_rtl` · `riscv_mini_cache_smoke` | 解释器 + verilator 逐拍比对（`verilator_e2e`） |
| **组件 / 流水线级** | `test_pipeline_exec` · `test_csr_unit` · `test_interrupt_flow` 等 | DUT = 单个组件或 wrapper（见下节拓扑） |

### 测试拓扑 ①：核级典型装配（`ch_device<Rv32iCoreTop>`）

核级测试几乎都直接实例化**自带 TCM** 的核（核级 DUT 自足），只需把 8 根 AXI4-Lite
输入 **tie 0**（核级程序**不做** MMIO 访问，否则流水线永久冻结）：

```
  ch::ch_device<Rv32iCoreTop>   +   Simulator
  ┌─────────────────────────────── 核级 DUT（自足）───────────────────────────────┐
  │ TB ── ext_rst / prog_we/prog_addr/prog_data ──► Rv32iCoreTop                    │
  │                                                ├─ InstrTCM / DataTCM（核内）    │
  │                                                └─ axil_* 19 根                  │
  │ TB ── axil_{awready,wready,bresp,bvalid,arready,rdata,rresp,rvalid} = 0 ──► tie  │
  │ TB ◄── obs_* / dbg_*（观测 / 诊断）                                              │
  └─────────────────────────────────────────────────────────────────────────────────┘
```

> 唯一带 MMIO 的核级判据 `test_rv32i_core_mmio` 例外：它外接一个**响应式 AXI4-Lite
> 从设备 stub**，让 MMIO 事务真的完成（读值经既有 `obs_data_write_data` 观测 ⇒ 端口面零变化）。

### 测试拓扑 ②：组合单元 DUT（`ForwardingDut`）

组件级判据把「冒险检测 + 前推数据 mux」装成**组合 DUT**（`tests/forwarding_dut_fixture.h`），
用来测前推档位真值表（**不是**装配镜像 —— 无「档位打一拍」对齐）：

```
  ch::ch_device<riscv_test::ForwardingDut>  +  Simulator
  ┌──────────────── ForwardingDut（test-only 组合 DUT）────────────────┐
  │  TB ─(rs/rd/ex/mem 地址·写使能·load/branch)─► HazardUnit            │
  │       HazardUnit ──forward_a/b(stall/flush/pc_src)──► ForwardingMux  │
  │  TB ─(rs1/rs2_data_raw · ex_alu_result · mem_alu_result · is_jump=0)─► ForwardingMux │
  │  TB ◄── rs1_data/rs2_data(= mux.alu_input_a/b) · stall/flush/pc_src  │
  └──────────────────────────────────────────────────────────────────────┘
  ⚠️ 只证「档位选择逻辑」与「mux 数据选择」⇒ 不作装配级证据（ADR-047 D10）。
```

> `test_rv32i_pipeline_example` 也用这个组合 DUT；它与根 `tests/test_rv32i_pipeline.cpp`
> （测流水线各级）**不是**副本关系。

## 集成契约要点（复用方必读 · 详见 `AGENTS.md`）

| 契约 | 内容 |
|---|---|
| **端口面** | **53** = 框架 2 + 核自有 51（12 IN + 39 OUT） |
| **复位** | `ext_rst` **高有效**；装载固件期 MUST 保持 `ext_rst=1` |
| **MMIO** | 19 根 AXI4-Lite 主口 · 分流判据 = 地址 ∈ MMIO 段 · MMIO **不进 D-L1** |
| **事务语义** | 核内 `ready` 是**单拍完成脉冲**；从设备不应答 ⇒ 核一直等（不超时、不自造响应） |
| **错误语义（现状）** | `bresp`/`rresp` **不消费** ⇒ 软件无法区分 DECERR/SLVERR（补错误观测 = S5） |
| **中断** | **无 `irq` 端口** ⇒ IP v1 = polling-only |
| **事件语义** | `obs_data_write_en` = store 提交（单拍脉冲）· `dbg_wb_write_en` = 写回事件 |
| **已知限制** | 数据侧 TCM **越界静默别名**；MMIO 未接外设由宿主回 DECERR |

## 跑自定义 ELF 固件

见 [`RUNNING-ELF.md`](RUNNING-ELF.md)：`elf → rv32i-fw-dump --format mem-split → itcm.mem/dtcm.mem
→ tb_rv32i_soc --firmware <dir>`。入口 `0x8000_0000`、无重定位、代码/数据落在两个
16 KB TCM 内 —— 违反任一则转储器 exit 3。

## 延伸阅读

| 想了解 | 位置 |
|---|---|
| 核端口表 / 集成契约 / 测试接线 | `AGENTS.md`（本目录） |
| 测试架构（资产地图 / 清单 / 护栏 / 锚点） | `docs/riscv-mini/test-architecture.md` |
| 官方 riscv-tests（来源 / 改造 / 排除 / 复现） | `tests/riscv-tests/PROVENANCE.md` |
| 跑 ELF 固件 | `RUNNING-ELF.md` |
| RV32I 微架构与契约明细 | `docs/architecture/rv32i-microarchitecture.md` |
| CPU 子系统局部规则 | `include/cpu/AGENTS.md` |
