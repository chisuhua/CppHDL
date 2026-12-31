# 设计：ch-verif 边界流族（单通道 Producer/Consumer + 面语义 traits + 并列记分板）

> **决策面**：`docs/adr/ADR-105-ch-verif-stream-family-traffic-generator.md`（**Accepted** · 2026-12-31 用户签批）
> **审稿记录**：`.rddf/reviews/ADR-105-ch-verif-stream-family-traffic-generator.md`（oracle 2 轮 + critic 1 轮 · 0 BLOCKER）
> **本文件定位**：**实施设计**（metis 第 1 轮登记的 9 项**立项前任务**在本文件落地 ⇒ 决策层的事实在 ADR，细则在本文件）
> **来源清单**：`.rddf/improvements/ch-verif-stream-family-2026-12.md`（metis 结论 N1–N27）

## 1. 实施顺序（DAG · metis N23）

> **护栏先行**：先落「护栏收紧 + 投毒负例」（红）⇒ 再落实现（绿）⇒ 每步带**否定对照**。

| 阶段 | 内容 | 依赖 |
|---|---|---|
| **S0 护栏收紧（红）** | ① 依赖护栏：C1 尖括号洞 + C3 禁表 + 各自投毒负例 ② 期望白名单护栏：词法禁项（include 类 / 符号类 / RNG / AXI-Lite / `PacketChannelPayload` / 测试侧 codec 导出符号）+ 各自投毒负例 ③ 新护栏骨架 `verify_ch_verif_coverage.sh`（台账空 ⇒ 报红）+ `--self-test` 投毒清单 ④ 诊断行检查（扩 `expect_compile_failure.cmake` 或新脚本 + 自测） | — |
| **S1 库头** | `include/ch-verif/ch_verif_stream.h`：`StreamProducer` / `StreamConsumer`（纯端口 traits · 编译期守卫）⇒ `ch_verif.h` 聚合 | S0 |
| **S2 记分板** | `StreamScoreboard`（带通道句柄）+ L1/L2 两层不变量 | S1 |
| **S3 控制面** | 纯值脚本（`StallScript` / `SelectScript`）+ 测试侧 `SelectDriver`（`MemMappedBfm` 子类） | S1 |
| **S4 表 B 逐行夹具** | 行 1 bridge（CPU 侧 + `fabric` Responder）· 行 2 core I/D 腿 · 行 3 fetch · 行 4 data · 行 5 mux | S2 · S3 |
| **S5 编译负例 + 正例对照** | 三 token 负例 TU（面形状 / 角色方向 / 叶位宽）+ 正例 TU（显式实例化被测方法） | S1 |
| **S6 词法禁项落地** | S0 已建的判据逐条投毒复跑 | S0 |
| **S7 台账** | `.rddf/checks/ch-verif-coverage.tsv`（**依赖 S4 的用例名冻结** ⇒ 必须在 S4 之后） | S4 · S5 |
| **S8 CI / 锚点 / 文档** | CI `EXPECT` 表 + 锚点 + 描述同步面 + ADR-104 Amends ①–④ | S7 |
| **S9 回归** | 全部护栏清单 + 全量重建 + `ctest` | S8 |

## 2. `(类, 端口组)` 提取算法（metis N2 · V10 的**判等对象**）

> **口径**：判等对象 = **(`__io` 所属类, 具名端口组) 对集合**（**不是**类名集合 ⇒ 内部实现类与流面类可同时出现在同一类上）。

| 步 | 规则 |
|---|---|
| ① 枚举对象 | `include/ch-*/**`（**除** `include/ch-verif/**` ⇒ 非组件库）内含 `__io(` 的文件；剥注释后取 `__io` 块的**成员声明** |
| ② 组名 | `__io` 块的**顶层成员名**（如 `up` · `down` · `a_in` · `ports` · `dw`）；**对已知 bundle 结构体展开到叶集合**：`ChStreamMuxPorts<N,T>` ⇒ `in{i}_payload`/`in{i}_valid`/`in{i}_ready`/`out_payload`/`out_valid`/`out_ready`/`select`（`select` 随 `N` 变 ⇒ 记为 `select`）；`StreamInPorts<P>` / `StreamOutPorts<P>` ⇒ `payload`/`valid`/`ready`；`ChCpuBridgeDwPort<true,PDW>` ⇒ `dw_in` 的三叶（`false` 特化 ⇒ **空组**）；canonical `MemMappedSlavePorts` ⇒ 20 个 `ch_out` 叶 |
| ③ 类名归一 | 去**模板实参**（`ChStreamMux<N,T>` ⇒ `ChStreamMux`）· `ChStreamICache` ⇒ `ChStreamDCache`（别名归一）· **别名不重复计类** |
| ④ 条件特化 | 取**并集**（同一类在不同特化下的端口组并集）并在台账标注「特化差异」⇒ 登记行按**类**聚合，不按特化重复 |
| ⑤ 逐类登记 | 既有 **26** 个 `__io` 类（ch-cpu 22 / ch-cache 1 / ch-dev 2 / ch-stream 1）**逐一**登记进「表 A 覆盖」或「表 C 显式排除」（**禁**「N 个 `__io`」式模糊计数）⇒ 登记行数 = 26（可机判） |

