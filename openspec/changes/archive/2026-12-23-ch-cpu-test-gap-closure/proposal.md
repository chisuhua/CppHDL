# ch-cpu-test-gap-closure

**ac_sharing**: full
**source_improvement**: ch-cpu-test-gap-closure
**siblings**: []

## Why

- 2026-12-22 审计发现：ch-cpu 的主路径覆盖扎实，但 **6 项 P1 是 ADR-096/097/098 明文要求、当前却零判据**
  （反压保持、控制面 kill 域/优先级、ExceptionUnit/SystemState 逐拍方程、CSR 计数器与 csrrc/立即数形式、JALR
  手推、MemBridge 反压/单 outstanding）；另有 8 项 P2 边界/组件/编译负例缺口。
- 现状存在**虚假覆盖**：JALR 标题但程序无 jalr、`:1274` 只是常量自洽；CSR 用例标题「6 指令」实际只有
  csrrw/csrrs；`ChCpuMemBridge` 全部测试把所有 ready 恒置 1（无 ready=0 注入）；`ChCpuTb::stall_a` 反压注入
  钩子定义了却从未使用；trap 用例标题写「不退休」但未断言 `obs_instret`/`minstret`。这些会被「测试全绿」掩盖。
- 补测后，任何反压丢拍/重复、kill 后仍写使能、trap 写序颠倒、CSR 计数器失配、MemBridge 反压丢响应等缺陷都会
  被手推期望值直接抓住；同时为后续 ch-riscv-mini/full SoC 装配提供可复跑的 core 级判据。

- **ADR-096 V3（`docs/adr/ADR-096-...md:222`）**：`valid && !ready` payload 稳定 / 反压保持 / 反压期间标量侧
  `a_opcode`·`a_addr` 稳定；控制面逐事件逐拍用例（`branch_flush`/`trap_flush`/`commit` kill 域 + 同拍
  `trap > branch_flush > stall` + 被 kill token 的 regfile/CSR/store 写使能=0）；trap 场景；`len!=0`/`last!=1`
  拒收；错误路径；任意地址含 0 取指；CSR 9 项/单写口仲裁；exception；PC。
- **ADR-096 V4（`:223`）**：官方 40 镜像 + 手推 micro-programs（load-use / store→load / branch / **JAL/JALR link** /
  x0 / LB·LBU·LH·LHU 车道 / store 字节道 + mask 分流 PutFull·PutPartial / **CSR 6 指令** / trap entry
  `mepc`+`mcause`+不退休 + **同拍 trap 与年轻 branch** / 非法 4 态 / ECALL·EBREAK·FENCE·WFI / MRET 冻结 /
  SRET trap / trap 写序列 2 拍 / **未对齐访存含 `SH@1` 怪癖与 `SB@四偏移`** / CSR 未实现·只读写·非法 funct3 /
  bus error 不入 ISA）。
- **ADR-096 D3（`:51,:60,:131,:133`）**：核组件清单（decoder/ALU/regfile/hazard/CSR/exception/PC/load 车道/store
  对齐）；CSR 9 地址/复位值/WARL/读写语义；`OP_SYSTEM` funct3 细分。
- **ADR-097 V2（`:65,:142`）**：逐拍方程 MUST 被钉死（`busy` 纯寄存器、`trap_redirect` 0 拍组合、`tr_we`/
  `tr_waddr`/`tr_wdata` 合成、WB `consume` 门控三写口、`mem_rsp_update` 带寄存 `is_load`）；缺 hook/组件契约编译期失败；
  `Rv32iSystemState` 内嵌 `ChCpuCsr` 仅口适配。
- **ADR-098 D2/V2 + `include/ch-cpu/AGENTS.md`**：`ChCpuMemBridge` 单 outstanding、ready 捕获窗口、响应合流、
  tag 回填、违例本地消费、reset 清状态。
- **既有审计结论（2026-12-22）**：基线 `test_ch_cpu` 30 用例 / 1594 断言全过；官方 40 镜像 + 负向对照；mem_bridge
  16 用例源；compile_fail 7 负例 2 正例；缺口证据见本文件 P1/P2 与 `## metis 结论`。

## What Changes

**In Scope**:

