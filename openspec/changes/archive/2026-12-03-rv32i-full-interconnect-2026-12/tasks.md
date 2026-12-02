# Tasks: full 线 **full 互连落地 + 核纯化**（C-B5a = S4c-3a）

> **批次编号**：a1–a4（**一批一提交** · 每批自身站住绿）
> **依据**：`proposal.md` 的 AC1–AC7 · `design.md` §1–§9 ·
> `.rddf/checks/decision-request-c-b5-s4c3-scope-2026-12.md`（用户裁决 2026-12-02）
> **前置**：C-B4 已归档（`2026-12-02-rv32i-full-dma-boot-2026-12`）✔

## 0. 基线

- [x] B.0 **事实取证**（`design.md §1` 的 F1–F14 逐条带出处）· **用户裁决**（范围 = 拆两批 ·
      本批 = 完整核纯化 · D11 改口径 · mini 不动 · MMIO 挂 Lite）⇒ 落
      `.rddf/checks/decision-request-c-b5-s4c3-scope-2026-12.md`
- [x] B.1 **立项**：`proposal.md`（AC1–AC7）· `design.md` · `tasks.md` · spec delta
      （新增 `rv32i-full-memory-bus` · MODIFIED `axi-interconnect-routing` / `axi-dma-boot` /
      `rv32i-mmio-channel`）⇒ ⇒ `openspec validate --strict` exit 0

## 1. a1 —— **接线批**（核纯化 + SoC 级互连 + 装载迁移 + 判据迁移）· **一批一提交**

> ⚠️ **为什么 a1 / a2 / a3 合并成一批**（2026-12-02 立项后补测）：**三者互为依赖** ⇒ ⇒
> 拆开则**工作树不可能绿**（违反「每批自身站住绿」）：
> · 核一旦移出 TCM ⇒ ⇒ SoC 必须**同批**提供 SoC 级 TCM + 互连（否则核的访存无处落地）；
> · `prog_*` 一旦从核移除 ⇒ ⇒ SoC 必须**同批**接管装载（否则固件装不进去 ⇒ ⇒ 全线红）；
> · 核级判据（`test_rv32i_full_core` / `test_full_line_fetch_divergence` / `test_full_mmio`）
>   依赖**核内**的 TCM ⇒ ⇒ 必须**同批**迁到 SoC 级（否则判据失去被测对象）。
> ⇒ ⇒ **a1 = 一个原子接线批**（含三处联动）· 判据（等价性 / DECERR / 变异）另起 a2。

