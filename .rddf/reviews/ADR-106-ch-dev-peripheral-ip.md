# 审稿记录 —— ADR-106（外设 IP 迁入 `include/ch-dev`）

- **审稿对象**: `docs/adr/ADR-106-ch-dev-peripheral-ip.md`（+ `docs/adr/ADR-099-...md` 与 `docs/adr/ADR-094-...md` 末尾 dated addendum）
- **审查域**: 其他审查
- **审稿人**: oracle（3 轮：REJECT → 窄范围 REJECT → 增量复核 APPROVE）· critic（待补）
- **日期**: 2027-01-01
- **意图陈述（送审输入）**: 6 个 AXI4-Lite 外设（gpio/uart/timer/pwm/i2c/spi）迁入 `include/ch-dev/peripherals/`，以 canonical 从端 `up`（`MemMappedMasterPorts<AW,IDW,DW,SW>`）+ 根级 `rst_n` 驱动；寄存器与功能逻辑同属一个 IP 组件（一个 IP = 一个组件 = 一个 MMIO 窗口）；共享 canonical 从端骨架 + 各 IP 自持寄存器表；DMA 单列；`include/axi4/**` 零 diff；不改三份主 spec；不解锁目录级退役；ADR 四要素齐、≤250 行。用户裁决：Timer 修复（enable 门控 + TIMEOUT 可清）、I2C 路线 A（对齐旧实际行为 + 登记引擎缺口 + 删未读 `_in` 引脚）、SPI `CTRL.START` 触发 + 修复活 `wdata` 取样、维持 ADR-094 D1:45（不豁免另立退役 ADR）。

## 审查轮次

| 轮 | 审稿人 | 判定 | 说明 |
|---|---|---|---|
| 1 | oracle | **REJECT** | 7 条根因（见下） |
| 2 | oracle | **REJECT（窄范围）** | 上轮 7 条中 ⑤⑦ 完全闭合、①③④⑥ 主体闭合；残留 P1（`wr_commit` 锁存写目标 + V3 地址锁存用例）、P2（`CLR_RX` busy 白名单歧义）、P3（V9 `IDW≠1` 与 Axi4LiteAdapter 混写） |
| 3 | oracle | **APPROVE** | P1a/P1b/P2/P3 + 3 项顺手订正全部闭合，无残留 BLOCKER；无需再改 ADR 正文 |

## 第 1 轮 REJECT 根因（7 条）与处置

