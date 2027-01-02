# ch-dev-dma-2027-01

**ac_sharing**: full
**source_improvement**: ch-dev-dma-2027-01
**siblings**: []

## Why

- **ADR-107 已 Accepted（2027-01-01 用户签批）**：现状 DMA = 两组件 + 裸线控制面（`AxiDma` AXI4 Full 主端 + `AxiDmaLiteRegs` AXI4-Lite 4KB 寄存器窗口 · SoC 顶层 19 根 MMIO + 9 根 `reg_*` + 4 根状态回线）⇒ 迁为**单个协议无关 IP `ChDma`**（寄存器与功能逻辑同属 DMA 本体 · 用户核心诉求）。
- **`axi4-legacy-retirement` 资产矩阵 B3**：DMA 含**主端数据面** ⇒ 不属从端设备库 ⇒ 需独立设计（`.rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md:83,106-108`）。
- **canonical 下游约束**：`ch-dev` 从端与 `ch-cache` 窗口内只认单拍 `len==0` + 全字 ⇒ 数据面改**单拍请求 + 内部分组**（ADR-107 D4）；旧 `axi-dma-boot` 契约语义（store-and-forward、读错不写目标、状态粘滞、irq、复位）保留并按 canonical 统一。
…

> 完整 Why 见 `.rddf/improvements/ch-dev-dma-2027-01.md`

## What Changes

**In Scope**:

- 新组件 `ChDma`（`include/ch-dev/peripherals/ch_dma.h`）：`up`（canonical 从端）+ `down`（canonical 主端数据面）+ 寄存器表 + 搬运控制/状态逻辑 + 根级 `rst_n` + 根级 `irq`；**一个 IP = 一个组件**；
- 复用 ADR-106 共享 canonical 从端骨架（**不重复创建**）与 `up↔SSig` helper；**新增授权** `down↔MSig` cross-view helper（与 `up↔SSig` 同头文件）；
- 语义表 + delta 表（写 RTL 前冻结；四类互斥）；寄存器表逐字保留旧映射 + 封闭 delta 白名单（见 D3/D5）；
- 判据 V1–V9（双后端手推期望 + 变异自证 + 装配级链路 + 三场景）+ **V10** ch-verif 场景 `examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp`（Driver `up` + Responder `down` 同实例 + 测试侧 spy；三场景闭集：① 搬运闭环 `MBL=4, LENGTH=20`（`STATUS==0xA`）② `down` 源读错（`ErrorRule` 逐字段、读向量 `[src+0, src+4]`、写握手 `==0` 哨兵不变、`STATUS==0xC`）③ `stop` 排干（排干中 `STATUS==0x01`、`rd_req_valid` 保持、释放后 `rd_req` 握手 `==1`、写握手 `==0`、终态 `STATUS==0xC`））；`ch-verif-coverage.tsv` `kind=baseline` `up`/`down` 行 + excluded `irq,rst_n` 行；
- 登记/护栏/锚点：`include/ch-dev/AGENTS.md` · `include/AGENTS.md` · 根 `AGENTS.md` · 主题文档 · 字段契约表（DMA 新行 `core:ch_dev`）· `input-port-required-registry.md` · `example-only-headers.tsv` + `EXPECTED` · 计数锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES` / `non-perf` / `tests/test_*.cpp`）· CI `EXPECT` 下界；
- **OpenSpec**：**新建独立 capability `ch-dev-dma`**（`## ADDED Requirements`；不可行才走 architect dated addendum，不由 builder 自选）· `verify_openspec_delta.sh` 绿 · 禁 `--skip-specs` · `## Purpose` 归档后手工更新。

### 关键场景

