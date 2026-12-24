# ch-cache-test-gap-closure-2026-12

**ac_sharing**: full
**source_improvement**: ch-cache-test-gap-closure-2026-12
**siblings**: []

## Why

- 首期验收（8/8 AC）证明主路径：冷/温读事务计数、write-through、写命中合并、写错误失效、fill 原子性、
  替换、旁路、非法请求、复位、stray、fanin。但「已 pass」不等于测试完整：反压、单 outstanding、读错误变体、
  非法写字段、I-cache 多拍、reset 指针/响应寄存器等分支没有判别用例，而两个后端 codegen 与组合时序在这些
  分支上最易出现「实现错但测试绿」的假阴性。
- 本 change 只补测试（必要缺陷修复限定 `include/ch-cache/**`），把首期 spec 的每一条 MUST 变成可复跑、
  可判别、双后端可比的用例，同时保持既有 5 个核心 pair、产物/保护面与既有字段契约不变。

- **ADR-098 D1/D5/V1/V3**：`include/ch-cache` 是独立 stream-native cache；现有 spec
  `openspec/specs/ch-cache-stream-semantics/spec.md` 已写明：冷 miss/温命中事务计数、fill 整行原子提交
  （任一拍 `resp != Okay || corrupt` 中止且不提交）、write-through 写命中合并/写错误失效命中行、写 miss
  不分配、窗口内非法请求显式失败（读 `len+1` 拍 SlaveErr；写排空 `wr_beat` 后保持型 SlaveErr，零下游事务）、
  I 腿任何写请求同形态拒收、窗口外 1:1 旁路、单窗口合法性与窗口子集 constexpr 助手、根级 `rst_n` 同步清空、
  stray 按 ready 排空、单 outstanding、反压 payload 保持、`valid` 不组合依赖 `ready`。
- **首期验收缺口（2026-12-22 复查）**：`tests/test_ch_cache.cpp` 目前 19 个 TEST_CASE / 1119 断言，覆盖
  AC 主路径，但未覆盖以下可点数缺口：
  - **P1**（6 项）：
    1. **下游反压**：`down.rd_req_ready` / `down.wr_addr_ready` / `down.wr_beat_ready` 在 `cache_idle()`
       恒为 1，全文件无拉低测试；未验证 fill 请求 / 写穿 addr·beat / 旁路请求在反压时 valid 与 payload
       保持、不丢不重。
    2. **单 outstanding**：只测温命中响应 pending 时 `up.rd_req_ready==0` 与复位中途
       `up.wr_beat_ready==0`；未测 fill 在途 / write-through 在途 / `wr_resp` pending / `wrsp_valid` 待消费
       期间拒绝新读写，以及同拍读+写时读优先。
    3. **读 fill 错误变体**：fill 失败仅测 `SlaveErr` 且 `corrupt=0`；未测 fill 任一拍 `corrupt=1` /
       `ExOkay` / `Retry` / `Denied`（含 `corrupt=1 && resp=Okay` 与 `resp!=Okay && corrupt=1`）的中止、
       不提交、错误原样上送与后续重填。
    4. **非法写字段**：只测 `wr_addr_len != 0`；未测窗口内非法写的 `size != 2` / 非 Put* opcode /
       `burst != INCR`（排空至 last、零下游写、SlaveErr、id 回显）；非法读 opcode 只测 `Hint`，未测
       写 opcode 落到读通道与保留码。
    5. **I-cache 写拒收**：只测单拍 `wr_beat_last=1`；未测多拍 `wr_beat` 排空、上游延迟 beat、
       响应反压保持、窗口外写也拒收。
    6. **复位细节**：未验证 `repl_ptr` 复位为 0；未测响应 `rsp_valid`/`wrsp_valid` 已捕获但 `ready=0`
       时复位清空。
  - **P2**（5 项）：
    7. **双后端广度**：仅 5 个核心用例为 `DUAL_BACKEND_TEST_PAIR`；fill 原子性、replacement、write miss、
       非法请求、I-cache 写拒收、reset、stray 仅 interpreter。
    8. **正常路径反压保持**：未测 fill 完成 / 写穿 Okay `wr_resp` / 旁路读·写响应的上游反压 payload 保持。
    9. **PutFull 命中合并与 wstrb 边界**：只测 PutPartial 命中合并；未测 PutFull 命中合并、`wstrb=0` 与
       全 1 边界。
    10. **窗口编译负例**：`ch_cache_window_violation.cpp` 只触发 `size < LINE_SIZE`；未覆盖
        `window_is_valid`、`window_fits` 失败子条件。
    11. **窗口内低两位地址**：仅有旁路低两位保留测试；未测 `addr[1:0]` 非零时窗口内读/写的
        word 选择（按 `addr[OFF_BITS-1:2]`，忽略 `addr[1:0]`）与 `wstrb` 字节道合并。