1. **D5/V4 无封闭白名单 + 事实基线错** → §1.2 事实 ③④⑤⑥⑦ 按实测重写（spec 管辖纠正为 `dual-backend-test-coverage` + spec↔code DECERR 漂移登记；旧读恒 `OKAY`、低位截断别名、`SlaveErr→AXI SLVERR=2` 映射、I2C 死 FSM、SPI 活 `wdata`、UART `wstrb`、Timer 无 `enable` 门控等逐条带 `file:line`）；D5 改为**事前冻结的语义表 + delta 表**：`canonical强制` 封闭集 + `预授权缺陷修复` 逐条点名封闭集（UART/SPI/Timer/I2C/PWM）；白名单外 ⇒ 判红须用户裁决 + dated addendum；V4 写「写 RTL 前冻结并评审 / 未标 delta = 与旧代码实际行为一致」。
2. **D3/D6 值通道悬空** → D3 钉死：骨架不持业务寄存器存储；IP 持全部业务 `ch_reg` 与每寄存器唯一 `next`；值通道 `rd_hit`/`wr_hit`/`rd_data_in` + 一次性事件 `rd_accept`（合法读握手拍，附 offset）、`wr_commit`（合法写末拍提交拍，附锁存写目标）+ `wr_data_raw`/`wstrb`/`byte_mask`；读快照/读清在 `rd_accept` 拍（替代旧 R 完成读清 / 活 `arvalid` 读清）、set-over-clear、反压期新事件不丢；写副作用只接 `wr_commit` 脉冲、严禁接 `wr_resp_valid` 电平；`wstrb==0` 不触发；D6 加「写副作用恰好一次（计数器 `==1`）」+「RW 覆盖寄存器逐寄存器优先级公式」。
3. **能力清单与代码错配 + 逐 IP 怪癖** → D3 改「机制词汇表（非每 IP 必备）」，W1C 等通用机制由专用最小协议夹具覆盖，真实 IP 只覆盖自身语义表实际条目；D5 逐 IP 裁决落地（Timer 修复；I2C 路线 A + 删死 `_in` + 缺口登记且不构成完整功能继任；SPI `CTRL.START` + `TX_DATA` 寄存器源 + `START`/`CLR_RX` 写触发读回 0 + `START` busy 忽略（`CLR_RX` 保持旧 busy 行为）+ `DATA_WIDTH∈{8,32}`；PWM 无新增 delta / 写优先 / `NUM_CHANNELS==4`；全 IP 读回宽度口径；`COUNTER_WIDTH==32`）。
4. **D2/D7 装配拓扑与错误边界** → D2 钉死 `up` 地址 = 绝对字节地址、`MemMappedCore` 下游 `SSig` 挂接点（`MemMappedFabric` 协议端口不能直插）、库层纯 `SSig ↔ MemMappedMasterPorts` helper（禁消费者 include `examples/**` helper）；设备对到达 `up` 的任何非法请求一律回保持型 `SlaveErr`，绝不 `DecErr`、绝不靠 `ready=0` 拒收；V9 新增装配级双后端判据。
5. **D4 双 FSM** → 选项 #2b：骨架从 RegBlock 协议部分抽出共用；`ChMemMappedRegBlock` 内部委托同一骨架，公开模板签名/端口/观测行为全部不变（`test_ch_dev` + `ch-memmapped-device` 为 golden）；V6 改为收敛判据。
6. **V1–V8 恒绿/漏登** → V1 封闭端口清单 + 无 RegBlock 类型名 + 端口具名 + 编译守卫固定 token + 负例 TU + 正例对照（`STRICT_STATIC_ASSERT`）+ `offset+4<=WindowSize` + 类作用域 `static_assert`；V2 测试命名 `test_ch_dev_periph*` / `compile_fail/ch_dev_periph_*` / target 含 `ch_dev`（或扩脚本）+ `.d` 非空；V3 补齐错误响应反压保持、读错拍数、写排空、反压副作用 `==1`、跨拍反压不丢、`rst_n` 逃生、**地址锁存判别**、波形级手推断言、变异自证清单；V7 改为闭合登记清单（含 input-port-required-registry / example_only / port_naming / address-map-sites / agents_size / header_self_contained+odr / field_contracts 扫描 glob + 变异 / OpenSpec ADDED + Purpose 手工更新等）；V8 拆 V8a/V8b 并补用户签批。
7. **两份 addendum** → ADR-094 addendum 改为真·无决策变更：删伪引文、逐字引 D1:45「后续是否淘汰旧实现另立 ADR」、明确只指定继任路线 / 不授权物理淘汰 / 不加 `[[deprecated]]` / 不改公开弃用行；两段均加生效条件（随 ADR-106 用户签批并转 Accepted 生效，之前不生效，被否决则撤除）；ADR-099 addendum 保留「首期交付 2 组件」历史事实 + RegBlock 公开契约不变（内部委托骨架）+ D7 适用条款继续有效。

## 第 2 轮定点修补（P1–P3 + 顺手项）

- **P1a** D3 值通道句改正方向并补「`wr_commit` 附 `wr_offset_latched` / `wr_sel_latched`，写更新目标 MUST 取该锁存目标」。
- **P1b** V3 补地址锁存判别（`wr_addr` 握手后改写活 `up.wr_addr_addr` 为 B ⇒ 写入仍落锁存 A；读侧同理）。
- **P2** D5 SPI 拆写：`START` 写触发读回 0、busy 忽略；`CLR_RX` 保持旧 busy 行为（不门控、照常清）；UART 部分 `wstrb` 语义指向事前语义表。D6 与之一致。
- **P3** V9 拆两条腿：AXI 响应码判据在 `IDW=1` `Axi4LiteAdapter` ingress 链路；另在 `IDW≠1` `MemMappedCore` 上用同 `IDW` canonical 信号验 `rd_beat_id`/`wr_resp_id` 回显。
- 顺手项：D1 补旧功能模板参数（`NUM_GPIOS`/`UART_BIT_PERIOD`/`PRESCALE_WIDTH`/`BAUD_WIDTH`）名称默认值生效语义沿用旧头 + 类作用域 `static_assert`；事实 ⑤ 读回宽度表述收窄对齐代码。

