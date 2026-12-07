# 验收报告 —— `rv32i-full-l2-dram-2026-12`（C-B6 b2/b3 批）

- **日期**：2026-12-06 · **角色**：verifier（build agent · 经 `scripts/role-switch.sh verifier --by user` 切换）
- **验收对象**：commit `de8a77e3`「feat(full-soc): C-B6 b2/b3 —— SoC 级 L2 + 私有 DRAM 接入 s3」
- **轮次**：**1 / 3**（首轮）
- **结论**：**FAIL**（1 项实现缺口 · `implementation_gap` ⇒ 路由回 **builder**）

## 0. 判据来源与分流记录

- **判据来源**（按优先级）：
  1. **用户 2026-12-06 指令**：「对最新提交的变更进行审查 … 还需要切 verifier 进行验收」；
  2. `openspec/changes/rv32i-full-l2-dram-2026-12/proposal.md` 的 **AC0–AC8**（本 change 自己声明的验收标准）；
  3. **本次变更自己声明的行为**（`tasks.md` §3.1 的自查记录 + `docs/CHANGELOG.md` 条目）—— 属判据来源第 3 项；
  4. `docs/adr/ADR-086-full-line-l2-dram-address-semantics.md` 的 **D1–D4 + V1–V10**（决策面约束）。
- **分流记录**：`rddf rdd-verify --dry-run` ⇒ **`No eligible changes to verify`**（本 change 的 T4.3「验收报告」未勾 ⇒ 而它**本身就是**验收这一步）⇒ ⇒ 走**本地验收**（1–5 步）⇒ ⇒ **未**使用 skill 的 verdict cache（`.rddf/state/verifier/` 本轮无 verdict 文件）。
- **角色边界**：verifier **只验不改** —— 下列 F1 的修复**由 builder 执行**；本报告**未**修改任何实现文件（所有探针放在仓外 `/tmp/opencode/`）。

## 1. 逐条判定

