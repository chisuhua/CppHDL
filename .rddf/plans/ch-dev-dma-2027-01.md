# ch-dev-dma-2027-01 Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 落地 DMA 继任 IP `ChDma`（单组件双面 canonical 设备：`up` MMIO 从端 + `down` 单拍数据面 + 寄存器与搬运逻辑同体），并闭合 V1–V10 判据、登记面、护栏与锚点（决策权威 = `docs/adr/ADR-107-dma-successor-ip.md`；设计细节 = `openspec/changes/ch-dev-dma-2027-01/design.md`）。

**Architecture:** `ChDma<AW,IDW,DW,SW,MAX_BURST_LEN,WindowBase,WindowSize>` 复用 `ch-dev-peripherals-2027-01` 已归档的 `ChDevSlaveCore`（`up` 面协议 FSM）与 `up↔SSig` helper；新增 `down↔MSig` cross-view helper（落 `include/ch-dev/ch_dev_slave_core.h`）。`down` 侧 7 态 FSM（`kIdle/kRdReq/kRdData/kRdDrain/kWrAddr/kWrData/kWrResp`）+ `ch_mem` 组缓冲 + `stop_pending`/`fail` 锁存标志。数据面每个字一笔 canonical 单拍请求（`len==0`/`size==2`/`INCR`/`id=0`），`MAX_BURST_LEN` 为内部 store-and-forward 分组深度。

**Tech Stack:** C++23, CppHDL (`ch.hpp`), Catch2 v3, canonical MemMapped (`interconnect/canonical/mem_mapped.h`, `interconnect/core/mem_mapped_core.h`), ch-verif (`include/ch-verif/ch_verif_mem_mapped.h`), dual backend (`DUAL_BACKEND_TEST_PAIR`).

