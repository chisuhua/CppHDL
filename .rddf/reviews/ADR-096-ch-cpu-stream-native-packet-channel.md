# ADR-096 审稿报告

- ADR: `docs/adr/ADR-096-ch-cpu-stream-native-packet-channel.md`
- 日期: 2026-12-19
- 角色: architect

## 意图检查点（oracle 调用前）

- 用户请求：为 `ch-cpu` stream-native CPU 族首期起草 ADR（此前无任何 ADR / change / improvement 定义目标与验收项）。
- 意图陈述（写进 oracle 输入）：要解决的问题 + 范围边界（首期：单拍 / 单 outstanding / 无预取 / 错误仅观测口 /
  单后端；不改 `include/cpu/**`、`include/axi4/**`、`include/interconnect/**`；不要求顶层 A/DW/R 端口产品单元；
  不替用户签批）。
- 歧义 / slop / 边界枚举：先单独调 **metis**（隐藏意图 / 歧义 / AI slop / 缺失验收标准 / 边界 / 建议修改 6 节）；
  其输出作材料进 oracle 输入。
- 审查域声明：`审查域: 其他审查`（ADR 审查，非治理面）。

## oracle（第 1 轮）

- **第 1 轮**：**REJECT** —— F-01～F-06（高/中高/中）：

  | ID | 级别 | 摘要 | 处置 |
  |---|---|---|---|
  | F-01 | 高 | 复位 flush × `tag=0` × `r_ready=st_wait` ⇒ 复位后首笔事务静默消费陈旧 R；D4/D5 写成「按 tag/状态区分」不成立；V3 测不出 | **已修**：D4 采纳「每事务唯一 tag + 校验 `r_tag`（tag 寄存器不随 `rst_n` 清零）」；D5 L3 去掉 `tag=0` tie；V3 增加「在途复位→旧 R 被丢弃→新事务取回自己的响应、R 不堵死」 |
  | F-02 | 高 | 与 ADR-094 §6.1（`kOp*` 仅 MemMapped）/ §6.4（PacketChannel 不合成错误包）冲突；漏 `interconnect-adapter-field-contracts.md` 登记；`opcode_err` 驱动落点未定；`slave_reverse_in` 注释与实现矛盾 | **已修**：D2 改 PacketChannel 原生口径（§6.1 闭集拒收、不适用 §6.4、CPU profile 自有 opcode 编码 0/1/2 不复用 `kOp*`）；adapter 无状态仅映射 + 判定、拒收动作归使用组件；`opcode_err` 须由使用组件 build 后 `<<=` 驱动（不悬空）；补两张登记表与捕获测试名/变异义务（含扩 `parse_test_case_names` 扫描面） |
  | F-03 | 高 | emit CLI 契约无 CI 载体且现有 tb 自动补 `--out rtl_out`；D3 声称三通道 canonical 但示例未用 adapter/ch_stream；mini 未用 `ChFetchUnit` 未披露 | **已修**：D6 钉死 `rtl_emit/cli.h` 三件套 + 缺 `--out` exit 2（禁兜底）+ 新护栏 `scripts/verify_examples_ch_cpu_emit.sh`（含 `--self-test`、ci.yml + guard-reachability 双向登记）；D3 披露 `ChFetchUnit` 适用边界与 mini 仅 D 腿；V4 删除模糊豁免（端到端链路由 CTest 判据承担，示例标量直连须显式标注） |
  | F-04 | 中高 | 「复位向量 `instr_addr==0`」误诊（实际 `kPcReset=0x80000000`）；真根因是 `want = st_idle & addr_match` 无「已发请求」状态位 ⇒ 任意地址 0 永不取指 | **已修**：D4/V3 改为显式 `req_valid`/`primed` 状态位；断言 `instr_addr == 0` 任意时刻（含复位后首取 / `JAL x0,0`）可发起取指 |
  | F-05 | 中 | 选项表缺 PacketChannel vs MemMapped 权衡；§4「可接 L1 Core / L2 适配器」夸大；缺复位/重定向陈旧响应选项行；每指令拍数差 1 拍 | **已修**：§3 增 3 行选项（profile 家族 / 复位陈旧响应 / 表外 opcode 拒收）+ opcode 编码 3 行；§4 收窄为「可接 PacketChannel 点对点链路与未来同 profile fabric；不能直连 12 个 MemMapped L2 适配器」；L2 拍数订正为「fabric 往返 + 4 拍」 |
  | F-06 | 中 | V1 基线无 SHA、保护面漏 `src/**` 等；V3/V4 缺 `len!=0`/`last=0` 拒收与 slave 侧 opcode 判据；V5「精确断言」无锚点且示例有死寄存器；V7 散文；V8 漏护栏；`include/ch-cpu` 不在 R8b 扫描根 | **已修**：V1 填基线 `83380118` + 保护路径扩至 `src/**`、`include/{chlib,core,bundle}/**`；V3/V4 补拒收与错误路径、端到端判据；V5 钉精确期望（固定拍数 `dbg_instret` / store 地址数据 / load-after-store）+ 删死寄存器 + emit smoke 载体；V7 改具体可见判据；V8 补 `verify_product_lines`/`verify_header_self_contained`/`verify_port_naming`；V6 加 R8b 扫描根评估 |