- **S1 · 单组件双面 IP 落地**：`ChDma` 落 `ch-dev/peripherals/ch_dma.h`；`__io` 封闭清单 {`up`, `down`, `rst_n`, `irq`}；无 `reg_*`/`status_*` 裸线、无 `ChMemMappedRegBlock` 子实例；模板守卫 `AW==32` / `DW==32&&SW==4` / `MAX_BURST_LEN∈[1,16]` / `IDW>=1` / 窗口 + `offset+4<=WindowSize`。
- **S2 · 寄存器与功能同体**：CTRL/STATUS/SRC/DST/LENGTH 逐字保留旧映射；`CTRL` 写触发（`wstrb[0]==1`）、按态互斥；`STATUS` RO 写 `Okay` + 读 `rd_accept` 快照；`irq=done|error`；`start` 锁存并清粘滞；`LENGTH==0` 忽略。
- **S3 · canonical 单拍数据面 + 内部分组**：每字一笔 `len==0` 请求（Get/PutFull · size=2 · INCR · wstrb=0xF）；组内读齐再写、组间串行；`MAX_BURST_LEN` 内部分组；地址/计数公式；读错本组零写 + 停发剩余读 + 排干；写错部分写入；`stop_pending` 排干（不撤已拉高 valid、不丢已接受请求响应）；协议异常/stray 语义；共享复位域。
- **S4 · delta 白名单事前冻结**：写 RTL 前冻结语义/delta 表（四类互斥）；`CTRL wstrb[0]`、`stop` 排干、`LENGTH` 无回绕计数为缺陷修复三项；总线粒度 delta（单拍/内部分组/id=0/写错部分写入/读错停发剩余读）显式登记。
- **S5 · V10 ch-verif 三场景**：`examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp`（`Driver` 绑 `up` + `Responder` 绑 `down` 同实例 + 测试侧 spy + 单 Scheduler；`MBL=4, LENGTH=20` 闭环 = `R×4,W×4,R,W` + `STATUS==0xA`；读错 = `STATUS==0xC`；stop 排干 = 排干中 `STATUS==0x01` → 释放后 `rd_req` 握手 `==1` → `STATUS==0xC`）；`ch-verif-coverage.tsv` `kind=baseline` + excluded 行 + 同批原子落地。

**Out of Scope**:

- `include/axi4/**` 的任何改动 · 旧 `AxiDma` / `AxiDmaLiteRegs` 物理淘汰或 `[[deprecated]]`（须另立退役 ADR + 独立移除 change · 目录级退役不解锁）；
- 三份主 spec（`axi-dma-boot` 旧头契约保留至退役 change 移交）；
- SoC 示例迁移（`examples/riscv-full-soc` / `stream-full-soc` 的 DMA 装配改接 `ChDma`）；
- 共享骨架 / `ChMemMappedRegBlock` 收敛 / `up↔SSig` helper 的创建（前置于 `ch-dev-peripherals-2027-01`）；
- `len>0` 多拍 · `len=0` 读多 outstanding 流水 · 窄读窄写 · 多 outstanding · 任意 DW · scatter-gather / 描述符链 / 多通道 / 仲裁 · `MAX_BURST_LEN>16` · 通用双面设备框架 · 内嵌 `MemMappedCore`/路由；
- ADR-107 D1–D6 决策重开；旧测试（`test_axi_dma*.cpp` · `test_dma_boot.cpp`）改写。

## Capabilities

- **新增**：`ch-dev-dma`（**新 capability**）—— `ChDma` 双面 IP 契约（`up` canonical 从端 + `down` canonical 主端单拍数据面 + 寄存器归本体 + 内部 store-and-forward 分组 + `stop` 排干 + 错误/协议异常/复位/共享窗口 + ch-verif 场景口径），经 change spec delta（`## ADDED Requirements`）新增。
- **复用/不改**：`ch-memmapped-device`（ADR-106 外设 IP 框架 + 共享骨架 · 前置 change 落地）· `generic-interconnect-contract`（canonical / `MemMappedCore` / L1/L2 · 不改）· `axi-dma-boot`（旧头契约 · 不改，退役 change 移交）· `ch-verif` / `ch-verif-stream-family`（V10 消费者 · 不改库）。

## Impact

