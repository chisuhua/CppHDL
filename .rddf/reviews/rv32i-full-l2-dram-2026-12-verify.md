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