| AC | 判据（摘要） | 工具证据 | 判定 |
|---|---|---|---|
| **AC0**（Q1 归属已裁决）| Q1 = ①′（绝对字节地址 + 同一张表译码）· 根端口面 9 不变 · 不触 ADR-077 D3 | `grep` 裁决载体 `.rddf/reviews/decision-recommendations-c-b6-c-b7-c-d3-2026-12-03.md`（§1 = C-B6 的 Q1 · 末尾 dated「本文件自此从建议书转为已裁决记录」）⇒ 落地路径 §1.6（capability `rv32i-full-memory-bus` ADDED）；`rv32i_full_soc_top.h` 装载通道**实测**用绝对字节地址（`prog_in_dram = prog_addr ∈ [kDram.base, +size)` · `prog_dram_word = bits<13,2>(prog_addr − kDram.base)`）⇒ 根端口面**实测 9**（`kFullSocTopPorts` = 9 · manifest `port_table` 9 项 · 护栏 ⑧「manifest 端口表 == 产物端口表 · 逐字逐序」PASS）⇒ **未加端口** | **PASS** |
| **AC1**（库层地址表 · 单一真相）| L2 段与 DRAM 段 MUST 在 `include/cpu/riscv/rv32i_mem_map.h` · 既有段地址/大小 MUST **逐字不变** | `git show de8a77e3 --stat -- include/cpu/riscv/rv32i_mem_map.h` ⇒ **空**（本批未改库层表 ⇒ 由 b1 批 `ae96ab71` 落地 · 47 行新增）；实测 `rv32i_mem_map.h:126` `kDramBytes = 0x4000` · `:129` `kDram{0xF001'0000, 0x4000}` · `:132` `kReserved{0xF000'0000, 0x1000}`；既有段（`kItcm` / `kDtcm` / MMIO）**未出现在本次 diff** ⇒ 逐字不变；编译期断言（`rv32i_mem_map.h:135-147` + `full_soc_interconnect_map.h:47-62`）全部编译通过 | **PASS** |
| **AC2**（窗口表 · 下标 == 从口下标）| MUST 含内存段（w3 · 派生自 `kDram`）· 段下标 MUST 对应 **s3** · 每段 MUST 有编译期断言 · **w2 MUST 保持预留** | `full_soc_interconnect_map.h:44-56`：`windows[3] = {riscv::kDram.base, riscv::kDram.size}`（**派生**非手写）+ `static_assert(windows[3].base == riscv::kDram.base && windows[3].size == riscv::kDram.size)` ⇒ **w3 ⇒ s3** 钉死；`windows[2] = {kReserved...}` + `static_assert` ⇒ **w2 保持预留**（s2 仍 tie 0 · `rv32i_full_soc_top.h` `xbar.io().s2_*` 全 tie 0）| **PASS** |
| **AC3**（L2 · write-through · **组件级**判据）| L2 MUST write-through（无 dirty · 16 B 行 · 单 outstanding）⇒ **判据**：写经 L2 ⇒ DRAM 侧收到**同值写**，且上游应答 MUST 在 DRAM 写完成**之后** | 组件级判据 `./build/examples/riscv-full-soc/test_full_soc_l2` ⇒ **All tests passed（41 断言 / 3 用例）**（J1 写穿同值 + bvalid 严格晚于最后一笔写 · J4 写后必重取）⇒ **字面满足**；⚠️ **但覆盖的形态是生产链路结构性不可达形态** ⇒ 见 **F1**（判据形态错 ⇒ 实质未验收）| **FAIL**（F1 · 形态覆盖缺口 ⇒ 实质未验收）|
| **AC4**（DRAM · 可编程数组）| 装载一个值 ⇒ **经 CPU 经 L2** 读回**同一值**；未装载处读回**确定值 = 0** | `./build/examples/riscv-full-soc/test_full_soc_dual_parity` ⇒ **All tests passed（620 断言 / 2 用例）**（含新用例 `DramL2ReadbackDualParity` · 双后端逐拍全等 · `writeback_count == 8` / `store_count == 2`）⇒ **读方向**满足；⚠️ 装载值经 `prog_*` 直写 DRAM 记忆体（`rv32i_full_soc_top.h:394-415`）⇒ 读回链路（CPU → D-L1 → m0 → s3 → L2 → DRAM）**实测**通；**store 方向**（写穿）**零覆盖** ⇒ 见 **F1** | **PASS**（读方向）· **store 方向未验收**（F1）|
| **AC5**（路由）| 内存段访问 MUST 路由到 **s3**（其余从口 MUST NOT 被选中）· **w2 预留语义 MUST 不变** · 未映射段 MUST 仍是 DECERR + ID 回显 | **读方向**：`full_soc_dual_parity` 的 DRAM 读回**端到端**证明 w3 ⇒ s3（`DramL2ReadbackDualParity` · 双后端 620 断言全绿）；`test_full_interconnect` ⇒ **All tests passed（43 断言 / 5 用例）**（U8 = 主存段 ⇒ s3 被选中 · 非 DECERR；w2 预留 · 未映射 DECERR + ID 回显）；**store 方向**：**零证据**（见 F1）⇒ **AC5 的「访问」在写方向未验收** | **PARTIAL**（读方向 PASS · 写方向未验收 ⇒ F1）|
| **AC6**（等价性 · 承重）| 既有判据的**断言**期望值 MUST 逐字未变且仍绿 | `ctest --test-dir build -LE perf`（verifier 自跑）⇒ **288 / 288 通过 · exit 0**（总耗时 2688.58 s · `verilator_e2e` 88 条）；定向：`test_full_soc_dual_parity` **620 断言** · `test_full_soc_l2` **41 断言** · `test_full_interconnect` **43 断言** · `test_dma_boot` · `test_rv32i_full_soc` 全绿；既有**断言**未被改（`git show de8a77e3 --stat` 未触碰 `tests/test_full_interconnect.cpp` / `tests/test_rv32i_full_soc.cpp` / `examples/riscv-full/tests/*` ⇒ 只改判据**载体**）；产品 TB `tb_riscv_full_soc` ⇒ `RESULT: checks=8 fails=0`（护栏 ⑨ 解释器条数相等）| **PASS** |
| **AC7**（mini 零回归）| mini 线 MUST **逐字不变**（八条 mini 护栏 + `tb_rv32i_soc` / `tb_riscv_soc` 逐字仍绿）| `git show de8a77e3 --stat` ⇒ **未触碰** `include/**` / `examples/riscv-mini/**` / `examples/riscv-soc/**` ⇒ 结构上不受影响；实测 `tb_rv32i_soc` ⇒ `RESULT: checks=24 fails=0`；`ctest -LE perf` 288/288 全绿（含 mini 的 `test_rv32i_soc_dual_parity` 462.42 s PASS）⇒ 逐字仍绿 | **PASS** |
| **AC8**（治理面 + 遗留清扫）| 受影响锚点 / 护栏 / 期望源 / 登记面 MUST 同批重算且全绿 ⇒ 遗留清扫逐条闭合 | 护栏（verifier 自跑 · 全 exit 0）：`verify_examples_rtl_sim` ⇒ **PASS（20 项）** · 层次化 module **18**（`examples-rtl-expectations.md:1826` 与实测发射**逐字一致** · 含 `FullSocL2`）· `verify_test_counts` **exit 0** · `verify_runtime_budget_registry --check` **exit 0** · `verify_openspec_delta` **4 条全绿**；遗留清扫（6 个被触文件）：TODO/FIXME/XXX/HACK **0** · `SKIP(`/`DISABLED`/`[!mayfail]` **0** · 临时调试日志 **0**（唯一 `std::cout` 在 `test_full_soc_dual_parity.cpp:225` = **环境变量门控**的逐拍 dump · 既有形态）；⚠️ **3 处登记面漂移**（见 §4 G1–G3）| **PARTIAL**（护栏全绿 · 登记面漂移 3 处）|

## 2. 失败项与路由

**1 项失败（实现缺口 · `implementation_gap`）**