## 3. 角色与 traits 契约（V2 · V3 · V4）

### 3.1 三物理维度误绑（固定 token · V2）

| 维度 | 构造 | 固定 token |
|---|---|---|
| 面形状 | 把整束端口结构（如 `MemMappedMasterPorts`）当单通道三叶面传入 | `ch-verif-stream-face-shape` |
| 角色方向 | 把 DUT **输出**侧（`StreamOutPorts` / `out_*`）绑 producer；把 DUT **输入**侧（`StreamInPorts` / `a_in`）绑 consumer | `ch-verif-stream-role-dir` |
| 叶位宽 | `payload` 宽度 ≠ traits 声明宽 或 > 64；`valid`/`ready` 宽度 ≠ 1 | `ch-verif-stream-leaf-width` |

- **防级联**：traits 内所有成员访问 MUST 用 `if constexpr (valid)` 包裹 ⇒ 除该 `static_assert` 外**零**形状硬错误。
- **诊断行判据**：现有 `tests/chlib/compile_fail/expect_compile_failure.cmake:21` 只做 `MATCHES "${TOKEN}"`（**不**排除形状硬错误）⇒ MUST 扩展为「stderr 含**静态断言诊断行**且 token 命中 **且** **不含** `no member named` / `no matching constructor` / `no type named`」⇒ 新脚本或该 cmake 的新模式 + **自带 `--self-test`**（负例：源码行里含 token 字样的**硬错误** ⇒ 检查脚本 MUST 判失败 ⇒ 证明不是裸 grep）。
- **正例对照**：MUST **显式实例化被测方法体**（`template class StreamProducer<GoodTraits>;` 或直接调用 `drive_phase`/`sample_phase`）⇒ 否则成员体不被编译 ⇒ 正例假绿。

### 3.2 traits 的「不持 `Simulator&`」作用域（metis N5）

- **traits 方法**与 **D4 的期望纯函数**：MUST NOT 持 `Simulator&`（⇒ 结构上无法回读仿真值）。
- **角色类**（`StreamProducer` / `StreamConsumer`）：**持** `Simulator&`（沿用 `MemMappedBfm` 绑定惯例；否则无法 `set_input_value` / `get_port_value`）。

### 3.3 `ready` 的驱动归属与绑定校验（metis N15）

| 端口位置 | `ready` 由谁驱动 | 角色 |
|---|---|---|
| DUT **输入**侧（`StreamInPorts` · `a_in` · `in{i}_*`） | **DUT** 驱动 | producer **只采样** `ready` |
| DUT **输出**侧（`StreamOutPorts` · `r_out` · `i_r` · `d_r` · `r_in` · `out_*`） | **BFM（consumer）** 驱动（默认 **1**，`StallScript` 按拍覆盖） | consumer 驱动自己那侧 `ready` |

- **每通道一个角色实例**（多通道 DUT MUST 多实例）⇒ 绑定校验（沿用 `detail::require_bindable`：`num_srcs()==0` + node id 在 `data_map()` + 同 Simulator 不重复绑）⇒ **只校验本角色自己驱动的 `ch_in` 叶**（consumer 采样的 `payload`/`valid` 是 DUT `ch_out` ⇒ `num_srcs()>0` 属正常 ⇒ **不**误拒）。
- `drive_phase()` 是**唯一**写 `ready` 的位置（⇒ 脚本不可能改 `valid`/`select`/payload）。

### 3.4 mux 特化边界（metis N16）