## 第 3 轮增量复核（oracle · APPROVE）

P1a/P1b/P2/P3 与 3 项顺手订正全部闭合，无残留 BLOCKER；未引入新矛盾/未扩范围/未改用户裁决 ④–⑦。两条落笔提醒（不要求改 ADR）：
- `wr_commit` 的 `wr_offset_latched` / `wr_sel_latched` 二选一，design 选定后在骨架与 6 个 IP 统一；
- `rd_data_in` 在 `rd_accept` 拍须对应当拍受理读偏移；事前语义表把 UART 部分 `wstrb` 公式与各寄存器同拍优先级写成唯一表达式。

## critic 审查

- **输入契约**: 7 字段完整（`changes_summary` / `intent` / `focus` / `review_profile: arch` / `diff_or_paths` / `context` / `expected_format`）
- **判定**: **APPROVE** · `profile: arch` · `mergeable: yes` · `scope_exceeded: false`
- **BLOCKER**: 无（按 arch 档四类逐项核查：冲突/备选与取舍/自相矛盾/伪决策 均通过）
- **SHOULD_FIX**: 无
- **NITS（2 条 · 已采纳）**:
  1. D2 装配拓扑理由措辞：`up` 不能直插 Core 下游 `SSig` 的真因是 **ports bundle vs signals 视图（`canonical::MemMappedSlaveSignals`）形态差异**，非「`SSig` 是协议端口」；已改。
  2. D5 I2C 条目补半句「MMIO 语义对齐旧实际行为」，使条目自足；已补。
- **验证建议（记录）**: 实施期按 V4 复核 §1.2 事实的 `file:line`；D2 helper 落点二选一后跑 `verify_ch_dev_no_forbidden_dep.sh` + `verify_interconnect_protocol_isolation.sh`（主 + `--self-test`）；V9 `IDW≠1` 回显与 `Axi4LiteAdapter` `ID_W=1` 主张实施期实测；addendum 生效标注列入实施 change 登记面勾验。

## 收口状态

- [x] 用户签批（V8a · 2027-01-01）
- [x] Status 转 Accepted + 两段 addendum 生效标注更新（V8a · 2027-01-01）
- [x] oracle 审查完成（3 轮 · APPROVE）
- [x] critic 审查完成（APPROVE · mergeable: yes · scope_exceeded: false）

## V10（ch-verif 流量发生器驱动场景验收补充）审查补充

用户 2027-01-01 追加裁决：6 个新 IP 每个 ≥1 条 ch-verif 驱动业务场景（`examples/ch-dev/tests/test_ch_verif_*_scenario.cpp`）。经 dated addendum 增补 V10（不改 D1–D7 / V1–V9 判据体；附表「生效条件：随用户签批生效」）。

