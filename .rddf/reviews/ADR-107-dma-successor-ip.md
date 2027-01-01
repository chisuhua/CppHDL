# 审稿记录 —— ADR-107（DMA 继任 IP `ChDma`）

- **审稿对象**: `docs/adr/ADR-107-dma-successor-ip.md`（+ `docs/adr/ADR-099-...md` 与 `docs/adr/ADR-094-...md` 末尾 ADR-107 dated addendum）
- **审查域**: 其他审查
- **审稿人**: oracle（3 轮：REJECT → 窄范围 REJECT → 增量复核 APPROVE）· critic（待回填）
- **日期**: 2027-01-01
- **意图陈述（送审输入）**: ADR-106 D7 将 DMA 单列；用户 2027-01-01 指示起草 DMA 继任 ADR —— 把现状 `AxiDma`（AXI4 Full 主端数据面 + 裸线控制面）+ `AxiDmaLiteRegs`（AXI4-Lite 4KB 寄存器窗口）合并成单个协议无关 IP `ChDma`（MMIO 从口 `up` + canonical 主端数据面 `down` + 寄存器归本体）；沿用 ADR-106 canonical 骨架 / 寄存器归本体 / 封闭 delta 白名单；行为契约继承 `openspec/specs/axi-dma-boot/spec.md` 并按 canonical 语义统一；不改 `include/axi4/**`；不授权物理淘汰（ADR-094 D1:45 另立退役 ADR）；不解锁目录级退役；SoC 迁移另属后续 change。

## 审查轮次

| 轮 | 审稿人 | 判定 | 说明 |
|---|---|---|---|
| 1 | oracle | **REJECT** | F-1..F-6（事实基线错、D4 未钉死逐相位与 stop/fail 排干、D5 白名单与「预授权」措辞、双面端口模板与 helper、V 判据缺口、addendum 口径） |
| 2 | oracle | **REJECT（窄范围）** | F 主体闭合；残留 N-1（额外拍×stray×V5 三方互斥）、N-2（`up↔SSig` helper 落点与不重复创建冲突）+ 顺手小项 |
| 3 | oracle | **APPROVE** | N-1/N-2 与顺手小项全闭，未引入新矛盾；138 行 ≤250、Draft 合规 |

## 第 1 轮 REJECT 要点（F-1..F-6）与处置

1. **事实基线 / D5 白名单**：STATUS 写旧行为纠正为 `Okay(0)` 不改值（非 DECERR；`axi_dma_lite_regs.h:123,127,144` + `tests/test_axi_dma_lite_regs.cpp:228-229`）；`status_busy = !(is_idle | is_done_st)`；cache 单拍限定「窗口内」（窗口外旁路透传 `len`）；helper 行号改 `ch_riscv_soc_port_wiring.h:157-180,212-228`。D5 改四类互斥：`canonical强制`（`up` 完整错误格式/快照/反压/快照时点）· `本 ADR 签批的缺陷修复 delta`（`CTRL wstrb[0]`、`stop` 排干、`LENGTH` 顶端值无回绕计数）· `等价`（STATUS 写 Okay、CTRL 按态互斥、读整组再写…）· `总线粒度 / canonical 数据面 delta`（单拍请求、内部分组、id 恒 0、写错部分写入、corrupt 判错、协议守卫、读错停发剩余读+排干）——「签批即批准 D5 全部非等价 delta 行」（用户裁决 ⑤）。
2. **D4 逐相位表**：组读相/组写相/完成；`down` 单 outstanding 定义；`stop_pending` 5 条（未拉高新拉/已拉高不撤+payload 保持到握手/已接受读排干至 `last=1`/已握手 `wr_addr` 发完 W 收完 B/结清后回 IDLE；排干期 busy=1；error/irq 回 IDLE 沿置 1、done=0）；错误/协议异常排干收尾；IDLE stray；共享复位域（继承 ADR-099 D6）；计数与地址公式（`src_al`/`dst_al`、`w_total` 31 位、`g=min(...)`、`raddr(k)=src_al+4*k`、`waddr(k)=dst_al+4*k`）。
3. **D1–D3 与骨架接口**：模板独立 `SW` 并静态约束 `==4`；`up` 读写合计单 outstanding + 支持集 + ADR-106 D2 错误格式；窗口公式 `in_window`；`wr_commit` 锁存写目标强制。
4. **D6 / addendum / spec 落点**：实施顺序前置依赖 ADR-106 实施 change；spec 建议新 capability `ch-dev-dma`；ADR-099 addendum 事务契约按 `up`/`down` 分侧、`RegSpec` 限定于 `ChMemMappedRegBlock`、补 D7 继承句；ADR-094 addendum 补「不修改 D1 对类 1/2/3/5 的冻结表述」。helper 授权改为只新增 `down↔MSig`、位置跟随 ADR-106 已落地 `up↔SSig` 所在头（D2/D6 一致，不改 ADR-106）。
5. **V 判据补齐**：V2 负例命名/target 含 `ch_dev`/参数覆盖；V3 补 6 组（up 读写合计互斥 / 非零 id 回显 / 地址锁存 A/B / 1 字短搬运 + `wr_resp_ready=0` ≥64 拍 ⇒ start 副作用恰好 1 次 / 直连 up 非法请求精确响应 / STATUS 反压快照 + rst_n 静默 + valid 不依赖 ready）；V4 在途计数断言；V5 `MAX_BURST_LEN=1/3` 跨组、异常注入、大长度探针；V6 逐相位临界态 + 失败后重启；V7 两拓扑 + `toVerilog` + `verilator --lint-only`；V8 护栏 + `--self-test` + `.d` 非空前置 + `ChDma` 注释纪律 + ≥5 条变异自证 + `verify_test_counts.sh`；V9b 指定 `.rddf/improvement-suggestions.md` 载体 + 前置依赖。

