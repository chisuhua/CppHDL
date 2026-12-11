# Design: stream-interface-hw-and-soc-2026-12

> **定稿权威** = `docs/architecture/stream-bus-product-line-design.md`（rev b · T0 已回填）。
> 本文件只承载 change-local 的**实现决策增量**（批次内才需要拍板的点）；
> 拓扑 / 地址表 / 逐腿契约 / 不变量 I1–I7 / 判据-suite **不在此复述**（引用设计文档，避免双真相）。

## D-1 落点与构建

- `include/axi4/stream_interconnect_full.h`（`FullAdapter` + `EngineMS::kM/kS` 的登记义务走设计 §8⑤）。
  ⚠ 引擎常量加在 `stream_interconnect_s6.h`（纯编译期 · 零行为）；`public-api-surface.md` 同批登记。
- `examples/stream-full-soc/`：
  - `src/stream_full_soc_map.h`（表 + `static_assert(N == Eng::kS)` + 逐段派生断言 + 差异登记注释）
  - `src/stream_full_ic.h`（`StreamFullIc` · `__io` 端口结构体腿 + signals 归一 + `build(...,rst_n)`）
  - `src/stream_full_soc_top.h`（`StreamFullSocTop` · 9 根 · line_id=3 · TCM/L2/dma_regs 装配）
  - `tb_stream_full_soc.cpp` + `tb_stream_full_soc.sv` + `tests/`（判据）+ `compile_fail/`（V8 反例 ×2）
- `examples/stream-riscv-mini/`（b6 后置批同构）。
- CMake：两目录 `add_subdirectory` + ctest target 注册（标签 `verilator_e2e` 按 dual 判定）；
  `examples/riscv-full/.rddf-line.yaml::members` += stream-full-soc；`riscv-mini/.rddf-line.yaml::members` += stream-riscv-mini。
- **组件纪律（T0 实测）**：所有新 `Component` MUST 带 `create_ports() override { new (io_storage_) io_type; }`。

## D-2 FullAdapter 机制（设计 §3.0 的模板形态）

- 模板：`template <unsigned AW, unsigned IDW, unsigned DW, unsigned NB> struct FullAdapter`，
  四象限 `master_in/master_out/slave_in/slave_out(LP&, FS&)`（LP 泛型 = 任意腿端口集）。
- 字段按「转接-vs-tie 表」（设计 §3.1/§3.2/§3.4/§3.5）；异构可选字段
  `if constexpr (requires { lp.xxx; })` 守卫（缺字段 ⇒ 走 tie 常量；D 腿无 `b*` 输入 ⇒ `bready=1` tie）。
- signals 的 `awprot/arprot`：FullPorts 无来源 ⇒ tie 0（引擎 `if constexpr` 守卫已证语义无损）。
- **不**新增 `FullMasterPorts` 的 prot 字段（改 30 字段公开面 = 无必要扩张）。

## D-3 golden manifest 与语料

- manifest = `.rddf/checks/stream-golden-manifest.md`，字段按 A1 必填列；基线 commit =
  **本 change 开工点**（`60e00a6e`，b2 批写入并冻结）。
- 语料扩展走「新增头」而非改 legacy：`examples/stream-full-soc/tests/stream_corpus.h`
  （re-export `full_soc_program.h` + 新增「末 store 读回」程序 P2 + I5 边界地址程序 P3）；
  legacy 文件逐字不动（manifest 差异登记 = 语料新增类别）。
- 读回判据 = 设计 I6 首选（test-only 总线监视：读 `StreamFullIc` 的 `m0` 腿端口值）。

## D-4 判据与变异编号

- M1 `ar_len` 误 tie 0 → slave 侧 R 拍数判据转红；M2 `bready` 误 tie 0 → mapped act 锁死；
  M3 `bready` 误 tie 0 → ERR `ew_bpend` 锁死（双路径）；M4 删 `requires` 守卫 → 对应用例编译红；
  M5 manifest 期望故意改错 → 差分红（I7 负对照）；M6（rev c 改定）登记行判别力 = **R3**
  （用例删除/改名 ⇒ `verify_input_port_required_registry` 红）；R2 反向根 = include/ only（实测）
  ⇒「删登记行」机判不可见 = 已登记边界（设计 §4）；
  M7 compile_fail token 改名 → 守卫脚本红（防任意编译错误假绿）。
- 还原后 MUST 全量重建再判绿（二进制也是状态）。

## D-5 批次顺序与依赖

`b0 ✅（T0 已过）` → `b1（kM/kS + FullAdapter + 单元判据）` → `b2（地址表 + N==S 反例 + compile-guards + manifest 初版）`
→ `b3（StreamFullIc + rst_n 登记/在途复位 + I3）` → `b4（SocTop + TB 四模式 + SV TB + A2/A3/A6）`
→ `b5（归线 + 锚点 + 文档 ×9 + V7 面）` → `b6（StreamRiscvMini · A9）`。
依赖硬约束：b2 依赖 b1 的 `kS`；b4 依赖 b3 的可探针腿；b6 复用 b1 适配器零改动。