- **oracle 第 1 轮（V10 增补）**：**REJECT**（F1–F7）：coverage tsv 口径（kind=baseline 禁 covered / K2/K4/K5 / excluded 全成员）· CMake/双后端/CI `EXPECT`/`CH4_ANCHOR`/`EXAMPLES_TEST_SOURCES` 锚点 · `@expect-source` 取值与宏体内位置 / V2 target 命名作用域 / V3 单测禁 ch-verif · ADR-106 addendum 生效状态自相矛盾（正文已无条件下写 V10）· 6 IP 可构造性（未映射偏移非 RO/非窗口外；I2C 路线 A 特化；`uart_rx=1`/`spi_miso`/`CTRL=0x3`；Timer 先停用再 W1C）· DMA 同实例场景闭集（attach/total_single_outstanding、spy、last 归属、ErrorRule 逐字段非一次性）· V10 与 V3–V5/字段契约捕获 glob 边界。
- **修订** → **oracle 第 2 轮（V10 增补）**：**REJECT（窄范围）**：R1（`ChGpio` 全零恒绿口：需钉非零写值 `0x5A`/`0x0F`/`INTERRUPT` 写 `1` → `irq` `0→1`）· R2（`ch-verif-coverage.tsv` K2 义务跟 `__io` 头无条件生效，不得挂「V10 生效时」标签）· M3（`verify_test_counts.sh` / `verify_example_assertion_quality.sh` 无 `--self-test` 分支，按真实自证载体写：后者主 + `verify_assertion_quality_fixtures.sh`）· M4（DMA spy 事件粒度 = `rd_req`/`wr_addr` 握手 10 项、`wstrb`/`last` 用配对 `wr_beat` 记录；沿前握手判定允许采对端 valid；`[src+0, src+4]` 有序向量；`EXPECT` 下界前提）。
- **修订**：R1/R2/M3/M4 + 低项（`pwm_out_0..3` 展开为字面名禁省略号）按 oracle 给定文本逐条落盘 —— oracle 明示「核对完即可直接提请用户签批 ADR-106 文末 V10 addendum，不必再排一轮完整复审」；自检 grep 已确认（无「V10 生效时」残留、ChGpio 含 `0x5A`/`0x0F`、`--self-test` 不再误挂 test_counts/assertion_quality）。
- **待用户签批**：ADR-106 文末 V10 addendum（签批后把「生效条件」翻为「已生效（2027-01-01 · 用户签批本 addendum）」并去除正文三处临时条件注）。
- **critic（V10 增补 · 7 字段契约 · `review_profile: arch`）**：**APPROVE** · `mergeable: yes` · `scope_exceeded: false` · 0 BLOCKER / 0 SHOULD_FIX。NITS（2 条 · 记录不阻断）：① ADR-107 V10 场景②「独立宏块避免 rules_ 跨场景残留」理由措辞（真实收益 = 同块共享 Responder 时 rules_ 累积的防呆；宏展开本就每半新建实例）；② 错误路径「非 RO 偏移」被「不在寄存器偏移集内」包含（冗余提示无害）。验证建议：`__io` 头落地批先跑 `verify_ch_verif_coverage.sh --self-test`，再验证「只合头不合 tsv 行」判红（K2 双向）；CI `EXPECT` 下界本地 `ctest -V` 复跑核对无 WARN-skip 且每宏体恰 1 次 `mark_verilator_ran()`；K4 载体真实性（归一后子串命中）核对。
- **V10 增补收口**：oracle 2 轮 + critic 1 轮闭合 → **待用户签批 ADR-106 文末 V10 addendum**（签批后翻「已生效」并去除正文三处临时条件注）。
- **用户签批（2027-01-01）**：V10 addendum 已生效（「生效状态：已生效（2027-01-01 · 用户签批本 addendum）」；正文三处临时条件注已去除；V8a 注记已更新）。

## 2027-01-01 元数据回填（关联 change 指针 + V↔A AC 映射）

- **动作**：planner 立项登记后（improvement approved · change 目录已建 2027-01-01 · `proposal.md` 待 builder P0 生成），architect 回填 ADR-106 元数据第 15–16 行：`关联 change` → `openspec/changes/ch-dev-peripherals-2027-01/`；`AC 映射` → V1→A1 … V8a→A8a · V8b→A8b · V9→A9 · V10→A10（当前载体 = `.rddf/improvements/ch-dev-peripherals-2027-01.md` `## Acceptance`；P0 派生 `proposal.md` 逐字继承，若另编 AC 号须同批同步）。**无决策变更**；不动 Verification 章 / Status 行 / 决策条目（V8b 保持 `[ ]`）。
- **意图检查点**：意图由调用方给齐（只改同两条 bullet 表述、不改决策）⇒ 未调 metis，直接送 oracle。
- **审查**：oracle（审查域: 其他审查）第 1 轮 **REJECT**（仅两处措辞落点：Acceptance 当前载体归属变更目录 / ADR-107 前置措辞混入计数基线）→ 按建议文本逐字替换 → 同会话复核 **APPROVE**。按 `build.md` §审查配对「Accepted ADR 描述性措辞修订」豁免（只改同一条 bullet 表述 · 不增删 bullet · 不动表格/章节标题/决策条目/选项对比表/后果章/Verification 章/Status 行）⇒ 免 critic。
- **自检**：`grep` 元数据行各恰 2 条且无 `backlog:` · `grep -c '^- \[x\] \*\*V'` = 1（V8a）· `verify_docs_links.sh` PASS。