> **a1 进度（2026-12-02 · 已完成）**：T1.1–T1.11 **全部落地并逐条取证**
> ⇒ ⇒ 核端口 **117**（V1/V2/V3 三方闭环绿）· 核级三条判据 + `test_dma_boot`(11) +
> `tb_riscv_full_soc`(8) 逐字绿 · `verify_full_fetch_isolation` PASS。
>
> **本批实测发现两条**（如实登记，不留静默尾巴）：
> · **F-a1-1（已修）**：分层发射器拒收 **3 处未驱动输入** —— `top_core_i_rid`
>   （SoC 漏接 `m1_rid`）+ `dcache.b_resp` / `b_valid`（`DCacheSync` 的两个**死输入**：
>   模块内零读取点，但 MUST 有确值）。⇒ ⇒ 平铺仿真把它们读成 0 所以**测试全绿**，
>   只有分层产物的 undriven-input 判据（ADR-072 D1-f）如实拒绝。
>   ⇒ ⇒ 修复：SoC 补接 `core.io().i_rid <<= xbar.io().m1_rid`；核内在 `d_*` 边界上
>   显式 tie `b_resp=0` / `b_valid=false`（B 通道丢弃的**语义落点**）。
>   ⚠️ 残余（**交 backlog**）：`DCacheSync` 的 `b_resp` / `b_valid` / `b_ready` 是
>   **死端口**（无读取点 · `b_ready` 恒真）⇒ ⇒ 属 `include/cpu/**` 的既有债，
>   本批**不**改（共享件零 diff）。
> · **F-a1-3（文档订正 + 库层债务登记）**：`design.md §3.4` 的装载伪码初稿写成
>   「`itcm_slave.tcm_addr ← select(prog_active, …)`」⇒ ⇒ **不可实现**（那 5 根是
>   `TcmAxiSlave` 的**输出** ⇒ SoC 只能读）⇒ ⇒ 已按实际实现（**存储侧选通**）订正；
>   同时订正「装载期 AXI 写被**背压**」这句措辞 —— `tcm_ready` 是**死输入**（模块内
>   零读取）⇒ ⇒ 真实语义 = 「装载的地址/数据选通赢 ⇒ 装载期的 AXI 写被**吞掉**」
>   ⇒ ⚠️ **改前同型**（旧核的 `islave.tcm_ready <<= select(prog_active, false, …)`
>   同样是空操作）⇒ ⇒ **语义逐字保持 · 无回归**。
>   ⇒ ⇒ 库层三条既有缺陷/死代码已登记为 `design.md §9.1` 的 **R1 / R2 / R3**
>   （R1 = `TcmAxiSlave` 的 AR/W 并发窗口 ⇒ W beat 被丢 ⇒ 从口永久卡死 ⇒ **a2 探测**）。
> **a2 进度（2026-12-02 · 已完成 · 待提交）**：新增 `examples/riscv-full-soc/tests/
> test_full_interconnect.cpp`（**38 断言 / 4 用例**）+ test-only 探针
> `examples/riscv-full-soc/tests/full_interconnect_probe.h`；窗口表抽成独立头
> `examples/riscv-full-soc/src/full_soc_interconnect_map.h`（**产品与判据同源**）。
> ⇒ ⇒ **U1/U2/U3** 窗口路由（kItcm → s0 · kDtcm → s1 · 窗口下标 == 从口下标）·
> **U4/U5** 未映射（MMIO 段）⇒ **DECERR**（`rresp`/`bresp` = `2'b11`）+ **ID 回显** ·
> **U6** b 批预留窗口 ⇒ 路由到 s2 且**无响应**（**不是** DECERR）·
> **U7** D 侧 store → load 同一地址 ⇒ **读回 42**（⇒ ⇒ **R1 的 AR/W 并发窗口在本负载下不可达**）。
>
> **等价性（AC4 · T2.1）的证据链**（**相对 + 绝对**两条都有）：
> · **相对**（改路径前 == 改后）：a1 前后**既有判据的期望值逐字未变且逐字仍绿**
>   —— `test_dma_boot`(11) · `tb_riscv_full_soc`(checks=8) · 三条核级判据(7/14/88) ⇒ ⇒
>   这本身就是「改前 == 改后」的**逐拍**证据（期望值未动 ⇒ 实测值逐字相同）。
> · **绝对**（手推值）：新增 U1–U7 的期望值**全部手推**（窗口下标 / DECERR 码 / ID 回显 /
>   读回值 42）⇒ ⇒ **禁抄仿真输出**这条纪律在本批得到落实。
> · **TCM 内容逐字**：受「SoC 根端口面 9 ⇒ 看不到 D-TCM 内容」限制 ⇒ ⇒ 内容面判据落在
>   **核级装配**（U7）⇒ ⇒ 与 SoC 侧**不可直接对照**（harness 的 TCM 从口是**别名**解码）⇒
>   ⇒ 如实登记为**判据的层次边界**（已在判据文件头声明）。
>
> **变异自证（T2.3 · 实测记录）**：
> · **M1'（有效 · 运行期必红）**：把 **w2（预留窗口）的 base** 错开一个窗口
>   （仍按 size 对齐 ⇒ 编译期护栏放行）⇒ ⇒ 判据 **U6 红**（`s2_arvalid` 变 false）⇒ ⇒
>   还原 + 重建 ⇒ **复绿**（38 断言）✔
> · **M2（有效 · 运行期必红）**：把 **w1 改成 MMIO 段**（并**同步去掉**两条
>   `static_assert`，否则编译期即拒收 ⇒ 测不到运行期判据）⇒ ⇒ 判据 **U3 / U4 / U5 红**
>   ⇒ ⇒ 还原 + 重建 ⇒ **复绿** ✔
> · **M1（**无效变异** · 如实登记）**：把 **w1 的 base** 改错 ⇒ ⇒ **编译失败**
>   （本批加的 `static_assert`「窗口 1 MUST 等于库层表 kDtcm」承重）⇒ ⇒ 按纪律
>   「编译失败 ⇒ 跑的是旧二进制 ⇒ 假绿」⇒ ⇒ **该次运行的结果作废**（不计入判别力证据）
>   ⇒ ⇒ 改用 M1'（不被编译期护栏覆盖的那一条）⇒ ⇒ 顺带证明**编译期护栏本身有判别力**。
>
> **demo 固件的地址修正（F-a1-2 收口）**：D 侧 store 改用 **D-TCM 全局地址**
> （`lui x2, 0x80010` + `sw x1, 0(x2)`）⇒ ⇒ C++ 侧 / `.sv` 侧 / `test_rv32i_full_soc`
> **三处同改** ⇒ ⇒ 期望值重推（**手推**：写回数 1 → **2**）⇒ ⇒
> **副作用是正向的**：两个计数**不再相等**（store 1 · writeback 2）⇒ ⇒
> 「事件源接反 ⇒ 判据恒绿」那个**结构性盲区被关闭**（期望源 §「小程序」已登记）。

