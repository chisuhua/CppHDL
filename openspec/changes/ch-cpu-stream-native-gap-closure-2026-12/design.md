# Design — ch-cpu-stream-native-gap-closure-2026-12

> 权威：行为 = ADR-096（D3/D4/D5 L1/D7 R6/R7 · V3/V7）；分层/兼容 = ADR-097。
> 规划期裁决（R-A1..R-A8）= improvement `ch-cpu-stream-native-gap-closure-2026-12` §设计前置。
> 本 change 不改 ISA 行为、不改 ADR-096/097 正文、无 spec delta、不新增 ctest target。

## 1. 范围与映射（AC ↔ 设计）

| AC | 设计落点 | 说明 |
|---|---|---|
| A1 | `tests/ch_cpu_tb.h` `SlaveState` + `ChCpuTb`；`examples/ch-riscv-mini/tb_ch_riscv_mini.cpp` `Slave` | early-DW 槽 / 孤儿 DW 脉冲（D7 R6） |
| A2 | `include/ch-cpu/core/channel_adapter.h::ChCpuAdapter::slave_forward_out` | `ch_bool` 返回拒收 + valid 门控（D5 L1） |
| A3 | `tests/ch_cpu_tb.h` `ChCpuTb::reset()` + `SlaveState` 状态；`tests/test_ch_cpu.cpp` | 复位清空 + 半笔写复位 / tag 回绕上界（D4/R3） |
| A4 | `tests/test_ch_cpu.cpp`（lnode 组合 fanin 遍历） | `valid` 不组合依赖 `ready`（D3/V3） |
| A5 | `tests/ch_cpu_tb.h` / 示例 TB slave 模型 | R7 单拍 R 仲裁 + 全局 accept 序（D7 R7） |
| A6 | `include/ch-cpu/AGENTS.md` · `.rddf/checks/input-port-required-registry.md` · 本文件 §4 | 登记/文档收口 |
| A7 | 验证口径 | 行为零变化 / 保护面零 diff / 锚点不变 |
| A8 | 护栏清单 | 构建与护栏绿 |

## 2. Slave 模型设计（A1 / A3 / A5）

两处共享 RAM slave 模型（`tests/ch_cpu_tb.h` 的 `SlaveState`/`ChCpuTb` 与
`examples/ch-riscv-mini/tb_ch_riscv_mini.cpp` 的 `Slave` + 主循环；C3 禁互 include ⇒ 两处各自实现）
必须同语义同改。

### 2.1 状态与转移

- **per-leg 1 深 early-DW 槽** `EarlyDw { valid, data, mask, tag }`：
  - DW 握手（`dw_valid && dw_ready`）时：
    1. 该腿有在途写 A（`pending.active`）且 `pending.tag == dw_tag` ⇒ 配对提交：按
       `dw_mask` 做 RMW 落盘 + 入队 R（`seq = pending.accept_seq`）+ 清 pending。
    2. 否则（无待配对 A 或 tag 不匹配）⇒ 无匹配 A 的 DW：槽空 ⇒ 锁存（不当拍丢弃）；
       槽已占 ⇒ 丢弃**新** DW + 本拍 `orphan_dw_pulse = 1`（保留原槽）。
  - A 握手（`a_valid && a_ready`）时：
    1. 读（`opcode == 0`）：入队读 R（`seq = next_accept_seq++`）；若槽有暂存 DW ⇒
       丢弃槽 + 本拍 `orphan_dw_pulse = 1`。
    2. 写（`opcode != 0`）：若槽有暂存 DW 且 `early.tag == a_tag` ⇒ 与 early DW 配对提交
       （RMW 落盘 + 入队 R `seq = a 的 accept_seq` + 清槽，**不**设 pending A）；
       否则（槽空 / 异 tag / 非写）⇒若槽有 DW 则丢弃槽 + 脉冲；再按普通写 A 设
       `pending = {addr, mask, tag, accept_seq, active=true}` 等 DW。
    3. 异 tag A 与非写 A 都丢弃暂存槽 + 1 拍脉冲，**不阻塞**后续合法请求。
  - `rst_n=0` 复位：清 backend 状态（`pending[2]` / `early[2]` / `rsp[2]` 队列）；
    观测脉冲为寄存单拍且 `& rst_n`（复位拍/释放首拍不补发）。
  - 观测：`orphan_dw_pulse` 每拍 1 bit（`begin_cycle` 清零，`step` 末推入
    `orphan_dw_log`），另有 `orphan_dw_tags` / 计数供断言。
  - 「脉冲宽度 = 1 拍」断言：连续日志中 1 之后下一拍必为 0。
