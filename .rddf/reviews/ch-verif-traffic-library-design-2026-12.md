# MemMapped 流量/激励库（`ch-verif`）— 设计选项与实施清单（给 architect）

- **日期**：2026-12-30
- **作者角色**：builder（只读分析 + 建议；**未修改**任何 ADR / 架构文档 / openspec / 代码）
- **目的**：用户提议「建一个流量发生器，对所有 MemMapped 接口的 ch-* IP/逻辑模块进行读写，用于构建更接近业务场景的测试」⇒ 本文件给出仓内事实基线、已裁决项、待裁决的边界选项、API 草案、护栏成本、AC 草案与切片计划，供 architect 落 ADR。
- **状态**：**待 architect 审阅/裁决**（本文件不是 ADR，不是决策记录）
- **用户已裁决（2026-12-30）**：① 形态 = **三件套**（主端驱动器 + 从端应答模型 + 场景库）② 落点 = **`include/ch-verif/`** 新库 ③ 首版**不做随机化**（脚本化事务 + 固定场景）④ **只做 canonical 层**（协议层后补）

---

## 0. 基线（仓内事实）

### 0.1 需求已被登记（不是新需求）

- `.rddf/improvements/soc-rtl-product-and-tb-2026-11.md:84`：「『对外 AXI 主口』档（T-3）… 阻塞只剩『**无 AXI 从机 BFM**』+『顶层 AXI 展平策略未定义』」⇒ **独立立项**。
  ⇒ 本提案是**已知缺口的实现路径**，不与既有决策冲突；但落点（`include/ch-verif/`）与「`ch-*` 前缀语义」有关（见 D-A）。

### 0.2 已有三份「原型」，成本估算必须按「抽取 + 补齐」算，不是从零

| 原型 | 位置 | 能力 | 缺口 |
|---|---|---|---|
| **canonical 主端驱动** | `tests/test_ch_dev.cpp:79-223`（`dev_idle` / `dev_reset` / `drive_rd_req` / `drive_wr_addr` / `drive_wr_beat` / `bus_read_ok` / `bus_write_ok`） | 已是 canonical MemMapped 主端事务 helper | ① 局部在单测试文件 ② 单拍（`len=0`）③ **不容忍反压**（直接 `REQUIRE(ready==1)`）④ **只期望 `Okay`** ⑤ 无参考模型/记分板 |
| **AXI4-Lite 主端夹具** | `tests/axi_lite_slave_fixture.h:48-125` | 事务级 API + 内部逐拍握手 | 协议专属；无随机化、无参考模型 |
| **从端模型** | `examples/ch-riscv-mini-soc/tb_ch_riscv_mini_soc.cpp:131-190`（`AxiSlaveModel`） | 手写从端应答 + 记账 | ad-hoc、AXI 专属、不可复用 |
| **双向 TB 角色样例** | `tests/test_ch_cache.cpp:60-102`（上游作主端 / 下游作从端） | 同一测试里同时扮演两个角色 | 手写、无抽象 |

### 0.3 `.verif` DSL 的定位（**不是**流量发生器）

- `include/rtl_emit/verif.h:48-62`：原语是**封闭集**（`SET`/`TICK`/`SETTLE`/`WAIT`/`EXPECT`/`EXPECT_STABLE`/`OBSERVE`/`RESET` + 历史序列类）。
- **逐信号 / 逐拍脚本**：无事务级 API、无随机化、无参考模型对象、无响应队列。
- 能表达读写，但代价是**手工把一笔事务拆成多条 `SET`/`TICK`/`WAIT`/`EXPECT`**（样例：`examples/axi4/tb_axi4_lite_example.verif:31-181`）。
- ⇒ **`.verif` = 人可读的激励脚本 + 产物面 TB**；**不**承担事务级流量发生器职责（见 D-D）。

### 0.4 期望值纪律（不可违反的既有约束）

- `tests/test_ch_dev.cpp:16` 文件头：「手推期望，禁抄仿真输出」；全仓**无独立 shadow 内存模型**，期望值一律手写字面量。
- ⇒ shadow 模型若引入，**只能用于「自洽检查」**，不能成为「功能正确」的结论来源（见 D-E）。

### 0.5 无通用功能覆盖率基础设施

