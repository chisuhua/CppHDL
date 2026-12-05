# Tasks: full 线 **L2 + DRAM**（C-B5b）

> **立项**：2026-12-03 · 母 improvement = `.rddf/improvements/rv32i-soc-platform-2026-11.md`
> （**S4c-3**）· roadmap = `.rddf/roadmap/soc-bus-changes-2026-11.md` **C-B5b**
> **前置**：C-B5a ✅ 已归档（2026-12-03）· A1 / A2（architect 的 dated addendum）**不阻塞实施**
> 但**阻塞归档**（见 proposal §前置）

## 0. 开工前（**未完成 ⇒ 不得进 b1**）

- [x] T0.1 **Q1 已裁决 = ①′**（用户 2026-12-03 采纳）：`prog_addr` = **绝对字节地址** + 同一张地址表译码装载目标
      ⇒ ⇒ **不触** ADR-077 D3（根端口面 9 不变）· 落点 = capability + change
      ⇒ ⇒ 载体 = `.rddf/reviews/decision-recommendations-c-b6-c-b7-c-d3-2026-12-03.md` §1 + 末尾 dated
      ⇒ ⇒ **开工闸门已闭**
- [x] T0.2 **Q2 / Q3 定案（**必须在 b1 前**）**：L2 实现形态 · **容量 / 相联度 / 行大小（行 MUST = 16 B）/ 替换策略** ·
      **窗口容量（段大小）** ⇒ ⇒ 结论 MUST 写进 `design.md` §3（留痕）
      ⚠️ 理由：Q3 决定**新段的 base/size**（b1 直接消费）⇒ ⇒ 先定后 b1，避免返工
      ⇒ ⇒ **✅ 已定案（2026-12-06 · builder · 判据设计项）** ⇒ ⇒ 载体 = `design.md §3.1`：
      **Q2 = ② 新写 SoC 级 L2**（落 `examples/riscv-full-soc/src/full_soc_l2.h` · **example-local ⇒ 公开面零增长** ·
      `ch_mem` 数据 + tag 阵列 · 无 dirty · 单 outstanding · 上游 = AXI4 从口形态（4-beat INCR = 1 行 16 B）·
      下游 = **私有直连 DRAM**（不经 m2/m3）· 与 DRAM/互连同窗口复位）；
      **Q3 = 参数集**：段 base **`0xF001_0000`**（不变）· 段大小 **16 KiB**（`0x4000`）· DRAM **16 KiB**
      （depth 4096）· L2 数据 **16 KiB**（1024 行）· **直接映射（1 路）** · 行 **16 B**（ADR-086 D3）·
      索引 `addr[13:4]` / tag `addr[31:14]`+valid（**派生**）· 替换 = **无替换**（段等容 ⇒ 无冲突）· 无一致性协议
      ⇒ ⇒ 逐条满足 ADR-086 D1–D4（不触 ADR-077 D3：根端口面 9 不变）
- [x] T0.3 确认窗口/从口口径：**w2（`0xF000_0000`）保持预留 ↔ s2 tie 0** · **w3（`0xF001_0000`）=
      内存段 ↔ s3 = L2** · **DRAM 私有于 L2（不作互连从口）**（ADR-086 D1）
      ⇒ ⇒ `AxiAddrWindow` **无 `target` 字段** ⇒ ⇒ 段序 == 从口下标 ⇒ 段序不可乱
      ⇒ ⇒ **✅ 已确认（2026-12-06）**：与 `design.md §3.1` 一致（w2 **逐字不变**（4 KiB · s2 tie 0）·
      w3 基址**不变**、大小 4 KiB → **16 KiB**（Q3）· **s3 = L2** · DRAM **私有**于 L2（不经 m2/m3）·
      段序 == 从口下标 ⇒ ⇒ 扩段**只在 w3 之后**（不插入 ⇒ 不改既有段下标）

## 1. b1 —— 地址表 + 窗口表扩段（**零行为变化**）