- **改动面**：`include/ch-dev/peripherals/ch_dma.h`（新）· `down↔MSig` cross-view helper（库层 · 与 `up↔SSig` 同头）· `include/ch-dev/AGENTS.md` · `include/AGENTS.md` · 主题文档 · `tests/test_ch_dev_dma*.cpp` + `tests/compile_fail/ch_dev_dma_*`（新）· `examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp`（新）· `examples/ch-dev/CMakeLists.txt` · `.github/workflows/ci.yml`（`EXPECT`）· 登记表与计数锚点 · OpenSpec delta（新 capability `ch-dev-dma`）。
- **保护面零改动**：`include/axi4/**` · `axi-dma-boot` / `ch-memmapped-device` 主 spec · 旧测试（`test_axi_dma*.cpp` · `test_dma_boot.cpp`）· `include/ch-cpu/**` / `include/ch-cache/**`（不得 include `ch-dev`）· `include/cpu/**`。
- **风险**：① 静默改软件可见 MMIO 语义 ⇒ 事前冻结语义/delta 表 + 封闭白名单 + 手推双后端 + 变异自证；② `down` 单拍 + 逐字串行 ⇒ 吞吐代价（ADR-107 §4 已登记）；③ 写错误可部分写入（delta 显式测试）；④ 与 `ch-dev-peripherals-2027-01` 共享骨架/RegBlock/helper ⇒ **硬前置 + 禁并行改同一批文件；共享锚点（`CTEST_TOTAL`/`VERILATOR_E2E_TOTAL`/`DUAL_BACKEND_PARITY_*`/`EXAMPLES_TEST_SOURCES`/`non-perf`/`tests/test_*.cpp`/`EXPECTED`）基线取 peripherals 合入后实测值，禁并行改同一批数字**；⑤ `ch-verif-coverage.tsv` K2 常驻 ⇒ `__io` 头与 tsv 行同批原子落地；⑥ 旧 SoC 示例仍用旧 DMA ⇒ 并行期，退役另立 ADR；⑦ 根 `AGENTS.md` 仅余 ~2.7 KB ⇒ 只改数字 + 一行指针（细节落 `include/ch-dev/AGENTS.md`）。
- **依赖**：上游 = **`ch-dev-peripherals-2027-01`（硬前置）**；下游 = 无；设计权威 = ADR-107（Accepted · 2027-01-01）。

## 用户可见变更

- **新增公开 API**：`include/ch-dev/peripherals/ch_dma.h` —— `ch::ch_dev::ChDma`（canonical 双面 DMA IP：`up` MMIO 从端 + `down` 主端单拍数据面 + 寄存器归本体 + `rst_n`/`irq`）；`down↔MSig` cross-view helper（落 `include/ch-dev/ch_dev_slave_core.h`，与 `up↔SSig` 同头）。
- **行为/契约**：MMIO 映射保留旧 CTRL/STATUS/SRC/DST/LENGTH 语义（含封闭 delta 白名单）；数据面改 canonical 单拍请求 + 内部分组（`MAX_BURST_LEN` store-and-forward）；错误分层 `up` 回 `SlaveErr`/`DecErr` 由 Core/L2 负责，`down` 遵循 canonical 单 outstanding。
- **测试侧**：`tests/test_ch_dev_dma*.cpp`（双后端）+ `tests/compile_fail/ch_dev_dma_*` + `examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp`（V10 三场景）。
- **不改动**：`include/axi4/**` 零改动；`axi-dma-boot` / `ch-memmapped-device` 主 spec 不改；旧 `test_axi_dma*.cpp` / `test_dma_boot.cpp` 保持 golden。

## Acceptance

> 单一权威 = ADR-107 V1–V10；**本表 A 行为索引（判据体以 ADR-107 Vk 原文为准）**；每条须有工具证据（命令 + 输出摘要），禁凭 AC 文本推断。