## What Changes

**In Scope**:

- **In Scope**（允许改动文件白名单）：
  - `tests/test_ch_cache.cpp`（P1 1–6、P2 7–9/11 用例新增/扩展/双后端转换；期望值手推）
  - `tests/compile_fail/ch_cache_window_invalid_violation.cpp`、
    `tests/compile_fail/ch_cache_window_fits_violation.cpp`（P2-10）
  - `tests/CMakeLists.txt`（ch_cache compile-fail foreach 列表 +2 TU；不增其他 target）
  - 根 `AGENTS.md`（`CTEST_TOTAL` 368→370、`DUAL_BACKEND_PARITY_PAIRS` 382→395、`non-perf` 373→375 等按实测同步）
  - `.rddf/checks/product-lines.md`（`scripts/gen_product_lines.py` 派生的产品线登记面；随 `AGENTS.md` 锚点同步重生成）
  - `openspec/changes/ch-cache-test-gap-closure-2026-12/` 的 change 文档（由 builder P0/P1 生成；含
    `.openspec.yaml` `skip_specs: true`、design 手推表）
  - 若既有字段契约行捕获测试名需因重命名更新：`.rddf/checks/interconnect-adapter-field-contracts.md`
    （预期不改；不改描述名则不碰）
  - 仅当测试暴露实现缺陷：`include/ch-cache/**` 最小修复（按设计前置 §6 门槛，并更新设计/测试）

**Out of Scope**:

