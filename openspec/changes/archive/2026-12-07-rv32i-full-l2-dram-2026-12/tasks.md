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

- [x] T2.1 DRAM（`ch_mem` + 装载 API）· **私有于 L2**（**不**作互连从口 · 不经 m2/m3）
      ⇒ ⇒ **✅ 已实施（2026-12-06）**：`Rv32iFullSocTop` 内联 `ch_mem<ch_uint<32>, 4096> dram_mem`
      （16 KiB = Q3 · `static_assert` 钉死 4096 字）· 初值经新增构造参数 `dram_init_`（默认空）·
      **只**由 L2 私有下游口 + 装载通道访问 ⇒ ⇒ **不是**互连从口（m2/m3 仍 tie 0）。
- [x] T2.2 装载通道：`prog_addr` = **绝对字节地址** + 同一张地址表译码（I-TCM 段 ⇒ I-TCM · DRAM 段 ⇒ DRAM）；
      装载期 L2 **处于复位**（tag 无效）⇒ ⇒ 装载后无陈旧行
      ⇒ ⇒ **✅ 已实施（2026-12-06）**：`prog_in_dram = prog_addr ∈ [kDram.base, +size)`（硬件节点 `&`，
      非 C++ `if`）· `prog_dram_word = bits<13,2>(prog_addr − kDram.base)`（段内字索引）·
      DRAM 写口 mux：`dram_word/wdata/wstrbe/we` 装载期选装载、否则选 L2 私有写 ⇒ ⇒ 装载值经
      `byte_lane_apply` 整字写入（strbe `0xF`）⇒ ⇒ 装载期 `ext_rst` 高 ⇒ `l2.rst_n=0` ⇒ L2 无请求
      ⇒ ⇒ 装载写口独占 ⇒ 复位代机制保证装载后无陈旧行。
- [x] T2.3 判据：装载值 ⇒ **经 CPU 经 L2** 读回**同值**；未装载处读回 **0**
      ⇒ ⇒ **✅ 已实施（2026-12-06）**：`examples/riscv-full-soc/tests/full_soc_dram_program.h`
      （13 字固件 · 手推：命中=x4==哨兵、word1 未装载=x8==0）+
      `test_full_soc_dual_parity.cpp` 新增 TEST_CASE `DramL2ReadbackDualParity`
      （**双后端逐拍全等** · 每后端 310 断言）⇒ ⇒ 终值 `writeback_count==8`（读回同值 + 未装载读 0
      双证；任一坏 ⇒ 7）· `store_count==2`（两条 store 都执行）⇒ ⇒ 全绿。
- [x] T2.4 变异自证 ≥ 2 条（各自必红 ⇒ 还原 ⇒ 重建 ⇒ 复绿）
      ⇒ ⇒ **✅ 已实施（2026-12-06）**：**M5** 装载不写 DRAM（`dram_we` 装载期强制 0）⇒
      DRAM[0]=0 ≠ 哨兵 ⇒ 终值 `writeback 7 / store 1`（期望 8/2）⇒ **红**（两后端）⇒ 还原 ⇒ 重建复绿。
      ⚠️ 本 task **专属** M5（b2 侧）；连同 T3.4 的 M1–M4 + M6 ⇒ ⇒ 本批变异 **6 条** ≥ 2 ✓。

## 3. b3 —— SoC 级 L2（write-through · 私有下游）