### 两项开放决策（architect 裁定，写进 ADR）

1. **复位陈旧响应** → 方案 B：每事务唯一 tag + 校验 `r_tag`（tag 寄存器不随 `rst_n` 清零）。
   排除 A（drain）：fabric 同时复位时旧响应永不到达 ⇒ 等待死锁；排除 C（集成方静默义务）：转嫁防腐责任。
2. **opcode 命名空间 / 错误口径** → PacketChannel 原生口径（ADR-094 §6.1 闭集拒收，不合成错误应答包）+
   CPU profile 自有编码 0/1/2 登记规范字段表（不复用 `kOp*`，不调用 §6.4，不修订 ADR-094）。

## 修订后增量复核（oracle 第 2 轮）

- **第 2 轮**（只验闭合）：**APPROVE** —— F-01～F-04 全部闭合，修订未引入新 BLOCKER；
  非阻塞观察项 N-01～N-03 已顺手修订：
  - N-01（笔误）：V7 的 `last!=0` → `last!=1`（已改）。
  - N-02（tag 回绕上界）：D4 补「单腿每次未排空中途复位最多遗留 1 笔旧响应，须在 `2^IDW` 回绕前排空；
    首期 `IDW=4` + fabric 反压使该前提不可达；`next_tag` 带上电初值、仅 `!rst_n` 不清零」（已补）。
  - N-03（护栏联动）：D6 补「新增 `verify_examples_ch_cpu_emit.sh` ⇒ 根 AGENTS.md 护栏索引 61→62 + 补行；
    扩 `parse_test_case_names` ⇒ 同步 R3 文案与 self-test 投毒自证」（已补）。

## critic（arch 档 · 第 1 轮）

- **第 1 轮（arch 档）**：**APPROVE_WITH_CONDITIONS**（mergeable: yes · scope_exceeded: false）
  —— 无 BLOCKER；focus 3 项（与既有 ADR 一致性 / 首期契约自洽性 / V1–V8 可机判性）均核验通过。
  - SHOULD_FIX 2 条 + NIT 4 条（均已处置）：
    1. SF-1：Status 行含审稿轮次（过程日志）且「待增量复核」与审稿记录漂移 ⇒ 改为
       `Status: Proposed（待用户签批）`，轮次史只留本审稿文件。
    2. SF-2：D4「标量侧稳定性」不变量无 V3 验收载体 ⇒ V3 补「反压期间 `a_opcode`/`a_addr` 稳定不变」。
    3. NIT：D2 补「各通道字段集 = 括号内 profile 字段 ∪ 强制规范字段」；opcode 写明沿用 canonical 4-bit；
       D3 四象限引用改 ADR-093 D1/D2；V1 补 `grep -r 'include "interconnect/proto/' include/ch-cpu` 机判。
  - 无 BLOCKER ⇒ 不触发复审（预算：critic 1/2 轮已用）。

## 收口

- 四要素：元数据 / 选项对比表（≥3 行）/ 独立「后果 / 代价」章 / Verification（前瞻可勾选 V1–V8）齐。
- 双审完成：oracle（第 1 轮 REJECT → 修订 → 第 2 轮增量 APPROVE）+ critic（第 1 轮 APPROVE_WITH_CONDITIONS，
  无 BLOCKER；SHOULD_FIX/NIT 已逐条处置）。