- **跨腿全局 accept 序**：`next_accept_seq` 单调递增（每笔 A 握手分配；写 R 的 `seq`
  = 其 A 接受时的 seq，即使 R 在 DW 握手后才入队）。
- **单拍 R 驱动**：`drive()`/示例主循环里：取所有非空 `rsp` 队列队头中 `seq` **最小**者
  （跨腿全局序）；仅当其 `delay<=0` 时驱动该腿 `r_valid=1`（另一腿 `r_valid=0`）；
  否则两腿 `r_valid=0`（严格按序）。`driven_r_leg` 记录本拍驱动的是哪一腿。
- **`sample()` / 队列推进**：只对 `driven_r_leg` 出队并记 `served_tags[leg]` 与全局
  `served_events`（`(leg, seq, tag)`）；`delay` 照旧每拍递减。
- **复位清空**：`ChCpuTb::reset()` 调 `slave.reset_state()`（清 `pending`/`early`/`rsp`），
  修当前「只拉 `rst_n` 不清 `inflight` ⇒ 复位后 D 腿被 stale inflight 卡死」的根因。
- **可定向驱动接口**：`SlaveState` 提供 public `reset_state()` / `on_a_accept(leg, addr,
  opcode, tag, mask)` / `on_dw_accept(leg, data, mask, tag)` / `begin_cycle()`；
  `ChCpuTb::compute_ready()` 改为 public（供 N / N+1 拍定向断言）。`settle()` 改调
  `on_a_accept` / `on_dw_accept`（同一实现，无第二套逻辑）。

### 2.2 既有行为的兼容

- `slave.accepts` / `served_tags[leg]` / `stores` / `tohost` 观测与既有断言保持；
  `AcceptEvent` 增 `seq` 字段（不删旧字段）。
- `R` 严格全局序可能使并发 I/D 场景的 `r_valid` 出现「一腿让另一腿」⇒ **官方 40 镜像
  `cycles` 可能漂移**：按 R-A7 先实测比对；漂移则逐镜像手推原因（`r` 等待）并重录基线
  （report `ch-cpu-isa-independent-core-2026-12-baseline.md` 的「重构后」节追加新基线），
  禁止抄仿真输出。

## 3. `len!=0` / `last!=1` 闭集拒收（A2）

- 判定落 `ChCpuAdapter::slave_forward_out(SP&, ch_stream<PA>&, ch_stream<PDW>&) -> ch_bool`：
  - `ok = (a.payload.fields.len == 0) & a.payload.last & dw.payload.last`
    （`len` 任意非 0 都拒；`last` 0 拒；`R.last` 不纳入）
  - `s.a_valid <<= a.valid & ok`；`s.dw_valid <<= dw.valid & ok`（不发起/不接受事务）
  - 返回 `!ok`（组合拒收，口径同 `master_forward_in` / `slave_reverse_in` 的 opcode reject）
- **不扩** `ChCpuMasterPorts`/`ChCpuSlavePorts` 的字段集；不改 `master_stream_out`/`master_stream_in`。
- 既有调用点：仓内 ch-cpu 侧无 `slave_forward_out` 调用点（仅 interconnect 自家 adapter 各有
  同名函数，互不相干）；新增 test 包装 DUT 直接以 `ch_stream<PA>/<PDW>` 注入非法 payload。
- 正例对照：`len=0,last=1` 时 `reject=0`、valid 原样透传。
- 表外 opcode 与非法 `len/last` 同拍：两个观测位都置位（opcode reject 走既有路径，
  `len/last` reject = `slave_forward_out` 返回）。

## 4. tag 实际值域记录（A3）

- 实现现状：`next_tag` / `inflight_tag` 为 `ch_uint<IDW>`（`IDW=4`）；`next_tag` 初值 1，
  每事务 `+1`（4-bit 回绕）⇒ 实际序列 **1,2,…,15,0,1,…**；既有测试断言
  `(last_tag+1) % 16`（`tests/test_ch_cpu.cpp` 仲裁用例）。