> · **F-a1-4（已修 · 产物面判据抓到的真缺陷）**：`xbar` 的 **s2 / s3 tie-off 位宽错** ——
>   10 处响应面输入（`bid` 4 位 / `bresp` 2 位 / `rdata` 32 位 / `rid` 4 位 / `rresp` 2 位）
>   被统一写成 `ch_bool(false)` ⇒ ⇒ **平铺仿真读 0 完全不报错**（C++ 侧 6 个判据全绿）
>   ⇒ ⇒ **只有产物面判据抓到**：独立 Verilog TB 对层次化产物编译时
>   `WIDTHEXPAND` ×10 ⇒ `%Error: Exiting due to 10 warning(s)` ⇒ ⇒
>   `verify_examples_rtl_sim` ④ 红。⇒ ⇒ 已按**逐口真实位宽**重写（ID=4 · 响应码=2 ·
>   数据=32）⇒ ⇒ Verilator 编译零告警 + 独立 TB `RESULT: checks=8 fails=0` ✔
>   ⚠️ **教训（已写进根 `AGENTS.md`）**：**tie-off MUST 用该口的真实位宽** ——
>   平铺仿真对位宽**不敏感**（常量 0 在 1 位与 32 位口上等价）⇒ ⇒ 位宽错**只**在
>   产物面（Verilator `WIDTHEXPAND`）暴露 ⇒ ⇒ 接线批 MUST 自带一次**产物面编译**。
> · **F-a1-2（留 a2 收口）**：SoC 级 demo 固件的 `sw x1, 0(x0)` 访问**地址 0** ——
>   旧拓扑靠 `TcmAxiSlave` 只看低 12 位**别名**到 D-TCM[0]；新拓扑地址 0 **未映射**
>   ⇒ ⇒ 互连自应答 DECERR ⇒ 写入**落空**（`store_count` 仍 +1，因为 D-L1 是
>   write-through，不等写响应）。⇒ ⇒ a1 **保持**期望值逐字（红→绿判据不变），
>   a2 的「未映射 ⇒ DECERR 且 TCM 内容不变」判据 + 把 demo 固件改用**真实 D-TCM
>   全局地址**（`0x8001_0000`）同批收口。
>
> 实测订正（**与立项时的估算不同**）：
> · **D 侧 = 22 根**（AR 6 + R 5 + **AW 6** + W 5 ⇒ 立项时漏了 `aw_ready`）
> · **I 侧 = 29 根**（共口 mux 的 s 面**没有 `w_id`** ⇒ 立项时按 30 算）
> · ⇒ 核端口面 = 2 + (67 − 3 + 22 + 29) = **117** ✔（**总数不变**，但拆分要按实测口径）
> · ⇒ SoC 侧接线注意：`AxiInterconnect4x4` 的每面是 **30 根**（**有 `w_id`**）·
>   `TcmAxiSlave` 的 AXI 面是 **29 根**（**无 `w_id`**）⇒ ⇒ `m1_wid` 与 `s0_wid` / `s1_wid`
>   **无对应** ⇒ MUST tie 0 / 丢弃（不得漏）。

- [x] T1.1 `examples/riscv-full/src/rv32i_full_core_top.h`：**移出** `itcm` / `dtcm` / `islave` /
      `dslave` 四个子件（**TCM 全部移出核**）⇒ ⇒ 核保留 `pipeline` / `icache` / `imux` / `dcache` /
      `mmio_master`（**零功能删减** · AC1）
- [x] T1.2 同文件：**引出 D 侧 22 根 `d_*`**（AR 6 + R 5 + AW 6 + W 5 · **无 ID** · **无 B**）
      + **I 侧 29 根 `i_*`**（AR 7 + R 6 + AW 7 + W 5 + B 4 · **含 ID**）⇒ ⇒ 全部**具名**
      （`ident{"name"}` 且 `ident == name`）⇒ ⇒ 核端口面 **69 → 117**（AC2）