| 项 | 口径 |
|---|---|
| `N` | ∈ {2, 3, 4, 8}；`N=2` 时 `select` 仅 1 bit ⇒ **无越界编码** ⇒ 越界用例只在 `N=3`（`select` 2 bit ⇒ `select=3` 可表示） |
| 越界期望 | `out_valid=0` 且全部 `in{i}_ready=0`（ADR-100 D4 表）⇒ 必含具名用例 |
| `T` | `ch_uint<W>`（`W ≤ 64`，与 `ch_stream_mux.h:184` 的既有 `static_assert` 同口径）为主判据；`T=ch_bool` 至少一条 smoke |
| `rst_n` | mux **无** `rst_n` ⇒ 该夹具 MUST NOT 调 `set_reset_source`（否则 `get_port_value` 空指针） |
| `select` 归属 | `ch_in` 标量（TB 侧驱动）⇒ 表 C MUST 给 `ChStreamMux` 的 `select` 端口组归属行 |

## 4. 两层不变量（V5 · V3 规格）

### 4.1 L1 通道局部

| # | 不变量 | 采样 | 证据归属 |
|---|---|---|---|
| L1-1 | **DUT 输出反压保持**（consumer 侧）：上拍沿前 `valid && !ready` 且**非复位期** ⇒ 本拍 `(valid, payload)` MUST 与上拍相同 | 相位② `eval_combinational()` 后、相位④ `tick()` 前的**沿前快照** | **DUT 行为证据**（观测 `ch_out`） |
| L1-2 | **源端自检保持**（producer 侧）：同式，比较 producer **自己驱动**的输出 | 同上 | **BFM 自检** ⇒ MUST NOT 计入 DUT `@observe` 功能证据 |

### 4.2 L2 拓扑匹配（四类）

| 拓扑 | 期望来源 | 比对 | 禁止 |
|---|---|---|---|
| 1:1 直通 / loopback | 期望队列**只在 `submit(payload)` 时**压入 TB 纯 C++ 激励值 | 沿前握手时取 DUT `ch_out` 值与队首**按位置逐笔**比对（序 + 值 + 笔数） | 禁「值互不相同」；禁「任意时刻两端 payload 逐拍相等」 |
| bridge（行 1） | 手推映射真值表 + 预装载 `fabric` 图案；**非法请求**期望 = `opcode_err` **单拍脉冲** + **无 `r_out` 响应** + **下游请求计数不增**（**仅 bridge 成立** —— 核与单元的 `opcode_err` 恒 0） | 与 DUT 观测口逐项比对 | 禁跨 `A`/`DW` ↔ `R` 套「笔数相等」或「payload 相等」 |
| core / fetch / data（行 2–4） | **TB 响应计划**（`status`/`tag`/`data` 的手推映射）+ 器件**真实观测口**（`fetch_err`/`data_err`/`obs_*`） | 同上 | 禁套 bridge 的 `opcode_err`/`r_out` 公式 |
| mux（行 5） | producer 的 **C++ 模型值**（本拍选定要驱动的 C++ 状态 · **非** `get_port_value(in{k}_payload)`）+ **select 计划值** | 与 DUT `out_payload`/`out_valid`（`ch_out`）同拍比对 | 禁回读自有 `ch_in` 当期望 |

### 4.3 通道句柄与 M3 的构造（V5）

- `StreamScoreboard` API：`expect(ch, payload)` / `on_complete(expected_ch, observed_src_ch, value)` ⇒ **携带通道句柄**。
- **通道句柄类型** = **指向 BFM 实例的 `const void*`**（生命周期 = 该 `TEST_CASE` 内；**不得**跨 `TEST_CASE` 复用 ⇒ 句柄失效即抛异常）。
- **M3 构造**：A 通道交 `[0x11, 0x12]`、B 通道交 `[0x21]` ⇒ 令 `observed_src_ch = B` 而 `expected_ch = A` ⇒ MUST 抛 **`stream-xchan`**（**不是**靠「跨通道取队首」这种 scoreboard 看不见的事件 ⇒ 单通道 FIFO 无法判别 ⇒ 必须靠**句柄**）。

### 4.4 复位 / 清空 / 超时 / quiescence（metis N14）