| 项 | 内容 | 证据 | 路由 |
|---|---|---|---|
| **F1** | **L2 写通路在「AW 与 W 不同拍」时用陈旧地址 ⇒ CPU 经 L2 的每一次 store 都落到错误地址**（且写失效作用于错误的行 ⇒ 目标行永不作废 ⇒ 后续读命中**陈旧副本**） | **机制**：`full_soc_l2.h:189-190` `w_addr->next = select(w_fire, w_beat_off + 4, w_addr)` ⇒ **只在 `w_fire` 时前进，无 `aw_fire` 项** ⇒ AW 握手时**不锁存** AW 偏移；`:184` `w_beat_off = select(aw_fire, aw_off, w_addr)` ⇒ 只有「AW 与首拍 W **同拍**」才用 `aw_off`，否则用 `w_addr`（复位后首笔 = **0**）。**生产形态结构性异拍**：`d_cache_sync.h:299-302`（`w_hold` 是 `ch_reg` ⇒ **W 最早在 `aw_fire` 的下一拍才 valid**）→ `rv32i_full_core_top.h:451-452`（无重定时）→ `axi_interconnect_4x4.h:579-580`（`s3_wvalid` 组合转发）→ `rv32i_full_soc_top.h:640` ⇒ **L2 侧 `aw_fire`（拍 N）与 `w_fire`（≥ 拍 N+1）永不重合**。<br>**verifier 实测（3 个独立探针 · 仓外 `/tmp/opencode/`）**：① 组件级：AW/W **同拍** ⇒ 落点 **0x40**（正确）· AW/W **异拍** ⇒ 落点 **0x0**（错误）；② SoC 级端到端（`Rv32iFullSocTop` + 真实 D-L1 → m0 → s3 → L2 → DRAM）：写 DRAM+0x40 ⇒ 读 **DRAM+0x40** 得哨兵 **不成立** · 读 **DRAM+0x00** 得哨兵 **成立** ⇒ **写落在段首**；③ verifier 独立判别探针（生产形态）：`[verifier] 生产形态（AW/W 异拍）写 AW=0x40 ⇒ DRAM 侧观测落点 = 0x0` ⇒ **FAILED**。<br>**判据为何看不见**：`test_full_soc_l2.cpp:315` 注释明写 J1 只驱动「AW 与第一个 W **同拍**」；J4 的写（`:417-426`）同样同拍 ⇒ 对生产形态覆盖率 **0**；SoC 级 `full_soc_dram_program.h:64,71,75` 两条 `sw` 的基址是 `x2 = kDtcm.base` ⇒ **零** store-to-DRAM 覆盖 ⇒ AC3 / AC5 的 **store 方向零证据**。<br>**违反的契约**：spec delta `openspec/changes/rv32i-full-l2-dram-2026-12/specs/rv32i-full-memory-bus/spec.md`「**WHEN** 一次写经 L2 **THEN** 该写 MUST 在**下一级**（DRAM）可见」· `ADR-086:66`（D3「每次写**同步写穿**到 DRAM」）· 组件自身头注释 `full_soc_l2.h:43`（「AW 握手后**逐拍**收 W ⇒ 逐拍写穿到 DRAM」—— 文档承诺了异拍形态）。 | **builder**（须修实现 + 同批补形态判据）⇒ ⇒ **不是** `proposal_drift`（判据无漂移；是实现与自身契约 + spec delta 不符）|

⇒ ⇒ **其余 AC（AC0 / AC1 / AC2 / AC6 / AC7）PASS**，AC3 **FAIL**、AC4 / AC5 / AC8 **PARTIAL**（读方向 PASS · store 方向未验收 / 登记面漂移）。
⇒ ⇒ **本 change 不得归档**（T4.4 前置未闭）。

## 3. 变异自证的结构复核（verifier 边界内）

> ⚠️ **未独立重跑变异**（角色边界：改实现属 builder）⇒ 以下为**结构复核**（读代码推导「变异 ⇒ 失败值」是否与 `tasks.md` 记录一致）+ **判别力分析**。

| 变异 | builder 记录 | verifier 结构复核 | 判别力评价 |
|---|---|---|---|
| **M1** 去掉写失效（`stamp.write(..., w_fire)` ⇒ `false`）| J4 红（命中陈旧行）| 一致：写穿 ⇒ DRAM 有新值 · L2 副本未作废 ⇒ 再读命中旧值 ⇒ J4 的 `beats[0] == 0x1234'5678` 不成立 | ⚠️ **判别力仅在「同拍」形态下成立**；生产形态（异拍）下写本来就落错地址 ⇒ 该变异在真实链路上**不可判别**（两种形态都错 ⇒ 绿/红不可分）|
| **M2** 提前应答（`bvalid ← w_last_fire \| b_valid`）| J1b 红（`bvalid cycle=3` 与最后一笔写同拍）| 一致：`b_valid` 由「末拍后**下一拍**才置位」改为「末拍同拍置位」⇒ 应答拍 == 最后一笔写拍 ⇒ 违反「应答严格晚于 DRAM 写完成」 | 有效（与形态无关 —— 顺序判据在两种形态下都成立）|
| **M3** 填充错位（`cache.write` 索引恒 0）| J2 红（`beat[0]=0xA0000003`）| 一致：4 个 beat 全部落 index 0 ⇒ beat0 取到的是 beat3 的数据 | 有效（读方向 · 与形态无关）|
| **M4** 复位代冻结（`gen->next = gen`）| J5 红（复位后再读 `rd_count=0` 命中陈旧行）| 一致：`gen` 不变 ⇒ 复位前的 stamp 与当前 gen 仍相等 ⇒ 陈旧行复活 | 有效（读方向 · 与形态无关）|
| **M5** 装载不写 DRAM（`dram_we` 装载期强制 0）| 终值 `writeback 7 / store 1`（期望 8/2）⇒ 红 | 一致：装载值未进 DRAM ⇒ 读回 0 ⇒ `bne` 跳 ⇒ 少 1 写回 + 少 1 store | 有效（SoC 级 · 装载路径）|
| **M6** `r_off` 行号 vs 字节基址 | J6 红（0x80 行读成 word 2..5）| 一致：`bits<13,4>` 右对齐成行号 ⇒ `mem_addr` 落错行 | 有效（读方向 · 与形态无关）|

⇒ ⇒ **6 条变异的判别力在「同拍」形态下成立**（M1 除外，见上）；**M1 在生产形态下不可判别** ⇒ ⇒ 修 F1 时 MUST 同批补「AW 先握手 / W 下一拍」形态判据（否则新形态判据可能恒绿）。

## 4. 遗留清扫（本 change 范围）