- [x] T1.3 同文件：**移除** `prog_we` / `prog_addr` / `prog_data` 三根端口（TCM 移走后核内无装载目标）
      ⇒ ⇒ ⚠️ `obs_data_rdata` 的**取源** MUST 随 D-TCM 移出而改道（D-L1 的读回数据）⇒ ⇒
      **端口语义登记**进契约表（不得静默改义）
- [x] T1.4 `examples/riscv-full-soc/src/rv32i_full_soc_top.h`：新增 `FullSocInterconnectMap`
      （4 窗口 · **下标 == 从口下标** · 逐段派生自 `riscv::kItcm` / `kDtcm` + 逐段 `static_assert`）
      ⇒ ⇒ w0 = I-TCM · w1 = D-TCM · w2/s3 = 预留（tie 0）· **MMIO 段 MUST NOT 进表**（AC3）
- [x] T1.5 同文件：新增 `AxiInterconnect4x4` 实例（**m0** = 核 `d_*` · **m1** = 核 `i_*` ·
      **s0** = SoC 级 I-TCM 从口 · **s1** = SoC 级 D-TCM 从口 · s2/s3 tie 0）⇒ ⇒
      m0 面的 **ID tie 0** + **B 通道丢弃** + **`bready` tie 1**（否则从口写通道挂死 · `design.md §3.1`）
- [x] T1.6 同文件：新增 **SoC 级 I-TCM / D-TCM**（`ch_layer<TcmAxiSlave>` + 内联 `ch_mem` ·
      与既有 `srcslave` + `src_mem` 同型）⇒ ⇒ `rst_n` 由 `!ext_rst` 驱动（低有效）
- [x] T1.7 同文件：**装载路径迁移** —— SoC 根的 `prog_*`（**3 根 · 根端口面仍 9** · ADR-077 D3）
      驱动 **SoC 级 I-TCM** 的装载口（TCM 面）⇒ ⇒ 装载**优先**于 AXI 写（装载期 DMA 的写被背压）
      ⇒ ⇒ 语义与改前**逐字相同**（`design.md §3.4` 的选通式）
- [x] T1.8 同文件：`itcm_init` / `dtcm_init` 的**透传改道**到 SoC 级 TCM（构造**签名不变** ⇒
      既有 TB **零改动**）
- [x] T1.9 **核级判据迁移**：`examples/riscv-full/tests/test_rv32i_full_core.cpp` ·
      `test_full_line_fetch_divergence.cpp` · `test_full_mmio.cpp` ⇒ ⇒ 三者的被测对象从
      「核（**含** TCM）」改成「SoC 级装配（核 + SoC 级 TCM）」⇒ ⇒ 断言**逐字保留**（期望值不变）
      ⇒ ⇒ ⚠️ 这三条的**期望值是手推的** ⇒ ⇒ 迁移 MUST NOT 改期望值（只改被测装配）
- [x] T1.10 登记面同批重算：核端口契约表（`examples/riscv-full/AGENTS.md` · 69 → 117 行）·
      `verify_no_duplicate_rv32i_headers.sh` 的 C6 逐线快照 ·
      `verify_riscv_soc_core_ports.sh` 的期望表 ⇒ ⇒ **三方闭环**（V1/V2/V3 全绿）
- [x] T1.11 **本批的绿判据**：C-B4 的 `test_dma_boot`（**11 断言**）与 `tb_riscv_full_soc`
      （**checks=8 fails=0**）**逐字仍绿**（AC5）· 迁移后的三条核级判据**逐字仍绿**
      · `verify_full_fetch_isolation.sh` PASS（共享件零 diff）

## 2. a2 —— **判据批**（等价性 + DECERR + 变异自证）

- [x] T2.1 **等价性判据**（AC4 · **承重**）：同一固件在「改路径前 / 后」**逐拍**比对
      ① `store_count` ② `writeback_count` ③ 取指地址序列 ④ `line_id` ⑤ D-TCM 内容 ⑥ I-TCM 内容
      ⇒ ⇒ 期望值 MUST **手推**（禁抄仿真输出）⇒ ⇒ **相对**（前 == 后）+ **绝对**（手推值）**两条都要**
      ⇒ ⇒ 基线取法 = **只读命令**（`git show <base>:<path>` 重演基线版本）
      ⚠️ **本 change 的实测捷径**（合法且更强）：`test_dma_boot`(11) / `tb_riscv_full_soc`(8) /
      三条核级判据的**期望值在 a1 前后逐字未变**且**逐字仍绿** ⇒ ⇒ 这已构成「绝对判据的
      改前 == 改后」证据；T2.1 还要补的是**相对判据的观测面**（取指地址序列 / TCM 内容逐字）。