- [ ] **A1 = ADR-107 V1** 组件与端口封闭清单：`include/ch-dev/peripherals/ch_dma.h` 存在 `ChDma`；`__io` 成员集合 == {`up`, `down`, `rst_n`, `irq`}（无 `reg_*`/`status_*` 裸线、无 `ChMemMappedRegBlock` 子实例、无 `axi4/**` include）；**无通用双面设备基类/框架头**（私有非 Component helper 不受限）；端口全具名；`ch-dev` 内无 SoC 基址字面量。
- [ ] **A2 = ADR-107 V2** 编译期守卫：固定 token + 负例 TU（`tests/compile_fail/ch_dev_dma_*.cpp`）+ 正例对照 TU + CTest target 名含 `ch_dev`；`STRICT_STATIC_ASSERT` 诊断校验；覆盖 `AW!=32` · `DW!=32` · `SW!=4` · `MAX_BURST_LEN=0/17`（正例 `1/3/16`）· `IDW=0` · 非法窗口 · `offset+4>WindowSize`。
- [ ] **A3 = ADR-107 V3** 寄存器语义表与行为判据（双后端 · 手推期望）：语义表写 RTL 前冻结（落 `design.md` 具名小节 · commit 早于首笔 RTL commit）；覆盖 CTRL/STATUS/SRC/DST/LENGTH 偏移/复位/属性/字节道；CTRL 写触发（`wstrb[0]`）· `wstrb==0` · 非 byte0 道 · bit0+bit1 按态互斥（IDLE 只 start / busy 只 stop）· busy 时 start 忽略 · CTRL 读 0；STATUS 写 `Okay` 不改值；STATUS 读快照（反压期完成/错误不体现在本次读值、释放后下一次读看到新状态）；`up` 读写合计互斥；`up` 非零请求 id 回显（如 `IDW=4, id=0xB`）；地址锁存判别（`wr_addr`/`rd_req` 握手后改活地址为 B ⇒ 仍只落锁存 A）；未映射/窗口外/未对齐 `SlaveErr` 禁别名（`WindowBase+0x1000` 不别名到 CTRL；基址非 0 可访问）；正常与错误响应 `ready==0` ≥2 拍保持 payload + `id` 回显 + 读错 `data=0`/`corrupt=0`/拍数；直连 `up` 非法 `opcode/size/len/burst/last` 精确响应；`SRC/DST/LENGTH` busy 期间写不影响当前事务；1 字短搬运 + `up.wr_resp_ready=0` ≥64 拍 ⇒ `start` 副作用恰好 1 次、`done` 不被重启；`rst_n=0` 输出全静默；**`valid` 不组合依赖 `ready`（lnode fanin 或结构断言）**。
- [ ] **A4 = ADR-107 V4** 数据面请求形态与计数判据：每笔 `down` 请求 `opcode ∈ {Get, PutFull}`、`size==2`、`len==0`、`burst==INCR`、写 `wstrb==0xF`、每笔 `last==1`；valid 只在其相位 + 无幻影 + `ready==0` ≥2 拍时 `valid==1` 且 payload 逐拍不变；**在途计数断言（定义：读 `rd_req` 握手 `+1`、`rd_beat.last` 握手 `-1`；写按 D4 模型计数；任意时刻 `0 ≤ 在途 ≤ 1` 且组间读写相位无重叠）**；`up`/`down` 各自独立单 outstanding、互不阻塞。
- [ ] **A5 = ADR-107 V5** 数据搬运 / 分组判据：`LENGTH==0` 不启动状态不变；`LENGTH = 1/2/3/4/5/63/64/65/68` 拍数 `ceil(L/4)`、低 2 位截断、尾部整字写与旧等价；`MAX_BURST_LEN=16` 17 字事务（组 16+1）；`MAX_BURST_LEN=1` 与 `=3` 跨组（如 `MBL=3, LENGTH=28` ⇒ 组 3/3/1）；每拍地址 `+4`；读错误（不再发本组后续未发读、本组零写、已接受读响应排干至 `last`、前组保留、`error=1`/`done=0`/`busy=0`/`irq=1`、不继续下一组）；写错误（第 k 笔后终止，不再发第 k+1 笔 `wr_addr`，前 k-1 字保留）；异常直连 `down` 注入（`last=0` 后续发 `last=1` 排干；IDLE stray 丢弃且 `done/error/irq` 不变；非零错误 `id`；`ExOkay/Retry/Denied` + 1 保留码）；`LENGTH=0xFFFFFFFD/0xFFFFFFFF` 启动探针。
- [ ] **A6 = ADR-107 V6** 控制状态机判据：**逐相位临界态枚举**（`rd_req_valid` 已高 `ready=0`、`wr_addr` 已握手 `wr_beat` 未发、`wr_beat_valid` 已高 `ready=0`、`WrResp` 等响应、`stop` 与最后一笔 `wr_resp`/正常完成同拍）+ 排干中间拍/回 IDLE 沿的 `busy`/`error`/`done`/`irq` 精确值；`stop` 各相位（含 IDLE 忽略）；`start` busy 忽略 / `LENGTH==0` 忽略 / 完成后重启并清粘滞；`stop`/读错/写错回 IDLE 后各重启一次新搬运 ⇒ 正常完成 `done=1`/`error=0` 且数据正确；`done/error` 粘滞仅 start 清；`rst_n` 清全部控制态 + 配置寄存器；中途复位（`ChDma` + Core + 下游同一 `rst_n` 窗口）后可重启无陈旧响应。
- [ ] **A7 = ADR-107 V7** 挂接与装配级判据（双后端 · 拆两拓扑）：Core 拓扑（`down` 经库层 helper 挂 `MemMappedCore` M 侧 + 两个 `ChMemMappedRamSlave`（源/目标窗口均在 `WindowBase` 的 `WindowSize` 范围外）完成搬运；路由未命中 ⇒ 总线 `down` 响应 == `kRespDecErr` 且 `STATUS.error=1`/`done=0`；`up` 经 Core 的 `SlaveErr` vs `DecErr` 分层；`IDW=4` 实例 `up` 非零 id 回显、`down` id=0）；直连拓扑（`down` 直连从端（测试 harness 内逐字段 `<<=`，不新增库 helper）、`up` 直连 canonical 主端接口）；产物面（测试内 `toVerilog` 写临时目录 + `verilator --lint-only`（无 `-Wno-fatal`）无 `WIDTHEXPAND`/`WIDTHTRUNC`/`%Error`，ctest 直接执行）；hand-crafted 双后端用例放 `tests/test_ch_dev_dma.cpp`（已有 `DUAL_BACKEND_TEST_PAIR`；若另放独立无宏 `.cpp` 则同批更新 `HANDCRAFTED_DUAL` 白名单 + 锚点）；共享 `rst_n` 无死锁。
- [ ] **A8 = ADR-107 V8** 合同与登记闭合：`include/axi4/**` 零 diff；`axi-dma-boot` / `ch-memmapped-device` 主 spec 本批零 diff；旧 `test_axi_dma*.cpp` / `test_dma_boot.cpp` 不动且仍绿；新测试命名 `tests/test_ch_dev_dma*.cpp`（不得 include `axi4/**`、不得引用 ch-verif）；先全量构建相关目标使 `.d` 非空再跑护栏；**护栏基线 = `ch-dev-peripherals-2027-01` A7 同一清单**（含 `verify_ch_dev_no_forbidden_dep.sh` / `verify_input_port_required_registry.sh` / `verify_rst_n_wiring.sh` / `verify_example_only_headers.sh` / `verify_port_naming.sh` / `address-map-sites.tsv` + `verify_address_map_single_truth.sh` / `verify_agents_size.sh` / `verify_header_self_contained.sh` / `verify_public_api_visibility.sh` / `verify_interconnect_field_contracts.sh` / `verify_dual_backend_parity.sh` / `verify_interconnect_fabric_boundary.sh` / `verify_example_test_wiring.sh` / `verify_test_counts.sh` 主 / `verify_example_assertion_quality.sh` 主 + `verify_assertion_quality_fixtures.sh` / `verify_ch_verif_coverage.sh` 主 + `--self-test` + `ch-verif-coverage.tsv` 随 `__io` 头无条件生效并同批原子落地 / `verify_ch_verif_no_forbidden_dep.sh` / `verify_ch_verif_oracle_whitelist.sh`）；**DMA 增量**：`down↔MSig` helper（落 `include/ch-dev/ch_dev_slave_core.h`，不落 `include/interconnect/**` ⇒ 不触发 `verify_interconnect_protocol_isolation.sh`）、Core 拓扑、`HANDCRAFTED_DUAL`、`docs/architecture/ch-verif-traffic-library-contract.md` §10.1 dated 注；`example-only-headers.tsv` + **`EXPECTED 77 → 78`**（只登 `ch_dma.h`；基线取 peripherals 合入后实测；若 peripherals 未落则 71→72 并注明）；**字段契约**（`core:ch_dev` 新行：覆盖 `up` 转接面 + `down` 生成面 · 10 列 · 捕获测试名在 `tests/test_ch_dev_dma*.cpp` · 错转接变异）+ `verify_interconnect_field_contracts.sh`；`input-port-required-registry.md`（`ChDma` `rst_n` 1 行 + 宏体直接驱动 `rst_n`）+ `verify_rst_n_wiring.sh`（**测试注释不写 `ChDma` 类名，用『DMA 本体』角色名**）；**文档同步四份**（`include/ch-dev/AGENTS.md` · `include/AGENTS.md` · 根 `AGENTS.md`（只改数字 + 一行指针）· `docs/architecture/generic-interconnect-architecture.md`）；`## 用户可见变更` + CHANGELOG；**`verify_header_odr.sh` 恒绿处理 = 新增 2-TU include `ch_dma.h` 的 ODR 链接目标**；`verify_header_self_contained.sh` 扫描面含新头；**`runtime-budget-registry.tsv` 若登记 `budget_s == CMake TIMEOUT == 600`**；锚点同步（`CTEST_TOTAL`/`VERILATOR_E2E_TOTAL`/`DUAL_BACKEND_PARITY_*`/`EXAMPLES_TEST_SOURCES`（按实际新增 `.cpp` 数）/`non-perf`/`tests/test_*.cpp` — **取 peripherals 合入后实测值，禁并行改同一批锚点数字**）；OpenSpec（新 capability `ch-dev-dma` 的 `ADDED Requirements` + `verify_openspec_delta.sh` 绿 + 禁 `--skip-specs` + `## Purpose` 归档后手工更新）；≥5 条变异自证（读错仍写当前组 / 组内未读齐提前写 / start 不锁存采活配置 / `wr_commit` 接 `wr_resp` 电平或活地址译码 / `up` 合计互斥去掉跨方向 `ready` 门控 ⇒ 必红；还原后全量重建复绿）。
- [x] **A9a = ADR-107 V9a** ADR 收口（**已闭 ✓ 2027-01-01**）：四要素齐 · oracle→critic 双审闭合 · 审稿报告落 `.rddf/reviews/ADR-107-dma-successor-ip.md` · 用户签批（含 D5 非等价 delta 行 + V10）· Status Accepted · ADR-094/ADR-099 两段外部 dated addendum 生效标注已更新。
- [ ] **A9b = ADR-107 V9b** 实施 change 承接：backlog 已登记（`.rddf/improvement-suggestions.md` + `.rddf/improvement-approved.md` · 2027-01-01）· `.planner-handoff.json` `awaiting_builder` 含本 change（顺序 peripherals 先、dma 后）· **进入 P2 前 `ls`/`grep` 断言前置已落地：`include/ch-dev/ch_dev_slave_core.h`（骨架 + `up↔SSig` helper）、`ChMemMappedRegBlock` 委托收敛已存在** · ⚠️ ADR 正文「关联 change 指针 + AC 映射」回填属 architect 域（planner 写集不含 `docs/adr`）⇒ 待 architect 回填（A1–A10 即 V1–V10 映射）；V1–V8/V10 的勾选主体 = 实施 change。
- [ ] **A10 = ADR-107 V10** ch-verif 三场景：`examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp` → target 同名 `test_ch_verif_dma_scenario`（`add_executable` 单行 · 同名 `add_test` · 四件套 · 禁 `add_dual_backend_test` · target 以 `test_ch_verif_` 开头不含 `ch_dev`）；`Driver` 绑 `up` + `Responder` 绑 `down` 同实例 + 测试侧 spy + 单 Scheduler（`drv.attach(sched)` + `total_single_outstanding(true)`；`src/dst` 互不重叠且避开 `WindowBase` 窗口；`DW=32/SW=4/IDW=4`；非零对齐 `WindowBase`）；三场景闭集：① 搬运闭环（`MBL=4, LENGTH=20`；spy 10 项 `R×4,W×4,R,W`（事件流取 `rd_req`/`wr_addr` 握手，`wstrb`/`last` 配对 `wr_beat`）；`STATUS==0xA` + `irq==1`）；② `down` 源读错（`ErrorRule` 逐字段 `has_opcode=true,opcode=kOpGet`；读向量 `[src+0, src+4]`；写握手 `==0` 哨兵不变；`STATUS==0xC`）；③ `stop` 排干（`set_rd_req_ready(false)` 造非 IDLE；排干中 `STATUS==0x01`/`irq==0`/`rd_req` 握手 `==0`/`wr_addr==0`/`rd_req_valid` 保持 1；释放后 `rd_req` 总握手 `==1`/读响应消费 1 拍/写握手 `==0`/`STATUS==0xC`）；`@expect-source: hand-derived` + `@observe`（真实 DUT `ch_out`）；`ch-verif-coverage.tsv` `kind=baseline` `up`/`down` 行 + excluded `irq,rst_n` + 同批原子落地；护栏主 + `--self-test`（`verify_ch_verif_*` / `verify_example_test_wiring.sh` / `verify_dual_backend_parity.sh` / `verify_interconnect_fabric_boundary.sh`；`verify_test_counts.sh` 主；`verify_example_assertion_quality.sh` 主 + fixtures）；CI **`EXPECT[test_ch_verif_dma_scenario]=3`**（= 该文件 `DUAL_BACKEND_TEST_PAIR` 调用数 · 每宏体恰 1 次 `mark_verilator_ran()`）；锚点同步（取 peripherals 合入后实测值）。