- `tests/test_ch_cpu.cpp`（新增/扩展 TEST_CASE，单后端 interpreter）
- `tests/ch_cpu_tb.h`（测试侧：可配置响应延迟、`stall_dw`、运行中复位辅助、顶层标量采样；既有默认行为不变）
- `tests/test_ch_cpu_mem_bridge.cpp`（+3 `DUAL_BACKEND_TEST_PAIR`）
- `tests/compile_fail/ch_cpu_isa_missing_{trait,hook,system_state}.cpp` ×3 + 扩展
    `tests/compile_fail/ch_cpu_positive_control.cpp`
- `tests/CMakeLists.txt`（注册 3 个编译负例 target）
- 根 `AGENTS.md`（锚点 + Test counts 快照）；`include/ch-cpu/AGENTS.md`（覆盖/缺口指针，不改契约语义）
- change 文档（`openspec/changes/ch-cpu-test-gap-closure/**`，含 design 可达性/变异记录）

**Out of Scope**:

- 生产代码 `include/ch-cpu/**` 语义/公开 API/端口变更（仅测试暴露缺陷时按 §设计前置 12 最小修复）
- core 测试双后端化（ADR-096 D5 L5 显式维持单后端）；emit smoke 的 Verilator lint（L5 残余）
- 新 guard 脚本 / CI job / capability / 第二个 ISA / 新字段契约行
- ADR-096/097/098 正文修改（含「trap 在 MEM（WB 空）与 trap 在 WB 两场景」措辞收口 → 另行 architect 立项）
- 删除 `ChCpuAdapter::master_reverse_out`；重命名既有 TEST_CASE
- 保护面：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`include/chlib/**`、
    `include/core/**`、`include/bundle/**`、`include/utils/**`、`src/**`、既有 examples、`examples/riscv-mini/tests/riscv-tests/**`
- 性能/拍数优化、新功能、新 ISA 指令

## Capabilities

- **MUST**：新增/修改用例全部手推期望（显式字面常量/手推表；禁调用实现 helper 计算 oracle、禁抄仿真输出）；
- **MUST**：只修改 §范围 白名单内的文件；既有 TEST_CASE 名与既有断言保持（只增/扩展，不删减既有覆盖）；
- **MUST NOT**：修改 protect surface（`include/cpu/**` 等）或缩窄既有覆盖；使用 `SKIP`/空测试/注释掉测试/
- **SHOULD**：同类变体合并为少量表驱动/循环 TEST_CASE（decoder/ALU/CSR/字节道/反压/阶段各 1–2 个）；

## Impact

- **正向**：把 ADR-096/097/098 明文要求却未判别的 6 项 P1（反压保持、控制面 kill 域/同拍优先级、
  ExceptionUnit/SystemState 逐拍方程、CSR 计数器与 csrrc/立即数形式、JALR 手推、MemBridge 反压/单 outstanding）
  与 8 项 P2 边界/组件/编译负例变成可复跑 Catch2 判据；修正 3 处虚假覆盖（JALR 标题/空断言、CSR「6 指令」
  实为 5 条、MemBridge ready 恒 1 的反压空白）；若暴露真实缺陷可在同 change 按门槛最小修复并留回归。
- **改动面（预计）**：`tests/test_ch_cpu.cpp`（主要）· `tests/ch_cpu_tb.h` · `tests/test_ch_cpu_mem_bridge.cpp` ·
  `tests/compile_fail/ch_cpu_isa_missing_{trait,hook,system_state}.cpp` ×3 ·
  `tests/compile_fail/ch_cpu_positive_control.cpp` · `tests/CMakeLists.txt` · 根 `AGENTS.md` ·
  `include/ch-cpu/AGENTS.md` · change 文档。生产代码 `include/ch-cpu/**` 预期零 diff。
- **锚点**：`CTEST_TOTAL` lib **370 → 373**（+3 compile-fail）· `non-perf` **375 → 378** ·
  `^test_ch_cpu` ctest **19 → 22** · `DUAL_BACKEND_PARITY_PAIRS` **395 → 398**（+3 dual pair = +6 Catch2 case）；
  `DUAL_BACKEND_PARITY_TOTAL` 80 / `VERILATOR_E2E_TOTAL` 93 / `tests/test_*.cpp` 198 /
  `tests/chlib/test_*.cpp` 52 / `tests/jit/test_*.cpp` 3 / `EXAMPLES_TEST_SOURCES` / samples 45 /
  examples main 54 不变。