- 新 cache 功能/策略变更（burst fill、writeback、多 outstanding、预取、多窗口等，见 ADR-098 §12 非承诺）；
- 修改 `include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`include/chlib/**`、
    `include/core/**`、`src/**`、既有 examples、ADR-092..097 正文；
- 新建 guard 脚本/CI job；新增 capability/spec delta（纯补测 `.openspec.yaml` `skip_specs: true`）；
- 拆分 P1/P2 为多个 improvement 或多个 change（已选方案 A）；
- 不改变既有 `ch-cache` 语义/端口/字段契约表协议字段；不新增字段契约行。

## Capabilities

- **MUST**：每条新增/修改用例用手推期望（显式字面常量/手推表；不调用实现算法生成期望）；每个 TEST_CASE
- **MUST**：新增/转换的行为用例使用 `DUAL_BACKEND_TEST_PAIR`（fanin 与编译负例除外）；保持既有描述串不变；
- **MUST NOT**：为让用例通过而删改既有断言、缩小既有覆盖、使用 `SKIP`、把测试期望抄仿真输出；
- **SHOULD**：公共测试 helper 只做驱动/断言、不做 oracle 计算；同类变体合并到少量 dual 用例内的循环

## Impact

- **正向**：把 spec 中此前未判别的反压/单 outstanding/读错误变体/非法写字段/I-cache 多拍/reset 指针与响应
  寄存器/低两位/窗口编译子条件/双后端异常路径变成可复跑 Catch2 判据；若暴露真实缺陷可在同 change 修复并留
  回归用例；既有 5 个核心 dual pair 与既有正确行为保持。
- **改动面（预计）**：`tests/test_ch_cache.cpp`（主要）；新增 2 个 `tests/compile_fail/ch_cache_window_*.cpp`；
  `tests/CMakeLists.txt`；根 `AGENTS.md` 计数锚点；change 文档。生产代码 `include/ch-cache/**` 预期零改动；
  字段契约表预期零改动。
- **锚点**：`DUAL_BACKEND_PARITY_PAIRS` 382→395（+13）；`CTEST_TOTAL` lib 368→370（+2 compile-fail target）；
  `non-perf` 373→375；`DUAL_BACKEND_PARITY_TOTAL` 80 / `VERILATOR_E2E_TOTAL` 93 / `tests/test_*.cpp` 198 /
  `EXAMPLES_TEST_SOURCES` 不变；`^test_ch_cache` ctest 8→10。
- **风险**：新增双后端用例增加 Verilator 编译/运行时间（需 <600s 余量）；若暴露实现缺陷则改动面扩展到
  `include/ch-cache/**`（受 §6 门槛限制，仍不触碰保护面）；新增 2 个 compile-fail target 需同步锚点，
  否则 `verify_test_counts.sh` 红。
- **验证结束判据**：A1–A12 全勾；`test_ch_cache` + 2 个新编译负例 ctest 全绿；相关护栏全绿；保护面零 diff；
  本 improvement 批准后进入 `improvement-approved.md`，由 builder P0 生成 change。

## 用户可见变更

- **无公开 API / 行为变更**（纯测试补强 · `skip_specs: true`）：`include/ch-cache/**` 生产代码零改动；
  本 change 只把 cache spec 中此前未判别的分支补成可复跑的双后端 Catch2 判据（下游反压 / 单 outstanding /
  读错误变体 / 非法写字段 / I-cache 多拍 / reset 指针与响应寄存器 / 窗口编译子条件等）。
- **新增编译负例**：`tests/compile_fail/ch_cache_window_invalid_violation.cpp`、
  `ch_cache_window_fits_violation.cpp`（+2 ctest 条目）。
- **计数锚点**：`CTEST_TOTAL` lib 368 → 370 · `DUAL_BACKEND_PARITY_PAIRS` 382 → 395 · `non-perf` 373 → 375；
  其余锚点不变。

## Acceptance

- [ ] **A1 下游反压**：新增 dual pair 驱动 `down.rd_req_ready=0` / `down.wr_addr_ready=0` /
      `down.wr_beat_ready=0`，每拍断言对应下游 `valid==1`、全部 payload 字段不变、无新上游请求接受、
      无重复事务；解除后恰好一次握手且 `valid` 随后按预期归 0/前进；旁路模式下 `down.*_ready=0` 时
      上游 `up.*_ready==0` 且字段保持；`up/down` 方向断言分清（窗口内 legal write 的 `up.wr_addr_ready`
      不被 `down.wr_addr_ready` 直接门控）。
- [ ] **A2 单 outstanding / 读优先**：在 fill 在途 / fill 响应待消费 / write-through 在途（addr/beat/wait resp）/
      `wrsp_valid` 待上游 / 旁路读在途 / 旁路写在途 / 非法读 / 非法写排空各状态断言新请求 `ready==0`、
      零下游事务；同拍窗口内 legal 读+写同时 valid ⇒ 读被接受、`up.wr_addr_ready==0`、零下游写。
- [ ] **A3 读 fill 错误变体**：fill 第 0 拍 / 中间拍 / 末拍出现 `corrupt=1 && resp=Okay`、
      `resp!=Okay && corrupt=1`、`ExOkay` / `Retry` / `Denied` 时：中止后续 beat（无下一笔 `down.rd_req_valid`）、
      不提交（victim 保持 invalid，不新旧混合）、上游 `rd_beat_resp`/`corrupt`/`id` 原样且 `last=1`、
      上游消费后同址重读触发完整 4 拍 fill；不新增 `data=0` 断言。
- [ ] **A4 非法请求字段完整**：窗口内非法写覆盖 size!=2、opcode ∈ {`kOpGet`,`kOpHint`,`kOpReservedFirst`}、
      burst ∈ {`kBurstFixed`,`kBurstReserved`}，`len=0` 与多拍 `len>=1` 均排空至 `wr_beat_last=1` 后才给
      保持型 `SlaveErr`、零下游写、id 回显；上游延迟 `wr_beat_valid=0` 不提前回响应；非法读覆盖 opcode ∈
      {`kOpPutFull`,`kOpPutPartial`,`kOpHint`,`kOpReservedFirst`}，`len=0` 回 1 拍、`len=N` 回 N+1 拍
      且仅末拍 `last=1`；每例断言零下游读/写。
- [ ] **A5 I-cache 写拒收完整**：2 拍 `wr_beat`（last=0→1）排空期间 `up.wr_beat_ready==1` 且
      `down.wr_beat_valid==0`、`up.wr_resp_valid==0`；last=1 后 `wr_resp_valid==1`、`up.wr_resp_ready=0`
      时保持；上游延迟 beat 不提前响应；窗口外写地址同样保持型 SlaveErr + id 回显 + 零下游写；
      写被拒不改写原缓存行（仍温命中且数据不变）。
- [ ] **A6 reset 完整**：使用 `DCacheBig` 的 dual pair 按手推序列验证：复位前 odd fill 置 `repl_ptr=1` ⇒ 复位后
      fill A(way0)/B(way1)/C 时 C 驱逐 way0 的 A、B 仍温命中、A 重读冷 fill（可观测 `repl_ptr=0`）；
      既有 reset dual 用例扩展：`rsp_valid` 与 `wrsp_valid` 已捕获且 `up.*_ready=0` 时 `rst_n=0` + `tick()`
      后对应 valid 为 0、释放后无陈旧响应；既有 fill/写/旁路中途复位与 valid 位清零断言保持通过。
- [ ] **A7 双后端 parity 扩展**：原 5 个 dual pair 保持；7 个既有 plain 用例按下表转成
      `DUAL_BACKEND_TEST_PAIR`；新增 6 个 dual pair；`--list-tests` 可见成对用例且 `test_ch_cache` 通过
      （含 verilator_e2e 真跑）；`DUAL_BACKEND_PARITY_PAIRS` 更新为 **395**、`DUAL_BACKEND_PARITY_TOTAL`
      保持 80、`VERILATOR_E2E_TOTAL` 保持 93，`verify_dual_backend_parity.sh` 绿；`valid` fanin 与 2 个
      compile-fail TU 保持单路径；dual lambda 无 `SECTION`。
- [ ] **A8 正常路径响应反压**：fill 完成响应、write-through Okay `wr_resp`、旁路读/写响应在对应上游
      `ready=0` 时每拍 `valid==1`、payload 逐字段不变、无新请求接受、无重复事务；解除后恰好一次握手；
      旁路写同时断言 `down.wr_resp_ready==0` 且下游 payload 保持。
- [ ] **A9 PutFull / wstrb 边界**：PutFull 命中合并全字覆盖；`wstrb=0` 仍发写事务但 Okay 后原字保持且行
      valid；`wstrb=1111` 覆盖；部分 `wstrb` 仅更新选道、未选道与同行未写字保持；读回温命中且手推值正确。
- [ ] **A10 窗口编译负例**：新增 2 个 TU 各自只违反 `window_is_valid` / `window_fits`（TU 内隔离 static_assert
      另两条件为真），命中 `ch_cache_window_violation` token；既有 window violation TU 补隔离断言；
      ctest target 注册后在重新 configure 的 `ctest -N` 下 `^test_ch_cache` 为 10 项（8→10）；
      `CTEST_TOTAL` lib 368→370、`non-perf` 373→375；`verify_test_counts.sh` 绿；positive control 仍绿。
- [ ] **A11 窗口内低两位地址**：按设计前置 §5 的语义/手推例子断言：`addr=kWinBase+0x15` 选 word1；
      写 `wstrb=0b0110` 仅改字节道 1/2 得 `0x55BBCC88`（不按 `addr[1:0]` 移位）；窗口最后一行最后一字
      `kWinBase+kWinSize-1` 读命中且 fill 4 拍不越窗；窗口外低两位保留旁路既有断言仍通过。
- [ ] **A12 全绿/零回归/清洁**：重新 configure + 构建后运行 `ctest -N` 核对锚点，再运行
      `ctest --test-dir build -R '^test_ch_cache' --output-on-failure`（10 项全过，含 test_ch_cache 双后端）；
      `verify_test_counts.sh` / `verify_dual_backend_parity.sh` / `verify_ch_cache_no_cpu_dep.sh`（主+self-test）/
      `verify_interconnect_field_contracts.sh`（主+self-test）/ `verify_rst_n_wiring.sh` /
      `verify_header_self_contained.sh` / `verify_input_port_required_registry.sh` / `verify_port_naming.sh` /
      `verify_component_naming.sh` / `verify_docs_links.sh` / `verify_guard_reachability.sh` 全绿；
      改动文件落在「范围」白名单内（`git diff --name-only` 名单核对）；保护面零 diff 且 `include/ch-cache/**`
      预期零 diff（若有缺陷修复须按设计前置 §6 留下 design 记录与回归）；无新增 `SKIP`/空测试/注释掉测试/
      临时日志；记录 `test_ch_cache` 冷/热运行时间并确认 < 600s timeout。