- [x] T3.1 L2 组件（形态按 T0.2 · **write-through · 无 dirty · 16 B 行 · 单 outstanding** ·
      下游**私有直连** DRAM（不经互连）· 与 DRAM/互连同窗口复位）
      ⇒ ⇒ **✅ 已实施（2026-12-06 · builder）**：`examples/riscv-full-soc/src/full_soc_l2.h`（`FullSocL2`）——
      16 B 行（4×32 bit）· 1024 行 · 直接映射 · write-through（**无 dirty**）· 单 outstanding ·
      写与填充**互斥**共用私有下游口（`mem_addr/mem_wdata/mem_wstrb/mem_we/mem_req/mem_rdata`）；
      **tag 被省略**（段大小 == L2 容量 ⇒ 段内地址唯一映射 ⇒ 显式 tag 无判别力，派生结论）；
      行有效性用 **`{valid, gen}` 复位代**机制（`ch_mem` 不可复位 ⇒ 复位期 `gen` 自增 ⇒ 陈旧行自动失配失效）；
      **写穿 ⇒ 写必作废缓存行**（无 dirty 的直接后果）；**同拍 AW+W 收第一个 W beat**（用 AW 地址）。
- [x] T3.2 判据（**组件级**）：L2 + 记录型 DRAM 从口 ⇒ 写经 L2 ⇒ DRAM 侧收到**同值写**，且 L2 的上游应答
      在 DRAM 写完成**之后** ⇒ ⇒ L2 无 dirty 位
      ⇒ ⇒ **✅ 已实施（2026-12-06 · builder）**：`examples/riscv-full-soc/tests/test_full_soc_l2.cpp`
      （**3 用例 / 41 断言 · 全绿**）：
      **J1** 4-beat 写 ⇒ DRAM 收到 4 笔**同值**写（偏移 `0x40/44/48/4C` · 数据 `0xDEAD0000+beat`）+ `bvalid`
      **严格晚于**（拍号 >）最后一笔写；**J2** 读未命中 ⇒ DRAM **4 笔**读请求 + 4 个 R beat = 手推 pattern；
      **J3** 再读同址 ⇒ **0 笔** DRAM 请求（命中）；**J4** 写穿后同址再读 ⇒ **必重取**（4 笔 · 写必作废缓存）
      + 值 = 写后新值；**J5** 复位代 ⇒ 取行 → 命中 → **再复位** → 再读**必 miss（4 笔）**（数据无关，
      只数请求笔数）；**J6** **非零行**读取（行 `0x80` = word 32 ⇒ 4 beat 手推 `0xA0000020..23`）——
      ⚠️ J6 专治 `r_off` 的「行号 vs 字节基址」缺陷（`bits<13,4>` 右对齐成行号 ⇒ `mem_addr`
      落到错误行 ⇒ 读成 word 2..5）；`r_off` MUST 用**掩码**保留字节基址。载荷初值 `0xA0000000+下标`
      （**手推**）；`RecordingDram` 为 test-only 替身（接口与生产 DRAM 逐字同型）。
      ⚠️ **组件级判据，不等于产品级等价**（SoC 装配级见 T2.3/T3.3）。
- [x] T3.3 判据：**内存段（w3）⇒ 路由到 s3（= L2）**（其余从口 MUST NOT 被选中）；w2 的预留语义不变
      ⇒ ⇒ **✅ 已实施（2026-12-06）**：路由层由 `test_full_interconnect` **U8** 钉住（主存段 ⇒ s3 被选中 +
      其余三路不被选中 · b1 批）· 层次由 `DramL2ReadbackDualParity` 端到端证明（CPU `lw` 0xF0010000
      ⇒ D-L1 → 互连 m0 → w3 → s3 → L2 → 私有 DRAM ⇒ 读回哨兵 ⇒ 控制流命中）· **w2 预留不变**
      （s2 仍 tie 0 · `riscv::kReserved` 窗口由 `FullSocInterconnectMap` 派生）。
