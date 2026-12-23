# 验收报告 · `ch-cpu-test-gap-closure`

- **change**: `openspec/changes/archive/2026-12-23-ch-cpu-test-gap-closure/`
- **实现分支 tip**: `openspec/ch-cpu-test-gap-closure` @ `392d17edcf7706bb34e24fc37e51696fd2d57193`
  （实现提交 `b8d5cedf` + 结果记录 `392d17ed`）
- **归档提交**: `8a76e44f`（归档为 `2026-12-23-ch-cpu-test-gap-closure`）
- **判定**: **PASS（17 pass / 0 partial / 0 fail；17/17 AC）** · `verification_state=passed` · `failed_acs=[]`
- **已用轮次**: 1（首次验收 · 无返工）
- **判据来源**（按优先级）：
  1. `openspec/changes/archive/2026-12-23-ch-cpu-test-gap-closure/proposal.md` `## Acceptance`（17 AC；
     `ac_fingerprint=d95251b49dc0e25afd60ff90baf236a5bc85742d69e9ddef401050888bde3f2a`）
  2. `.rddf/improvements/ch-cpu-test-gap-closure.md` §设计前置 / §精确用例清单
  3. `design.md` §1 可达性与逐拍契约 / §4 锚点 / §8 缺陷与变异记录
  4. ADR-096 V3/V4、ADR-097 V2、ADR-098 D2 + `include/ch-cpu/AGENTS.md`
- **verdict cache**: `.rddf/state/verifier/.ac-verdict-ch-cpu-test-gap-closure.json`（schema 3 · commit 392d17ed · 17/17 pass）
- **证据纪律**：每条 AC ≥1 条工具证据；期望值手推；verifier 不改实现。

---

## 1 逐条判定 + 证据