| 项 | 检查 | 结果 |
|---|---|---|
| 半截实现 | 判据载体 = 1 个新组件级用例 + 1 个共享固件头 + 1 个 SoC 级新 TEST_CASE + 1 组件 + 1 装配改动 ⇒ 无「只写一半」的分支 | 无 |
| 临时调试日志 | 6 个被触文件 `grep -nE 'std::cout\|printf\('` ⇒ 唯一命中 `test_full_soc_dual_parity.cpp:225` = **环境变量门控**的逐拍 dump（既有形态）· `:71` = `mkdtemp` 模板串（**假阳性**）| 无残留 |
| 被 skip 的测试 | `grep -rnE 'SKIP\(\|DISABLED\|\[!mayfail\]\|\[!shouldfail\]'`（`examples/riscv-full-soc/**`）⇒ **0** | 无 |
| TODO / FIXME / XXX / HACK | 6 个被触文件 ⇒ **0** | 无 |
| 变异残留 | `git status --short` ⇒ **工作树干净**（`de8a77e3` 已在 HEAD · 探针全在仓外 `/tmp/opencode/`）⇒ 无残留 | 无残留 |
| 未替换的 mock / 临时 fallback | 本批未引入 mock / fallback（判据跑真实 SoC 装配 + 真实 verilator 产物）| 无 |
| **登记面漂移（3 处）** | **G1** `docs/CHANGELOG.md:17-19` 写「J1–J5 · **35 断言** · 4+1 条变异」⇒ 实际 **J1–J6 / 41 断言 / 6 条变异**（`test_full_soc_l2` 实测 41 断言 · `tasks.md:151,182` 写 J1–J6 / 41 断言 · `:201` 标题写「**5 条**必红」但列了 **6** 条（M1–M6）⇒ **CHANGELOG / AGENTS.md / budget-registry 三处均为 b1 批旧值未随 b2/b3 同步**；**G2** `AGENTS.md:480` 与 `:556` 同样写「J1–J5」；**G3** `.rddf/checks/runtime-budget-registry.tsv:50` 写「J1–J5 · 实测 0.265 s」⇒ 实测 **0.52 s**（本次 ctest）⇒ **登记值与实测漂移**（不影响 300 s 预算判定，但登记面失真）⇒ ⇒ **AC8 的「登记面同批重算」未闭合** | **3 处待 builder 订正** |
| **跟踪文档 SHA 失效** | `.rddf/roadmap/full-line-acceptance-track-2026-12.md:97` 写「已提交 `48934cdb`」⇒ `git merge-base --is-ancestor 48934cdb HEAD` ⇒ **NO**（该 commit 是 amend 前版本 · dangling）⇒ 真实 HEAD = `de8a77e3` ⇒ **跟踪文档指向了不存在的提交** | **待 builder 订正** |

## 5. 修复方向（交 builder · 本报告不改实现）

1. **F1 修法**：`w_addr` MUST 在 `aw_fire` 时锁存 `aw_off`（或 `w_beat_off` MUST = 本事务 AW 偏移 + 已收 beat 数）。
   ⚠️ `mem_addr`（`full_soc_l2.h:284`）与 `w_index`（`:196`）**共用** `w_beat_off` ⇒ **只修其中一个会制造真陈旧读**（写到正确地址却作废错误的行 / 或反之）⇒ MUST **同源修**。
2. **同批补形态判据**（否则新判据可能恒绿）：
   - 组件级：J1 / J4 各加「AW 在拍 N 握手（`aw_valid=1` / `w_valid=0`）、W 在拍 N+1 才 `w_valid=1`」形态 ⇒ 断言 DRAM 侧落点 == AW 地址（当前会得 **0**）—— 与 `RecordingDram` 观测面（`test_full_soc_l2.cpp:90-93`）直接兼容；
   - SoC 级：新固件 `sw` 到 `kDram.base + 0x40` ⇒ `lw` 读回**新值**（双后端逐拍全等）⇒ 同时把 AC5 的 **store 方向**与 AC3 的 **write-through 可见性**端到端钉死。
3. **变异自证补强**：M1 MUST 在**生产形态**下重验（当前形态下不可判别）。
4. **登记面订正**：G1 / G2 / G3 + 跟踪文档 SHA（`de8a77e3`）。
5. **回归**（改了 `examples/**` 后 MUST 先**全量重建**，否则跑旧二进制假绿）：`cmake --build build -j$(nproc)` → `./build/examples/riscv-full-soc/test_full_soc_l2` → `./build/examples/riscv-full-soc/test_full_soc_dual_parity` → `ctest --test-dir build -LE perf` → `bash scripts/verify_examples_rtl_sim.sh`。

## 6. 已用轮次

- **轮次 1 / 3**（本轮 = FAIL · 唯一未闭项 **F1**（实现缺口 · `implementation_gap`）+ 3 处登记面漂移（G1–G3）+ 1 处跟踪 SHA 失效 ⇒ 与 C-B7 的轮次 1 同型（曾因 F1 = 缺 CHANGELOG 条目返工）⇒ ⇒ **路由回 builder**；轮次 2 将为**复验**（只验 F1 是否闭合 + 登记面是否订正 + 是否引入新红）。

---

# 轮次 2（复验）—— 2026-12-07

- **日期**：2026-12-07 · **角色**：verifier（build agent · 经 `scripts/role-switch.sh verifier --by user` 切换）
- **验收对象**：`de8a77e3`（b2/b3 基线）→ **`791ba5f0`**（b4 批：修 F1 + 补 store 方向判据 + 登记面订正）
  → `de4953e2`（交接件 rev2 · 文档）
- **轮次**：**2 / 3**
- **结论**：**PASS** —— F1 **闭合** · 登记面 **9 处全部订正** · **无新红**
  ⇒ ⇒ **AC3 / AC4 / AC5 / AC8 由 FAIL / PARTIAL 转 PASS** · AC0 / AC1 / AC2 / AC6 / AC7 维持 PASS

## 0. 判据来源与分流记录

- **判据来源**（按优先级）：
  1. **用户 2026-12-07 裁决**：Q1 = **路径 A**（收窄口径 · 不动 ADR-086）· Q2 = W7 合并一个 architect 回合 ·
     Q3 = **本会话继续** · Q4 = rev2 落盘后一起提交 ⇒ 以及本会话的**完成门 G1–G12**；
  2. `proposal.md` 的 **AC0–AC8**（`:48` `## 验收标准`）；
  3. 本次变更自己声明（`791ba5f0` 的 commit message + `tasks.md` §3.2 b4 批进度记录 + `CHANGELOG.md` b4 条目）；
  4. `ADR-086` 的 **D1–D4 + V1–V10**。