- **风险**：同拍 trap+branch 的排队窗口可能需按实际 TB 时序调慢响应参数（若不成立按 A2 停下报告，不伪造）；
  新增测试增加解释器运行时间（`test_ch_cpu` 现约 >2 min）需记录并确认未超 timeout；双后端新 pair 增加
  Verilator 时间（确认 <600s 余量）；若触发 `include/ch-cpu/**` 最小缺陷修复，须严格按 §设计前置 12 留证并
  重跑全部相关护栏；3 个新编译负例需同步锚点否则 `verify_test_counts.sh` 红。
- **验证结束判据**：A1–A17 全勾；`ctest -R '^test_ch_cpu'` 22 项 + `test_ch_cpu_mem_bridge` 双后端全绿；
  相关护栏全绿；保护面零 diff 且 `include/ch-cpu/**` 预期零 diff；本 improvement 已批准并登记
  `improvement-approved.md`，由 builder P0 生成 `openspec/changes/ch-cpu-test-gap-closure/`。

## 用户可见变更

- **一处行为修正（CSR 立即数解码）**：`include/ch-cpu/riscv/rv32i_decoder.h` 的 `csr_zimm` 解码由
  `bits<4,0>(ins)` 改为 `bits<19,15>(ins)`（CSR 立即数来自指令 `[19:15]` 位段）⇒ 修正
  `csrrwi` / `csrrsi` / `csrrci` 等立即数形式的 zimm 值；其余 `include/ch-cpu/**` 语义 / 公开 API /
  端口面零变化。
- **无新公开 API / 无新 capability**（`skip_specs: true`）：无新增公开头 / 组件 / spec delta。
- **测试面**：`tests/test_ch_cpu.cpp` / `tests/ch_cpu_tb.h` / `tests/test_ch_cpu_mem_bridge.cpp` 增补
  P1/P2 判据（反压保持 / 控制面 kill 域与同拍优先级 / ExceptionUnit·SystemState 逐拍方程 / CSR 计数器与
  csrrc·立即数形式 / JALR 手推 / MemBridge 反压与单 outstanding 等）+ 3 个编译负例 TU
  （`ch_cpu_isa_missing_{trait,hook,system_state}`）⇒ 新增 3 个 ctest 条目。
- **计数锚点**：`CTEST_TOTAL` lib 370 → 373 · `non-perf` 375 → 378 ·
  `DUAL_BACKEND_PARITY_PAIRS` 395 → 398；其余锚点不变。

## Acceptance

- [ ] **A1 反压与握手保持（P1-1）**：I/D A 与 D DW 反压 ≥2 拍期间 `valid==1`、全部 payload 字段逐字段稳定、
      零 accept/零重复提交；解除后恰好一次握手且事务完成；顶层标量侧 `a_opcode/a_addr` 稳定；`rsp_delay` 变体
      无重复/丢响应、无虚假 `fetch_err`/`data_err`；既有默认延迟 2 与既有测试行为不变。
- [ ] **A2 控制面 kill 域与 trap/branch 优先级（P1-2）**：branch 杀年轻 store（无 D 腿 A accept/不写盘）与 CSR 写
      （读回旧值）；trap 杀年轻 store/CSR 写且 trap 指令不退休（handler 读 `minstret` 精确值 + `obs_instret`
      断言）；慢 load 排队构造下同拍 trap（更老）vs 年轻 taken branch ⇒ trap handler 执行、branch target 不执行、
      `mepc == ecall PC`；若同拍构造实测不成立则停下报告（不伪造）；组件级 `ChExStageT` flush 拍 `taken==0`
      与 `ChPcRegT` trap>branch 覆盖；kill 逐相位语义按 §设计前置 1 记录（不写泛化 flush→out.valid=0，
      不假设 `tok_*` flush 清零，已发 store 不宣称可回滚）。
- [ ] **A3 ExceptionUnit 逐拍（P1-3a）**：直接 `Rv32iExceptionUnit` 用例按 T/T+1/T+2 表断言 `busy`（T 拍 0、
      T+1 拍 1、T+2 拍 0）、`trap_redirect`（仅 T 拍 1）、`trap_target==trap_vec`、`tr_we`/`tr_waddr`/`tr_wdata`
      （T 拍 mepc/trap_pc；T+1 拍 mcause/捕获的 trap_cause_r，改 live `trap_cause` 不影响）；`trap_start`
      未 tick 前 `busy` 仍 0；复位清 `busy/trap_cause_r`（tick 后断言）。