- [x] T3.4 变异自证 ≥ 2 条（改 write-back ⇒ 写穿判据红；提前应答 ⇒ 顺序判据红）
      ⇒ ⇒ **✅ 已实施（2026-12-06 · builder · 5 条变异各自转红 ⇒ 还原 ⇒ 重建 ⇒ 复绿）**：
      **M1** 去掉写失效（`stamp.write(..., w_fire)` → `false`）⇒ J4 红（命中陈旧行）；
      **M2** 提前应答（`bvalid ← w_last_fire | b_valid`）⇒ J1b 红（`bvalid cycle=3` 与最后一笔写同拍）；
      **M3** 填充错位（`cache.write` 索引恒定用 0）⇒ J2 红（`beat[0]=0xA0000003`）；
      **M4** 复位代冻结（`gen->next = gen`）⇒ J5 红（复位后再读 `rd_count=0` 命中陈旧行）；
      **M6** `r_off` 行号（掩码改回行号）⇒ **J6** 红（取到 word 2..5）。
      ⚠️ 5 条均**先确认编译通过**（避免跑旧二进制假绿）⇒ 还原后**重建**复绿（41 断言）。

### 3.1 b2/b3 批进度记录（2026-12-06 · builder 自查）

**改动面**：

| 文件 | 改了什么 |
|---|---|
| `examples/riscv-full-soc/src/full_soc_l2.h`（**新增**）| `FullSocL2`：write-through · 无 dirty · 16 B 行 · 1024 行 · 直接映射 · 单 outstanding · 复位代 `{valid,gen}` 失效 · 写穿作废行 · 私有下游口 |
| `examples/riscv-full-soc/src/rv32i_full_soc_top.h` | 内联 DRAM `ch_mem`（4096 字）+ `FullSocL2` 实例 · s3 → L2 · L2 → 私有 DRAM · 装载通道直写 DRAM（绝对字节地址）· 新增构造参数 `dram_init_` |
| `examples/riscv-full-soc/tests/test_full_soc_l2.cpp`（**新增**）| 组件级判据 **J1–J6**（3 用例 / 41 断言）+ `RecordingDram` 替身 + `L2Harness` |
| `examples/riscv-full-soc/tests/full_soc_dram_program.h`（**新增**）| SoC 级 DRAM 读回固件（13 字 · 手推期望 wb=8 / store=2）|
| `examples/riscv-full-soc/tests/test_full_soc_dual_parity.cpp` | 新增 TEST_CASE `DramL2ReadbackDualParity`（双后端逐拍全等 · 每后端 310 断言）+ `load_dram_firmware` |
| `.rddf/checks/examples-rtl-expectations.md` | 层次化 module 集 **17 → 18**（+`FullSocL2`）|
| `AGENTS.md` · `product-lines.md` · `runtime-budget-registry.tsv` · `docs/CHANGELOG.md` · `full-line-acceptance-track` | 锚点 riscv-full **7→8**（CTEST）/**7→8**（EXAMPLES_TEST_SOURCES）· 登记 `test_full_soc_l2`（预算 300s）· CHANGELOG 条目 · 跟踪文档 G4 in-progress |

**自查中发现并修复的实现缺陷**（**范围内 · 非 plan 变更**）：`r_off` 原用 `bits<13,4>`（右对齐成**行号**）
⇒ `mem_addr = r_off + fill_beat*4` 对**非零行**会落到错误 DRAM 地址（0x80 的行读成 word 2..5 而非 32..35）
⇒ ⇒ 改为**掩码**保留字节基址（`& 0x3FF0`）· 新增 **J6**（非零行读取）+ **M6** 变异（改回行号 ⇒ J6 红）。

**验证**：

| 项 | 命令 | 结果 |
|---|---|---|
| 组件级 L2 | `test_full_soc_l2` | **All tests passed（41 断言 / 3 用例）** |
| SoC 级双后端（含 L2 codegen） | `test_full_soc_dual_parity` | **All tests passed（620 断言 / 2 用例）** |
| 既有 SoC 回归 | `test_dma_boot` / `test_rv32i_full_soc` / `test_full_interconnect` | **11 / 10 / 43 断言全绿** |
| 产品 TB（扁平） | `tb_riscv_full_soc` | **RESULT: checks=8 fails=0** |
| RTL 产物面总护栏 | `verify_examples_rtl_sim.sh` | **PASS（20 项）** · 层次化 module **18** |
| 变异自证（**6 条**必红 → 还原复绿）| M1 写失效 / M2 提前应答 / M3 填充错位 / M4 复位代冻结 / M5 装载不写 DRAM / M6 r_off 行号 | 各自转红，还原后全绿 |
| 锚点 / 登记 / 治理 | `verify_test_counts` / `verify_runtime_budget_registry` / `gen_product_lines --check` / `verify_openspec_delta` / `verify_openspec_purpose` / `verify_docs_links` / `verify_public_api_visibility` / `verify_port_naming`（新端口全部**具名**）/ `verify_rst_n_wiring` | 全绿 |

⚠️ **本记录是 builder 的自查证据，不是验收判定**（T4.3 交 verifier）。

### 3.2 b4 批进度记录（2026-12-07 · builder 自查）

**修的实现缺陷（F1 · 唯一未闭项）**：`FullSocL2` 的 `w_addr`（**写偏移的唯一源**）只在接受写 beat 时
前进（`w_beat_off + 4`）⇒ ⇒ **AW 握手时不锁存 AW 偏移** ⇒ ⇒ 在**异拍**形态下（= **生产形态** ·
D-L1 的 `w_hold` ⇒ W 晚一拍）`w_beat_off` 取**陈旧**值 ⇒ ⇒ ① 写落到**段首**（`0x00`）而非目标地址
② 且**作废错误的行** ⇒ ⇒ 目标行**永不作废** ⇒ ⇒ 后续读命中**陈旧副本**（真陈旧读）。

**修法 = 相位无关的**不变量**（不是「写法」）**：`w_addr` 语义改为「**下一个**将被接受的 beat 的段内
字节偏移」⇒ ⇒ `aw_fire` 时 = 本事务 AW 偏移（**同拍**再收一个 beat ⇒ +4）/ `w_fire` 时 = 当前 beat + 4
⇒ ⇒ 不变量「`w_beat_off` == 本事务 AW 偏移 + 4 × 已接受 beat 数」对「同拍 / 异拍 / 单 beat /
多 beat」**同时**成立 ⇒ ⇒ `w_beat_off` → `w_index`（写失效）与 `mem_addr`（下游地址）**同源**自动正确。
⚠️ **唯一源** = `w_addr` ⇒ ⇒ 不需要（也不应）分别改派生表达式。

**改动面**：

| 文件 | 改了什么 |
|---|---|
| `examples/riscv-full-soc/src/full_soc_l2.h` | **唯一源** `w_addr->next`（+13 行注释含不变量推导）· `w_addr` 声明注释改语义 · `w_ready` 段补「`w_ready` 只解决能不能收 W · 不解决 W 写到哪」|
| `examples/riscv-full-soc/tests/test_full_soc_l2.cpp` | **追加**两个 TEST_CASE（**既有 J1–J6 逐字未变**）：**J7**（异拍 4-beat · 落点 MUST = `0x40/44/48/4C`）· **J8**（异拍 @ **非零偏移** `0x40` · 读 → 异拍写 → 再读 ⇒ MUST 重取 4 笔且得新值）|
| `examples/riscv-full-soc/tests/full_soc_dram_store_program.h`（**新增**）| SoC 级 **store 方向**固件（**8 字** · 手推 wb **5**（失败 **4**）/ store **1**）⇒ ⚠️ **无 `lw` 预载**（D-L1 写命中更新自己的副本 ⇒ 读回命中 D-L1 ⇒ **掩盖** L2 缺陷 ⇒ 恒绿）|
| `examples/riscv-full-soc/tests/test_full_soc_dual_parity.cpp` | 新增 TEST_CASE **`Rv32iFullSoc - DramStoreDualParity`**（**310 断言**）· 装载器泛化（`load_program`：命名空间**不能**作模板类型实参 ⇒ 改传「装载字数 + 取字函数」）|
| `docs/CHANGELOG.md` | b2/b3 条目计数订正（**J1–J6 / 41 断言 / 6 条变异**）+ **新增 b4 条目** |
| `AGENTS.md` | 两处 CI 锚点注释订正 + b4 批注（**锚点值逐字不变**）|
| `.rddf/checks/runtime-budget-registry.tsv` | `test_full_soc_l2` 行：判据名 + **实测**重算 |
| `.rddf/roadmap/full-line-acceptance-track-2026-12.md` | G4 行：**dangling commit `48934cdb` → `de8a77e3`** + b4 批状态 + 变异条数 |
| `.rddf/handoffs/next-session-2026-12-06.md` | 交接件 **rev2**（metis → oracle → critic 三段链归并 19 条 + 执行期实测记录）|

**判别力（red-first · 变异）**：

| 形态 | 期望 | 实测 |
|---|---|---|
| 未修树 · 组件级 | **J7 红**（`write[0] addr=0x0` vs `0x40`）· **J8 红**（读回 `0xA0000010` = 陈旧行）| ✅ 红（J1–J6 仍全绿 · 50 断言通过）|
| 未修树 · SoC 级 | **终值计数红**（`4 == 5`）⇒ ⇒ **300 条 parity 断言全绿** ⇒ ⇒ **实测确认 parity 对 F1 结构性恒绿** | ✅ 红 |
| ⓐ 半修负向对照（源不修 + 只把 `mem_addr` 改成 `aw_off`）| **J1 / J7 / J8** 红 | ✅ 三条红 |
| ⓑ **M1**（去掉写失效）| **J4 + J8** 红（⇒ M1 首次在**生产形态**下有判别力）| ✅ 两条红 |
| ⓒ **M7**（去掉 `aw_fire` 锁存项 · F1 回归变异）| **J7 + J8** 红而 **J1 绿**（⇒ 生产形态专属）| ✅ 两条红 + J1 绿 |
| 每条变异 | 还原 → **全量重建** → 复绿 | ✅ 全部复绿（**65 断言 / 5 用例**）|

**验证**：

| 项 | 命令 | 结果 |
|---|---|---|
| 组件级 L2 | `test_full_soc_l2` | **All tests passed（65 断言 / 5 用例）** |
| SoC 级双后端（含 L2 codegen）| `test_full_soc_dual_parity` | **All tests passed（930 断言 / 3 用例）** |
| 形态矩阵四格 | J1(M-A) / J7(M-B) / J4(M-C) / J8(M-D) | 全绿 ⇒ ⇒ **既有 J1（同拍）未回归** ⇒ ⇒ 排除「`aw_fire` 时直接 = `aw_off`」写法（实测打红 J1：落点 `0x40,0x40,0x44,0x48`）|
| 既有 SoC 回归 | `test_dma_boot` / `test_rv32i_full_soc` / `test_full_interconnect` | **89.72 / 29.72 / 38.39 s** 全绿 |
| 全量回归 | `cmake --build build -j$(nproc)`（1m47s）→ `ctest --test-dir build -LE perf` | **288/288 全 Passed · 0 失败**（⚠️ 因 shell 单次超时上限 3600 s ⇒ 拆两段跑：第 1–283 条 + `-I 284,288` 补 5 条 ⇒ **合起来覆盖全部 288 条 · 无跳过**）|
| 锚点 / 登记 / 治理 | `verify_test_counts` / `verify_runtime_budget_registry` / `gen_product_lines --check` / `verify_product_lines` / `verify_openspec_delta` / `verify_openspec_purpose` / `verify_docs_links` / `verify_public_api_visibility` / `verify_agents_size` / `verify_roadmap_fragments` | **全绿（exit 0）** |
| 端口 / 复位命名 | `verify_port_naming` / `verify_rst_n_wiring` | **全绿（exit 0）** |
| RTL 产物面总护栏 | `verify_examples_rtl_sim.sh` | **PASS（20 项）** · 层次化 module **18** |
| examples 运行护栏 | `run_all_ported_tests.sh` | **PASS 30 / FAIL 0 / TIMEOUT 0**（`STALE-ARTIFACT 16` = 旧构建目录里**已从 CMake 删除**的 target 残留二进制 ⇒ 与本批无关）|

⚠️ **本记录是 builder 的自查证据，不是验收判定**（T4.3 交 verifier）。

## 4. b4 —— 收口

- [x] T4.1 全部受影响锚点 / 护栏 / 期望源 / 登记面同批重算且全绿
      ⇒ ⇒ ⚠️ **2026-12-07（b4 批）撤销勾选并重做**：本项在 b2/b3 批被勾上，但**登记面**实际有
      **9 处漂移**（`CHANGELOG.md` 写「J1–J5 · 35 断言 · 4+1 条变异」· `AGENTS.md` 两处
      「J1–J5」· `runtime-budget-registry.tsv` 两行（`test_full_soc_l2` 的「J1–J5 · 0.265 s」+
      `test_full_soc_dual_parity` 的「33 s」）· 跟踪文档指向**不存在的提交** `48934cdb`
      （dangling · 真实 HEAD = `de8a77e3`）· `tasks.md` 三处计数不一致）⇒ ⇒ 该勾选**当时不成立**
      ⇒ ⇒ b4 批**同批订正**后才重勾（见下）。
      ⇒ ⇒ **✅ 已重做（2026-12-07 · builder · 修后实测）**：`CTEST_TOTAL` riscv-full **8**（**不变**）·
      `EXAMPLES_TEST_SOURCES` riscv-full **8**（**不变** · 新增 `full_soc_dram_store_program.h` 是
      **固件头** ⇒ 不计入该锚点）· `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY*` **不变**
      （新 TEST_CASE 复用既有 target/文件）· 组件级判据 **J1–J8**（**65 断言 / 5 用例**）·
      `test_full_soc_dual_parity` **930 断言 / 3 用例** · 层次化 module **18**
      （`examples-rtl-expectations.md`）· `runtime-budget-registry` 两行重算
      （`test_full_soc_l2` 实测 **0.65 s** / `test_full_soc_dual_parity` 实测 **110.33 s**）·
      `product-lines.md` 重生成（`gen_product_lines --check` 绿）⇒ **全量 `ctest -LE perf` 288/288
      全绿** + `verify_test_counts` / `verify_runtime_budget_registry` / `verify_product_lines` /
      `verify_openspec_delta` / `verify_openspec_purpose` / `verify_docs_links` /
      `verify_public_api_visibility` / `verify_agents_size` / `verify_roadmap_fragments` /
      `verify_port_naming` / `verify_rst_n_wiring` / `verify_examples_rtl_sim`（**20 项 PASS**）/
      `run_all_ported_tests`（**30/0**）**全绿**。
      ⚠️ 剩余登记面回填（roadmap G6 行 + `soc-bus-changes` 两处 + 母 improvement）归**归档批**（T4.4）。
- [x] T4.2 mini 零回归（八条 mini 护栏 + `tb_rv32i_soc` / `tb_riscv_soc` 逐字仍绿）
      ⇒ ⇒ **✅ 已核实（2026-12-06）**：本批**只改** `examples/riscv-full-soc/**` + 治理面（未触
      `include/**` / `examples/riscv-mini/**` / `examples/riscv-soc/**`）⇒ ⇒ mini 结构上不受影响。
      `run_all_ported_tests` **PASS 30 / FAIL 0 / TIMEOUT 0**（含 `tb_rv32i_soc` 24 检查 / `tb_riscv_soc` 16 检查逐字仍绿）。
- [x] T4.3 验收报告（逐条 AC + 工具证据 + 遗留清扫 + 已用轮次）
      ⇒ ⇒ ✅ **已闭（2026-12-07）**：`.rddf/reviews/rv32i-full-l2-dram-2026-12-verify.md` **轮次 3**（补审收口复验）
      = **PASS**（builder 自查 · 轮次 3/3）· AC0–AC8 逐条证据 + 判别力 M9/M10 + 遗留清扫 · 全量 288/288 零回归。
      ⚠️ 轮次 3 为 builder 自查（用户裁决「直接切 builder 收口归档」，非独立 verifier 复核）⇒ 如实登记于报告。
- [x] T4.4 归档（`openspec archive` + `rddf archive-sync`）+ 回填母 improvement + roadmap C-B5b 行
      ⇒ ⇒ ✅ **已归档（2026-12-07）**：`openspec archive rv32i-full-l2-dram-2026-12` ⇒ `openspec/changes/archive/2026-12-07-rv32i-full-l2-dram-2026-12/`
      （spec 合并 **+5**：`axi-interconnect-routing` +1 · `rv32i-firmware-loading` +1 · `rv32i-full-memory-bus` +3）·
      `rddf archive-sync` ⇒ iteration.json 更新 · 回填见 roadmap G6 / soc-bus-changes / 母 improvement
- [x] T4.5 ⚠️ **归档前**：A1 / A2 两条 dated addendum MUST 有结论（否则主 spec 与 ADR 的拓扑口径继续分叉）
      ⇒ ⇒ **✅ 已闭（2026-12-03 · 非本批引入）**：**A1** = ADR-078 §7.5 + §2.11 指针（「DMA 目标 = I-TCM」锁死 ⇒
      「让 DMA 写 DRAM」被决策面排除 ⇒ Q1 候选收窄为两条）· **A2** = ADR-077 §5 末尾 dated addendum
      （full 两级形态 + 根端口面 9 写进 ADR ⇒ Q1 由用户 2026-12-03 裁决 = ①′）⇒ ⇒ 见 `proposal.md` §前置 A1/A2 两行。
- [x] T4.6 **ADR-086 补审收口**（2026-12-07 · oracle `REJECT·2 BLOCKER` 已修 → critic `APPROVE_WITH_CONDITIONS·无 BLOCKER`）
      ⇒ 按 §7 移交清单最小闭合：
      ① **⑧ 等容 static_assert**（`full_soc_l2.h`）② **⑨ 偏移读**（`r_lane` 寄存器 · 判据 **J10**）
      ③ **N1 接受互斥**（`ar_ready <<= !busy & !aw_fire` · 判据 **J9**）④ capability spec 补「副本新鲜度 / 接受互斥 /
      burst 形态 / `prog_*` 仅装载期」⑤ `proposal.md` **AC3** 扩覆盖 B1/B2
      ⇒ ⇒ 组件级 **J1–J10（72 断言 / 7 用例）** · 双后端 **930 断言 / 3 用例不变且全绿**
      ⇒ ⇒ 变异 **M9**（去 `!aw_fire` ⇒ J9 红）/ **M10**（`r_data` 回 `r_beat` ⇒ J10 红）各自实测转红 → 还原复绿。
      ⚠️ 本项改了 `full_soc_l2.h` ⇒ **T4.3 须 verifier 轮次 3 重验**。

## 5. 预存红（**非本批引入 · 如实登记**）

| # | 护栏 | 现象 |
|---|---|---|
| ① | `verify_port_naming.sh` | 5 条未登记的非合规端口（`tcm_axi_slave.h` 的 `rst_n` · `rv32i_full_pipeline.h` 的 4 根）|
| ② | `verify_example_assertion_quality.sh` | `test_rv32i_soc_dual_parity` 逐用例计数 14 ≠ 分析器 15 |
| ③ | `verify_example_test_wiring.sh` / `run_all_ported_tests.sh` | `test_rv32i_soc_dual_parity` / `tb_riscv_soc` / `tb_riscv_full_soc` 退出码 124（机器速度）|
| ④ | `update_test_count_anchors.sh --check` | **空转**（只认标量锚点 ⇒ 分组形态下「跳过」而绿）|