- **分流记录**：① `proposal.md` 含 `## 验收标准` ✓ ② **`.rddf/state/iteration.json` 无本 change 条目**
  ⇒ ⇒ **P3 archive gate 未触发** ⇒ ⇒ **分流条件不满足** ⇒ 走**本地验收（1–5 步）**；
  ③ `rdd-skills.sh --json` 报 `rdd-verifier` 在 `available[]`（但 ② 已否 ⇒ 不调用）。
  ⇒ ⇒ 未产生 `.rddf/state/verifier/.ac-verdict-<change>.json`（该缓存是 skill 路径的产物）。
- **角色边界**：verifier **只验不改**。本轮所有变异取证都在**仓外副本**（`/tmp/opencode/mut/`）完成 ——
  角色门控实测**拒绝**了对 `examples/riscv-full-soc/src/full_soc_l2.h` 的 edit（`role-gate: 角色「verifier」禁止 …`）
  ⇒ ⇒ 仓库实现面**全程未被触碰**（`git status --porcelain` ⇒ **空**）。

## 1. 逐条判定

| AC | 轮次 1 | 本轮判据（摘要）| 工具证据（verifier 亲自运行）| 判定 |
|---|---|---|---|---|
| **AC0**（Q1 归属）| PASS | Q1 = ①′ · 根端口面 9 不变 · 不触 ADR-077 D3 | `grep kFullSocTopPorts` ⇒ `rv32i_full_soc_top.h:93` = **9**；装载通道实测为**绝对字节地址**（`:368-374` `prog_in_itcm = prog_addr ≥ kItcm.base` · `:399-403` `prog_in_dram = prog_addr ≥ kDram.base` + `prog_dram_word = bits<13,2>(prog_addr − kDram.base)`）；`verify_examples_rtl_sim` ⑧ 四件套「manifest 端口表 == 产物端口表」PASS ⇒ 未加端口 | **PASS** |
| **AC1**（库层地址表）| PASS | L2/DRAM 段在库层表 · 两两不重叠 · 既有段逐字不变 | `grep kDram include/cpu/riscv/rv32i_mem_map.h` ⇒ `:126` `kDramBytes = 0x4000` · `:129` `kDram{0xF001'0000,0x4000}` · `:135-147` 4 条 `static_assert`（2 的幂 / 对齐 / 不重叠 ×2）；`git diff --name-only de8a77e3..HEAD` ⇒ **未触及 `include/**`** ⇒ 既有段逐字不变 | **PASS** |
| **AC2**（窗口表 → s3 · w2 预留）| PASS | w3 派生自 `kDram` → s3 · 每段编译期断言 · w2 预留 | `grep` `full_soc_interconnect_map.h` ⇒ `:41` w2 = `kReserved`（注释「→ s2 = **预留** · tie 0」）· `:42` w3 = `kDram`（「→ s3 = **主存段**」）· `:47-62` 逐窗口 `static_assert`（w2/w3 两条明写「MUST 等于库层表」）；装配侧 `rv32i_full_soc_top.h:614-624` `xbar.s2_*` **全 tie 0** · `:630-660` `xbar.s3_*` ↔ `l2.io()` 四通道 + B **全接** | **PASS** |
| **AC3**（L2 write-through · 组件级）| **FAIL**（F1）| F1 是否闭合 + **判据是否承重** | ① 修法 = 改**唯一源** `full_soc_l2.h:199-204`（`w_addr->next` 增加 `aw_fire` 分支 ⇒ 不变量「`w_beat_off` == AW 偏移 + 4×已接受 beat 数」对同拍/异拍/单/多 beat 同时成立）⇒ `w_beat_off` → `w_index`(`:210`)/`mem_addr`(`:298`) 同源自动正确；② `./build/examples/riscv-full-soc/test_full_soc_l2` ⇒ **65 断言 / 5 用例全绿**（J1–J8 · 形态矩阵四格：J1=M-A 同拍 4-beat · J7=M-B 异拍 4-beat · J4=M-C 同拍单 beat · J8=M-D 异拍单 beat）；③ **承重取证（仓外副本 · verifier 独立复现 4 次编译）**：F1 复现 ⇒ J7(`:587` `0 == 64`) + J8(`:671`) **红** · ⓐ 半修 ⇒ J1(`:372`)+J7(`:587`)+J8(`:671`) **三红** · ⓑ M1 ⇒ J4(`:442`)+J8(`:671`) **双红** · ⓒ M7 ⇒ J7+J8 **红而 J1 绿**（生产形态专属）| **PASS**（F1 闭合 · 判据承重）|
| **AC4**（DRAM 可编程数组 · 读+写）| PASS（读方向）· store 未验收 | 装载值经 CPU 经 L2 读回同值 · 未装载读 0 · **且 store 方向** | `./build/examples/riscv-full-soc/test_full_soc_dual_parity` ⇒ **930 断言 / 3 用例全绿**：`DramL2ReadbackDualParity`（读回 `writeback 8` / 未装载读 0 · 双后端逐拍全等）+ **新 `DramStoreDualParity`**（store → 读回同值 ⇒ 经 `bne` 接控制流 ⇒ 终值写回 **5** / 失败路径 **4**）；**手推机械复核**：从固件指令列表派生写回数（rd≠x0 的 字 0/1/2/4/6）⇒ 5 · 失败路径跳过 字 6 ⇒ 4 · store 数 = 1 ⇒ **与声明常量逐一相等且 5≠4**（判别力成立）；固件编码与文件头程序表**逐条一致** | **PASS**（读 + 写双向）|
| **AC5**（路由）| **PARTIAL**（写方向未验收）| w3 ⇒ s3（其余从口不被选中）· w2 预留 · 未映射仍 DECERR + ID 回显 · **store 方向** | 静态：`xbar.s3_*` ↔ `l2.io()` · `xbar.s2_*` tie 0（见 AC2）；运行期：`test_full_interconnect` **Passed（36.98 s）**（U8 主存段 ⇒ s3 被选中 · w2 预留 · 未映射 DECERR + ID 回显）+ `test_dma_boot` **Passed（63.70 s）**（DECERR 后核继续执行的终值判据）+ **`DramStoreDualParity` 的 `store_count == 1` 断言**（那条 store 确实执行 ⇒ 未被 DECERR 吞掉）⇒ **写方向首次有证据** | **PASS** |
| **AC6**（等价性 · 承重）| PASS | 既有断言期望值**逐字未变**且仍绿 | ① **机械核对**：`git show de8a77e3:<f>` 与 HEAD 的 `REQUIRE/CHECK/INFO` 行集合作 diff ⇒ **零删除、零改写**（只新增 17 + 12 行）⇒ 两个测试文件的既有断言**逐字未变**；② `ctest --test-dir build -LE perf`（verifier 亲自跑 · **一次跑完**）⇒ **288 / 288 全 Passed · 0 失败 · exit 0 · 3305.31 s**（`verilator_e2e` 88 条 = 1562.90 s）⇒ 在**新二进制**上仍绿；③ `tb_riscv_full_soc` 两形态 `RESULT: checks=8 fails=0`（`verify_examples_rtl_sim` ⑨）| **PASS** |
| **AC7**（mini 零回归）| PASS | mini 线逐字不变 + 护栏全绿 | `git diff --name-only de8a77e3..HEAD` ⇒ **未触及** `include/**` / `src/**` / `examples/riscv-mini/**` / `examples/riscv-soc/**` / `tests/**` ⇒ 结构上不受影响；`run_all_ported_tests.sh` ⇒ **PASS 30 / FAIL 0 / TIMEOUT 0**（含 `tb_rv32i_soc` / `tb_riscv_soc`）；ctest 内 mini 的 `test_rv32i_soc_dual_parity` **Passed（452.10 s）** ⇒ 逐字仍绿 | **PASS** |
| **AC8**（治理面 + 遗留清扫）| **PARTIAL**（3 处 + SHA）| 锚点/护栏/期望源/登记面同批重算且全绿 · 遗留清扫逐条闭合 | **登记面 9 处全订正**（轮次 1 的 4 处 + b4 批新发现 5 处）：R1 CHANGELOG b2/b3 条目（→ J1–J6 / 41 断言 / 6 条变异）+ 新增 b4 条目 · R2 `AGENTS.md:480`/`:556`（→ J1–J6 + b4 注释）· R3 `runtime-budget-registry:50`（**0.265 → 0.65 s** · J1–J5 → J1–J8）· R4 跟踪文档 dangling `48934cdb` → **`de8a77e3`** · R5/R6 `tasks.md:167`/`:172`（4 → 5 条变异含 M6 · 35 → 41 断言）· R7 `tasks.md:201`（5 条 → **6 条**必红）· R8 `tasks.md:208` **T4.1 撤销 → 重做 → 重勾** · **R9（b4 新发现）** `runtime-budget-registry` 的 `test_full_soc_dual_parity` 行（**33 → 110.33 s** · 用例 2 → 3）。**护栏（verifier 亲自跑 · 全 exit 0）**：`verify_test_counts` · `verify_runtime_budget_registry` · `verify_openspec_delta` · `verify_openspec_purpose` · `verify_docs_links` · `verify_public_api_visibility` · `verify_agents_size` · `verify_roadmap_fragments` · `verify_product_lines` · `verify_examples_rtl_sim`（**PASS 20 项** · 层次化 module **18**）· `run_all_ported_tests`（**30/0/0**）；**遗留清扫**见 §3 | **PASS** |