- [x] T2.2 **未映射地址判据**：D 侧访问 MMIO 段地址 ⇒ 收到 **DECERR** 且 D-TCM 内容不变
      ⇒ ⇒ 断言「**有响应且是 DECERR**」（不是「没有响应」）
      ⚠️ **可判定性**：核的 MMIO **pre-cache 旁路**会把 `0x8010_0000` 段截在 D-L1 **之前**
      ⇒ ⇒ 这类地址**永远不会**到 `d_*` 主口 ⇒ ⇒ 判据必须落在**互连层**（用
      `FullSocInterconnectMap` 实例化 `AxiInterconnect4x4` 的 test-only 装配 ·
      断言 s0..s3 的 `arvalid`/`awvalid` 恒 0 + `rresp == 2'b11` / `bresp == 2'b11` +
      ID 回显）⇒ ⇒ **不是**在 SoC 顶层观测（那里结构性看不到）。
- [x] T2.3 **变异自证 ≥ 2 条**（各自必红）：如「把 D-TCM 的窗口 base 改错一位」/「去掉 m0 的
      `bready` tie 1」⇒ ⇒ 记录实测（无效变异 MUST 如实登记）
- [x] T2.4 **读后写序判据**（新增 · 探测 `design.md §9.1` 的 **R1** 可达性）：
      D 侧「**store → load 同一地址**」⇒ ⇒ 读到的值 MUST 等于刚写的值（**手推**）
      ⇒ ⇒ 该判据红 ⇒ ⇒ 说明 `TcmAxiSlave` 的 AR/W 并发窗口（`ar_ready` 不看
      `w_active` ⇒ W beat 被丢 ⇒ 从口卡死）**可达** ⇒ ⇒ 升级为**阻塞缺陷**
      ⇒ ⇒ 库层修复另立 change（`include/axi4/**` ⇒ 不在本 change 的 scope）
      ⇒ ⇒ 本批只登记，不静默放过

## 3. a3 —— 产物面（扁平 / 层次化 + 独立 TB + 期望源）

### 3.1 a3 的子项

> **a3 进度（2026-12-03 · 已完成）**：**本批无代码改动** —— 四项判据的证据在 a1/a2 已产生
> （批次纪律是「每批自身站住绿」，不是「每批必须有 diff」⇒ a3 与 a4 合并推进）。
> · **T3.1** 层次化 module 集 **14 → 17** · 根端口面 **9 不变** ⇒ 期望源 §产物形态 已订正
>   （原值 **10** 在 a1 之前就已陈旧：实测 14 ⇒ a1 后 17）。
> · **T3.2** `verify_examples_rtl_sim` PASS（**20 项** · ⑧ 四件套「manifest 端口表 == 产物端口表」
>   · ⑧'「层次化形态成立（module 数 17 · 根 = `top`）」· ⑧⁗ 顶层端口身份 1:1）。
> · **T3.3** 独立 `.sv` TB **两形态共用** ⇒ 扁平与层次化各 `RESULT: checks=8 fails=0`
>   ⇒ ⇒ 「层次化静默退化成扁平」由 ⑧' 抓（⑧ 对它结构性失明）。
> · **T3.4** mini 线零回归面**复跑全绿**：`rv32i_rtl_sim_env` PASS ·
>   `verify_rv32i_official_rtl --subset 8` **PASS=10 FAIL=0** · `verify_flat_rtl_emit` PASS ·
>   `verify_hierarchical_rtl` PASS（R1–R8 + R8′ + R9）· `verify_full_fetch_isolation` PASS
>   （**R3 共享件零 diff** = `stages/if_stage.h` + `rv32i_pipeline.h`）。

- [x] T3.1 层次化产物：module 集变化（14 → ?）· 根端口面 **9 不变** ⇒ ⇒
      `.rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-soc` 的期望源同批更新
- [x] T3.2 `scripts/verify_examples_rtl_sim.sh` 的 ⑧（四件套：manifest 端口表 == 产物端口表）·
      ⑧'（层次化形态：module 数 + 根 = `top`）⇒ ⇒ 全绿
