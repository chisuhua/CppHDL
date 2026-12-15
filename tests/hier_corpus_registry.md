# 层次化路径的语料级回归 · **登记表**

> **权威**：本文件是「**哪些既有语料的 DUT 被层次化路径覆盖**」的**唯一登记处**
> ⇒ ⇒ 护栏 `scripts/verify_hier_corpus_coverage.sh` 对它做**三向双向核对**：
> ① **登记 → 用例**（登记的每个 DUT MUST 有语料回归用例）
> ② **用例 → 登记**（每个语料回归用例涉及的 DUT MUST 在本表里）
> ③ **★ 语料 → 登记**（**所有**在 dual-backend 语料里**带子组件**的 DUT MUST 在本表
>    **或** 在下方的**豁免表**里 + 原因）
>    ⇒ ⇒ ⇒ **这一条才是让栅栏不随时间退化的机制**（★ 固定清单是 snapshot，不是 fence）。

## 覆盖的两层（T0 / T1）

| 层 | 覆盖什么 | 成本 | 判别力 |
|---|---|---|---|
| **T0 产物级** | 发射**成功** · `ForceLayer` 下**真的分层**（≥2 module）· 派生端口集**自洽** · **确定性**（两次发射逐字节相同）· 层次化产物 **≠** 扁平产物 · **lint** 门 | 低（lint 只需 `--lint-only`，**不编译**） | 抓**发射器/分析层**的硬失败 |
| **T1 行为级** | 逐拍**等价**（扁平 ≡ 层次化） | 高（每 DUT **2 次**编译：flat + hier） | 抓**语义**错误（兄弟边接错 / 端口方向互换 / 1 拍错位） |

## 登记清单