> 构建命令统一：`cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"`（重构建前置 `nice -n 10`）。改 `include/**` / `src/**` 后跑 ctest 前 MUST 先**全量重建**。

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/ch-dev/peripherals/ch_dma.h`（新） | `ChDma` 双面 IP：`__io`={`up`,`down`,`rst_n`,`irq`}；寄存器表（CTRL/STATUS/SRC/DST/LENGTH）；模板守卫；`up` 接骨架；`down` 搬运 FSM + 组缓冲 |
| `include/ch-dev/ch_dev_slave_core.h`（改 · 追加） | `down↔MSig` cross-view helper：`read_msig_from_down` / `drive_down_from_msig`（与 `up↔SSig` 同头；不改既有骨架/`up↔SSig`） |

### Tests

| File | Responsibility |
|---|---|
| `tests/test_ch_dev_dma_up.cpp`（新 · 双后端） | V3：MMIO 寄存器语义 + `up` 协议面（快照/锁存/非法请求/合单互斥/id 回显/反压/复位） |
| `tests/test_ch_dev_dma_engine.cpp`（新 · 双后端） | V4/V5/V6：直连 `down` harness —— 请求形态/在途计数/分组/边界/错误/协议异常/stray/`stop` 排干/逐相位/重启/中途复位 |
| `tests/test_ch_dev_dma.cpp`（新 · 双后端） | `down↔MSig` helper 接线 smoke（Task 1）+ V7 装配级（Core 拓扑 + 直连拓扑 + `toVerilog`+`verilator --lint-only`） |
| `tests/test_ch_dev_dma_guards.cpp`（新 · 静态判据） | V1：`__io` 封闭清单 / 无 `ChMemMappedRegBlock` / 无裸线 / 无 `axi4/**` / 无 SoC 基址字面量 / 无通用双面基类头 |
| `tests/compile_fail/ch_dev_dma_*_violation.cpp`（新 · 负例 TU）+ `ch_dev_dma_positive.cpp`（正例对照） | V2：固定 token 守卫（AW/DW/SW/IDW/MAX_BURST_LEN=0,17/窗口/寄存器表窗口） |
| `tests/odr/test_ch_dev_dma_odr_a.cpp` + `test_ch_dev_dma_odr_b.cpp`（新） | `verify_header_odr.sh`：2-TU include `ch_dma.h` 的 ODR 链接目标 |
| `examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp`（新 · 双后端） | V10：ch-verif 三场景（搬运闭环 / `down` 源读错 / `stop` 排干） |

### 登记 / 护栏 / 锚点

| File | 改动 |
|---|---|
| `tests/CMakeLists.txt` | `add_dual_backend_test` 3 个 + `add_catch_test(test_ch_dev_dma_guards)` + `add_catch_test(test_ch_dev_dma_odr)` + compile-fail 循环 + 正例对照 |
| `examples/ch-dev/CMakeLists.txt` | `test_ch_verif_dma_scenario` 四件套 target（`add_executable` 单行 · 同名 `add_test`） |
| `.github/workflows/ci.yml` | `EXPECT[test_ch_verif_dma_scenario]=3` |
| `.rddf/checks/ch-verif-coverage.tsv` | `ChDma` `up`/`down` baseline 行 + excluded `irq,rst_n` 行 |
| `.rddf/checks/input-port-required-registry.md` | `ChDma` `rst_n` 1 行 |
| `.rddf/checks/example-only-headers.tsv` + `scripts/verify_example_only_headers.sh` | 登 `ch_dma.h`；`EXPECTED 77 → 78` |
| `.rddf/checks/interconnect-adapter-field-contracts.md` | `core:ch_dev` 新增行（`up` 转接面 + `down` 生成面） |
| `scripts/verify_example_assertion_quality.sh` | `CH4_ANCHOR` 增 `test_ch_verif_dma_scenario` 行 |
| `docs/architecture/ch-verif-traffic-library-contract.md` | §10.1 dated 注 |
| `include/ch-dev/AGENTS.md` · `include/AGENTS.md` · `AGENTS.md`（根）· `docs/architecture/generic-interconnect-architecture.md` · `docs/CHANGELOG.md` | 文档同步（根只改数字 + 一行指针） |

---

### Task 1: `down↔MSig` cross-view helper + 接线 smoke

**Files:**
- Modify: `include/ch-dev/ch_dev_slave_core.h`
- Test: `tests/test_ch_dev_dma.cpp`（新建；本任务只加 helper 接线用例，Task 7 扩展）

- [ ] **Step 1: Write the failing test**

`tests/test_ch_dev_dma.cpp`（新建）：`DUAL_BACKEND_TEST_PAIR`，把 `read_msig_from_down` + `drive_down_from_msig` 用在
`MemMappedCore<1,1,32,4,32,4,Map>` 的 M 侧 signals 与一个直连信号载体之间，断言编译通过且「MSig 的请求字段 == down 请求输出字段」（用 `ch_uint` 接线后过 `eval_combinational` 对比）与「应答字段回灌到 down 输入」。

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_dma 2>&1 | tail -5`
Expected: FAIL（`read_msig_from_down` / `drive_down_from_msig` 未声明）

- [ ] **Step 3: Write minimal implementation**

`include/ch-dev/ch_dev_slave_core.h` 末尾（`namespace ch::ch_dev`）追加两个自由函数（复用 `ch_riscv_soc_port_wiring.h:157-180,212-228` 已验证逻辑；**不**动骨架与 `up↔SSig`）：

- `read_msig_from_down(MemMappedMasterSignals&, const MemMappedSlavePorts&)`：`m.rd_req_*`/`wr_addr_*`/`wr_beat_*`/`rd_beat_ready`/`wr_resp_ready` ← `down` 请求侧 `ch_out`；`m.rd_req_ready`/`wr_addr_ready`/`wr_beat_ready`/`rd_beat_*`/`wr_resp_*` ← `down` 应答侧 `ch_in`。
- `drive_down_from_msig(MemMappedSlavePorts&, const MemMappedMasterSignals&)`：`down.rd_req_ready`/`wr_addr_ready`/`wr_beat_ready`/`rd_beat_*`/`wr_resp_*` ← `m` 对应段。
- 字段名逐项对齐 `include/interconnect/canonical/mem_mapped.h:87-127,229-263`（`MemMappedMasterSignals` ↔ `MemMappedSlavePorts`）。
- 不引入新 include（既有头已含 `interconnect/canonical/mem_mapped.h`）。

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_dma && ctest --test-dir build -R '^test_ch_dev_dma$' --output-on-failure`
Expected: PASS（双后端）

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

### Task 2: `ChDma` 骨架 + 模板守卫 + 寄存器表 + `up` 面行为（V1 结构 / V2 头内守卫 / V3）

**Files:**
- Create: `include/ch-dev/peripherals/ch_dma.h`
- Test: `tests/test_ch_dev_dma_up.cpp`

- [ ] **Step 1: Write the failing test**

`tests/test_ch_dev_dma_up.cpp`（`DUAL_BACKEND_TEST_PAIR`，`DUT=ChDma<32,4,32,4,4,0x4000'0000ull,0x1000>`）：
① 寄存器偏移/复位/字节道：`SRC/DST/LENGTH` 复位 0，`wstrb` 单字节道写入按字节合并、`wstrb==0` 不改值；
② `CTRL` 写触发：`wstrb[0]==1 & bit0`（`LENGTH!=0`）⇒ 开始搬运（`STATUS.busy==1`）；`wstrb==0` / 仅非 byte0 道（`wstrb=0x2`）⇒ 无副作用；`CTRL` 读恒 0；
③ `CTRL` bit0+bit1 按态互斥：IDLE 同拍 bit0+bit1 ⇒ 只 start；busy 同拍 bit0+bit1 ⇒ 只 stop；busy 写 bit0 ⇒ 忽略；
④ `STATUS` 写 `Okay` 且不改值；`STATUS` 位域 `{27'b0,irq,error,done,busy}` 与 `irq=done|error`；
⑤ **`STATUS` 读快照**：`rd_req` 握手后 `rd_beat_ready=0` 反压期间 DMA 完成/出错，本次读值仍为握手拍快照；释放后下一次读看到新状态；
⑥ `up` 读写合计互斥（读在途/读反压期 `wr_addr_ready==0`；写自 `wr_addr` 到 `wr_resp` 完成期 `rd_req_ready==0`）；
⑦ `up` 非零请求 id 回显（`IDW=4, id=0xB`）；
⑧ **地址锁存判别**：`wr_addr` 握手后把活 `wr_addr_addr` 改为 B ⇒ 写仍只落锁存 A；
⑨ 未映射/窗口外/未对齐 ⇒ `SlaveErr(2)` 禁别名（`WindowBase+0x1000` 不别名到 `CTRL`；非零 `WindowBase` 可访问）；
⑩ 正常与错误响应 `ready==0` ≥2 拍保持 payload + `id` 回显 + 读错 `data=0`/`corrupt=0`/拍数 `len+1`/末拍 `last=1`；
⑪ 直连 `up` 非法 `opcode/size/len/burst/last` 的精确响应（写排空 `wr_beat` 至 `last` 后保持型 `SlaveErr`）；
⑫ `SRC/DST/LENGTH` busy 期间写不影响当前事务；
⑬ 1 字短搬运 + `up.wr_resp_ready=0` ≥64 拍 ⇒ `start` 副作用恰好 1 次、`done` 不被重启；
⑭ `rst_n=0` 输出全静默（`up` ready/valid=0、`down` 请求 valid=0、`irq=0`）；
⑮ `valid` 不组合依赖 `ready`（lnode fanin 断言：`down.rd_req_valid` 的 fanin 不含 `down.rd_req_ready`；`up` 侧骨架已有同类判据）。

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_dma_up 2>&1 | tail -5`
Expected: FAIL（`ch_dma.h` 不存在）

- [ ] **Step 3: Write minimal implementation**

`include/ch-dev/peripherals/ch_dma.h`（参照 `ch_gpio.h` 的形态）：
- `template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW, unsigned MAX_BURST_LEN, uint64_t WindowBase, uint64_t WindowSize> class ChDma : public ch::Component`
- 类作用域 `static_assert`（design §4 token）：`AW==32` / `DW==32&&SW==4` / `IDW>=1` / `MAX_BURST_LEN∈[1,16]` ⇒ `ch_dev_width_violation`；`window_is_valid && window_fits` ⇒ `ch_dev_window_violation`；`0x10+4 <= WindowSize` ⇒ `ch_dev_regspec_violation`
- `__io` 封闭清单（具名）：`ch_in<ch_bool> rst_n{"rst_n"}` · `MemMappedMasterPorts<AW,IDW,DW,SW> up{"up_"}` · `MemMappedSlavePorts<AW,IDW,DW,SW> down{"down_"}` · `ch_out<ch_bool> irq{"irq"}`
- `describe()`：`CoreT core{"core"}` + `make_core_in`/`core.step`/`drive_up_from_core`；寄存器 `src_r/dst_r/len_r`（`ch_reg<ch_uint<DW>>`）；`rd_hit` = 偏移 ∈ {0x00,0x04,0x08,0x0C,0x10}；`rd_data_in` = 寄存器 mux（CTRL→0；STATUS→`{irq,error,done,busy}`；SRC/DST/LEN→寄存器）；
- 写副作用：`wc = out.wr_commit`、`wo = out.wr_offset_latched`（**禁**活地址）；`SRC/DST/LENGTH` 按 `merge_bytes` 合并；`CTRL` 触发条件 `wc & wo==0x00 & bit_select(out.wr_wstrb,0)`；状态位 `done/error/busy/irq` 寄存器与 `start`/`stop` 事件（start 清粘滞并锁存 `src_r/dst_r/len_r`）
- 本任务可先只做 `up` 侧状态 + 最简单字搬运（`down` FSM 占位为 `kIdle`）/ 或直接把 `down` FSM 最小闭环（1 字）一起写，供 ⑬ 使用；完整引擎在 Task 3-5。
- 写日志/断言禁用变量名 `msg`；硬件值不参与 C++ 控制流。
- `tests/CMakeLists.txt` 增 `add_dual_backend_test(test_ch_dev_dma_up SOURCES test_ch_dev_dma_up.cpp TIMEOUT 600)`。

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_dma_up && ctest --test-dir build -R '^test_ch_dev_dma_up$' --output-on-failure`
Expected: PASS（双后端）

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit。

### Task 3: 搬运引擎正常路径 —— 请求形态 / 在途计数 / 计数与地址公式 / 内部分组（V4 / V5 正常）

**Files:**
- Modify: `include/ch-dev/peripherals/ch_dma.h`
- Test: `tests/test_ch_dev_dma_engine.cpp`

- [ ] **Step 1: Write the failing test**

`tests/test_ch_dev_dma_engine.cpp`（`DUAL_BACKEND_TEST_PAIR` + 直连 `down` harness：TB 用 `sim.set_input_value` 逐字段驱动 `down` 的应答输入并采样请求输出，按相位回应读/写；**不**新增库 helper；手推期望）：
① 每笔 `down` 请求 `opcode∈{Get,PutFull}` · `size==2` · `len==0` · `burst==INCR` · 写 `wstrb==0xF` · `last==1`；`valid` 只在其相位 + 无幻影 + `ready==0` ≥2 拍时 `valid==1` 且 payload 逐拍不变；
② **在途计数断言**（读 `rd_req` 握手 `+1` / `rd_beat.last` 握手 `-1`；写按 D4 模型）任意时刻 `0≤在途≤1` 且组间读写相位无重叠；
③ `LENGTH==0` 不启动、状态不变（`done/error/busy` 均不变，配置寄存器保留）；
④ `LENGTH = 1/2/3/4/5/63/64/65/68`：拍数 `ceil(L/4)`、低 2 位截断、尾部整字写（`wstrb=0xF`）与旧等价；
⑤ `MAX_BURST_LEN=16` 17 字事务（`LENGTH=68`）：组 1 的 16 读全完成才 16 写，组 2 的 1 读 1 写（断言组内不交错、组间串行）；
⑥ `MAX_BURST_LEN=1` 与 `=3`（非 2 的幂）跨组：`MBL=3, LENGTH=28` ⇒ 组 3/3/1；
⑦ 每拍地址 `+4`（源/目标独立累进，`src_al=SRC&~3`/`dst_al=DST&~3`）。

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_dma_engine 2>&1 | tail -5`
Expected: FAIL（目标尚未注册 / 断言失败）

- [ ] **Step 3: Write minimal implementation**

`ch_dma.h` 补齐 `down` 7 态 FSM（design §6/§7）：
- 寄存器：`dstate_`（`ch_reg<ch_uint<3>>`）· `stop_pending_` · `fail_` · `src_r_/dst_r_/len_r_`（start 锁存）· `raddr_r_/waddr_r_` · `words_rem_`（31 位）· `g_`（组深度）· `ri_/wi_`（0..15 索引）· `ch_mem<ch_uint<DW>, MAX_BURST_LEN> buf_`
- 计数/分组：`w_total = {len_r[31:2]} + (len_r[1:0] != 0 ? 1 : 0)`；`g = min(words_rem, MAX_BURST_LEN)`（比较 `idx < g`，不假设 2 的幂）
- 请求 payload 常量：读 `kOpGet / size=2 / len=0 / kBurstIncr / id=0 / addr=raddr_r`；写 `kOpPutFull / ... / addr=waddr_r`；写拍 `data=buf.aread(wi_) / wstrb=4'hF / last=1`
- `TDD add`: `tests/CMakeLists.txt` 增 `add_dual_backend_test(test_ch_dev_dma_engine SOURCES test_ch_dev_dma_engine.cpp TIMEOUT 600)`

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_dma_engine && ctest --test-dir build -R '^test_ch_dev_dma_engine$' --output-on-failure`
Expected: PASS（双后端）

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit。

### Task 4: 错误路径 / 协议异常 / stray / 排干（V5 错误）

**Files:**
- Modify: `include/ch-dev/peripherals/ch_dma.h`
- Test: `tests/test_ch_dev_dma_engine.cpp`

- [ ] **Step 1: Write the failing test**

`tests/test_ch_dev_dma_engine.cpp` 新增用例：
① **读错**（响应 `resp!=Okay` 或 `corrupt==1`）：不再发本组后续未发读（读请求地址向量只到出错字）、本组零写、已接受读响应排干至 `last`、前组保留、`error=1`/`done=0`/`busy=0`/`irq=1`、不继续下一组；
② **写错**：第 k 笔 `wr_resp` 出错后不再发第 k+1 笔 `wr_addr`（可计数断言），前 k 笔已写不回滚（`waddr` 向量断言）；
③ **`last=0` 排干**：读响应先给 `last=0` 异常拍再续发 `last=1` 收尾拍 ⇒ DUT 在收到 `last=1` 前一直保持 `rd_beat_ready=1`、两拍均被握手消费、当前组零写、收到 `last=1` 后回 IDLE `error=1/done=0`；
④ **IDLE stray 丢弃**：IDLE 期注入 `rd_beat_valid=1`（另测 `wr_resp_valid=1`）⇒ DUT `ready=1` 握手丢弃、`done/error/irq` 均不变、随后一次正常搬运结果正确；
⑤ **非零错误 `id`**：在 `RdData`/`WrResp` 正常握手响应拍注入 `id=1` ⇒ `error=1`；
⑥ **非枚举 resp**：`ExOkay/Retry/Denied` + 1 个保留码 ⇒ 判据是 `resp != Okay`（全部按 error）；
⑦ `LENGTH=0xFFFFFFFD` / `0xFFFFFFFF` 启动探针：只跑前几笔确认不立即假完成、读地址从 `(src&~3)` 正确 `+4` 推进，随后 `stop` 验排干回 IDLE `error=1`。

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_dma_engine 2>&1 | tail -5 && ctest --test-dir build -R '^test_ch_dev_dma_engine$' --output-on-failure`
Expected: FAIL（错误路径断言未通过）

- [ ] **Step 3: Write minimal implementation**

`ch_dma.h`：`fail_` 锁存标志 + `kRdDrain` 排干态 + 响应校验（`resp != kRespOkay` / `corrupt` / `id != 0` / `last != 1`）；读错禁本组写；写错终止后续写；回 IDLE 沿置 `error=1, done=0` 并清 `fail_`；IDLE stray 的 `rd_beat_ready=1`/`wr_resp_ready=1` 丢弃且不改 `done/error/irq`。

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_dma_engine && ctest --test-dir build -R '^test_ch_dev_dma_engine$' --output-on-failure`
Expected: PASS

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit。

### Task 5: 控制状态机 —— `stop_pending` 排干 / 逐相位 / 重启 / 粘滞 / 中途复位（V6）

**Files:**
- Modify: `include/ch-dev/peripherals/ch_dma.h`
- Test: `tests/test_ch_dev_dma_engine.cpp`

- [ ] **Step 1: Write the failing test**

`tests/test_ch_dev_dma_engine.cpp` 新增用例：
① **逐相位临界态**：`rd_req_valid` 已高 `ready=0`、`wr_addr` 已握手 `wr_beat` 未发、`wr_beat_valid` 已高 `ready=0`、`WrResp` 等响应、`stop` 与最后一笔 `wr_resp`/正常完成同拍 —— 逐项断言「未拉高 `valid` 不新拉高、已拉高保持到握手、`busy`/`error`/`done`/`irq` 在排干中间拍与回 IDLE 沿的精确值」；
② **`stop` 各相位**（read/write/等待响应；IDLE 忽略 ⇒ `error` 不变）；与正常完成同拍 ⇒ `error=1`/`done=0`；
③ `stop` 排干：排干期 `busy==1`，回 IDLE 沿 `error=1`/`done=0`/`irq=1`；
④ `start` busy 忽略 / `LENGTH==0` 忽略 / 完成后重启并清粘滞；
⑤ **重启闭环**：`stop` 排干回 IDLE 后、读错回 IDLE 后、写错回 IDLE 后各重启一次新搬运 ⇒ 正常完成 `done=1`/`error=0` 且数据正确（验证 `stop_pending`/`fail` 已清零）；
⑥ `done/error` 粘滞仅 start 清（或 rst_n）；
⑦ `rst_n` 清全部控制态 + 配置寄存器；中途复位（`up` 反压 / `down` 已接受 / 等响应）后可重启无陈旧响应。

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_dma_engine 2>&1 | tail -5 && ctest --test-dir build -R '^test_ch_dev_dma_engine$' --output-on-failure`
Expected: FAIL

- [ ] **Step 3: Write minimal implementation**

`ch_dma.h`：`stop_pending_` 锁存 + design §6 的 5 条排干规则（未拉高不新拉 / 已拉高保持到握手 / 读在途消费至 `last` / 已握手 `wr_addr` 发完 `wr_beat`+收 `wr_resp` / 全部结清才回 IDLE 且 `error=1, done=0`）；`busy = (dstate_ != kIdle)`；回 IDLE 沿清 `stop_pending_`/`fail_`；`rst_n==0` 复位全部控制态与配置寄存器。

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_dma_engine && ctest --test-dir build -R '^test_ch_dev_dma_engine$' --output-on-failure`
Expected: PASS

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit。

### Task 6: V1 静态判据 + V2 编译期守卫 TU + CMake

**Files:**
- Create: `tests/test_ch_dev_dma_guards.cpp`
- Create: `tests/compile_fail/ch_dev_dma_aw_violation.cpp`、`ch_dev_dma_dw_violation.cpp`、`ch_dev_dma_sw_violation.cpp`、`ch_dev_dma_idw_violation.cpp`、`ch_dev_dma_burst_len_zero_violation.cpp`、`ch_dev_dma_burst_len_over_violation.cpp`、`ch_dev_dma_window_violation.cpp`、`ch_dev_dma_reg_window_violation.cpp`、`ch_dev_dma_positive.cpp`
- Modify: `tests/CMakeLists.txt`

- [ ] **Step 1: Write the failing test**

`tests/test_ch_dev_dma_guards.cpp`（静态扫描，参照 `tests/test_ch_dev_periph_guards.cpp`）：
① `include/ch-dev/peripherals/ch_dma.h` 存在 `class ChDma`；`__io` 成员集合 == {`up`,`down`,`rst_n`,`irq`}（无 `reg_*`/`status_*` 裸线成员、无 `ChMemMappedRegBlock` 子实例/类型名、无 `ChRegSpec`/`RegEntry`、无 `axi4/` include）；
② `ch-dev` 目录内无 SoC 基址字面量（无 `riscv::` 引用）；
③ 无通用「双面设备」基类/框架头（`include/ch-dev/` 下除 `ch_dev_slave_core.h`/`ch_dev_common.h` 外无新的基类头；`ChDma` 只继承 `ch::Component`）；
④ `ChDma` 复用 `ChDevSlaveCore`（头内引用骨架）且端口全具名（含 `up`/`down`/`rst_n`/`irq` 的 `ident` 字面量）；
⑤ 负例 TU 每类固定 token（`ch_dev_width_violation` / `ch_dev_window_violation` / `ch_dev_regspec_violation`）—— 编译期由 CMake 循环断言失败；正例 `ch_dev_dma_positive.cpp`（`MAX_BURST_LEN = 1/3/16`）必须编译成功。

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_dma_guards 2>&1 | tail -5`
Expected: FAIL（目标未注册 / 负例 TU 缺失）

- [ ] **Step 3: Write minimal implementation**

- 8 个负例 TU（`using Bad = ch::ch_dev::ChDma<...>; static_assert(sizeof(Bad) > 0, ...);`，参照 `tests/compile_fail/ch_dev_periph_*_violation.cpp`）+ `ch_dev_dma_positive.cpp`（正例三档 MBL）
- `tests/CMakeLists.txt`（在 ch-dev periph 区块后追加）：
  - `add_catch_test(test_ch_dev_dma_guards test_ch_dev_dma_guards.cpp)` + `set_tests_properties(... LABELS "base" TIMEOUT 120)`
  - `foreach(_cf "ch_dev_dma_aw_violation:ch_dev_width_violation" ... "ch_dev_dma_burst_len_zero_violation:ch_dev_width_violation" "ch_dev_dma_burst_len_over_violation:ch_dev_width_violation" "ch_dev_dma_window_violation:ch_dev_window_violation" "ch_dev_dma_reg_window_violation:ch_dev_regspec_violation")` ⇒ `add_test(NAME test_${_src}_compile_fail COMMAND ${CMAKE_COMMAND} -DCXX=... "-DINC_DIRS=${_stream_gap_inc}" -DSRC=... -DTOKEN=${_tok} -P ${CMAKE_CURRENT_SOURCE_DIR}/chlib/compile_fail/expect_compile_failure.cmake)` + `LABELS "base" TIMEOUT 120`
  - `add_test(NAME test_ch_dev_dma_positive_compile_ok COMMAND ... -P ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/expect_compile_success.cmake)` + `LABELS "base" TIMEOUT 120`
  - 目标名均含 `ch_dev`（V2 要求）

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_dma_guards && ctest --test-dir build -R '^test_ch_dev_dma(_guards|_.*_compile_fail|_positive_compile_ok)$' --output-on-failure`
Expected: PASS（负例 token 命中 + 正例编译通过）

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit。

### Task 7: V7 装配级判据 —— Core 拓扑 + 直连拓扑 + 产物面 emit/lint

**Files:**
- Modify: `tests/test_ch_dev_dma.cpp`
- Test: `tests/test_ch_dev_dma.cpp`（扩展）

- [ ] **Step 1: Write the failing test**

`tests/test_ch_dev_dma.cpp` 新增 `DUAL_BACKEND_TEST_PAIR` 用例：
① **Core 拓扑**：`down` 经 `read_msig_from_down` / `drive_down_from_msig` 挂 `MemMappedCore<1,2,32,4,32,4,Map>` M 侧 + 两个 `ChMemMappedRamSlave<32,4,32,4,Words,WBase,WinSize>`（**源/目标两个 RAM 窗口均位于 `WindowBase` 的 `WindowSize` 范围之外**）完成搬运（数据手推）；路由未命中 ⇒ 总线 `down` 响应 == `kRespDecErr` 且 `STATUS.error=1`/`done=0`；`up` 经 Core 的 `SlaveErr`（窗口内未命中偏移）vs `DecErr`（未路由窗口）分层；`IDW=4` 实例 `up` 非零 id 回显、`down` id=0；
② **直连拓扑**：`down` 直连从端（测试 harness 内逐字段 `<<=`，**不新增库 helper**）；`up` 直连 canonical 主端接口（窗口外 `WindowBase+0x1000` ⇒ `SlaveErr`）；
③ **产物面**：测试内 `toVerilog` 写临时目录 + `verilator --lint-only`（**无 `-Wno-fatal`**）断言无 `WIDTHEXPAND`/`WIDTHTRUNC`/`%Error`，由 ctest 直接执行（参照 `test_ch_dev_periph_assembly.cpp` 的 emit 用例）；
④ 共享 `rst_n` 无死锁（同一 `rst_n` 窗口中途复位后重启成功）。

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_dma 2>&1 | tail -5 && ctest --test-dir build -R '^test_ch_dev_dma$' --output-on-failure`
Expected: FAIL（装配用例未实现）

- [ ] **Step 3: Write minimal implementation**

按需在 `tests/test_ch_dev_dma.cpp` 内构造 Core 拓扑 harness（`Map` 用现有 `WindowTable` 装配形态，参照 `tests/` 既有 Core 拓扑用例）；修正 `ChDma` 在 Core 挂接下暴露的缺陷（若有）。`tests/CMakeLists.txt` 已有 `add_dual_backend_test(test_ch_dev_dma ...)`（Task 1 建）。测试注释不写 `ChDma` 类名（用「DMA 本体」角色名）以避免 `verify_rst_n_wiring` 文本误判？——注意：本文件为双后端测试且宏体内**直接驱动 `rst_n`**（`sim.set_input_value(io.rst_n, ...)`），满足 `verify_rst_n_wiring` 的驱动判据。

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_dev_dma && ctest --test-dir build -R '^test_ch_dev_dma$' --output-on-failure`
Expected: PASS（双后端 + emit/lint）

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit。

### Task 8: V10 ch-verif 三场景 + coverage tsv + CMake + CI EXPECT

**Files:**
- Create: `examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp`
- Modify: `examples/ch-dev/CMakeLists.txt`、`.github/workflows/ci.yml`、`.rddf/checks/ch-verif-coverage.tsv`、`docs/architecture/ch-verif-traffic-library-contract.md`、`scripts/verify_example_assertion_quality.sh`

- [ ] **Step 1: Write the failing test**

`examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp`（`#include "ch_verif_test_support.h"`；`DUT=ChDma<32,4,32,4,4,0x4000'0000ull,0x1000>`；**3 个 `DUAL_BACKEND_TEST_PAIR`**，每宏体恰 1 次 `mark_verilator_ran()`）：
- 公共拓扑：`MemMappedDriver` 绑 `up` + `MemMappedResponder` 绑 `down`（同实例在线）+ 测试侧有序 trace spy（`MemMappedBfm` 子类，相位③采样 `io.down` 握手）+ 单个 `MemMappedScheduler`（`sched.register_bfm(&drv)`/`&rsp`/spy · `sched.set_reset_source(&io.rst_n)`）；`drv.attach(sched)` + `drv.set_total_single_outstanding(true)`；`src` 与 `dst` 互不重叠且避开 `up` 窗口（如 `src=0x1000_0000`、`dst=0x2000_0000`）；所有等待有显式拍数上界；事件流取 `rd_req`/`wr_addr` 请求握手，写 `wstrb`/`last` 由配对的 `wr_beat` 握手记录。
- 场景① 搬运闭环（`MAX_BURST_LEN=4, LENGTH=20`）：`rsp.preload(src, ...)` 源图案 + `rsp.preload(dst, ...)` 非零哨兵；写 `SRC/DST/LENGTH`（`wstrb=0xF`）→ `CTRL=1` start（`wstrb[0]==1`）→ 有界等待完成；spy 事件序列逐项等于 `R(src+0),R(src+4),R(src+8),R(src+12),W(dst+0),W(dst+4),W(dst+8),W(dst+12),R(src+16),W(dst+16)`；写通道 `down.wr_beat_wstrb==0xF` 且 `down.wr_beat_last==1`；目标写回与手推期望一致（`rsp.peek` + `down.wr_beat_data` spy 双比对）；`STATUS` 读回 `0xA` 且 `irq==1`。
- 场景② `down` 源读错（独立宏块；`MBL=4, LENGTH=16/20`）：`ErrorRule` 逐字段显式赋值（`lo=hi=src+4, resp=kRespSlaveErr, corrupt=false, has_opcode=true, opcode=kOpGet`）→ `rsp.inject_error_rule(rule)`；启动后等回 IDLE（有界）；读请求地址有序向量精确等于 `[src+0, src+4]`；写握手数 `==0` 且 `rsp.peek(dst, ...)` == 哨兵；`STATUS` 读回 `0xC` 且 `irq==1`。
- 场景③ `stop` 排干（独立宏块）：start 前 `rsp.set_rd_req_ready(false)`；写配置 + `CTRL=1` start（`up` 照常完成，`down.rd_req` 零握手）；有界确认 `down.rd_req_valid==1` 与 `STATUS.busy==1`；写 `CTRL=2`（`wstrb=0xF`）发 stop；排干中断言 `STATUS==0x01`、`irq==0`、`down.rd_req` 握手数 `==0`、`wr_addr` 握手数 `==0`、spy 见 `down.rd_req_valid` 保持 `1`；`set_rd_req_ready(true)` 释放后有界推进回 IDLE ⇒ `down.rd_req` 总握手数 `==1`、读响应被消费 1 拍（`down.rd_beat_valid && down.rd_beat_ready` 握手数 `==1`）、写握手数 `==0`（目标哨兵不变）、终态 `STATUS==0xC`、`irq==1`。
- 每个宏体物理包含 `// @expect-source: hand-derived` 与 `// @observe: ...`（真实 DUT `ch_out` 子集）；`STATUS` 字面量与命名位常量 `static_assert` 交叉核对。

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake -S examples/ch-dev -B /tmp/opencode/dma-cmake-probe 2>/dev/null || true` — 实际上在 `build/` 配置后：
`cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_verif_dma_scenario 2>&1 | tail -5`
Expected: FAIL（target 未注册）

- [ ] **Step 3: Write minimal implementation**

- `examples/ch-dev/CMakeLists.txt`：`add_executable(test_ch_verif_dma_scenario tests/test_ch_verif_dma_scenario.cpp)` 单行 + 同名 `add_test(NAME test_ch_verif_dma_scenario COMMAND test_ch_verif_dma_scenario)` + 四件套（`LABELS "base;verilator_e2e"` · `RESOURCE_LOCK "verilator_backend"` · PATH `ENVIRONMENT` · `TIMEOUT 600`）；**禁** `add_dual_backend_test`；target 名以 `test_ch_verif_` 开头、不含 `ch_dev`。
- `.rddf/checks/ch-verif-coverage.tsv`：`ChDma` `up` 行（`channel_group=up`、`roles=MemMappedDriver`、`carrier_cpp=examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp`、`carrier_case`=场景① 第 2 实参原始字面量、`kind=baseline`）与 `down` 行（`channel_group=down`、`roles=MemMappedResponder`，`carrier_case` 同上或按 tsv:37 参照）—— **与 `__io` 头同批原子落地**；excluded 行 `irq,rst_n`（`exclusion_class=non-flow-scalar`、`reopen_predicate=group-set-changed`、`baseline_snapshot=irq,rst_n`）。
- `.github/workflows/ci.yml`：`EXPECT` 增 `[test_ch_verif_dma_scenario]=3`。
- `scripts/verify_example_assertion_quality.sh`：`CH4_ANCHOR` 增一行（`examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp|<语义>|<真断言数下限>`）。
- `docs/architecture/ch-verif-traffic-library-contract.md` §10.1 dated 注（baseline 承载新语料、不扩 ADR-105 表 A 原始 4 器件、不改表 B）。
- `tests/test_ch_dev_dma*.cpp` **不得**引用 ch-verif。

- [ ] **Step 4: Run test to verify it passes**

Run: `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_verif_dma_scenario && ctest --test-dir build -R '^test_ch_verif_dma_scenario$' -V --output-on-failure`
Expected: PASS（3 个宏体 · 双后端 · 无 WARN-skip）

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit。

### Task 9: 变异自证 ≥5（V8）

**Files:**
- Modify: `include/ch-dev/peripherals/ch_dma.h`（临时变异，逐条还原）
- Test: `tests/test_ch_dev_dma_up.cpp` · `tests/test_ch_dev_dma_engine.cpp`

- [ ] **Step 1: 逐条施加变异并确认转红**

对每条变异：改源码 → **确认仍能编译** → 重建被观测目标 → 跑用例确认 FAIL → 还原源码。五条（design「变异自证清单」）：
① 读错仍写当前组（`fail_` 不禁写）⇒ `test_ch_dev_dma_engine` 红；
② 组内未读齐提前写（组读/组写交错）⇒ `test_ch_dev_dma_engine` 红；
③ `start` 不锁存（采活 `SRC/DST/LENGTH` 寄存器）⇒ `test_ch_dev_dma_up`/`engine` 红；
④ `wr_commit` 接 `wr_resp` 电平或活地址译码 ⇒ `test_ch_dev_dma_up` 红；
⑤ `up` 合计互斥去掉跨方向 `ready` 门控 ⇒ `test_ch_dev_dma_up` 红。

- [ ] **Step 2: 还原后全量重建复绿**

Run: `nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` + `ctest --test-dir build -R '^test_ch_dev_dma' --output-on-failure`
Expected: PASS（二进制也是状态 ⇒ 还原后 MUST 重建；无效变异如实登记，如某条恒绿需记录「不改变可观测行为」）

- [ ] **Step 3-5: 记录与延后提交**

记录 5 条变异结果（改哪行 / 期望红 / 实测红）到 change notes 或 commit message；不逐任务 commit。

### Task 10: 登记面 / 文档 / 锚点 / ODR / CHANGELOG（V8）

**Files:**
- Create: `tests/odr/test_ch_dev_dma_odr_a.cpp`、`tests/odr/test_ch_dev_dma_odr_b.cpp`
- Modify: `tests/CMakeLists.txt`（ODR target）· `.rddf/checks/input-port-required-registry.md` · `.rddf/checks/example-only-headers.tsv` · `scripts/verify_example_only_headers.sh` · `.rddf/checks/interconnect-adapter-field-contracts.md` · `include/ch-dev/AGENTS.md` · `include/AGENTS.md` · `AGENTS.md` · `docs/architecture/generic-interconnect-architecture.md` · `docs/CHANGELOG.md`

- [ ] **Step 1: Write the failing checks**

先跑 `scripts/verify_example_only_headers.sh` / `verify_input_port_required_registry.sh` / `verify_interconnect_field_contracts.sh` / `verify_test_counts.sh` 观察当前缺口（新头未登记 / 锚点未同步）。

- [ ] **Step 2: Run to verify it fails**
（同 Step 1 输出确认红。）

- [ ] **Step 3: 按实测补登记面**

- ODR：`tests/odr/test_ch_dev_dma_odr_a.cpp` / `_b.cpp`（两 TU 各自 include `ch-dev/peripherals/ch_dma.h` 并实例化不同特化/调用非内联符号）→ `tests/CMakeLists.txt` 增 `add_catch_test(test_ch_dev_dma_odr odr/test_ch_dev_dma_odr_a.cpp odr/test_ch_dev_dma_odr_b.cpp)`
- `.rddf/checks/input-port-required-registry.md`：`ChDma` `rst_n` 1 行（宏体直接驱动 `rst_n`）—— 注释用「DMA 本体」角色名，不写类名
- `.rddf/checks/example-only-headers.tsv`：登 `include/ch-dev/peripherals/ch_dma.h`；`verify_example_only_headers.sh` 的 `EXPECTED 77 → 78`
- `.rddf/checks/interconnect-adapter-field-contracts.md`：`core:ch_dev` 新行（10 列；覆盖 `up` 转接面 + `down` 生成面；捕获测试名在 `tests/test_ch_dev_dma*.cpp`；错转接变异）
- 文档四份：`include/ch-dev/AGENTS.md`（`ChDma` 端口/寄存器表/语义/delta 摘要/坑位）· `include/AGENTS.md` · 根 `AGENTS.md`（只改计数数字 + 一行指针；勿超 72KB FAIL 线）· `docs/architecture/generic-interconnect-architecture.md`
- `docs/CHANGELOG.md` 公告条（新组件 + helper + delta 摘要）
- 锚点（**取 peripherals 合入后实测值**）：`CTEST_TOTAL`（lib `440 → 440+新增 target 数`）· `VERILATOR_E2E_TOTAL`（lib `125 → 125+新增带标 target 数`）· `DUAL_BACKEND_PARITY_TOTAL`/`PAIRS`（新增测试源/宏调用，`verify_dual_backend_parity.sh` 实测）· `EXAMPLES_TEST_SOURCES`（`ch-dev` `8 → 9`）· `non-perf` 快照 · `tests/test_*.cpp` 快照（`221 → 221+新增文件数`）· `runtime-budget-registry.tsv` 若登记则 `budget_s == CMake TIMEOUT == 600`
- `address-map-sites.tsv`：若 `verify_address_map_single_truth.sh` 扫到 `riscv::k*` 引用才增行（本 change 预计无增量，实跑确认）
- `include/ch-dev/ch_dev_slave_core.h` 的 `down↔MSig` helper 有库侧消费者（`tests/test_ch_dev_dma*.cpp`）⇒ **不**登 example-only

- [ ] **Step 4: Run all registration guards to verify pass**

Run: `bash scripts/verify_example_only_headers.sh && bash scripts/verify_input_port_required_registry.sh && bash scripts/verify_rst_n_wiring.sh && bash scripts/verify_interconnect_field_contracts.sh && bash scripts/verify_header_self_contained.sh && bash scripts/verify_header_odr.sh && bash scripts/verify_public_api_visibility.sh && bash scripts/verify_ch_dev_no_forbidden_dep.sh && bash scripts/verify_ch_verif_coverage.sh && bash scripts/verify_ch_verif_no_forbidden_dep.sh && bash scripts/verify_ch_verif_oracle_whitelist.sh && bash scripts/verify_example_test_wiring.sh && bash scripts/verify_dual_backend_parity.sh && bash scripts/verify_example_assertion_quality.sh && bash scripts/verify_assertion_quality_fixtures.sh && bash scripts/verify_test_counts.sh && bash scripts/verify_agents_size.sh && bash scripts/verify_port_naming.sh && bash scripts/verify_interconnect_fabric_boundary.sh && bash scripts/verify_openspec_delta.sh && bash scripts/verify_openspec_purpose.sh`
Expected: 全绿（每个脚本也跑 `--self-test` 确认判别力未被破坏；`verify_ch_dev_no_forbidden_dep.sh` 的 C1/C3 覆盖新测试/负例）

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit。

### Task 11: 全量验证 + 收口

**Files:**
- Modify: `openspec/changes/ch-dev-dma-2027-01/tasks.md`、`.rddf/plans/ch-dev-dma-2027-01.md`（勾选）

- [ ] **Step 1: 全量构建（含 examples）**

Run: `nice -n 10 cmake --build build --target all-examples -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` 然后 `nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"`
Expected: 0 errors（新文件 0 warnings）

- [ ] **Step 2: 全量 ctest + 双后端确认**

Run: `ctest --test-dir build --output-on-failure` + `ctest --test-dir build -L verilator_e2e -V`（确认 `test_ch_verif_dma_scenario` 非 WARN-skip、3 个宏体都 `mark_verilator_ran()`）
Expected: 全绿

- [ ] **Step 3: 旧 golden 零回归 + includ 边界**

Run: `ctest --test-dir build -R 'test_axi_dma|test_dma_boot|test_ch_dev' --output-on-failure` + `git diff --stat -- include/axi4/`（空）
Expected: 旧测试仍绿；`include/axi4/**` 零 diff；`axi-dma-boot` / `ch-memmapped-device` 主 spec 零 diff

- [ ] **Step 4: 勾选 tasks.md + plan 复选框，交 P2.5**

更新 `openspec/changes/ch-dev-dma-2027-01/tasks.md` 与 plan 的 checkbox；准备 P2.5（`scripts/phase2_5_review.sh ch-dev-dma-2027-01`，HARD pause）与 P3（verifier + `openspec archive --yes`，禁 `--skip-specs`，`## Purpose` 归档后手工更新）。

- [ ] **Step 5: Defer commit**（archive 阶段统一提交）