- [x] T3.3 独立 Verilog TB（`tb_riscv_full_soc.sv`）**两种形态共用** ⇒ ⇒ 逐字仍绿
- [x] T3.4 `rv32i_rtl_sim_env.sh` + `verify_rv32i_official_rtl.sh` + `verify_flat_rtl_emit.sh`
      ⇒ ⇒ 全绿（mini 线零回归面）

## 4. a4 —— 收口

⚠️ **编号订正（2026-12-02 · a2 批）**：本节子项原写作 `T3.1`–`T3.4`，与 §3 的 `T3.1`–`T3.4`
**同号** ⇒ ⇒ 进度追溯会串号 ⇒ 改为 `T4.1`–`T4.4`（原有的 `T4.5` 不动）。

> **a4 进度（2026-12-03 · T4.1–T4.4 已完成 · T4.5 归档待做）**

> **critic 第 1 轮（2026-12-03 · 归档前增量审稿）= REJECT → 已闭合**：
> · **BLOCKER（1 条 · 已修）**：`specs/rv32i-full-memory-bus/spec.md:20` 写「I 侧 MUST 出现
>   `awid`/`arid`/**`wid`**/`bid`」，但 **`i_wid` 在实现中不存在**（核 `__io` 零命中 · 117 契约表无
>   `top_core_i_wid` · `rv32i_full_soc_top.h:417` 注释「核 I 侧没有 `w_id`」⇒ `m1_wid` tie 0）
>   ⇒ ⇒ 且与同一份 delta 的 Requirement 正文自相矛盾（I 侧 **29** = AR7+R6+AW7+**W5**+B4；含 `wid`
>   则是 30）⇒ ⇒ **归档会把一条假 MUST 冻进主 spec**（下游按 spec 接线会找不存在的端口）。
>   **同根因第二处** = `design.md §5.1` 的 I 侧写行列（列了 17 个名字却标 **16**，多出的正是 `i_wid`）
>   ⇒ ⇒ **修 ①** spec：I 侧改为 MUST 出现 `awid`/`arid`/`rid`/`bid` + 显式 **MUST NOT `wid`**；
>   **修 ②** design：删 `i_wid` 并在表下注明「核 I 侧 = mux 的 s 面 · 不带 W 数据 ID」。
>   ⇒ 复核：`verify_openspec_delta` 4/4 绿 · `grep -nE "i_(arid|rid|awid|bid|wid)"` 核侧 = 4 命中
>   （`i_wid` 零命中）· 端口计数不变（117 = 框架 2 + 自有 115）。
> · **SHOULD_FIX（2 条 · 记录后放行）**：① proposal「What Changes 第 6 条」把 **D11 的 dated
>   addendum** 写成本批交付项 ⇒ 已改写为「**待 architect** · 本 change 不改 ADR · 登记于 §5 A1」
>   ② 两条已登记债务的**跨 change 耐久性**（「互连路由无 Verilog 侧等价判据」+「D11 addendum 待补」）
>   ⇒ ⇒ 承接点 = **T4.5 回填母 improvement 时 MUST 写进残余段**（先例 = 决策请求文件 `:181` 的
>   「待 architect」形态）⇒ 已并入 T4.5 的验收项，不在本批遗漏。
> · **NIT（1 条 · 已修）**：§5 A3 行的「**a5 前** MUST 合并」是悬空批次号（本 change 只有 a1–a4）
>   ⇒ 改为「随 T4.5 归档合并」。
> · **三条 focus 的判定**（原文誊写见 `.rddf/reviews/rv32i-full-interconnect-2026-12-arch-review.md`）：
>   ① 契约面外移**不构成**隐式耦合（内存总线契约正上移到 capability spec · 窗口表归 SoC 装配 ·
>   ADR-077 D1/D3 + ADR-084 D1=B/Q0 全部保持）② 判据层次**足以支撑归档**（探针与产品共用窗口表头 ·
>   库层 `test_axi_interconnect_4x4` 已有双后端覆盖 · 残余失明面已三处登记）
>   ③ spec/ADR 矛盾窗口**真实但可接受**（spec 是单一真相 · D11 决策面不变 · dated 注记机制成熟）。