- Status：Draft → **Proposed**（待用户签批）。
- 关联 change：尚未立项 → 元数据登记 `backlog: ch-cpu-stream-native-2026-12`（立项后回填 AC 映射与指针）。

## 2026-12-19 方向反转（用户二次裁决）后状态

- 用户裁决反转：`include/ch-cpu` **不得调用 `include/cpu` 任何设计**（零 include/零复用）；**全链路 stream**（级间 `ch_stream` + 对外 canonical PacketChannel + 模块间无隐式共享信号）；**核逻辑优先**（RV32I 5-stage + decoder/ALU/regfile/hazard/CSR/exception/mem map + stream 取指/访存；cache/CLINT/译码/外设延后）；仅 1 个最小示例 `ch-riscv-mini`；直接修订 ADR-096。
- ADR-096 已按此裁决重写（D1/D3/D4/§3/§4/V1–V8 重写；D2/D5 保留并调整）。旧「复用 include/cpu 流水线」版实现（工作树：`include/ch-cpu/ch_data_unit.h`/`ch_fetch_unit.h` + 两个 example 复用 `cpu/pipeline/*`）**按新裁决作废，待 builder 按新 ADR 重写**；`ch_cpu_ports.h`/`ch_cpu_adapter.h` 契约仍适用但须按 D2 必改项修正。

### 重写版 oracle 第 1 轮（2026-12-19）

- **第 1 轮**：**REJECT** —— 5 类根因：

| # | 摘要 | 处置 |
|---|---|---|
| 1 | D4 控制面与级间流契约自相矛盾：端口「各一」不成立；trap「最老未提交」与 V4 `!flush` 门控冲突；kill 域未给表；sideband 允许随流阻塞；`valid`→`ready` 成环风险；chlib pipe 无 `rst_n`/`flush` 会复活 token | **已修**：D4 端口清单显式列出（删「各一」简化）；方案 A 精确按序 trap（ID 识别随 token 携带、最老级 MEM/WB entry、`trap > branch_flush > stall`）+ 逐事件真值表 + 被杀 token 写使能组合清 0；只走带外端口；`valid` 不组合依赖 `ready`；自有可 flush 1 深槽、禁 chlib pipe、禁改 chlib；V3/V4 同步 |
| 2 | 半笔写（A 已握手、DW 未握手）复位无契约 ⇒ 死锁或写错地址；tag 论证「fabric 反压」错，丢 `next_tag` 上电初值 / 复位期 `valid=0`；保留版 `ch_cpu_adapter.h` 旧稿残留（Denied 注释 / `opcode_err` 未门控 / slave 拒收无接线 / `kDefaultOpcodeMask` / `bad`↔`status` 未钉死） | **已修**：D4 方案 A（从端同 tag A+DW 齐备才提交、孤儿 A 显式丢弃 + 观测口、V3 用例）；tag 安全性改「单 outstanding + 同腿有序 + 不丢已收请求」+ 补回 `next_tag` 上电初值 / `rst_n=0` 时 `valid=0` / 多次复位累积上界；D2 适配器必改项 5 条 |
| 3 | 必撞红既有护栏：`interconnect_protocol_isolation.py` R3 要求 `proto/<p>/` 目录；`verify_no_duplicate_rv32i_headers.sh` C1b 对 `examples/*/src/` 未登记 marker 判红；官方套件资产/内存布局/分片/超时未闭合、预算登记文件写错为 `.md`；`rv32i-canonical-home` `## Purpose` 也写唯一权威、不随 delta 合并 | **已修**：R3 增核心级 master 类别 + self-test（禁建空 `proto/ch_cpu`）；示例设计头直接放 `examples/ch-riscv-mini/ch_riscv_mini_top.h`（无 `src/`）；V5 改 `.rddf/checks/runtime-budget-registry.tsv` + 官方套件按实测分片（照 `test_rv32i_official_suite.cpp` 先例）+ 跨线镜像资产依赖登记；V1 补 `## Purpose` 归档后手工同步 |
| 4 | IN/OUT 缺实现契约：PC/next-PC/分支解析无归属；store 对齐责任方与从端 RMW 未定义；regfile 写透 / CSR 读写级与单写口仲裁 / 9 CSR 复位与 WARL 表缺失 | **已修**：D3 新增 `ChCpuPc`（EX 解析分支 / JAL/JALR 目标）；store 核内左移对齐 + `mask` 分 `PutFull`/`PutPartial` + 从端 `ch_mem` RMW；WB→ID 写透规则写死；CSR ID 读/WB 写 + 不得静默丢更老写；9 CSR 清单 + 复位/WARL 逐项表（缺表 V3 不过）；复位 PC / `mtvec` / 地址布局 / `tohost` / 存储拓扑钉死 |
| 5 | 零 `include/cpu` 仅一次性 grep、可绕过且无 CI 常驻护栏；`static_assert` 缺编译负例 | **已修**：D1 新增常驻护栏 `scripts/verify_ch_cpu_no_cpu_dep.sh`（剥注释正则 + `.d` 闭包 + `--self-test` + `ci.yml`/`guard-reachability.md` 双向登记，语义厘清：禁 include/链接/整文件复制，允许自有常量）；D2/V2 编译负例 TU ×3（固定诊断 token + 正例对照）；护栏索引 61→63 |
| 6 | 低优先：R6 `SCAN_ROOTS` 与 R8b 发现器是两套面；L5 缺 emit smoke 不跑 lint 的残余风险；`strbe` 写入放大登记 | **已修**：D6/V6 要求显式结论 + 落地；D5 L5 补残余风险与归位优先级；V6 补写入放大登记 |