- [x] T1.1 `include/cpu/riscv/rv32i_mem_map.h` 加 **`kDram`**（`0xF001_0000` · 容量按 Q3）与 **预留段**
      （`0xF000_0000` · 语义 = 保留、不接设备）（两两不重叠 + 编译期断言）
      ⇒ ⇒ **✅ 已实施（2026-12-06）**：`riscv::kDram`（`0xF001_0000` · **16 KiB** · Q3）·
      `riscv::kReserved`（`0xF000_0000` · 4 KiB）· `riscv::kDramBytes` · `riscv::in_dram(uint64_t)`
      ⇒ ⇒ 编译期断言 **7 条**（2 的幂 / 按大小对齐 / 与预留段 · MMIO · D-TCM 不重叠）
      ⇒ ⇒ **必答项复核**：`openspec/specs/verilator-rv32i-e2e/spec.md:183-185` 的 `prog_*` 条款
      的 WHEN 明确限定 **`Rv32iPipelineTop` 装配 `InstrTCM` / `DataTCM`** ⇒ ⇒ **mini 线专属**
      ⇒ ⇒ 与 full 线 SoC 根的 `prog_*` 语义变更**无碰撞**（该行**未被泛化**）
      ⇒ ⇒ ⚠️ **必答项（architect 建议书 §7）**：`openspec/specs/verilator-rv32i-e2e/spec.md:185` 的
      `prog_*` 条款归属 —— **已核实为 mini 线专属**（上下文 = `Rv32iPipelineTop` 装配 `InstrTCM`/`DataTCM`）
      ⇒ ⇒ 与 full 线的 `prog_*` 语义变更**无碰撞** ⇒ ⇒ 但**实施时 MUST 复核该行未被泛化**
      ⇒ ⇒ ⚠️ **设备与窗口的绑定**（ADR-086）：**w3 = 内存段 → s3 = L2** · **w2 = 预留 → s2 tie 0**
- [x] T1.2 `FullSocInterconnectMap` 的 **w3 派生自 `kDram`**、**w2 派生自预留段**（逐段 `static_assert` +
      MMIO 非重叠断言仍在；既有段逐字不变）
      ⇒ ⇒ **✅ 已实施（2026-12-06）**：w0/w1 **逐字未动** · w2 ← `kReserved` · w3 ← `kDram`（**16 KiB**）·
      逐段 `static_assert` **4 条**（各窗口 == 库层表）+ MMIO 非重叠断言改由 `kReserved.base` **派生**
- [x] T1.3 既有段的地址与大小**逐字未变** ⇒ ⇒ 既有判据逐字仍绿
      ⇒ ⇒ **✅ 已核实（2026-12-06）**：w0（kItcm）/ w1（kDtcm）/ MMIO 段**逐字未变**；
      **w3 的基址逐字不变**（`0xF001_0000`）· 仅**大小**由 4 KiB → 16 KiB（Q3 授权）⇒ ⇒ **无任何既有判据
      访问该段**（既有 U6 只钉 w2）⇒ ⇒ 既有判据逐字仍绿（`test_full_interconnect` U1–U7 全绿）
- [x] T1.4 ⚠️ **中间态登记**：w3 在表里但 **s3 仍 tie 0** ⇒ ⇒ 访问该段 = **路由但无响应**（**不是** DECERR）
      ⇒ ⇒ 该形态 MUST 在判据里被钉住（承 C-B5a 的 U6 先例）
      ⇒ ⇒ **✅ 已钉住（2026-12-06）**：`examples/riscv-full-soc/tests/test_full_interconnect.cpp` 新增
      **U8**（主存段 `riscv::kDram.base` ⇒ **s3 被选中** + **其余三路不被选中** + **无响应**
      ⇒ ⇒ **不是** DECERR）⇒ ⇒ 用例注释与文件头的判据表同步登记