⇒ ⇒ **AC0 / AC1 / AC2 / AC3 / AC4 / AC5 / AC6 / AC7 / AC8 全部 PASS**。
⇒ ⇒ 轮次 1 的 **F1 闭合**；**AC6 的「仍绿」在新二进制上重跑**（不继承轮次 1 证据）；**无新红**（288/288）。

## 2. 判别力取证（verifier 独立复现 · 仓外副本）

> 角色门控拒绝对实现面的 edit ⇒ 四个变异体全部在 `/tmp/opencode/mut/<variant>/` 用**仓内同一测试源**
> + 改过的 `full_soc_l2.h` **副本**编译（`g++-14` + 该 target 的 `flags.make` 原样 include/flags + 链 `libcpphdl.a`）。

| 变异体 | 期望 | 实测 | 判定 |
|---|---|---|---|
| **F1 复现**（去掉 `aw_fire` 锁存项 · = 未修态）| J7 + J8 红 | `:587` `0 == 64`（J7 落点回段首）· `:671`（J8 读回陈旧行）⇒ **2 failed / 5 用例** | ✓ |
| **ⓐ 半修负向对照**（源不修 + 只把 `mem_addr` 改成 `aw_off`）| J1 / J7 / J8 红 | `:372`（J1 多 beat 落点被压平）+ `:587` + `:671` ⇒ **3 failed** | ✓ |
| **ⓑ M1**（`stamp.write(..., w_fire)` → `false`）| J4 + J8 红 | `:442`（既有 J4）+ `:671`（新 J8）⇒ **2 failed** ⇒ **M1 首次在生产形态下有判别力**（轮次 1 §3 曾指出它「在真实链路上不可判别」）| ✓ |
| **ⓒ M7**（F1 回归变异）| J7 + J8 红 · **J1 绿** | `:587` + `:671` 红 · J1 全绿 ⇒ **生产形态专属** | ✓ |