- 仓内只有「**登记面 / corpus 覆盖**」型护栏 idiom：`scripts/verify_examples_rtl_sim_coverage.sh`（守恒 + 列纯度 + `--self-test` 投毒）、`scripts/verify_hier_corpus_coverage.sh`。
- ⇒ 覆盖率闭环建议沿用该 idiom（见 D-F），**不引入**通用 functional coverage 基础设施。

---

## 1. ⚠️ 端口束命名陷阱（**实现前必须先共识**）

canonical 的端口束**按「对端视角」命名**，不是按「组件角色」命名：

| 端口束 | 装在谁的 `__io` 上 | 该组件的角色 | 出处 |
|---|---|---|---|
| `MemMappedMasterPorts` | **从端器件** | 收请求 / 发应答（**从端**） | `include/ch-dev/ch_mem_mapped_ram_slave.h:88`（`up`）· `include/ch-cache/ch_stream_d_cache.h:97`（`up`）· `include/ch-dev/AGENTS.md:36` |
| `MemMappedSlavePorts` | **主端器件** | 发请求 / 收应答（**主端**） | `include/ch-cpu/core/mem_bridge.h:78`（`fabric`）· `include/ch-cache/ch_stream_d_cache.h:99`（`down`）· `examples/ch-riscv-soc-common/ch_riscv_soc_core.h:47`（`s2`） |

⇒ **「主端驱动器」绑 `MemMappedMasterPorts` 面（因为它扮演主端去驱动一个从端器件）；「从端应答模型」绑 `MemMappedSlavePorts` 面（因为它扮演从端去应答一个主端器件）。**
⇒ 新库命名 MUST 自带对照表（否则库里两个角色名与 canonical 两个端口束名**正好对调**，是最容易踩的坑）。

### 1.1 覆盖面清单（谁需要哪个角色）

| 被测组件 | 面 | 端口束 | 组件角色 | 测试侧需要 |
|---|---|---|---|---|
| `ChCpuMemBridge`（`include/ch-cpu/core/mem_bridge.h:78`） | `fabric` | `MemMappedSlavePorts` | 主端 | **Responder** |
| `ChStreamDCache` / `ChStreamICache`（`ch_stream_d_cache.h:97,99`） | `up` | `MemMappedMasterPorts` | 从端 | **Driver** |
| 同上 | `down` | `MemMappedSlavePorts` | 主端 | **Responder** |
| `ChMemMappedRamSlave`（`ch_mem_mapped_ram_slave.h:88`） | `up` | `MemMappedMasterPorts` | 从端 | **Driver** |
| `ChMemMappedRegBlock`（`ch_mem_mapped_reg_block.h:78`） | `up` | `MemMappedMasterPorts` | 从端 | **Driver** |
| `ChSocDirectPath`（`examples/ch-riscv-soc-common/ch_soc_direct_path.h:23,30`） | `up` / `down` | Master / Slave | 透传 | **Driver + Responder** |
| `ChRiscvSocCore`（`ch_riscv_soc_core.h:47`） | `s2` | `MemMappedSlavePorts` | 主端（对外扩展窗口） | **Responder** |
| `ChRiscvSocIpBlock`（`ch_riscv_soc_ip_block.h:40`） | `i_fabric`/`d_fabric` | `MemMappedSlavePorts` | 主端 | **Responder** |
| `MemMappedFabric`（`include/interconnect/fabric/mem_mapped_fabric.h:70`） | `m*` / `s*` | `Adapter::MP` / `Adapter::SP`（**协议侧**，非 canonical） | 内部 core 路由 | 不在本库范围（协议层后补） |

⇒ **canonical 层的 Driver + Responder 两件套即可覆盖上表全部 canonical 面**（fabric 的协议侧除外）⇒ 这是「只做 canonical 层」这一裁决的技术根据。

### 1.2 canonical 字段编码（API 必须用的常量）