| AC | 判定 | 证据摘要 |
|---|---|---|
| A1 反压与握手保持（P1-1） | **pass** | `tests/test_ch_cpu.cpp:2133/2257` 新增 `[backpressure]` 2 用例：I/D A 反压 ≥2 拍 valid+全字段稳定、零 accept、解除后恰一次握手；D DW 反压稳定/单次提交；`rsp_delay` 0/8 变体无重复/丢响应；`./build/tests/test_ch_cpu` 49 cases pass |
| A2 控制面 kill 域与 trap/branch 优先级（P1-2） | **pass** | `:2597/2632/2680` branch/trap 杀年轻 store/CSR 写（无 D accept / 未写盘 / CSR 读回旧值）、trap 不退休（`minstret` 精确 7 + MRET 冻结 `obs_instret==3`）、同拍 trap vs 年轻 taken branch（两慢 load 排队构造；trap handler 胜出、branch target 未执行）；kill 逐相位记录见 design §1.4；M2b 组合禁 flush 变异红 |
| A3 ExceptionUnit 逐拍（P1-3a） | **pass** | `:2299` 直接 `ch_device<Rv32iExceptionUnit>` 逐拍断言 T/T+1/T+2 的 `busy`（0/1/0，纯寄存器）、`trap_redirect`、`trap_target`、`tr_we`/`tr_waddr`/`tr_wdata`（mepc→mcause、cause 捕获）、复位；M3 写序互换变异红 |
| A4 SystemState 映射（P1-3b） | **pass** | `:2375` 直接 `ch_device<Rv32iSystemState>`：tr_waddr 路由 mepc/mcause/其他忽略、`trap_target==mtvec_value`、`we`/`tr_*` 同地址 trap 优先与不同地址独立、mtval 不被 trap 改写 |
| A5 CSR 覆盖（P1-4） | **pass** | `:2479` `mcycle` 每 tick 递增/`minstret` 仅 commit 递增/写忽略、9 CSR 复位与可写读回、`mtvec/mepc` WARL、同地址 trap 优先；`:1363` 扩展为 6 条 CSR 微程序（`csrrc` + `csrrwi/csrrsi/csrrci`）；D1 修复 `rv32i_decoder.h:261 csr_zimm=bits<19,15>`（原 `bits<4,0>`），decoder 表 + CSR 微程序回归通过 |
| A6 JALR 微程序（P1-5） | **pass** | `:1229` branch/JAL/JALR 用例真执行三条 `jalr`（`:1266` 0 imm + 奇地址清 bit0、`:1270` +7、`:1272` -8），link=`pc+4`、flush 跳过路径；旧常量自洽空断言已删除 |
| A7 MemBridge 反压与单 outstanding（P1-6） | **pass** | `tests/test_ch_cpu_mem_bridge.cpp:584/685/802` 三个新 `DUAL_BACKEND_TEST_PAIR`：响应反压 r_valid/payload 保持+a_ready=0、fabric rd_req/wr_addr/wr_beat ready=0 保持、各阶段 reset+stray 排空；`./build/tests/test_ch_cpu_mem_bridge` **607 assertions / 32 cases**（interpreter+verilator 实跑） |
| A8 Decoder/ALU 表（P2-7/8） | **pass** | `:2741` decoder 立即数 I/S/B/U/J、非法保留组合表、freeze/sys_trap_kind/rd_we、CSR 6 指令字段；`:2897` ALU shamt 掩码/0/31/SRA 符号/SLT·SLTU 极值；M4 CSR 优先变异红 |
| A9 访存字节道与事务字段（P2-9） | **pass** | `:2977` SB 四偏移、LB/LBU@1..3、LH/LHU@0..3、SH@3、SH@1 怪癖、SW 对齐；事务字段断言 Get/PutFull/PutPartial opcode/mask/wdata/tag/len/last/size（不再仅 `ev.opcode != 0`） |
| A10 Fetch/Data 直测（P2-10） | **pass** | `:3841` ChFetchUnit：`addr=0` 取指、`served_valid` 去重、错 tag 丢弃、redirect 取消、a_out.ready 反压、r_ready 恒 1；`:3930` ChDataUnit：单 outstanding、Get/PutFull/PutPartial、错 tag、dw_out 反压、rsp 单拍/err 脉冲、复位；全部输入显式驱动 |
| A11 Stage 级直测（P2-11） | **pass** | `:4077` IF/ID/EX 握手/反压/flush/stall/tok（flush 不清 tok_*）；`:4268` MEM phase0/1/2 + flush phase2 响应排空；`:4382` WB normal/trap/freeze/busy consume 门控 + 兼容门面 `tr_mepc_we/tr_mcause_we` 分解；M5 taken flush 变异红 |
| A12 Adapter helper 与 size_log2（P2-12） | **pass** | `:4503` 直测 `master_stream_out`、`master_reverse_out`（bad=status!=Okay）、`slave_forward_ready`/`slave_reverse_ready`；`ch_cpu_size_log2` 1/2/4/8 静态断言；`master_reverse_out` 保留为兼容 API 未删 |
| A13 Isa 编译负例与正例（P2-13） | **pass** | `tests/CMakeLists.txt:1891-1893` 3 负例（token `kXlen`/`wb_decode`/`SystemState`，各自单一失败点 + 强制 `describe()`）；`ctest -R 'ch_cpu_isa_missing|ch_cpu_positive_control'` **4/4 PASS**；`ctest -N -R '^test_ch_cpu'`=22 |
| A14 错误路径与复位（P2-14） | **pass** | `:4601` 5 个 canonical 非 Okay 状态（1/2/3/4/5）在 fetch/load/store 注入：单拍脉冲不粘、无 trap、load 清写回仍退休、store 视为完成；`:4671` `begin_reset/end_reset` 在 I/D/DW 在途逐拍 `valid==0`、多次中途复位旧 tag 丢弃 + tag 续号 `1..15,0`（回绕上界记录为系统前提） |
| A15 判别力自证 | **pass** | `design.md` §8.2 M1–M6 表 + `/tmp/opencode/mutations.log`：M1（反压保持）、M2b（kill 写使能，三处 flush 禁用）、M3（ExceptionUnit 写序）、M4（CSR trap 优先）、M5（ExStage flush 抑制 taken）、M6（MemBridge r_valid 保持）均命红；M2 单改 ex flush 为无效变异已如实登记 |
| A16 全绿/零回归/清洁/锚点 | **pass** | `test_ch_cpu` **3948 assertions / 49 cases**（5m18.9s）；`test_ch_cpu_mem_bridge` **607 / 32**（2m07.6s）；官方 shards `ctest -R '^test_ch_cpu_official_g'` **8/8 PASS**（796.94s）⇒ `^test_ch_cpu` 22/22；锚点 `CTEST_TOTAL lib=373` / `non-perf=378` / `DUAL_BACKEND_PARITY_PAIRS=398`（`.rddf/checks/product-lines.md` 已同步）；17 个护栏 + 3 self-test 全绿；`git diff cdbaa066..392d17ed -- 保护面` 为空；无 SKIP/空测试/注释代码/临时日志 |
| A17 可达性记录与范围收敛 | **pass** | `design.md` §1（trap 点/两场景折叠、ExceptionUnit 逐拍、kill 相位、CSR 仲裁）+ §8；不改 ADR 正文/公开端口/API；不新增 capability/guard/第二 ISA；既有 TEST_CASE 名未改；`include/ch-cpu/**` 仅 `rv32i_decoder.h` 1 行缺陷修复 + AGENTS 指针 |

## 2 失败项与路由建议

无失败项（0 fail / 0 partial）⇒ 可实现归档。

## 3 遗留清扫

| 项 | 结果 |
|---|---|
| TODO / FIXME / XXX / HACK | 新增/改动行无新增（既有 CMake 注释 1 处非本次引入） |
| 临时调试日志 / printf | 未新增（`valid_not_depend_ready` 2 行 PASS/FAIL 为既有判据输出） |
| 注释掉的代码 / 被 skip 测试 | 无 |
| 未替换的 mock / 临时 fallback | 无 |
| 半截实现 | 无：A1–A17 全落点已勾 |
| 无效变异 | 1 条（M2 单改 ex flush）如实登记于 design §8.2，并用 M2b 覆盖该判据 |

## 4 复现命令

```bash
# 在仓库根执行
./build/tests/test_ch_cpu                 # 49 cases / 3948 assertions（归档后主仓重建）
./build/tests/test_ch_cpu_mem_bridge      # 32 cases / 607 assertions（interpreter + verilator）
ctest --test-dir build -R '^test_ch_cpu' -j"$(~/.config/opencode/scripts/build-budget.sh)"   # 22/22
bash scripts/verify_test_counts.sh && bash scripts/verify_dual_backend_parity.sh
bash scripts/verify_ch_cpu_no_cpu_dep.sh --self-test
```

## 5 备注

- 归档脚本在 P3 后自动生成了 `tasks.md.archived-snapshot` 并把 `tasks.md` 改为归档占位；
  本报告随该收尾批一并提交。
- 主仓既有未提交改动 `.rddf/improvements/ch-cpu-mem-bridge-2026-12.md` 非本 change 产生，未纳入本 change。