| 项 | 口径 |
|---|---|
| 复位期驱动值 | producer 驱动 `payload=0` · `valid=0`；consumer 驱动 `ready=1`（默认值） |
| `notify_reset()` | 清 BFM **在途激励**队列与握手游标（`StreamScoreboard` 持有的期望**不**由复位清 · 跨复位期望登记是合法场景 ⇒ 期望由测试侧显式管理）；**不清**测试侧尚未 `submit` 的 pending（pending 属测试计划 ⇒ 复位后仍可提交） |
| 跨复位释放 | L1 保持类判据在复位期**豁免** ⇒ MUST 有**专门用例**（复位释放后的第一拍不得误报保持违规） |
| `idle()` | consumer 无「在途事务」概念 ⇒ `idle()` **恒真**（`observed_` 是历史观测记录 · 期望判定归 `StreamScoreboard`）；**期望为空时收到握手 MUST 抛 unexpected**（**先于** idle 判定）⇒ 防静默漏判 |
| quiescence K | **可调参数**（默认 **4** 拍无新握手）⇒ 判笔数只在该窗口之后 |
| 超时 | 所有等待带 `max_cycles` ⇒ 超时抛**具名异常**（沿用 ADR-104 D5） |

## 5. 控制面脚本机制（metis N6 · V4）

| 项 | 口径 |
|---|---|
| `StallScript` | 签名 `(uint64_t cycle) -> bool`；**只返回 ready 位**；**不持** `Simulator&`；**禁改** `valid`（⇒ V5 的 M2 违规不会被合法化） |
| `SelectScript` | 签名 `(uint64_t cycle, const PrevScriptState&) -> uint32_t`；**只返回整数值** |
| `PrevScriptState` 字段 | `{ uint64_t cycle; uint32_t select_plan; bool out_valid_prev; bool out_ready_prev; }`（上拍的**计划值**与握手状态 ⇒ 非仿真回读） |
| `cycle` 归属 | **BFM 本地计数**（每个 BFM 自增；调度器不暴露全局拍号 ⇒ 避免耦合） |
| `select` 写入落点 | **测试侧**一个 `MemMappedBfm` 子类 `SelectDriver`：`drive_phase()` 内调 `SelectScript` 并 `set_input_value(select_port, v)` ⇒ `register_bfm` 进**同一** `MemMappedScheduler`（⇒ 库内核不接触 `select`） |
| 首拍 / 复位期 | `SelectScript` 的**初值** MUST 有定义（复位期与首拍：取**计划表首项**或调用点显式给初值） |

## 6. 宿主 codec 落点（metis N17）

| 项 | 口径 |
|---|---|
| 位置 | `tests/ch_verif_stream_codec.h`（**测试侧**支持头 · 纯 `uint64_t` 位运算/掩码） |
| 内容 | CPU-profile 字段（`addr`/`size`/`len`/`mask`/`tag`/`dst`/`opcode`/`last`）↔ `uint64_t` 互转（**纯宿主 C++**） |
| 位宽真值源 | `PA=60` · `PDW=49` · `PR=53`（`include/ch-cpu/core/channel_profile.h:82-93`）⇒ codec 头内 `static_assert` 钉死各字段偏移与总宽 |
| 禁项 | **禁**在流 BFM 驱动路径调 `ch_cpu_pack`/`ch_cpu_unpack`（**建 HDL 节点**的硬件算子）· **禁**改 `include/ch-cpu/**` · 该头的**文件名与导出符号** MUST 进 V12① 禁项表（库内不得出现） |

## 7. 词法禁项宿主与词表（metis N11 · V3②/V8③/V12①）

**宿主**：`scripts/verify_ch_verif_oracle_whitelist.sh`（**已在 CI** 跑主判据 + `--self-test` ⇒ **零新增调用点成本**）。

| 类别 | 判据 | 词表 / 规则 | 投毒负例 |
|---|---|---|---|
| include 类 | **只剥注释、保留字符串**（引号 include 的路径是**字符串字面量** ⇒ 剥字符串即判据自毁） | 禁命中 `ch-stream/` · `bundle/` · `ch-cpu/` | 各一条 |
| 符号类 | 剥注释**与**字符串 | 禁 `.select` 成员访问；禁器件/面专属符号（`ChCpu` · `PacketChannelPayload` · `ChStreamMux` · `ChCpuMemBridge` · `RamSlave`） | 各一条 |
| RNG 类 | 剥注释与字符串 | 禁 `<random>` · `mt19937` · `uniform_int_distribution` · `std::rand` · 词边界 `rand\s*\(` | 一条 |
| AXI-Lite 类 | 剥注释与字符串 | 禁词边界 `\b(awvalid\|awready\|wvalid\|wready\|bvalid\|bready\|arvalid\|arready)\b` · `axi4_lite` | 一条 |
| codec 支持头 | 剥注释与字符串 | 禁 `ch_verif_stream_codec`（文件名与导出符号） | 一条 |