`include/interconnect/canonical/fields.h:20-53`：
- 宽度：`kOpcodeWidth=4` / `kRespWidth=3` / `kBurstWidth=2` / `kSizeWidth=3` / `kLenWidth=8`；
- resp 码：`kRespOkay=0` / `kRespExOkay=1` / `kRespSlaveErr=2` / `kRespDecErr=3` / `kRespRetry=4` / `kRespDenied=5`（6..7 保留）；
- opcode：`kOpGet=0` / `kOpPutFull=1` / `kOpPutPartial=2`（`kDefaultOpcodeMask` 只放行这 3 个）；
- burst：`kBurstIncr=0` / `kBurstFixed=1`（`kBurstWrap` **编译期拒收**）；
- `len` = **拍数 − 1**，`kMaxBeats=256`。

---

## 2. 待裁决的边界选项（每条给选项 + 推荐 + 裁决点）

### D-A. 落点与「`ch-*` 前缀语义」（**与 `include/AGENTS.md` 库族分类表冲突面最大**）

| 选项 | 内容 | 后果 |
|---|---|---|
| **A1a（推荐）** | `include/ch-verif/` 新库（ns `ch::ch_verif`）+ 在 `include/AGENTS.md` 库族分类表**新增一档**「验证库（测试侧 · 非 synthesizable · 不进 RTL 产物面）」，并把「`ch-*` = 可复用组件库」的定义扩为「可复用库（硬件 IP + 测试侧库）」 | ✅ 用户已选落点；⚠️ **必须**由 ADR 显式修订 `ch-*` 前缀语义，否则与既有分类表口径冲突；⚠️ 机器判据 `scripts/verify_interconnect_fabric_boundary.sh` 的库族口径要同步 |
| **A1b** | 另起前缀（如 `vlib-` / `tb-`），避免污染 `ch-` 语义 | ✅ 语义纯净；❌ 与用户已选落点不一致；❌ `ch-*` 族 grep 判据要改 |
| **A1c** | 不新增库：落 `tests/support/`，`examples/**/tests/` 复用（需 `examples/CMakeLists.txt` 加 include 路径） | ✅ 护栏成本为零；❌ examples 消费 `tests/` 目录（层次倒挂）；❌ 未来对外复用不便 |

> **裁决点**：是否同意**修订「`ch-*` 前缀 = 可复用组件库」的定义**，把「测试侧验证库」纳入同一族？（A1a 是把定义扩一档，A1b 是另起前缀。）

### D-B. 三层的边界（库 vs 语料）

| 选项 | 内容 | 后果 |
|---|---|---|
| **B1（推荐）** | **库 = 机制**（L1 Driver + L2 Responder + L3 场景 DSL + 记分板，同居 `include/ch-verif/`）；**语料 = 业务场景内容**（落在 `examples/**/tests/` + `.rddf/checks/` 登记台账） | ✅ 机制可复用、语料可演进；✅ 业务场景不进公开 API 面 |
| **B2** | L1/L2 在 `include/ch-verif/`，L3 场景库也进库 | ❌ 业务语义进库 ⇒ 库变成「半产品」；⚠️ 与 B1 的差别只在 L3 落点 |

> **裁决点**：L3「场景 DSL 机制」进库、**业务场景内容不进库** —— 是否认可？

### D-C. 依赖边界（护栏形态）

| 选项 | 内容 | 后果 |
|---|---|---|
| **C1（推荐）** | `include/ch-verif/**` 只许依赖 `include/interconnect/canonical/**` + `include/core/**` + `include/simulator.h` + `include/utils/**`；**MUST NOT** 依赖 `ch-cpu` / `ch-cache` / `ch-dev` / `axi4` / `interconnect/proto` / `interconnect.h` | ✅ 新增 `scripts/verify_ch_verif_no_forbidden_dep.sh`（照 `scripts/verify_ch_dev_no_forbidden_dep.sh` 的 C1 源码正向 / C3 `.d` 闭包 / `--self-test` 投毒三判据形态）⇒ **代价可控** |
| **C2** | 允许依赖 `ch-dev`（复用其 4B 银行语义） | ❌ 库反向依赖硬件 IP ⇒ 语义重复 + 违反零依赖既有纪律；⚠️ shadow 的 4B 字节道语义应**照 spec 重实现**（`openspec/specs/ch-memmapped-device/spec.md:61-66`），不代码依赖 |

> **裁决点**：C1（禁依赖清单照 ch-dev 护栏）是否认可？

### D-D. 与 `.verif` DSL 的分工