| DUT 类型 | 语料文件 | 覆盖层 | 结构类 | 判别力上限 / 已知边界 |
|---|---|---|---|---|
| `Rv32iPcDut` | `tests/test_rv32i_arch_dual.cpp` | T0 | 单子组件（带 1 个 `ch_reg`） | 顶层只有 **1** 个 output ⇒ 「观测集合内部互换」这一维**不存在** |
| `ClintDut` | `tests/test_rv32i_arch_dual.cpp` | T0 | 单子组件（带 4 个 `ch_reg` · `mtime` 自由运行） | 顶层 **2** 个 output（32 bit / 1 bit）⇒ 无「同宽可交换」问题 |
| `CsrBankDut` | `tests/test_rv32i_arch_dual.cpp` | T0 | 单子组件（带 9 个 `ch_reg`） | ⚠️ **`interrupt_req` = `timer_interrupt_pending \| external_interrupt_pending`** ⇒ 它是另 2 个观测的**确定函数** ⇒ **恒相关** ⇒ 「逐拍全等」**分不清**它被交换（★ 本 change **只**做 T0 ⇒ 不做逐拍 ⇒ 该上限在此登记） |
| `StageDut` | `tests/chlib/test_pipeline_dual.cpp` | T0 | 单子组件（带 1 个 `ch_reg`） | 顶层只有 **1** 个 output |
| `ChainDut` | `tests/chlib/test_pipeline_dual.cpp` | T0 | 单子组件（带 3 级 `ch_reg`） | 顶层只有 **1** 个 output |
| `ModuleValueTransferTop` | `tests/test_module.cpp` | T0 | 单子组件（**0 reg** ⇒ **纯组合**） | ⚠️ 子组件**时序缺陷不可测**（纯组合）· 顶层只有 1 个 output 且 **≡ 激励** ⇒ 观测**不携带信息**（⇒ 只做 T0 ⇒ T0 不看观测面 ⇒ 无影响） |
| `ModuleChainTop` | `tests/test_module.cpp` | **T0 + T1** | ★ **C2**：兄弟跨模块边 + **同类型多实例** | ⚠️ 纯组合（子组件 **0 reg**）⇒ **时序判别力 = 0** ⇒ ★ T1 只覆盖**连线语义**；★ 发射器按 `sanitize(module_type_name)` 分组并编号 ⇒ 产出 `<Type>` / `<Type>_1` **两份同体 module** ⇒ ⇒ 这是 C2 的**真正**判别点 |
| `ModuleIoDirectionTop` | `tests/test_module.cpp` | **T0 + T1** | ★ **C1'**：**双子组件**（两个 `ModuleDataProcessor`） | ⚠️ 纯组合 ⇒ **时序判别力 = 0** ⇒ T1 只覆盖**连线语义**（两个子组件的 `select` 两路） |
| `ICachePrefetch` | `examples/riscv-mini/tests/test_cache_smoke.cpp` | **T0 + T1** | ★ **C3**：root 持 `ch_mem` + 子组件带 AXI 端口 | ⚠️ **已知观测偏差**：内层 `miss`(1 拍 `sread`) 与 `axi_addr`(当拍地址) 存在 **1 拍错位** ⇒ ⇒ 比对时 **MUST NOT** 把它当缺陷（★ 但它**不影响**逐拍等价：比的是 flat ≡ hier ⇒ ⇒ 两侧**同样**错位） |
| `VMemArgTop` | `tests/test_mem_port_arg_cross_layer_values.cpp` | **T1** | ★ **C4**：root 持 `ch_mem` + **mem 端口实参跨层**（`(ii)` 形态） | ⚠️ **判别力的真实来源**：① **手推绝对基准**（`0xD0 + addr`）—— ⚠️ 「层次化 ≡ 扁平」**抓不到**「两侧同错」（实测：地址偏移 1 ⇒ `res.equal` 仍 `true` ⇒ ⇒ 同构缺陷 ⇒ ⇒ 只有手推基准能抓）；② **产物级声明断言**（父 body 内 MUST 有显式 `logic` 声明 ⇒ ⇒ 非 implicit wire）。★ **形态** = ADR-066 决策 ⑦ 的 `(ii)`（mem 本体与使用者同 module · 仅 `addr`/`en`/`wdata` 实参视线跨层 · 且相邻）⇒ ⇒ 产物形态 = 决策 ⑧（复用决策 ① 的父侧落点网）⇒ ⇒ 对应的负向桶 `(iii)`（非相邻实参）见 `tests/test_mem_port_arg_cross_layer.cpp` |
| `VMemArgWriteTop` | `tests/test_mem_port_arg_cross_layer_values.cpp` | **T1** | ★ **C4'**：**写侧**的 mem 端口实参**三槽全部**跨层（`addr` / `wdata` / `en`） | ⚠️ **判别力的真实来源**：① **手推绝对基准**（写侧期望 = **本拍** `wdata` —— ⚠️ 实测拍对齐 = **沿后**看到本拍写入值 ⇒ ⇒ 原按「沿前 ⇒ 上一拍」手推**不符** ⇒ ⇒ 已按实测订正并登记）；② ⚠️ **产物级是必需的** —— 实测：**解释器级判据对「分析层放行判定被收窄」零判别力**（变异 M8：实参槽判定收窄为「只有 `addr`」⇒ ⇒ 解释器级**全绿** ⇒ ⇒ **产物级**才转红）；③ ★ **`en` 未接上 ⇒ 写恒不发生** ⇒ ⇒ 观测值恒定 ⇒ ⇒ harness 的 `no-varying-signal` 判据**天然**抓住它（⚠️ 这也是「stim 必须含 `en` 列」的由来） |
| `ImmConsistencyDut` | `tests/test_rv32i_stage_dual.cpp` | **T0（支持边界）** | ✅ **可层次化**（ADR-066 决策 ① 落地后） | ★ `io().equal <<= (dec.io().imm == ids.io().imm);` ⇒ 根的 `equal` 由**两个子组件的 output 端口**驱动 ⇒ ⇒ 形态 = **族 ①/③**（父侧带运算消费子 `ch_out`）⇒ ⇒ 发射器为两个子输出各合成一根**父侧落点网**（网名 = 驱动端点的 ctx 全局名）⇒ ⇒ 父侧比较读那两根网 ⇒ ⇒ 同一子输出**既**直通父 `output` 端口、**又**参与运算 ⇒ ⇒ MUST 扇出**同一根**网（决策 ⑤）⇒ ⇒ 本行的用例从「拒绝边界」改为「**支持边界**」的钉桩。⚠️ **归因订正**：旧条目写「内部线网」+「需要隐式端口合成 ⇒ 发射器不支持」⇒ ⇒ 前者不准（是 **output 端口**）· 后者**已过时**（隐式端口合成 B2b 五批 2026-11-05 已全部落地）⇒ ⇒ 真实形态 = 「父侧带运算」= 台账行 16 |

## 结构类的覆盖情况（T1）

| 结构类 | 含义 | 代表 DUT | 状态 |
|---|---|---|---|
| **C1'** | **双子组件**（各自独立） | `ModuleIoDirectionTop` | ✅ |
| **C2** | **兄弟跨模块边** + **同类型多实例** | `ModuleChainTop` | ✅ |
| **C3** | **root 持 `ch_mem`** + 子组件带 AXI 端口 | `ICachePrefetch` | ✅ |
| **C4** | **root 持 `ch_mem`** + **mem 端口实参跨层**（`(ii)` 形态 · ADR-066 决策 ⑦/⑧） | `VMemArgTop`（读侧）· `VMemArgWriteTop`（**写侧** · 三槽全跨层） | ✅ |
| **C1**（原计划） | **双子组件**且**各自带寄存器** | — | ⏠ **仍记 backlog**：唯一候选 `ImmConsistencyDut` **现已可**层次化（见上表 · ADR-066 决策 ① 落地后）⇒ ⇒ 但本轮**未**据此改判 C1（判据 = 双子组件**各自带寄存器** ⇒ 需单独复核）⇒ ⇒ 状态不变 |