- [x] T1.5 **Q1 落地路径**（同批，否则归档口径分叉）：
      ① capability `rv32i-full-memory-bus` ADDED（DRAM 初值 MUST 可装载且读回同值 · 装载目标由同一张表派生）
      ② `rv32i-firmware-loading` 的 scope 句**加交叉指引**（不弱化原句）
      ③ `public-api-surface.md:66`（full SoC 装载语义）+ `:115`（mini 预告）两处更新
      ④ `docs/CHANGELOG.md` 行为变更条目（装载序列：字索引 → 字节地址）
      ⑤ **5 处消费方**装载序列改写：`tb_riscv_full_soc.cpp` / `tb_riscv_full_soc.sv` /
      `tests/test_rv32i_full_soc.cpp` / `tests/test_dma_boot.cpp` / `tests/test_full_interconnect.cpp`
      ⇒ ⇒ ⚠️ core 级 harness 的同名 `prog_addr`（`full_core_harness.h` 等 4 处）**不在**本语义变更范围（harness 自有字索引）
      ⇒ ⇒ **✅ 已实施（2026-12-06）**：
      ① capability delta `specs/rv32i-full-memory-bus/spec.md` **ADDED** 一条「运行期装载口 MUST 用
      **绝对字节地址**译码装载目标」（含「顶层端口面 MUST 不变」+「装载值 MUST 读回同值」两个 Scenario）；
      ② **新增** delta `specs/rv32i-firmware-loading/spec.md`（**ADDED** 交叉指引一条：发射期装载
      vs 运行期装载的归属指路 · **明文「不弱化上述任何一句」**）⇒ ⇒ ⚠️ `## Purpose` 段**不可**经 delta
      合并（仓内规则：`docs/developer_guide/openspec-specs-guide.md` §「`## Purpose` 的修改通道」
      ⇒ **只能归档后手工写**）⇒ ⇒ 该动作归 **归档批**（T4.4 之后）；
      ③ `public-api-surface.md`：**行为变更**表新增「`Rv32iFullSocTop` 的 `prog_addr` 语义变更」行
      （含**迁移指引**：沿用字索引者会**静默**装丢）+ **新增公开符号**表新增「`riscv::kDram` /
      `kReserved` / `kDramBytes` / `in_dram`」行 + **mini 预告**行追加 dated（「full 线已实施 ·
      mini 线**仍未实施**」）；
      ④ `docs/CHANGELOG.md` 新增 **2026-12-06** 条目（行为变更 + 迁移指引 + **中间态如实登记**）；
      ⑤ **5 处消费方**改写为 `riscv::kItcm.base + 4 × 字索引`（`.sv` 侧 = `32'h8000_0000 + idx*4`）
      ⇒ ⇒ ⚠️ **第 6 处**（本批新增的用例 `tests/test_full_soc_dual_parity.cpp`）**同批**改写；
      ⇒ ⇒ ⚠️ `tests/test_full_interconnect.cpp` 的 U7 用例走**核级 harness** ⇒ ⇒ **保持字索引**
      （T1.5 的显式例外）⇒ ⇒ 该处已加注「为何不改」的说明。


### 1.1 b1 批进度记录（2026-12-06 · builder 自查）

**改动面**（**零行为变化**除装载地址语义外）：

| 文件 | 改了什么 |
|---|---|
| `include/cpu/riscv/rv32i_mem_map.h` | 加 `kDram` / `kReserved` / `kDramBytes` / `in_dram()` + 7 条编译期断言 |
| `examples/riscv-full-soc/src/full_soc_interconnect_map.h` | w2 ← `kReserved` · w3 ← `kDram`（16 KiB）+ 逐段 `static_assert` ×4 |
| `examples/riscv-full-soc/src/rv32i_full_soc_top.h` | 装载口：`prog_addr` = **绝对字节地址**（I-TCM 段命中才写 · **非 I-TCM 段不写**）|
| `examples/riscv-full-soc/tests/test_full_interconnect.cpp` | 新增 **U8**（主存段 ⇒ 路由到 s3 + 无响应）|
| 6 处 SoC 级消费方 | 装载序列 = `riscv::kItcm.base + 4 × 字索引`（`.sv` 侧 = `32'h8000_0000 + idx*4`）|
| capability delta ×2 · `public-api-surface.md` ×3 · `docs/CHANGELOG.md` ×1 · `CH4_ANCHOR` 38 → 43 | 治理面 |

**验证**：

| 项 | 命令 | 结果 |
|---|---|---|
| 全量重建 | `cmake --build build -j4` | **exit 0 · 0 error** · **我改的文件 0 warning**（仓内既有 671 条来自未改的 `include/core/lnodeimpl.h`）|
| 全量零回归 | `ctest -LE perf --output-on-failure` | **287 / 287 通过**（2441 s · exit 0 · `verilator_e2e` **88** 条）|
| 定向复测（最终二进制） | `ctest -R 'test_full_interconnect\|test_rv32i_full_soc\|test_dma_boot\|test_full_soc_dual_parity'` | **4 / 4 通过**（131 s）|
| **U8 单跑** | `test_full_interconnect '[dram-segment]'` | **All tests passed（5 assertions in 1 test case）** |
| examples 运行护栏 | `run_all_ported_tests.sh` | **PASS 30 / FAIL 0 / TIMEOUT 0** |
| 产物面（扁平 + 层次化） | `verify_examples_rtl_sim.sh` | **PASS（20 项）** |
| 护栏 | `public_api_visibility` · `test_counts` · `product_lines` · `port_naming` · `docs_links` · `example_assertion_quality` · `openspec_delta` | 全绿 |