- ADR-096 D7 R3 写作 `tag = ((n-1) mod 2^IDW)+1`（数学值域 1..16）——与实际 4-bit 表示
  （1..15 后回绕 0）字面不同。**本 change 不改行为、不改 ADR 正文**（行为零变化 + ADR-097
  兼容面不变）；实际值域以现实现为准：**16 个值 = {0..15}**，0 是合法 tag 值（`inflight_tag`
  复位值 0 与「无在途」的区分由 `active`/`valid` 承担，不靠 tag 值）。
- 上界用例以 16 个 tag 值（含 0）为域：连续未排空中途复位后旧 tag 响应被丢弃；
  回绕前（16 次内）旧响应已排空（`r_ready` 恒 1）。

## 5. `valid` 不组合依赖 `ready` 判据（A4）

- 位置：`tests/test_ch_cpu.cpp`（测试内实现，**不新建** `scripts/verify_*.sh` / 不动 ci.yml）。
- 遍历器 `collect_comb_inputs(lnodeimpl* root, ...)`：
  - DFS 组合 fanin（`num_srcs()/src(i)`），`visited` 去重；
  - **遇 `type_reg` / `type_mem` 停**（寄存/存储节点是时序边界；`type_reg.src(0)` 是 `next`
    组合输入 ⇒ 不进）；
  - `type_input`：`inputimpl` 有 `driver()`（`set_driver` 同时 `add_src(drv)`）⇒ **穿透**
    到 driver；无 driver ⇒ 顶层输入（记为 terminal input 节点，停）；
  - `type_output` / `type_proxy` / `type_op` / `type_mux` / `type_bitsupdate` 等组合
    节点 ⇒ 继续遍历其 src；其它（clock/reset/mem_port 等）停。
  - 收集到达的「leaf input」集合；判据 = 该集合与「该 DUT 的 `ready` 输入端口节点集合」
    **交集为空**。
- 被检节点清单（各 DUT 单独实例化 / 已有包装 DUT）：
  - stage：`ChIfStage` / `ChIdStage` / `ChExStage` / `ChMemStage` 的
    `out.valid`（`StreamOutPorts::valid`）；`ChWbStage` 无 `out` 流（不纳入）
  - `ChFetchUnit`：`a_out.valid`、`out.valid`
  - `ChDataUnit`：`a_out.valid`、`dw_out.valid`
  - `ChCpuCore`：`i_a.valid`、`d_a.valid`、`d_dw.valid`
  - `ChCpuAdapter` 包装 DUT：`a.valid`、`dw.valid`（`master_forward_in` 产物；`r.valid`
    是 `master_stream_in` 的 `m.r_valid` 透传，不纳入）
- 负例投毒 DUT：`valid = a & b_ready`（b_ready 为 input）⇒ 同一遍历器必判红色（assert
  失败/显式 FAIL）；判据输出显式 PASS/FAIL 文本（`INFO`）。

## 6. 登记 / 文档（A6）

- `.rddf/checks/input-port-required-registry.md`：新增**非解析小节**
  「## 设计豁免（无 `rst_n` 端口）」列 `ChCpuRegfile`（`ChRegfileT<Isa>`）—— 依据：架构寄存器
  不随复位清零（ISA 可接受，ADR-096 D4）；现状测试指针 = `tests/test_ch_cpu.cpp` regfile
  用例。不得写成 4 列表行（解析器 R1 会因该组件无 `ch_in<rst_n>` 而红）。
- `include/ch-cpu/AGENTS.md`：新增「## 首期补充边界（非 D5）」小节（落 `ChCpuRegfile` 无
  `rst_n` 设计豁免、`ChCpuCore::opcode_err` 首期恒 0 边界、tag 实际值域说明）；
  §「已知缺口」逐条勾销/迁移并指向对应判别用例；**不动 KNOWN LIMITATIONS 表**（与 ADR-096 D5 同文）。
- 无 spec delta（不改任何 spec / 不需要 Purpose 同步）。

## 7. 验证口径（A7 / A8）

- baseline 单一真相 = `.rddf/reviews/ch-cpu-isa-independent-core-2026-12-baseline.md`
  （24 TEST_CASE / 1130 断言）；verify 报告中「21 cases / 295 assertions」为陈旧数字。
- 保护面零 diff + ADR-096/097 零 diff；锚点不变（`verify_test_counts.sh` 用主仓 build 复核）。
- 护栏清单见 proposal A8；改动/new test 并入既有 `tests/test_ch_cpu.cpp`（不新增 target）。