### 重写版 oracle 第 2 轮（只验闭合）

- **第 2 轮**：**APPROVE** —— 上轮 6 类根因**全部闭合**；修订 diff 无新 BLOCKER；2 处措辞级精度项已并入：
  - **R2-N01**：`ready` gating 作用域订正（仅被杀边界输出 `valid & !kill` 或接收侧 `ready`/装载使能；触发 flush 的较老级自身推进 `ready` 不得被拉低 ⇒ 防活锁）+ V3 补「触发级不停摆」断言。
  - **R2-N02**：`bad` 关系统一为 `bad = (status != Okay)`（PacketChannel payload 无 `corrupt` 字段，仅 MemMapped）。

### 重写版 critic（arch 档 · 第 1 轮）

- **第 1 轮（arch 档）**：**APPROVE_WITH_CONDITIONS**（mergeable: yes · scope_exceeded: false）—— 无 BLOCKER；focus 3 项（与既有 ADR/spec 一致性 / D1/D3/D4 自洽性 / V1–V8 可机判性）均核验通过。SHOULD_FIX 5 条 + NIT 4 条（均已并入 ADR）：
  1. **SF-1**：`verify_ch_cpu_no_cpu_dep.sh` 正则 `[^">]*cpu/` 会误伤合法 `#include "ch-cpu/…"` ⇒ D1/V1 改为锚定路径边界 `(^|[<"/])cpu/` + 豁免 `ch-cpu/` + self-test 加「合法 `ch-cpu/` TU 不误报」正例。
  2. **SF-2**：`trap_flush` kill 域字面枚举「ID/EX/MEM」与「trap entry 在最老未提交级（MEM/WB）」矛盾（trap 在 MEM 时会被自身杀）⇒ D4 真值表改为**严格更年轻于 trap token 所在级**（trap 在 MEM ⇒ IF/ID/EX；在 WB ⇒ IF/ID/EX/MEM）；V3 增加「trap 在 MEM（WB 空）」与「trap 在 WB」两场景分别成例。
  3. **SF-3**：Status 行内嵌审稿轮次过程史且与实际漂移 ⇒ 改为纯 `Status: Proposed（待用户签批）`，轮次史只留本审稿文件。
  4. **SF-4**：`A.mask` 语义未定义 ⇒ D2 补钉死（读全 1；写 = 实际字节道，与 `DW.mask` 等值同源；`PutFull`/`PutPartial` 按该 mask 是否全 1 判定）。
  5. **SF-5**：级间缓冲选项表漏了 chlib `stream_fifo`（自带 `flush`）⇒ §3 补行并写明不采纳理由（`flush` 全量清空、表达不了按 kill 边界逐 token 门控；多槽不必要）。
  - NIT：`branch_flush` kill 域删「EX 中更年轻 token」冗余表述（已改）；示例 slave 拓扑钉死单一平坦 RAM（已改）；`ch_mem` RMW 挂根 `AGENTS.md` T2/T5/T6 时序不变量指针（已改）；`mtval` 注明只取旧线 ISA 语义登记值、不 include 其头（已改）。
  - 无 BLOCKER ⇒ 不触发复审（预算：本轮 critic 1/2 轮已用）。