## 第 2 轮定点修补（N-1/N-2 + 顺手项）

- **N-1**：删「额外拍 ⇒ error」；协议异常 = `last!=1`（排空至 `last=1` 再判错）/ `id` 不符 / `resp!=Okay`·`corrupt==1`；无在途 stray 排空丢弃不置 error；全相位 `ready` 确定值；V5 拆 ① `last=0` 后 `last=1` 排干用例 ② IDLE stray 丢弃用例 ③ 非零 id 用例 ④ 非 Okay 含保留码；写错误补「收到第 k 笔错误 `wr_resp` 后不再发第 k+1 笔 `wr_addr`」。
- **N-2**：D2 `up↔SSig` 直接消费 ADR-106 已落地版本（不重复创建/不改位置）；本 ADR 唯一新增授权 `down↔MSig`，落与 `up↔SSig` 相同的头；D6 同步。
- 顺手项：`stop_pending`/`fail` 锁存标志回 IDLE 沿清 + V6 补 `stop`/读错/写错回 IDLE 后重启用例；地址公式拆两式（去斜杠）；D3 删 `brand 例外` + 「`done=1` 的空闲」；V2 删运行期项；V7 补 RAM 窗口在 `WindowBase` 之外 / 直连不新增库 helper / `HANDCRAFTED_DUAL` 条件；V8 补 `verify_test_counts.sh`；D5 `LENGTH` 顶端值计数移入缺陷修复 delta（三项）。

## 第 3 轮增量复核（oracle · APPROVE）

N-1、N-2、顺手小项全闭，无新矛盾；138 行 ≤250；Status Draft、V1–V8/V9a 未预勾合规。收口建议：V9 拆 V9a/V9b 两独立复选框（已拆）；oracle 两条可选润色（stray 相位细化、`last=0` 括注仅限读拍）留 change design。

## critic 审查

- **输入契约**: 7 字段完整（`changes_summary` / `intent` / `focus` / `review_profile: arch` / `diff_or_paths` / `context` / `expected_format`）
- **判定**: **APPROVE** · `profile: arch` · `mergeable: yes` · `scope_exceeded: false`
- **BLOCKER**: 无（按 arch 档四类逐项核查：冲突/备选与取舍/自相矛盾/伪决策 均通过）
- **SHOULD_FIX**: 无
- **NITS（2 条 · 已采纳）**:
  1. D4 stray 措辞收窄为「IDLE 期（在途计数 == 0 且非搬运进行态）」的 stray 丢弃；组内字间隙按相位表 `ready` 驱动（已改）。
  2. D5「下表」改为「D5 下列全部非等价 delta 行（缺陷修复三项 + 总线粒度清单）」，并加「实施 change 冻结 delta 表须逐行回引本 ADR 三组 bullet 编号」（已改）。
- **验证建议（记录）**: 实施 change 写 delta 表时逐条回验事实基线的 `file:line`（以「写 RTL 前」时点 HEAD 为准，防 commit 漂移）；护栏主 + `--self-test` 全绿且先全量构建使 `.d` 非空。

## 收口状态

- [x] 用户签批（V9a · 2027-01-01 · 含「签批即批准 D5 全部非等价 delta 行」+ V10）
- [x] Status 转 Accepted + 两份 addendum 生效标注更新（V9a · 2027-01-01）
- [x] oracle 审查完成（3 轮 · APPROVE）
- [x] critic 审查完成（APPROVE · mergeable: yes · scope_exceeded: false）