| 选项 | 内容 | 后果 |
|---|---|---|
| **D1（推荐）** | `.verif` 保持「逐信号激励脚本 + 产物面 TB」定位，**不动**；ch-verif 提供事务级 C++ API；两者可组合（顶层 `.verif` + 模块级 ch-verif） | ✅ 不新增第二门 DSL；✅ 工作量可控 |
| **D2** | 把 `.verif` 扩成事务级（加 `MM_WRITE`/`MM_READ` 原语） | ❌ `.verif` 要同时支持 interpreter + Verilog 渲染两条后端 ⇒ 双倍工作量 + 两门 DSL 维护面 |

> **裁决点**：D1（`.verif` 不动）是否认可？

### D-E. shadow 参考模型的合法性边界

| 选项 | 内容 | 后果 |
|---|---|---|
| **E1（推荐）** | shadow **只用于自洽检查**（写后读回一致 / id 回对 / 无重复丢失 / 错误码符合期望）；**功能正确性结论仍由手推期望值给出** | ✅ 不违反 `tests/test_ch_dev.cpp:16` 的既有纪律；✅ 避免「shadow 抄 DUT 实现 ⇒ 同构缺陷一起错」 |
| **E2** | shadow 作为唯一期望来源 | ❌ 违反既有纪律；❌ 双后端同源缺陷盲区（同 AGENTS.md 的「两后端一致不能当正确性证据」） |

> **裁决点**：E1（shadow 只做自洽检查，不做正确性结论）是否认可？

### D-F. 覆盖率闭环

| 选项 | 内容 | 后果 |
|---|---|---|
| **F1（推荐）** | 沿用仓内 idiom：`.rddf/checks/ch-verif-scenario-coverage.tsv` 登记面 + `scripts/verify_ch_verif_scenario_coverage.sh`（守恒 + 列纯度 + `--self-test` 投毒）；判据 = 「每个 MemMapped ch-* IP × 每类场景族 ≥ 1 条」+「错误路径族必被走到」 | ✅ 与既有护栏风格一致；✅ CI 可挂 |
| **F2** | 引入通用 functional coverage（bin/line） | ❌ 仓内无此基础设施 ⇒ 成本高、收益不确定 |

> **裁决点**：F1 是否认可？

---

## 3. API 草案（供 architect 评估边界，非最终签名）

```cpp
// include/ch-verif/ch_verif_mem_mapped.h
namespace ch::ch_verif {

// ⚠️ 命名对照（canonical 按「对端视角」命名 ⇒ 与角色正好对调）：
//   MemMappedDriver    绑定 canonical::MemMappedMasterPorts 面（扮演主端，驱动从端器件）
//   MemMappedResponder 绑定 canonical::MemMappedSlavePorts 面（扮演从端，应答主端器件）

struct MemMappedResp {          // 单笔事务的应答摘要
    uint64_t resp = 0;          // canonical resp 码（kRespOkay/kRespSlaveErr/kRespDecErr/…）
    bool     corrupt = false;
    uint64_t id = 0;            // id 回显校验用
};

struct MemMappedReadResult {
    std::vector<uint64_t> beats;   // len+1 拍拼接（首版：单拍用 1 元素）
    MemMappedResp resp;
    bool last_seen = false;        // 是否见到 last=1
};

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
class MemMappedDriver {
public:
    MemMappedDriver(ch::Simulator& sim,
                    ch::interconnect::canonical::MemMappedMasterPorts<AW,IDW,DW,SW>& face);

    // ── 事务级 API（脚本化；首版无随机化）──
    MemMappedResp write(uint64_t addr, uint64_t data, unsigned size_log2,
                        uint8_t wstrb, uint64_t id, unsigned len = 0,
                        uint64_t opcode = canonical::kOpPutFull);
    MemMappedReadResult read(uint64_t addr, unsigned size_log2, uint64_t id,
                             unsigned len = 0,
                             uint64_t opcode = canonical::kOpGet);

    // ── 记分板 / 观测 ──
    struct Stats { uint64_t issued_reads, issued_writes, beats_rx, errors; };
    const Stats& stats() const;
};

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
class MemMappedResponder {
public:
    MemMappedResponder(ch::Simulator& sim,
                       ch::interconnect::canonical::MemMappedSlavePorts<AW,IDW,DW,SW>& face);

    // shadow 存储：4B 银行 + wstrb 选字节（无 RMW，对齐 ch-dev 语义）
    void shadow_write(uint64_t addr, uint64_t data, uint8_t wstrb);
    uint64_t shadow_read(uint64_t addr) const;

    // 错误注入：命中即回指定 resp（驱动「错误路径」判据）
    void inject_error(uint64_t addr, uint64_t resp_code);

    // 每拍调用一次：消费 DUT 发出的请求、产生应答
    void step();
};
```

