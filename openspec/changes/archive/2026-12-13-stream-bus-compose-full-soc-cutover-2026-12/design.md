# Design: stream-bus-compose-full-soc-cutover-2026-12

> 方案 c（metis 推荐）：**保 4 窗口不动**，S=4，s2 接 DECERR 应答从件；替换 full SoC 的 xbar 调用点为 EngineMS。引擎本体不改。

## 1. 装配形态：**内联 `FullMasterSignals` + `Eng::build`（倾向）** vs 薄 wrapper Component

- 已归档 fixtures 的既有形态 = `describe()` 内局部 `FullMasterSignals`/`FullSlaveSignals` + `Eng::build`（`tests/fixtures/full_ic_skeleton/b1_live_lock.cpp`）。
- **倾向内联**：在 `Rv32iFullSocTop::describe()` 内直接装配 ⇒ **零新增 module、零 121 端口 wrapper、端口命名/接线负担最小**；现有 core↔xbar / TCM↔xbar 接线大部分保留（只换 xbar 本体）。
- 若必须在产物里出现独立 `FullSocXbar` module 名（便于产物台账），则用薄 wrapper；**需写明理由**（否则默认内联）。

## 2. 表形态 = **保 4 窗口** + s2 → DECERR 从件（方案 c）

- `FullSocInterconnectMap` **不改**（w0=I-TCM · w1=D-TCM · w2=kReserved · w3=kDram→L2）⇒ 旧 `AxiInterconnect4x4` / 探针 / 回滚全部成立。
- `FullWindowDesc<Map>` 下标 == 从口 ⇒ `S = 4`；**加 `static_assert(N == S)`**（把「下标==从口 + decode 哨兵==S」从散文升级为编译期判据；避免主存被判未映射）。
- **s2 = DECERR 应答从件**（~20 行）：AW/AR 接受（awready/arready=1）+ W 收满 `awlen+1` + B=bresp DECERR + R=`len+1` 拍 rresp DECERR/末拍 rlast；即把 `0xF000_0000` 从「死从口挂死」变为「DECERR 应答」。
  （注：这是**产品从件**，非引擎 ERR；w2 仍是「映射到 s2」，只是 s2 变成会应答的从件。）

## 3. 接线 + 复位

- m0（D-L1 · 22 端口 · **无 B** ⇒ `bready` tie 1 · 无 ID ⇒ awid/wid=0 · aw_len=0/size=2/INCR）→ master 0。
- m1（I-L1 · 有 4 位 ID · 无 w_id）→ master 1。
- s0/s1（I/D-TCM）← slave 0/1；s2 ← DECERR 从件；s3 ← L2（现有 `rv32i_full_soc_top.h:626+`）。
- `rst_n <<= !ext_rst`（ext_rst 高有效 → rst_n 低有效；引擎 `rs = !rst_n` ⇒ **单次取反、语义一致**，wrapper/内联内 MUST NOT 再取反）。
- 新互连 `rst_n` MUST 进 `scripts/verify_rst_n_wiring.sh` 的 `COMPONENTS_W_RST_N`（若用 wrapper）。

## 4. 回滚

- 表不改、旧 `AxiInterconnect4x4` 不删 ⇒ 撤回 `describe()` 内的 EngineMS 装配、恢复 `ch_layer<AxiInterconnect4x4>` ⇒ 回滚成立。

## 5. 判别力 + 回归（metis 点名的承重项）

- **主存零回归**：`test_full_soc_dual_parity`（DRAM 读/写 · 930 断言）· `test_full_soc_l2`（7）· `test_rv32i_full_soc` · `test_dma_boot` 全绿；改前/改后 `store_count`/`writeback_count` **逐值相同**（手推对照，防 parity「两侧同错」失明）。
- **w2 DECERR**：`0xF000_0000`（段首）/`0xF000_0FFF`（段末，今天挂死）⇒ DECERR + 零 `s*_awvalid/arvalid`；`0xF000_1000`（不在表 ⇒ 今天已 DECERR）/`0xF001_0000`（L2 首·活）作对照。
- **U6 退役**：`0xF000_0000` 判据「→s2 无响应」改为「→DECERR + 零 slave」。**U8 修**：`0xF001_0000` 「→s3 无响应」已过时 ⇒ 「→L2 从口」。
- **延迟**：引擎 W 通道比旧互连晚 1 拍（`act` 是寄存器）；改后实测 DRAM 程序完成拍 ≤ `kCycles`（`full_soc_dram_program.h`），否则调大并登记。
- `m0_bready` tie 1：加断言（写侧 `act` 只在 `b_fire` 清 ⇒ bready=0 写平面永久锁死）。

## 6. 已知边界（metis）

- DECERR 在 ISA 层不可见（D-L1/I-L1 的 `r_resp` 无消费者 ⇒ 静默脏数据，不 trap）。
- I-L1 取指到未映射 → 4 拍 DECERR 填垃圾 → 未知 opcode 冻结（与今天「挂死」的差异 = 挂死→冻结，非「变对」）。
- 引擎对违约 master（`awlen`≠W 拍数）无超时；DRAM 程序 `kCycles=300` 余量需复核。
- 复位拍 slave 侧 B/R 可能仍在途 ⇒ 逐拍等价需覆盖（引擎只清自身状态）。