### D7 口径补全审查（2026-12-19 · 用户切回 architect 补 8 条裁决）

- **背景**：planner 立项时 metis 报 8 条未钉死口径（adapter 放置 / namespace / `next_tag` 初值 / 未对齐访存与 `ma_data` / 错误观测口 / DW-A 对称边界 / 共享 RAM 仲裁 / CSR 未实现地址）；architect 新增 **§2.7 D7（R1–R8）** + §3 选项行 + V2/V3/V4/V5 增补。
- **oracle 第 1 轮**：**REJECT**（4 阻断 + 3 中/低）：
  1. R6 自相矛盾（孤儿 DW「立即丢弃」vs「DW 先于 A 配对」）→ **已修**：1 深 early-DW 暂存槽 + 异 tag A / 非写 A / `rst_n=0` 丢弃 + 单拍观测脉冲 + 复位清空 + 回绕上界；
  2. R1 级间 payload 写错 + 封装层边界二义 → **已修**：分层（`StagePayload` / `PacketChannelPayload` / 顶层封装 = Core + 每腿 adapter，对外平铺标量 I/D 两腿 + `rst_n` + 观测口；slave 在示例 TB/父层）；D3 端到端链路同步；
  3. R5 脉冲相位/假握手死锁/fetch_err 永久冻结/写回语义未钉死 → **已修**：寄存单拍脉冲 `& rst_n`；master 侧拒收本地消费（不等 R、丢配对 DW、`master_forward_ready` 接线）；`fetch_err` 清 `req_addr` 可重发（周期脉冲属 L4）；`data_err` 清 WB `reg_write` 且照常退休计 `minstret`；V2 同步；
  4. R7 机判载体冲突（V3 漏项 × V5 禁固定拍数）→ **已修**：逐拍仲裁入 V3；V5 只保留并发功能断言；R 按腿+接受顺序路由；
  5. R8 `mtval` trap 写 0 偏离旧线 + 非法 funct3 未限定 `OP_SYSTEM` → **已修**：`mtval` trap entry 不改写（2 拍 `mepc`→`mcause`）；`funct3=100` trap、`funct3=000` 按 `imm` 细分（ECALL 11 / EBREAK 3 / WFI NOP / MRET 冻结 / SRET·未定义 trap）；
  6. R3 漏每腿取模 + R4 隐含 `SW==4` → **已修**：每腿 `tag=((n-1) mod 2^IDW)+1`；核与前端 `static_assert(SW==4)`、adapter 保持参数化；V2 编译负例 TU ×4；
  7. V3 结构判据（R1/R2 独立编译探针）+ V4 `MRET`/`SRET` 用例 → **已补**。
- **oracle 第 2 轮（只验闭合）**：**APPROVE** —— 7 条全部实质闭合，无新矛盾；2 处文字订正已并入（`IDW=4` 序列 `1..16,1..`；D2 表外 opcode 段与必改项 ② 对齐 R5 本地消费/寄存脉冲措辞）。
- **D7 措辞订正**：见上；不改变架构结论。
- **D7 critic（arch 档 · 第 2 轮）**：**APPROVE_WITH_CONDITIONS**（mergeable: yes · scope_exceeded: false）—— 无 BLOCKER；核验「与既有 ADR/spec 无新冲突」（R5↔ADR-094 §6.1、R1↔ADR-042 D5/ADR-095 D1、R4↔旧线 load lane/store lane、R8↔`rv32i-privilege`）与 V2–V5 载体齐全。SHOULD_FIX 1 条 + NIT 2 条（已并入 ADR）：
  1. **SF-1**：§3「半笔写复位 B」行整体 ❌ 拒与 R6 采纳 1 深暂存槽冲突 ⇒ 该行补注「D7 R6 部分采纳：拒绝的仅是 A/DW 同拍并发限制；1 深暂存槽按 R6 采纳」。
  2. **NIT**：R2 措辞订正（保留版 `ch_cpu_ports.h`/`ch_cpu_adapter.h` 的 `ch::cpu` 同样按本裁决改名为 `ch::ch_cpu`）；R4 补注 `SH @ addr[1:0]=1` 的沿旧线已知怪癖（V4 增 `SH`/`SB` 判别性用例并登记 PROVENANCE）。
  - 无 BLOCKER ⇒ 不触发复审；ADR 维持 **Accepted**。