⇒ ⇒ **判据承重成立**：新判据（J7/J8）在**未修态**转红、在**半修态**转红、在**正确修复**下全绿；
既有 J1（同拍）在 M7 下**仍绿** ⇒ 佐证「同拍形态对 F1 结构性不可判」。
⇒ ⇒ 另实测：**「`aw_fire` 时直接 = `aw_off`」的字面写法会打红 J1**（落点 `0x40,0x40,0x44,0x48`）
⇒ 交接件 rev2 因此改为「不变量 + 形态矩阵」而非写法 —— 该写法**已在本批被排除**。

## 3. 遗留清扫（本 change 范围 · 代码文件 4 个）

| 项 | 检查 | 结果 |
|---|---|---|
| TODO / FIXME / XXX / HACK | `grep -nF` 于 4 个被触代码文件 | **0** |
| 被 skip 的测试 | `SKIP(` / `DISABLED` / `mayfail` / `shouldfail` | **0** |
| 临时调试日志 | `std::cout` / `printf(` | 唯一 `std::cout` = `test_full_soc_dual_parity.cpp:222` = **环境变量门控**的逐拍 dump（`FULL_SOC_DUAL_DEBUG`）· **既有形态**（`git diff -U0` 未命中）⇒ 记录、**不判缺陷** |
| 注释掉的代码 | `^\s*//\s*(io\(\)|sim\.|const |ch_bool|ch_uint|std::)` | **0** |
| 半截实现 | 修法的三个派生消费者（`w_beat_off`/`w_index`/`mem_addr`）**同源** ⇒ 无「只改一处」的分支残留 | 无 |
| 未替换的 mock / 临时 fallback | 判据跑真实 SoC 装配 + 真实 verilator 产物（`RecordingDram` 是**登记在案的 test-only 替身**，非本批新增）| 无 |
| 文档未回填标记 | `tasks.md` / 交接件 / CHANGELOG 的 `⏳`/`待回填` | **0**（`行名待定` = **归档批**义务，已登记于交接件 §五 step 5）|

## 4. 新发现（**不构成 AC 失败** · 但 MUST 在归档前登记）

| # | 内容 | 影响面 | 处置建议 |
|---|---|---|---|
| **N1** | **同拍 AW+AR 双接受**：`full_soc_l2.h:168` `busy = w_active \| b_valid \| r_active` **同时**门控 `aw_ready`(`:169`) 与 `ar_ready`(`:226`) ⇒ **顺序上**写/读互斥**已成立**；真洞是 `busy=0` 时两个 `ready` **同拍**为高 ⇒ 下一拍 `w_active` 与 `filling` 同真 ⇒ `mem_addr` 2:1 mux（`:298`）**写优先** ⇒ 填充拍被静默丢弃而 `fill_beat` 照常自增 ⇒ **缓存行静默损坏**（违反 `ADR-086:60` D2 + 组件头注释 `:47`）| **当前接线不可达**：D-L1 的 `is_read = !we`（`d_cache_sync.h:206`）与 `is_write = we & req`（`:289`）互斥 + m1（I 侧）取指只走 I-TCM ⇒ 属**潜在**缺陷 | **architect 面**：并入 ADR-086 补审回合 ⇒ **§6 残留表新增一行**（注明「当前接线不可达」）· **本批不修**（改 `aw_ready`/`ar_ready` 属设计面）· **不加判据**（对未修缺陷加判据 = 永久红）|
| **N2** | **ADR-086 §7 的审查欠账仍未补**（`ADR-086:3-6` / `:145-153`：2026-12-05 两次 oracle 调用均 `Model unavailable` ⇒ 登记「审查恢复后 MUST 补 oracle + critic」）| 决策面（**不是**本 change 的 AC）| **归档前 MUST 闭**（architect 面 · 独立回合）⇒ 若补审出 BLOCKER ⇒ 改在归档**前**（成本最低）|
| **N3** | `gen` 复位代 15 bit ⇒ 连续复位 32768 拍后回绕 ⇒ 陈旧行可能复活 | 生产装载期仅几十拍 ⇒ **不可达** | 非阻断 · 已记入交接件 §六（建议加一行注释登记该边界）|

## 5. 结论与路由

- **本轮结论 = PASS**：F1 **闭合**（唯一源修复 + 判据承重，四条变异仓外独立复现）· 登记面 **9 处全订正** ·
  **无新红**（288/288）· 遗留清扫闭合 · 既有断言**逐字未变**。
- **T4.3（验收报告）= 可勾**；`tasks.md` 的 **T4.1 已重勾**（b4 批）。
- **归档（T4.4）的剩余前置**（**不属于本报告的 AC 判定**，但 MUST 在归档前闭）：
  1. **N2**：ADR-086 的 oracle + critic 补审（**architect 角色** · 独立回合）；
  2. **N1**：同拍 AW+AR 残留登记（建议并入 1 的同一回合）；
  3. 归档批回填：roadmap `G6` 行 + `.rddf/roadmap/soc-bus-changes-2026-11.md:39`/`:359` +
     母 improvement 的 `S4c-3b` 行。
- **本轮未使用 `rdd-verifier` skill**（分流条件 ② 不满足：`iteration.json` 无本 change 条目）⇒
  **无** `.rddf/state/verifier/.ac-verdict-<change>.json`；若归档门需要该缓存 ⇒ 由后续走 skill 的回合产生。

## 6. 已用轮次

- **轮次 2 / 3**（本轮 = **PASS**）⇒ 剩余 **1 轮**额度**未使用**。
- 轮次 1 = FAIL（F1 + 3 处登记面 + SHA）⇒ 轮次 2 = 复验（F1 闭合 + 登记面 + 无新红 + **AC3/4/5/8 重判**
  + **AC6/7/8 在新二进制上重跑**）⇒ 两轮之间**无第 3 轮**需求。

---

# 轮次 3（**补审收口复验**）—— 2026-12-07