- [ ] **A4 SystemState 映射（P1-3b）**：直接 `Rv32iSystemState` 用例：`tr_waddr=mepc`/`mcause` 分别写对应 CSR、
      其他地址不写；`trap_target==mtvec_value`（复位 + 写后）；`we` 与 `tr_*` 同地址 trap 优先、不同地址独立；
      trap 不改写 `mtval`；复位后断言。
- [ ] **A5 CSR 覆盖（P1-4）**：`ChCpuCsr` 直测 9 CSR 复位值 + `mstatus/mcause/mtval/mscratch` 可写读回 +
      `mhartid/mcycle/minstret` 写忽略 + `mcycle` 每拍递增（手推 tick 数）+ `minstret` 仅 `commit==1` 递增 +
      `mtvec/mepc` WARL 保持；Core 微程序覆盖 `csrrc` 与 `csrrwi/csrrsi/csrrci`（含 `zimm=0` 不写、`rd=x0`、
      `rs1=x0`、相邻 CSR RAW、旧值返回、未实现地址、mtvec/mepc WARL）；更老 CSR 写跨 trap 不丢（handler 读回）；
      同地址 trap 写优先/不同地址独立按 §设计前置 5 断言。
- [ ] **A6 JALR 微程序（P1-5）**：既有 branch/JAL/JALR 用例**真的执行 jalr**：目标 `(rs1+imm)&~1`（奇地址最低位
      清 0）、`rd=pc+4`、零/正/负 imm、顺序路径被 flush；删除常量自洽断言；标题/注释与程序一致。
- [ ] **A7 MemBridge 反压与单 outstanding（P1-6）**：3 个新 `DUAL_BACKEND_TEST_PAIR` 按 §设计前置 7 名字与断言
      全部通过（响应反压 hold、fabric rd_req/wr_addr/wr_beat ready=0 hold、单 outstanding `a_ready==0`、
      各阶段 reset + stray 排空 + `opcode_err` 单拍 `& rst_n`）；interpreter 与 verilator 两半均实际执行；
      既有 5 dual pair / 11 plain 不变。
- [ ] **A8 Decoder/ALU 表（P2-7/8）**：decoder 立即数 I/S/B/U/J 正负/符号位逐位手推 + `illegal_reason` 表
      （OP-IMM shift f7、STORE f3、BRANCH f3=2/3、JALR f3≠0、FENCE f3≠0、SYSTEM f3=4/未定义 imm、未知 opcode=2、
      MRET reason=1+freeze）+ `sys_trap_kind` + 已定义 `rd_we`；ALU 12 操作含 shamt 掩码（b=32/33/0x1f）、0/31、
      SRA 符号、SLT/SLTU 极值/相等边界。
- [ ] **A9 访存字节道与事务字段（P2-9）**：SB @0/1/2/3、LB/LBU @1/2/3、LH/LHU @0..3（`addr[1]` 选择）、SH @3、
      SH @1 怪癖保留、SW 忽略低位，最终内存/读回全部手推正确；DataUnit/顶层 accept 断言 `Get`/`PutFull`
      （全 mask）/`PutPartial`（部分 mask）的 opcode/mask/wdata/tag/len/last/size（不再只查 `ev.opcode != 0`）。
- [ ] **A10 Fetch/Data 直测（P2-10）**：`ChFetchUnit`：`pc_in=0` 取指、`served_valid` 同 PC 去重、错 tag R 丢弃、
      `redirect` 取消在途、`a_out.ready=0` valid+payload 保持、响应延迟变化、`opcode_err==0`；
      `ChDataUnit`：`req_ready` 仅 idle（单 outstanding）、写 full/partial opcode + 字段、错 tag R 忽略、
      `a_out.ready=0`/`dw_out.ready=0` 保持、`rsp_valid`/`rsp_err`/`data_err` 单拍且 `& rst_n`、复位。
      两组件直测全部输入显式驱动并驱动 `rst_n`。
- [ ] **A11 Stage 级直测（P2-11）**：通用 `Ch*StageT<Rv32iIsa>` 直测：IF/ID/EX 握手/反压/flush/stall/token
      （flush 拍 `taken==0`、`tok_*` 不以 flush 清零）；MEM phase0/1/2（phase2 等响应、`out.valid==0`、
      `in.ready==0`；flush 于 phase2 排空后 `phase→0`、不接受新 token）；WB normal/trap/freeze/busy 的
      `rf_we/sys_we/commit/trap_redirect/in.ready` 精确值；兼容门面 `ChWbStage` 的
      `tr_mepc_we/tr_mcause_we/tr_*_val` 按 `tr_waddr` 分解直测。
