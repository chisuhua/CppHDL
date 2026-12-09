# Tasks: stream-bus-compose-full-soc-cutover-2026-12

> 判据 = improvement §3 AC1–AC6。硬前置（change A / mapped-fixes / compliance）已归档。
> 方案 c：**保 4 窗口不动 + s2 → DECERR 从件**；引擎本体不改。

## b1 —— 装配 + s2 DECERR 从件 + U6/U8 判据

- [ ] b1.1 在 `Rv32iFullSocTop::describe()` 内装配 EngineMS（内联 `FullMasterSignals` + `Eng::build(...,!ext_rst)`，或薄 wrapper）；
      `FullWindowDesc<FullSocInterconnectMap>` + **`static_assert(N == S)`**（N=S=4，防主存被判未映射）。
- [ ] b1.2 新增 s2 的 **DECERR 应答从件**（~20 行）：AW/AR 接受 + W 收满 + B=bresp DECERR / R=len+1 拍 rresp DECERR 末拍 rlast。
- [ ] b1.3 退役 U6（`0xF000_0000`：→s2 无响应 → 改 **DECERR + 零 `s*_awvalid/arvalid`**）；修 U8（`0xF001_0000`：→s3 无响应 → 改 **→L2 从口**）。
      判据 AC2：写 AW+`awlen+1` W ⇒ bresp DECERR；读 AR+`arlen+1` 拍 ⇒ rresp DECERR + 末拍 rlast；`0xF000_0FFF` 段末。

## b2 —— 接线 + 复位 + bready

- [ ] b2.1 core D-L1（22 端口 · 无 B ⇒ bready tie 1 · id/len tie）/ I-L1 → master；I/D-TCM → slave0/1；s2→DECERR 从件；s3→L2。
- [ ] b2.2 `rst_n <<= !ext_rst`（单次取反）；若用 wrapper 则进 `COMPONENTS_W_RST_N`。判据 AC4：复位后事务正常。
- [ ] b2.3 `m0_bready` tie 1 加断言（写侧 `act` 只在 `b_fire` 清 ⇒ bready=0 会锁死）· AC6 延迟：改后 DRAM 完成拍 ≤ kCycles。

## b3 —— 产物面 + 回归 + 收口

- [ ] b3.1 判据 AC1：产品头 `rv32i_full_soc_top.h` 内 `AxiInterconnect4x4` == 0；探针显式豁免或随 U6 退役。
- [ ] b3.2 判据 AC3：`test_full_soc_dual_parity`（DRAM 读/写 · 930 断言）+ `test_full_soc_l2`（7）+ `test_rv32i_full_soc` + `test_dma_boot` 全绿；
      改前/改后 `store_count`/`writeback_count` 逐值相同（手推对照）。
- [ ] b3.3 AC5 产物面：`tb_riscv_full_soc`（`--emit-rtl` / `--hierarchical`）生成 + Verilator lint + 跑通；
      module 名变更同步 `examples-rtl-expectations.md` / `examples-rtl-sim-targets.tsv`（顺手修 17 vs 18 漂移）。
- [ ] b3.4 AC6 计数锚点按实测更新并写期望值；`verify_openspec_delta`（skip_specs）/ docs-links / 产物面护栏全绿。