> ⚠️ **证据来源 = builder 自查（实现后重验）**：本轮由 **builder** 在**补审收口改动**后重验，
> 非独立 verifier 判定（用户 2026-12-07 裁决「直接切 builder，按 §7 最小闭合后归档」）。
> 独立复核请以本表证据 + 变异自证为准；判定结论标注为「builder 自查 · PASS」。

> **触发**：ADR-086 补审（oracle `REJECT·2 BLOCKER` 已修 → critic `APPROVE_WITH_CONDITIONS·无 BLOCKER`）
> 派生三项实现缺口 —— **N1 接受互斥** / **⑨ 偏移读** / **⑧ 等容断言** —— 及四类 spec/AC 条款
> ⇒ ⇒ 改了 `examples/riscv-full-soc/src/full_soc_l2.h`（24 行）+ 测试（J9/J10）⇒ ⇒ 须轮次 3 重验，
> **不继承**轮次 2 证据（「还原源码 ≠ 复原 · 二进制也是状态」同型）。

## 0. 判据来源
- `proposal.md` **AC0–AC8**（**AC3 已扩**为覆盖 B1/B2：副本新鲜度 / 接受互斥 / AW-W 异拍 / 写后同址读回）。
- ADR-086 D1–D4（修订后）· §5 V1–V10 · §6 ①–⑨。
- 分流：`rddf rdd-verify --dry-run` 未命中（`iteration.json` 无本 change 条目 ⇒ 走本地验收）；**轮次 3/3**。

## 1. 逐条判定

| AC | 本轮判据（摘要）| 工具证据（亲自运行）| 判定 |
|---|---|---|---|
| **AC0**（Q1 归属）| 装载语义 = 绝对字节地址 | 未改（b1 已闭）· `rv32i_mem_map.h` 段未动 | PASS（不变）|
| **AC1**（地址表单一真相）| `kDram`/`kReserved` 派生 · 既有段逐字不变 | `test_full_interconnect` · 地址表 `static_assert` 未动 | PASS（不变）|
| **AC2**（窗口下标 == 从口）| w3→s3 · w2 tie 0 | 同上 | PASS（不变）|
| **AC3**（L2 write-through · **组件级**）| 同址同值写 + AW/W 异拍 + 写后同址读回新值 + **接受互斥** + **偏移读** | **`test_full_soc_l2` J1/J7/J8/J9/J10 · 72 断言 / 7 用例全绿**（J9 同拍 AW+AR ⇒ `aw_ready`/`ar_ready` 不同高；J10 偏移读得行内 word 2 = `pattern+2`）| **PASS** |
| **AC4**（DRAM 可编程数组）| 装载 ⇒ 经 CPU 经 L2 读回同值；未装载读 0 | 行基址读路径（`r_lane=0`）与既有逐字相同 ⇒ 既有 AC4 判据不受影响；`test_full_soc_dual_parity` 930 断言全绿 | PASS（不变）|
| **AC5**（路由）| w3→s3 · 未映射 DECERR · w2 预留 | 未改（互连/窗口表未动）| PASS（不变）|
| **AC6**（等价性承重）| 既有断言期望值逐字未变且仍绿 | **`test_full_soc_dual_parity` 930 断言 / 3 用例全绿**（接受互斥/偏移读在非并发、行基址刺激下行为与既有逐字相同）| **PASS** |
| **AC7**（mini 零回归）| mini 结构不受影响 | 本批只改 `examples/riscv-full-soc/**` + 治理面；mini 未触 | PASS（不变）|
| **AC8**（治理面 + 遗留清扫）| 锚点/护栏/期望源/登记面同批 + 清扫 | `runtime-budget-registry` J1–J10·72 断言·~1.0s · CHANGELOG b4 补审条目 · ADR §6/§7 回填 · spec/AC；**全量 `ctest -LE perf` 288/288 全绿（0 failed）**；护栏：`verify_runtime_budget_registry` / `verify_test_counts` / `verify_example_test_wiring`(PASS,0 违规) / `verify_dual_backend_parity` / `verify_openspec_delta` / `verify_docs_links` 全绿；**遗留清扫**见 §3 | **PASS** |

## 2. 判别力（builder 自查 · 仓内原位变异 · 各自实测转红 → 还原 → 重建复绿）
- **M9**：`ar_ready <<= !busy & !aw_fire` → `!busy` ⇒ **J9 红**（`aw_ready=1 ar_ready=1` · 即 N1 根因）⇒ 还原复绿。
- **M10**：`r_data` 下标从 `r_index*4 + bits<1,0>(r_lane+r_beat)` → `r_index*4 + r_beat` ⇒ **J10 红**（返回 `0xA0000000` 行首字 ≠ `0xA0000002`）⇒ 还原复绿。

## 3. 遗留清扫（本次触碰文件）
- `full_soc_l2.h` / `test_full_soc_l2.cpp`：**无** TODO / FIXME / `printf` / `std::cout` / `SKIP(` / `#if 0` / 临时日志（`grep` 零命中）。
- 临时文件：变异用 `/tmp/opencode/l2.good{,2}` 在仓外，工作树未被污染（`git diff --stat` 仅 2 源文件 + 文档）。

## 4. 结论与路由
- **`PASS`（builder 自查 · 轮次 3/3）**：补审派生的 3 项实现缺口全部闭合，既有 288/288 零回归，判别力 2 条自证。
- **已用轮次**：**3/3**（轮次 1 FAIL → 轮次 2 PASS → 轮次 3 补审收口 PASS）⇒ 额度用尽。
- ⇒ ⇒ 满足归档前置（T4.3 报告 + critic SF5 清单已闭）⇒ 可归档 b4。
- ⚠️ **诚实登记**：本轮为 builder 自查（非独立 verifier），独立性弱于轮次 1/2；用户已裁决 builder 收口归档。