## 豁免表（**每个 MUST 有原因**）

| DUT 类型 | 原因 |
|---|---|
| `riscv::IdStage` | **2026-11-15 · B4 · C4 之后才成为复合 DUT**：立即数改由库组件 `riscv::Rv32iDecoder` 承担（内联的 5 种立即数生成 + 8 级 select 链已删）⇒ ⇒ 类体里出现 `ch_module<` ⇒ ⇒ 触发 ③。**它不是层次化输出目标**（它是 `Rv32iPipeline` 的**中间级** ⇒ 单独发射无意义）⇒ ⇒ 它作为流水线的一级被 `test_rv32i_stage_dual`（**flat** 用例）覆盖，且 `Rv32iPipeline` 的层次化形态**目前 fail-closed**（22 条跨 module 边）⇒ ⇒ 故**不纳入**层次化语料（**与 `riscv::ExStage` 同一理由**）|
| `TcmSlaveDut` | **2026-11-23 · S3（change `rv32i-dcache-burst-2026-11`）新增**：`axi4::TcmAxiSlave` + `riscv::DataTCM` 的**功能夹具**（`tests/test_tcm_axi_slave.cpp`），用于钉 `ARLEN=3` / `AWLEN=3` 的 burst 读写与 TCM 落值。**它不是层次化输出目标** ⇒ ⇒ 本 DUT 的形态（root 持 `ch_mem` + 子组件带 AXI 端口，即 C3）若要纳入层次化语料，MUST **单独**立一个 flat≡hier 等价用例（**本 change 未做** ⇒ 已记 backlog，不在此静默声称覆盖）⇒ ⇒ flat 行为由该文件的双后端用例（`DUAL_BACKEND_TEST_PAIR`）覆盖 |
| `riscv::ExStage` | **2026-11-14 · B4 · C3 之后才成为复合 DUT**：算术核心由库组件 `riscv::Rv32iAlu` 承担（内联 10 个分支已删）⇒ ⇒ 类体里出现 `ch_module<` ⇒ ⇒ 触发 ③。**它不是层次化输出目标**（它是 `Rv32iPipeline` 的**中间级** ⇒ 单独发射无意义）⇒ ⇒ 它作为流水线的一级被 `test_rv32i_stage_dual`（**flat** 用例）覆盖，且 `Rv32iPipeline` 的层次化形态**目前 fail-closed**（22 条跨 module 边）⇒ ⇒ 故**不纳入**层次化语料 |

| `Rv32iCoreTop` | **2026-11-24 · S4a-0（change `rv32i-commit-event-pulse-2026-11`）新增进 dual-backend 语料**：`examples/riscv-mini/tests/test_rv32i_soc_dual_parity.cpp` 追加 `DUAL_BACKEND_TEST_PAIR(Rv32iCoreTop, "Rv32iSoc - CommitEventPulse", …)` —— 判据是**提交事件端口的脉冲性**（`dbg_wb_write_en` / `obs_data_write_en`），**与层次化无关**。⇒ ⇒ **它的层次化产物另有专门判据**（`rv32i_rtl_sim_env.sh` 的 `checks=24` · `R8′` 顶层端口表 == 手推 **53** 根 · `verify_hierarchical_rtl.sh` R1–R8 + R8′ + R9），但**逐拍 flat≡hier 等价（T1）未覆盖** ⇒ ⇒ 若要纳入层次化语料 MUST 单独立一个 flat≡hier 等价用例（**本 change 未做** ⇒ ⇒ 记 backlog，**不静默声称覆盖**）|
| `AddrRegCache` | **2026-12-16 登记（既有基线红收口）**：`tests/test_full_fetch_golden.cpp` 的取指 golden 夹具 wrapper（`ch_reg` 驱动 `addr` + `ch_module<ICacheSync>`，令 0/1 拍时序差异可判别）。它**不是层次化输出目标**；flat 行为由该文件的 `DUAL_BACKEND_TEST_PAIR` golden 判据覆盖，**逐拍 flat≡hier 等价（T1）未覆盖** ⇒ ⇒ 显式豁免；若纳入层次化语料 MUST 单独立 flat≡hier 等价用例（记 backlog，不静默声称覆盖）|
| `WideTop` | **2026-12-16 登记（既有基线红收口）**：ADR-087 D2/D3 的 73 位内部 payload + 端口结构体夹具（`tests/fixtures/struct_73/hier_struct_73_dut.h`；`WideLeaf` 子组件 ⇒ 复合）。**不是层次化语料目标**：两形态发射/成层/lint/端口位宽由专用门 `scripts/verify_struct_73_rtl.sh` 钉住，flat 行为由 `tests/test_struct_73_dual.cpp` 双后端用例覆盖，**逐拍 flat≡hier 等价（T1）未覆盖** ⇒ ⇒ 显式豁免；若纳入层次化语料 MUST 单独立 flat≡hier 等价用例（记 backlog）|