> · **T4.1** 全量重建 0 error + 全量 `ctest -LE perf` **286/286 全绿**（a1 是 285 ⇒ +1 = 本批新判据）·
>   `verify_examples_rtl_sim` / `verify_guard_reachability` / `verify_test_counts` /
>   `verify_example_assertion_quality`（新条目 38 ≥ 38）/ `verify_product_lines` /
>   `verify_dual_backend_parity` / `verify_examples_rtl_sim_coverage`（守恒 30 == 18 ∪ 12）/
>   `verify_openspec_delta`（4/4）/ `verify_rst_n_wiring` / `verify_assertion_quality_fixtures` /
>   `verify_public_api_visibility`（含 `--self-test`：M1–M5 各自转红）全 PASS；
>   新 target 的 C3 侧单独取证 = 直跑 `exit=0` + 日志 **0** 条 error/fatal。
> · **T4.2** mini 零回归四条：`tb_riscv_soc` **checks=16 fails=0**（直跑）· `tb_rv32i_soc`
>   **24/0**（`verify_examples_rtl_sim` 内）· `verify_riscv_soc_core_ports --line riscv-mini`
>   PASS（53 端口契约）· `verify_full_fetch_isolation` PASS（R3 共享件零 diff）
>   ⇒ R1/R2/R3 三条库层残差**逐条未修**（按 §9.1 登记，不在本 change 修）。
> · **T4.3** 登记面已落地：2 个锚点随 a2 改 + `product-lines.md` **重生成**（派生物不可手改）+
>   **补 a1 遗留的登记债**：`public-api-surface.md` 加**移除 1 行**（`Rv32iFullCoreTop::prog_*`）·
>   **行为变更 1 行**（69 → 117 · D 侧无 ID 无 B ⇒ `m0_bready` MUST tie 1 · MMIO 不进表 ⇒ DECERR）·
>   **新增 2 行**（两组主口 · `FullSocInterconnectMap`）+ **1 个 `re` 型机械探针**
>   ⇒ 锚点 `EXPECTED_PROBES` 51 → **52** · `EXPECTED_REMOVAL_ROWS` 34 → **35**（护栏是棘轮：
>   本次新增**自己把它推红过一次** ⇒ 证明登记面有判别力）+ `docs/CHANGELOG.md` 置顶本批条目。
>   ⚠️ `input-port-required-registry.md` **实测无需改**（本批未新增带风险输入的组件类；
>   `TcmAxiSlave.rst_n` 行已在表内且 `verify_rst_n_wiring` PASS）。

- [x] T4.1 全量 `cmake --build`（0 error）+ 全量 `ctest -LE perf`（全绿）+
      `verify_examples_rtl_sim.sh` + `verify_guard_reachability.sh` + 全部受影响护栏
- [x] T4.2 mini 零回归四条（AC6）：`tb_rv32i_soc` 24/0 · `tb_riscv_soc` 16/0 ·
      `verify_riscv_soc_core_ports.sh --line riscv-mini` PASS · `verify_full_fetch_isolation.sh` PASS
      （R1/R2/R3 · 共享件零 diff）
- [x] T4.3 登记面：5 个全局锚点（✅ a2 已改 `CTEST_TOTAL` / `EXAMPLES_TEST_SOURCES` +
      `product-lines.md` 已重生成）+ ⚠️ **`public-api-surface.md` 的 a1 遗留登记债**
      （`Rv32iFullCoreTop` 移除 `prog_we`/`prog_addr`/`prog_data` + 端口面 69 → 117 ·
      MUST 走「移除 / 改名登记」）+ `docs/CHANGELOG.md` 一行
      （`input-port-required-registry.md`：**实测无需改** —— a1/a2 未新增带风险输入的组件类，
      `TcmAxiSlave.rst_n` 行已在表内且 `verify_rst_n_wiring` PASS）
- [x] T4.4 验收报告 `.rddf/reviews/rv32i-full-interconnect-2026-12-verify.md`（逐条 AC + 工具证据 +
      遗留清扫 + 已用轮次）
- [x] T4.5 归档（`openspec archive` + `rddf archive-sync`）+ 回填母 improvement（S4c-3a 已闭）·
      **残余段 MUST 显式写进以下三条**（critic 第 2 轮 NIT：不能只写「残余 = b 批」）：
      ① b 批（L2 + DRAM）② **ADR-078 D11 的 dated addendum 待 architect**（非 b 批语义内）
      ③ **互连路由在 Verilog 侧是否等价 = 无判据**（full 线 `VERILATOR_E2E=0` / dual parity = 0）
      + roadmap C-B5 行