⚠️ **本记录是 builder 的自查证据，不是验收判定**（T4.3 交 verifier）。

## 2. b2 —— 存储层次（DRAM 私有 + L2 前置）

> ⚠️ **b2 与 b3 MUST 同批落地**（ADR-086 D1：DRAM **私有于 L2** ⇒ 没有 L2 时 DRAM 不可达）
> ⇒ ⇒ 本节的判据在 §3 完成后一起跑；**不得**只交 b2。

- [ ] T2.1 DRAM（`ch_mem` + 装载 API）· **私有于 L2**（**不**作互连从口 · 不经 m2/m3）
- [ ] T2.2 装载通道：`prog_addr` = **绝对字节地址** + 同一张地址表译码（I-TCM 段 ⇒ I-TCM · DRAM 段 ⇒ DRAM）；
      装载期 L2 **处于复位**（tag 无效）⇒ ⇒ 装载后无陈旧行
- [ ] T2.3 判据：装载值 ⇒ **经 CPU 经 L2** 读回**同值**；未装载处读回 **0**
- [ ] T2.4 变异自证 ≥ 2 条（各自必红 ⇒ 还原 ⇒ 重建 ⇒ 复绿）

## 3. b3 —— SoC 级 L2（write-through · 私有下游）

- [ ] T3.1 L2 组件（形态按 T0.2 · **write-through · 无 dirty · 16 B 行 · 单 outstanding** ·
      下游**私有直连** DRAM（不经互连）· 与 DRAM/互连同窗口复位）
- [ ] T3.2 判据（**组件级**）：L2 + 记录型 DRAM 从口 ⇒ 写经 L2 ⇒ DRAM 侧收到**同值写**，且 L2 的上游应答
      在 DRAM 写完成**之后** ⇒ ⇒ L2 无 dirty 位
- [ ] T3.3 判据：**内存段（w3）⇒ 路由到 s3（= L2）**（其余从口 MUST NOT 被选中）；w2 的预留语义不变
- [ ] T3.4 变异自证 ≥ 2 条（改 write-back ⇒ 写穿判据红；提前应答 ⇒ 顺序判据红）

## 4. b4 —— 收口

- [ ] T4.1 全部受影响锚点 / 护栏 / 期望源 / 登记面同批重算且全绿
- [ ] T4.2 mini 零回归（八条 mini 护栏 + `tb_rv32i_soc` / `tb_riscv_soc` 逐字仍绿）
- [ ] T4.3 验收报告（逐条 AC + 工具证据 + 遗留清扫 + 已用轮次）
- [ ] T4.4 归档（`openspec archive` + `rddf archive-sync`）+ 回填母 improvement + roadmap C-B5b 行
- [ ] T4.5 ⚠️ **归档前**：A1 / A2 两条 dated addendum MUST 有结论（否则主 spec 与 ADR 的拓扑口径继续分叉）

## 5. 预存红（**非本批引入 · 如实登记**）

| # | 护栏 | 现象 |
|---|---|---|
| ① | `verify_port_naming.sh` | 5 条未登记的非合规端口（`tcm_axi_slave.h` 的 `rst_n` · `rv32i_full_pipeline.h` 的 4 根）|
| ② | `verify_example_assertion_quality.sh` | `test_rv32i_soc_dual_parity` 逐用例计数 14 ≠ 分析器 15 |
| ③ | `verify_example_test_wiring.sh` / `run_all_ported_tests.sh` | `test_rv32i_soc_dual_parity` / `tb_riscv_soc` / `tb_riscv_full_soc` 退出码 124（机器速度）|
| ④ | `update_test_count_anchors.sh --check` | **空转**（只认标量锚点 ⇒ 分组形态下「跳过」而绿）|