- [ ] **A12 Adapter helper 与 size_log2（P2-12）**：直测 `master_reverse_out`（字段 + `bad=(status!=Okay)`）、
      `master_stream_out`、`slave_forward_ready`、`slave_reverse_ready`、slave 正反向；
      `ch_cpu_size_log2` SW=1/2/4/8 断言；`master_reverse_out` 记录为无 ch-cpu 调用点的兼容 API（不删）。
- [ ] **A13 Isa 编译负例与正例（P2-13）**：3 个新 TU 各自只触发单一失败点并命中固定 token（`kXlen` /
      `wb_decode` / `SystemState`）；3 个 `test_ch_cpu_isa_missing_*_compile_fail` ctest 条目 PASS；
      `ch_cpu_positive_control.cpp` 强制实例化 `ChCpuCoreT<Rv32iIsa>` 并触发 `describe()` PASS；既有 4 个
      宽度负例 + 正例保持 PASS；`CTEST_TOTAL` lib 370→373、non-perf 375→378、`^test_ch_cpu` 19→22 与
      `ctest -N` 实测一致。
- [ ] **A14 错误路径与复位（P2-14）**：Core 对 `{ExOkay=1, SlaveErr=2, DecErr=3, Retry=4, Denied=5}` 在
      fetch/load/store 路径注入：观测脉冲单拍不粘、无 trap（bus error 不入 ISA）、load 清写回仍退休、
      store 视为完成；运行中 `rst_n=0` 经 TB 辅助在事务在途时每拍 `i_a/d_a/d_dw valid==0`（tick 后）、释放后
      无陈旧交付；多次中途复位 + 注入旧 tag 响应循环：旧 tag 丢弃、tag 单调续号/回绕（`1..15,0`）、不死锁；
      回绕上界记录为系统前提（不由 Core 单测宣称证明）。
- [ ] **A15 判别力自证**：对关键 P1 判据（反压保持、flush kill 写使能、trap/branch 优先级、ExceptionUnit
      写序/busy、CSR trap 优先、MemBridge `r_out.valid` 保持）各做至少 1 条临时变异 ⇒ 对应新增用例必红 ⇒
      还原复绿；记录于 change design / 验收报告；不新增常驻 guard 脚本；期望值全部手推字面量（无仿真抄值/
      实现 helper oracle/宽松 `>=N` 替代）。
- [ ] **A16 全绿/零回归/清洁/锚点**：全量重构建后运行 `ctest -R '^test_ch_cpu'`（22 项，含 3 新编译负例）
      与 `test_ch_cpu_mem_bridge`（双后端真跑）全 PASS；`verify_test_counts.sh` / `verify_dual_backend_parity.sh` /
      `verify_ch_cpu_no_cpu_dep.sh`（主 + `--self-test`）/ `verify_rst_n_wiring.sh` /
      `verify_interconnect_field_contracts.sh`（主 + `--self-test`）/ `verify_interconnect_protocol_isolation.sh` /
      `verify_header_self_contained.sh` / `verify_input_port_required_registry.sh`（主 + `--self-test`）/
      `verify_port_naming.sh` / `verify_component_naming.sh` / `verify_docs_links.sh` /
      `verify_guard_reachability.sh` 全绿；`DUAL_BACKEND_PARITY_PAIRS` 实测 398、`CTEST_TOTAL` lib 373、
      non-perf 378；改动文件落在白名单；保护面零 diff 且 `include/ch-cpu/**` 预期零 diff（若有缺陷修复须按
      §设计前置 12 留 design 记录与回归）；无 SKIP/空测试/注释掉测试/临时日志；记录 `test_ch_cpu` 运行时间
      并确认未超既有 timeout。
- [ ] **A17 可达性记录与范围收敛**：change `design.md` 记录 §设计前置 1 可达性表（trap 点/场景折叠/
      `ChMemStageT` phase 表/`tok_*` 现状/`trap_start` 单拍协议）与 A15 变异记录；不改 ADR-092..098 正文；
      不新增 capability/guard/CI job/第二个 ISA；不改公开端口/API；不删 `master_reverse_out`；既有 TEST_CASE
      名保持不变（字段契约表引用完整）；`include/ch-cpu/AGENTS.md` 覆盖指针与根 `AGENTS.md` 锚点同步。