⚠️ **每条 MUST 各配投毒负例** ⇒ 缺宿主 = 判据空转 = 恒绿 ⇒ 禁。

## 8. 依赖护栏收紧（V1 · metis N4）

| 项 | 口径 |
|---|---|
| 正向白名单 | **配置逐字不变**（新增流族头不引入新依赖 ⇒ C1 命中集不变）⇒ 需一条「**配置逐字相同**」的机判（比对配置项集合，非实际命中串） |
| C1 尖括号洞 | `<...>` 中明显属于项目库的顶层前缀（`ch-stream/` · `bundle/` · `ch-cpu/` · `ch-cache/` · `ch-dev/` · `cpu/` · `axi4/` · `noc/` · `interconnect/` · `core/`）MUST NOT 无条件豁免 ⇒ 按白名单判定 ⇒ 各一条投毒负例 |
| C3 禁表 | 增加 `/include/ch-stream/` 与 `/include/bundle/` ⇒ 投毒负例 |
| 收紧误红 | **收紧 ≠ 扩白名单** ⇒ 正向白名单**逐字不变**（任何误伤都算实现缺陷） |

## 9. 覆盖清单台账格式（V9 · metis N2）

| 列 | 语义 |
|---|---|
| `device` | 器件/组件模板特化类别（**去模板实参**；`ChStreamICache` ⇒ `ChStreamDCache`） |
| `face_family` | 面族（`canonical-memmapped` · `cpu-profile` · `ready-valid`） |
| `channel_group` | 具名通道组（`a_in` · `dw.dw_in` · `r_out` · `i_a` · `i_r` · `d_a` · `d_dw` · `d_r` · `a_out` · `dw_out` · `r_in` · `in{i}_*` · `out_*`）**集合** |
| `roles` | 角色组（`StreamProducer` / `StreamConsumer` 集合） |
| `carrier_cpp` | **具体** `.cpp` 相对路径（**禁通配 / 禁「同上」**） |
| `carrier_case` | 具名 Catch2 `TEST_CASE` **全名**（含 `[interpreter]` / `[verilator]` 后缀之外的**用例名**） |
| `kind` | `covered`（表 B）· `baseline`（表 A）· `excluded`（表 C） |
| `exclusion_class` | 排除项类别（`internal-stage-token` · `ch-flow-family` · `non-flow-scalar` · `internal-impl`） |
| `reopen_predicate` | 排除项的**机判式重开触发谓词**（**禁空占位**）：① 叶签名集合相对基线快照变化 ② `ch_flow\s*<` 实例化出现（扫描域 = `include/**` 除 `include/ch-verif/**`） |
| `baseline_snapshot` | 基线快照（叶签名集合 / 成员名集合的**摘要**） |

- **比较键** = `device` + `channel_group`（集合）+ `roles`（集合）+ `kind` ⇒ **不比散文**（`夹具前提` 等散文列变化**不**触发误红）。
- **双向校验**：台账集合 **==** 清点集（`(类, 端口组)`）⇒ 缺登记 ⇒ 红；台账多行 ⇒ 红。

## 10. 新测试文件踩既有护栏的坑（metis N18）

| 坑 | 纪律 |
|---|---|
| 命名 | 用例文件 MUST 落 `tests/**/test_ch_verif_*.cpp`（⇒ 扫描面 ①）· `tests/compile_fail/**` 负例 TU **不**含 Catch2 宏（豁免 ≠ 免检） |
| 标记 | 每个 `TEST_CASE` 块内 MUST 含 `// @expect-source:` 与 `// @observe:`（`@observe` 填 DUT **输出**端口名） |
| `rst_n` | 凡实例化带 `rst_n` 的组件（`ChCpuMemBridge` / `ChCpuCoreT` / `ChFetchUnitT` / `ChDataUnitT` / `ChMemMappedRamSlave` / `ChMemMappedRegBlock` / `ChStreamDCache`）⇒ **逐 `TEST_CASE` 驱动** `rst_n`；且**注释里不写这些带 `rst_n` 的类名**（`verify_rst_n_wiring.sh` 是文本判据 ⇒ 注释提及也算 ⇒ 只写角色名） |
| ODR | 新头 `#pragma once` + 非模板自由函数 MUST `inline`；`ch_verif.h` include 它 ⇒ `tests/odr/test_ch_verif_odr_{a,b}.cpp` 自动覆盖（**不**新增 target） |
| 头登记 | 新头经 `ch_verif.h` include ⇒ 库侧有消费者 ⇒ **不**登记 `example-only-headers.tsv`（登记会触发 R5 必红） |
| 计数 | 新 `add_dual_backend_test` ⇒ `CTEST_TOTAL`（lib）· `VERILATOR_E2E_TOTAL` · `DUAL_BACKEND_PARITY_TOTAL/PAIRS`（若用 `DUAL_BACKEND_TEST_PAIR`）· compile-fail target 只影响 `CTEST_TOTAL` 与 non-perf 快照 |