## 重写版收口（2026-12-19）

- 四要素：元数据 / 选项对比表（>3 行）/ 独立「后果 / 代价」章 / Verification（前瞻可勾选 V1–V8）齐。
- 双审完成：oracle 第 1 轮 REJECT → 修订 → 第 2 轮增量 APPROVE → R2-N01/N02 并入；critic 第 1 轮 APPROVE_WITH_CONDITIONS（无 BLOCKER）；SHOULD_FIX 5 条 + NIT 4 条全部并入 ADR。
- Status：Draft → Proposed → **Accepted**（用户 2026-12-19 签批：确认方向、批准 ADR-096；下一步切 planner 立项）。
- 关联 change：尚未立项 → 元数据登记 `backlog: ch-cpu-stream-native-2026-12`（立项后回填 AC 映射与指针）。
- 工作树旧方向实现（`include/ch-cpu/ch_data_unit.h`/`ch_fetch_unit.h`、`examples/ch-riscv-*`、`tests/test_ch_cpu.cpp` 及相关登记行）按新 ADR 作废，待 planner 立项后由 builder 清理并重写。

## 2026-12-21 描述性措辞订正（R3 / V3 tag 公式）

- **背景**：实现 `next_tag` / `inflight_tag` 为 `ch_uint<IDW>`（`IDW=4`，初值 1，逐位宽递增）⇒ 实际序列 `1..15, 0, 1..`；ADR 原式 `((n-1) mod 2^IDW) + 1` 数学值域 1..16，第 16 笔会得到 4-bit 不可表示的 16。已归档 change `ch-cpu-stream-native-gap-closure-2026-12` 的 `design.md §4` 与 `include/ch-cpu/AGENTS.md` 已记录实际值域，但 ADR 正文未同步。
- **本次范围**：只订正 D7 R3 bullet 与 V3 句中的公式措辞为 `tag = n mod 2^IDW`（等价 `(((n-1) mod 2^IDW) + 1) mod 2^IDW`；`IDW=4` 序列 `1..15, 0`；0 为合法 tag，由 `active`/`valid` 区分「无在途」）。不改 Status / 决策条目 / 选项对比表 / 后果章 / 其他 Verification 条款；不改代码 / spec。
- **审查域**：`其他审查`（ADR 文档，项目内 `docs/adr`，非治理面）。
- **oracle**：**APPROVE** —— 公式与 4-bit 递增实现一致；与 D4（`rst_n` 不清零 / 复位陈旧响应）、V3 回绕上界（16 值域）、L3（每腿单 outstanding）无新矛盾；属描述性修订，不构成决策变更。低优先观察：`.rddf/checks/interconnect-canonical-fields.md:53` 仍保留旧公式（范围外，另做纯描述同步）。
- **无 BLOCKER ⇒ 不触发 critic 复审**（ADR 行豁免：描述性措辞修订只走 oracle）；ADR 维持 **Accepted**。


## 2026-12-28 治理对齐批复审（oracle 第 6 轮 + critic 第 1 轮）

- **批次**：`adr-092-102-governance-alignment-2026-12`（主审账本 = `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §7–§8）。
- **oracle（arch 档 · 第 6 轮 · 用户 2026-12-28 明确批准）**：判定 **REJECT**（6 BLOCKER B1–B6 + 6 SHOULD_FIX + 文档卫生项）⇒ 已同批处置（账本 §6.2）。
- **critic（arch 档 · 第 1 轮）**：**APPROVE_WITH_CONDITIONS**（`mergeable: yes` · `scope_exceeded: true` · **0 BLOCKER** · 2 SHOULD_FIX（均范围外，登记 backlog）+ 2 NIT）⇒ 判定与处置见账本 §8。
- **本 ADR 本批落笔**：R-1 dated 段（核验口径澄清）+ V1 行尾追加 + N-1 状态标注 + 8 条 checkbox 收口。