- **场景层（机制，非语料）**：`include/ch-verif/ch_verif_scenario.h` —— 步骤序列（配置 / 触发 / 轮询 / 校验）+ 期望值声明 + 记分板断言；**业务场景内容**放 `examples/**/tests/`。
- **公共依赖**：`ch::Simulator`（`include/simulator.h`：`set_input_value` / `get_port_value` / `tick` / `eval_combinational`）。

---

## 4. 成本清单（护栏 + 登记面）

| 项 | 落点 | 形态 | 成本 |
|---|---|---|---|
| 新依赖边界护栏 | `scripts/verify_ch_verif_no_forbidden_dep.sh` | 照 `verify_ch_dev_no_forbidden_dep.sh`（C1 源码正向 / C2 反向 / C3 `.d` 闭包 + `--self-test` 投毒） | 中 |
| example-only 头登记 | `.rddf/checks/example-only-headers.tsv` | **逐头一行**（先例：`include/ch-dev/ch_mem_mapped_ram_slave.h:59`、`ch_mem_mapped_reg_block.h:60`） | 低 |
| 库族分类表 | `include/AGENTS.md` | 新增「验证库」一档 + `ch-*` 前缀语义修订（D-A） | 低 |
| 场景覆盖登记面 | `.rddf/checks/ch-verif-scenario-coverage.tsv` + `scripts/verify_ch_verif_scenario_coverage.sh` | 守恒 + 列纯度 + `--self-test` | 中 |
| 护栏可达性台账 | `.rddf/checks/guard-reachability.md` | 新护栏 MUST 登记（`scripts/verify_guard_reachability.sh` 双向 1:1） | 低 |
| 既有护栏连带 | `verify_agents_size` / `verify_docs_links` / `verify_public_api_visibility` / `verify_header_self_contained` / `verify_header_odr` | 新头 MUST 自包含 + 无孤儿 + 登记 | 低 |

---

## 5. AC 草案（可勾选；给 planner 立 improvement / builder 立 change 时用）

- **A1（L1 · 驱动 · 单拍 + 错误码）**：Driver 在 `ChMemMappedRamSlave` / `ChMemMappedRegBlock` 上：写后读回 == 手推期望；非法 `size`/`len`/`burst`/`opcode` ⇒ **返回** `kRespSlaveErr`（不抛断言失败）；`id` 回显一致。
- **A2（L1 · 多拍）**：`len=1` 的读收 2 拍并按 `last` 拼接；写侧 beat 的 `last` 与 `len` 一致。
- **A3（L1 · 反压容忍）**：Driver 在经 `MemMappedCore` 的路径（`ChStreamDCache::up`）上跑通读/写，**全程等 `ready`**，不假设 `ready==1`。
- **A4（L2 · 应答 + shadow）**：Responder 以 4B 字节道 shadow 存储应答 DUT 主端读请求 ⇒ DUT 读回 == shadow 期望；部分字节写（`wstrb`）后邻字节保持。
- **A5（L2 · 错误注入）**：Responder 可注入 `kRespDecErr` / `kRespSlaveErr` ⇒ DUT 侧可观测到错误档。
- **A6（L3 · 场景 + 记分板）**：一个业务场景 = 步骤序列（配置 → 触发 → 轮询 → 校验）+ 记分板断言（写后读回一致 / id 配对 / 无重复丢失 / 错误码符合期望）。
- **A7（复用面）**：同一套 Driver/Responder **复用覆盖 ≥ 3 个不同的 MemMapped ch-* IP**（ch-dev RAM / ch-dev RegBlock / ch-cache / ch-cpu bridge 任选组合）。
- **A8（双后端）**：A1–A7 的判据在 **interpreter + verilator** 双跑绿（`DUAL_BACKEND_TEST_PAIR`）。
- **A9（护栏 + 登记）**：新增依赖边界护栏与场景覆盖护栏均带 `--self-test`（投毒必红 / 还原复绿）；`example-only-headers.tsv` 逐头登记；`include/AGENTS.md` 库族分类表同步；`guard-reachability.md` 登记；既有护栏（`verify_agents_size` / `verify_docs_links` / `verify_header_self_contained` / `verify_header_odr` / `verify_public_api_visibility`）全绿。