> ⚠️ **豁免表不是垃圾桶**：每条 MUST 有**具体**原因 ⇒ ⇒ 护栏会核对「豁免的 DUT **确实**在语料里」
> ⇒ ⇒ ⇒ 「为一个早已不存在的 DUT 豁免」会被抓住。

### 豁免行的**写法要求**（★ 全部由机器核验 ⇒ ⇒ ⇒ 写错**必红**）

| # | 要求 | 护栏方向 | 违反时的现象 |
|---|---|---|---|
| ① | 原因 MUST **非空** | **③''** | 「豁免的 DUT 'X' **没有写原因**」 |
| ② | 原因 MUST NOT 是**占位符**（★ `—` · `-` · `N/A` · `NA` · `TODO` · `TBD` · `无` · `?` · `待定` ⇒ ⇒ **整串精确匹配**） | **③''** | 「原因是**占位符**（'—'）」 |
| ③ | 被豁免的 DUT MUST **确实**在语料的复合 DUT 集合里 | **③'** | 「不在语料的复合 DUT 集合里 ⇒ 豁免表成了垃圾桶」 |
| ④ | 被豁免的 DUT MUST **没有**语料回归用例（★ 「豁免」= 「**不覆盖**」） | **②** | 「有用例却**未登记** ⇒ 覆盖在暗中漂移」 |
| ⑤ | 同一个 DUT MUST NOT **既**在登记清单**又**在豁免清单 | **③'''** | 「既在登记清单又在豁免清单 ⇒ 两者互斥」 |

⚠️ **反例**（**必红**）：

```
| `Foo` | — |            ← 违反 ②（占位符）
| `Foo` |  |             ← 违反 ①（空原因）
| `Foo` | 暂不覆盖 |      ← ⚠️ **不**在占位符集合里 ⇒ ⇒ 绿 ⇒ ⇒ ⇒ 但它**不是**具体原因
                             ⇒ ⇒ ⇒ ⇒ ⇒ 真正的兜底是**人工评审**（机器只能判「占位符」）
```

⚠️ **限名注意**：豁免项按**简单名**匹配 ⇒ ⇒ ⇒ 语料里若以 `ns::Foo` 被调用 ⇒ ⇒ ⇒
豁免表写 `ns::Foo` 或 `Foo` **都可以** ⇒ ⇒ ⇒（★ 护栏方向 ③' 的比较**两侧都取简单名**）。

## 已知边界（**只登记，不清理**）

- ⚠️ **122 个叶子 DUT**（132 个 dual-backend DUT 里）**不在**本表 ⇒ ⇒ 理由：叶子在
  `ForceLayer` 下**仍只有 1 个 module** ⇒ ⇒ **逐拍**等价上**结构性零判别力** ⇒ ⇒
  它们**不是**有效回归对象 ⇒ ⇒ ⇒ 但它们**仍**是**发射器回归**的对象 ⇒ ⇒ 「全语料产物级」
  扫描记为 **backlog**（本 change 只做**复合** DUT）。
- ⚠️ **顶层只有 1 个 output** 的 DUT ⇒ ⇒ 「观测集合内部互换」这一维**不存在**
  ⇒ ⇒ 「逐拍全等」**分不清**输出被交换。
- ⚠️ **恒相关信号**（如 `CsrBankDut` 的 `interrupt_req`）⇒ ⇒ 同上。
- ⚠️ **纯组合 DUT**（子组件 0 reg）⇒ ⇒ 子组件的**时序缺陷**结构性测不出。

## 相关

- 护栏：`scripts/verify_hier_corpus_coverage.sh`（三向双向核对 + `--self-test`）
- 共享 fixture：`tests/hier_corpus_fixture.h`（T0 的通用判据）
- 公共 API：`include/hierarchy_equivalence.h`（P8 · 本 change **零**重复实现 ⇒ ⇒ 顺带是
  「公共面真的够用」的第三个消费方）
- capability：`hierarchical-corpus-regression`