## 11. 复位 / 空闲 / 超时的用例清单（V5 配套）

| # | 用例 | 期望 |
|---|---|---|
| R-1 | 复位期（`rst_n=0`）一拍的驱动值 | producer `payload=0`·`valid=0`；consumer `ready=1` |
| R-2 | 复位释放后的第一拍 | L1 保持判据**豁免**（不误报） |
| R-3 | 复位时在途期望 | `notify_reset()` 清空 ⇒ 复位后无残留期望 |
| R-4 | 期望队空时 DUT 冒出一笔握手 | MUST 抛 **unexpected**（**先于** idle 判定） |
| R-5 | `max_cycles` 到界 | MUST 抛具名超时异常（消息含端口/通道名） |
| R-6 | quiescence K 拍窗口内**无**新握手 | 笔数判定成立；窗口内有新握手 ⇒ 笔数不判（延后） |

## 12. 风险与回退

| 风险 | 缓解 |
|---|---|
| traits 过度设计 | 泛化上限 = 覆盖表 A/B 既定流面所需的**最小抽象**；第三个**器件族**出现前不得再泛化 |
| 收紧类护栏误红既有写法 | 正向白名单**逐字不变**；每条收紧各有**正例**（合法写法不误报）+ 投毒负例 |
| 词法禁项误伤 | 词表用**词边界**（禁裸 `select` ⇒ 用 `.select` 成员访问）；`PacketChannelPayload` 等**具名**符号 |
| 台账与实现漂移 | 台账行**依赖用例名冻结** ⇒ 台账 MUST 在 S4 之后写；护栏双向精确相等 |
| 共享文件竞态（与 X1 change 并行） | 互斥清单已登记 ⇒ **后合入者统一刷新** |
| 复位/空闲语义分歧 | §4.4 / §11 逐条钉死 + 具名用例 |

## 13. 实施期裁决（2026-12-31 · 用户裁决 C）

**问题**：`ChCpuCoreT` 无法经 `VerilatorBackend` 初始化 —— 其子模块级间 payload
（`id_stage.out_payload` 210 bit · `ex_stage.out_payload` 190 bit · `mem_stage.out_payload`
153 bit）是 `type_output` 节点且 > 64 bit ⇒ 撞 ADR-035 R3 的 64-bit 端口上限
（实测 `PortBitwidthOverflow: port id 1634 has bitwidth 153 > 64`）⇒ 表 B 行 2（core I/D 腿）
的 `DUAL_BACKEND_TEST_PAIR` 的 verilator 半被 WARN-skip（`verilator=RAN` 计数 0）。

**裁决（用户 · C）**：放宽 `VerilatorBackend` 的 64-bit 上限到**只查顶层端口**。

**落地**（`src/core/verilator_backend.cpp` + `tests/dual_backend_fixture.h`）：

| 项 | 口径 |
|---|---|
| 「顶层端口」判定 | 端口节点归属的组件是**根组件**（`owner->parent() == nullptr`），或节点无归属（clock/reset） |
| `build_port_access_table` | >64 的后代 `type_output` ⇒ 跳过（不进 `port_access_`）；顶层 >64 仍报 `PortBitwidthOverflow`（既有 `WideSignalRejection` 用例不回归） |
| `emit_sim_main_postlude` | 同上范围：不为后代宽端口生成 accessor `case`（`QData` cast 在 `VlWide` 字段上编译不过） |
| `dual_backend_fixture.h::max_top_output_bitwidth` | 同口径（只扫顶层输出）⇒ 预检不再因后代宽输出 skip |
| AGENTS.md / `verilator_backend.h` 描述 | 64-bit 上限描述改为「仅顶层端口」+ 后代宽 `ch_out` 是内部信号 |

⇒ 表 B 行 2 的 dual 测试恢复双后端（core 测试 `DUAL_BACKEND: verilator=RAN`）。