---

## 6. 切片计划

| 切片 | 内容 | 覆盖 IP | 出口判据 |
|---|---|---|---|
| **S1** | L1 Driver（单拍 + 多拍 + 反压 + `resp` 返回 + `id` 回显 + 记分板）+ ctest `test_ch_verif_driver` | ch-dev RAM、ch-dev RegBlock（2 个） | A1 + A2 + A3 |
| **S2** | L2 Responder（4B shadow + 错误注入）+ 接到 cache `down` / bridge `fabric` | + ch-cache、ch-cpu bridge（累计 ≥ 4 个） | A4 + A5 + A7 |
| **S3** | L3 场景 DSL + 记分板 + 场景登记台账 + 覆盖护栏 + 一个真实业务场景（ch-riscv mini SoC：s1 MMIO 窗口写寄存器 → 读回 → 触发 s0 RAM 写 → 读回比对；外加一条错误路径） | + ch-riscv mini SoC 装配层 | A6 + A8 + A9 |

---

## 7. 技术坑（实现前必须带进设计，逐条有对策）

1. **端口束命名反直觉**（§1）⇒ 库头文件顶部 MUST 写死对照表；命名避免与 canonical 对调。
2. **TB 只能驱动「无内部 driver 的 `ch_in`」**：被 `<<=` 过的端口是内部线，TB 写无效（AGENTS.md 已登记该反模式）⇒ Driver/Responder 绑定时 MUST 校验绑定口未被内部驱动。
3. **反压**：现有 helper 直接 `REQUIRE(ready==1)` ⇒ 接真实 fabric 立刻死锁 ⇒ 新库 MUST 等 `ready`（`kMaxBeats` 之外还要有超时上界）。
4. **错误码是返回值不是断言**：ch-dev 非法请求 ⇒ `kRespSlaveErr`（`openspec/specs/ch-memmapped-device/spec.md:68-70`）；canonical core 窗口未命中 / 非法 opcode ⇒ 错误应答路径（`include/interconnect/core/mem_mapped_core.h:77-286`）⇒ API MUST 返回 `resp`。
5. **多拍语义**：`len` = 拍数 − 1（`fields.h:51`）⇒ 读侧收 `len+1` 拍、写侧 `last` 必须与 `len` 一致。
6. **W-before-AW skid**：写 beat 可能先于地址到达（`.rddf/reviews/generic-interconnect-architecture-2026-12-verify.md:56-61`）⇒ Driver 必须能「先发 beat、等 addr」。
7. **顺序不可假设**：canonical core **读写分方向**仲裁（ADR-099 §1.2 ⑩ 引 `include/interconnect/core/mem_mapped_core.h:45-47,288-343`）⇒ 记分板 MUST 按 `id` 配对，不得依赖完成顺序（除非 DUT 契约明文保证）。
8. **单 outstanding**：ch-dev 合计单 outstanding ⇒ Driver 串行化发起（并发发起会被 `ready=0` 挡）。
9. **shadow 的字节语义**：4B 银行 + `wstrb` 选字节、**无 RMW** ⇒ shadow 写模型不得整字覆盖。
10. **双后端时延**：verilator 侧长事务/长场景耗时 ⇒ 场景长度有界 + ctest `TIMEOUT` 按仓内惯例标注。

---

## 8. 与既有决策的关系（自查）

- **不与任何已签批 ADR 冲突**（本提案只新增测试侧库 + 场景语料，不改任何硬件 IP 的决策）。
- **唯一需要修订的既有口径**：`include/AGENTS.md` 库族分类表的「`ch-*` 前缀 = 可复用组件库」语义（D-A1a）⇒ 属 ADR 修订面，builder 不自行改。
- **不新建 openspec change / 不写 improvement**：立项与 AC 编号由 planner 阶段补（沿用仓内既有分工）。