> **归档完成（2026-12-03）**：change 归档为
> `openspec/changes/archive/2026-12-03-rv32i-full-interconnect-2026-12/`；4 个 spec delta 合并进
> 主 spec（`axi-dma-boot` MODIFIED · `axi-interconnect-routing` ADDED · **`rv32i-full-memory-bus`
> 新建**（3 条 requirement）· `rv32i-mmio-channel` MODIFIED）；`rddf archive-sync` ⇒
> `iteration.json` 已对账（`status = archived`）；母 improvement `.rddf/improvements/
> rv32i-soc-platform-2026-11.md` 的 `残余` 段已写进**三条残余**（① C-B5b = L2 + DRAM
> ② ADR-078 D11 dated addendum 待 architect ③ 互连路由在 Verilog 侧是否等价 = 无判据）
> + `进度` 段已记本批；roadmap C-B5 行 + §3.7 已更新。
> **验收**：`.rddf/reviews/rv32i-full-interconnect-2026-12-verify.md`（AC1–AC7 全通过 · 轮次 **1/3**）
> **架构面审稿**：`.rddf/reviews/rv32i-full-interconnect-2026-12-arch-review.md`
> （critic 2 轮：第 1 轮 REJECT ⇒ BLOCKER = spec delta 写了实现不存在的 `i_wid` ⇒ 已修
> ⇒ 第 2 轮 APPROVE）

## 5. 待 architect 的 addendum（**builder 不单方面改 ADR**）

| # | 待补 | 归属 |
|---|---|---|
| A1 | ADR-078 **D11** 的 dated addendum（「不经 full 互连」限定为 S4c-2 批内 · 目标仍是 I-TCM） | `docs/adr/ADR-078-...md` §2.11 |
| A2 | ADR-077 **D1** 的 dated addendum（full 线的核复合体**不再含 TCM** · 两线形态分叉的理由） | `docs/adr/ADR-077-...md` §2.1 |
| A3 | capability `axi-dma-boot` 的「DMA 数据面直连 I-TCM 从口（**不经 full 互连**）」⇒ 改写为「**目标** MUST 是 I-TCM」 | 本 change 的 spec delta（MODIFIED · 已落 `specs/axi-dma-boot/spec.md`）⇒ **随 T4.5 归档合并**（原写「a5 前」是悬空批次号：本 change 只有 a1–a4） |

⚠️ **A1 / A2 是 ADR 面** ⇒ ⇒ 本 change **不**改这两个 ADR ⇒ ⇒ 登记为 residual + 交 architect
（先例 = C-B3 的「口径偏差如实登记」）。

## 6. 预存红（**非本批引入 · 如实登记**）

| # | 护栏 | 现象 |
|---|---|---|
| ① | `verify_port_naming.sh` | 5 条未登记的非合规端口（`tcm_axi_slave.h` 的 `rst_n` · `rv32i_full_pipeline.h` 的 4 根）—— **本批的新端口 MUST 全部具名** ⇒ **零新增债** |
| ② | `verify_example_assertion_quality.sh` | `test_rv32i_soc_dual_parity` 逐用例计数 14 ≠ 分析器 15（raw string 破坏 brace-matching） |
| ③ | `verify_example_test_wiring.sh` | `test_rv32i_soc_dual_parity` 退出码 **124**（护栏内 300 s 预算 · 机器慢） |
| ④ | `run_all_ported_tests.sh`（默认 30 s/例） | `tb_riscv_soc` 退出码 **124**（判据本身 `checks=16 fails=0`）—— **CI 同样红**（run `46867171163` ⇒ `PASS 29 / FAIL 1`）⇒ 先例 = `.rddf/reviews/rv32i-full-soc-assembly-2026-12-verify.md:82` |
| ⑤ | `run_all_ported_tests.sh`（默认 30 s/例） | `tb_riscv_full_soc` 本机 124（判据本身 `checks=8 fails=0`）⇒ 与 **a0（`dafea15c`）同机交替计时对照**：a0 48/34 s · head 57/27 s ⇒ **无系统性变慢** ⇒ 本机数受**负载**污染（4 核 · load 19 · 另一会话在跑测试）⇒ ⇒ **未抬 30 s 默认值**（不放松判据）|
| ⑥ | `update_test_count_anchors.sh --check` | **空转**：解析式 `^[-*] KEY: [0-9]+` 只认**标量**锚点，而 S4c-0 起锚点是**分组**（`lib=…`）⇒ 五个锚点全报「没有该锚点 ⇒ 跳过」并**以绿退出** ⇒ ⇒ 却被既有验收报告当**证据引用** ⇒ **登记为残留 · 本 change 不修**（不在 CI 内；真门 = `verify_test_counts.sh`，实测它抓到了本批的锚点漂移）|