## V10（ch-verif 流量发生器驱动场景验收补充）审查补充

用户 2027-01-01 裁决：`ChDma` 场景落 `examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp`（Driver `up` + Responder `down` 同实例）。ADR-107 仍为 Draft，直接新增 V10（随本 ADR 签批生效）。

- **oracle 第 1 轮（V10 增补）**：**REJECT**（F1–F7，同 ADR-106 V10 补充的同一审查会话）：coverage tsv 口径 · CMake/CI `EXPECT`/examples 护栏/锚点 · `@expect-source`/`@observe` 硬规则 · 元数据与生效条件 · DMA 三场景闭集（attach/total_single_outstanding、spy 序列、last 归属、ErrorRule 逐字段非一次性、stop 排干相位）· V10 与 V3–V5/字段契约捕获 glob 边界。
- **修订** → **oracle 第 2 轮（V10 增补）**：**REJECT（窄范围）**：R1/R2/M3/M4（同上）+ M4 的 DMA 措辞两点（spy 事件粒度 10 项为 `rd_req`/`wr_addr` 握手、`wstrb`/`last` 配对 `wr_beat`；沿前握手允许采对端 valid，DUT 证据取 DUT `ch_out`/成交计数；`[src+0, src+4]` 有序向量；`EXPECT` 下界前提）。
- **修订**：按 oracle 给定文本落盘（R1/R2/M3/M4 全部闭合；自检 grep 确认）；V8 中 `verify_ch_verif_coverage.sh`/`ch-verif-coverage.tsv` 已改为随 `__io` 头无条件生效；`verify_test_counts.sh`（仅主）/`verify_example_assertion_quality.sh`（主 + fixtures）自证载体已按真实情况拆分。
- **状态**：随 ADR-107 用户签批（V9a）一起生效（签批即批准 D5 非等价 delta 行 + V10）。
- **critic（V10 增补 · 7 字段契约 · `review_profile: arch`）**：**APPROVE** · `mergeable: yes` · `scope_exceeded: false` · 0 BLOCKER / 0 SHOULD_FIX（DMA 三场景闭集逐位复核：STATUS `0xA`/`0xC`/`0x01` 与 D4 stop 语义一致；`MBL=4, LENGTH=20` 10 项 spy 序列与相位表一致；场景③同时杀两类变异；6 IP 锚点可构造无恒绿）。NITS 2 条（记录不阻断）同 ADR-106。
- **V10 收口**：oracle 2 轮 + critic 1 轮闭合 → **随 ADR-107 V9a 用户签批生效**（签批即批准 D5 非等价 delta 行 + V10）。
- **用户签批（2027-01-01）**：ADR-107 Status → Accepted、V9a 勾选、ADR-094/ADR-099 两段外部 dated addendum 翻「已生效（2027-01-01 · 用户签批 ADR-107 转 Accepted）」；V10 随本签批生效。

## 2027-01-01 元数据回填（关联 change 指针 + V↔A AC 映射）

- **动作**：planner 立项登记后（improvement approved · change 目录已建 2027-01-01 · `proposal.md` 待 builder P0 生成），architect 回填 ADR-107 元数据第 15–16 行：`关联 change` → `openspec/changes/ch-dev-dma-2027-01/`（前置依赖 = `ch-dev-peripherals-2027-01` · D6 三件套）；`AC 映射` → V1→A1 … V8→A8 · V9a→A9a · V9b→A9b · V10→A10（当前载体 = `.rddf/improvements/ch-dev-dma-2027-01.md` `## Acceptance`；P0 派生 `proposal.md` 逐字继承，若另编 AC 号须同批同步）。**无决策变更**；不动 Verification 章 / Status 行 / 决策条目（V9b 保持 `[ ]`）。
- **意图检查点**：意图由调用方给齐（只改同两条 bullet 表述、不改决策）⇒ 未调 metis，直接送 oracle。
- **审查**：oracle（审查域: 其他审查）第 1 轮 **REJECT**（与 ADR-106 同一审查会话 · 两处措辞落点）→ 按建议文本逐字替换 → 同会话复核 **APPROVE**。按 `build.md` §审查配对「Accepted ADR 描述性措辞修订」豁免 ⇒ 免 critic。
- **自检**：`grep` 元数据行各恰 2 条且无 `backlog:` · `grep -c '^- \[x\] \*\*V'` = 1（V9a）· `verify_docs_links.sh` PASS。