## 2027-01-01 · V9 装配级链路两腿载体分离与 V2 命名口径澄清（dated addendum · 用户裁决）

- **意图检查点**：用户 2027-01-01 裁决「选路径 c」（V9 拆两腿：`IDW≠1` 腿留 `tests/`，AXI 腿移 `examples/`）；意图由用户给定（要解决的问题 = ADR-106 V9 AXI 腿必然 include `interconnect/proto/**` vs ADR-099 D7 ⑥ 护栏 C1/C3 红线；范围边界 = 只澄清 V9 载体落点与 V2 命名口径，不改 D1–D7 / V1–V9 判据体 / 护栏脚本 / ADR-099）⇒ 未调 metis，直接送 oracle。
- **oracle 第 1 轮（审查域: 其他审查）**：**`判定: APPROVE`**（4 段式：根因 / 建议 / 已排除的替代方案 / 下一步）。无 BLOCKER；实施期约束（建议，已并入 addendum）：腿二约束是传递闭包零禁项（含间接闭包）；CMake 须同名 `add_test`；`kErr` 窗口断言待实施补齐（当前工作区 Map2 无 kErr 窗口）；新 examples 文件不得引用 ch-verif（白名单 ④）；CH4_ANCHOR 下界按静态计数；字段契约捕获面仍只取 tests/ glob。已排除方案：路径 a（护栏豁免，违背主 spec `ch-memmapped-device` MUST 报红场景）· 路径 b（两腿全搬 examples，churn 更大）· 选项 d（留 tests/ 改名躲 glob，违背 V2 命名约束与 D7 ⑥ 口径）· 去 AXI 腿（违反用户裁决）。
- **critic（7 字段契约 · `review_profile: arch`）**：**APPROVE_WITH_CONDITIONS** · `mergeable: yes` · `scope_exceeded: false` · 0 BLOCKER。
  - SHOULD_FIX（3）：① 腿二需 `MemMappedCore`（`interconnect/core/mem_mapped_core.h`）—— 既不在 ADR-099 D4 允许清单也不在 D7 ⑥ 禁用集，须裁决依赖口径；② 登记面增量未点名 change 文档同步（design.md V9 判据映射行 / tasks.md Task 11）；③ §4 回滚路径枚举未含本轮 addendum。
  - NITS（3）：腿二 include 面边界（`l2_err_gate.h` 归腿一）；V8a 勾选项未随新 addendum 更新（记录）；共享 `rst_n` / emit·lint 判据归腿一（与 V9 原文总量守恒一致）。
  - 验证建议：拆分后跑 `verify_ch_dev_no_forbidden_dep.sh`（主 + `--self-test`）、`verify_dual_backend_parity.sh`、`verify_ch_verif_oracle_whitelist.sh`、`verify_example_test_wiring.sh`、`verify_example_assertion_quality.sh`；腿二 `.d` 闭包实证不含 `interconnect/proto/`。
- **处置（SHOULD_FIX 逐条）**：① → addendum 腿二 bullet 补 include 面边界 + `interconnect/core/**` / `l2_err_gate.h` 依赖口径（D4「只可依赖」列举按库头 `include/ch-dev/**` 口径；测试载体不受该列举约束，依赖边界由 D7 ⑥ 禁用集判）；② → 登记面增量 bullet 补「实施 change 同批同步 design.md 判据映射 V9 行与 tasks.md Task 11」；③ → §4 回滚路径补本轮 addendum 入枚举（+「载体回退单文件需重走裁决」）。NIT ① 已并入腿二 bullet；NIT ②/③ 记录不修（与 V9 原文一致，无矛盾）。
- **生效状态**：ADR-106 文末 dated addendum 已生效（2027-01-01 · 用户裁决「选路径 c」）；Status 维持 Accepted；不改 ADR-099 / 护栏脚本 / spec。
- **复核命令**：`git diff docs/adr/ADR-106-ch-dev-peripheral-ip.md` · `bash scripts/verify_docs_links.sh`。
