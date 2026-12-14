# stream-soc-integration-gates —— 逐 IP 增量验收的**门定义**（机器可读 + 人读）
#
# 载体 = 提案 `stream-soc-integration-gate-2026-12` 的 **P1 四件事 ①**（AC ⑩）⇒ ⇒
# **本文件 MUST 被创建**（否则 §Capabilities 的落点指向一个「没人建的文件」）。
#
# ⚠️ **机器可读段**（`scripts/select_integration_gates.sh` 读它 ⇒ ⇒ **单一真相**）：
#    · `GATE:` 行 = 一个门 + 它的**命令**
#    · `RULE:` 行 = 一条**变更面 → 必跑门集合**的规则
#      （`PATH` = 路径规则 · `DOCS` = 文档面豁免 · `CONTENT` = **内容级**规则 ⇒ 见下）
# ⚠️ **改门 = 改本文件**（⇒ ⇒ 分类器与文档不会漂）。
#
# ── 门定义（GATE）─────────────────────────────────────────────────────
# GATE: G1	bash scripts/verify_dual_backend_parity.sh
# GATE: G2	ctest --test-dir build -R 'test_stream_full_diff|test_full_soc'
# GATE: G3a	bash scripts/verify_examples_rtl_sim.sh
# GATE: G3b	bash scripts/verify_examples_rtl_sim.sh
# GATE: G3c	bash scripts/verify_hierarchical_rtl.sh
# EVIDENCE: HEAD sha | verify_examples_rtl_sim.sh rc | verify_hierarchical_rtl.sh rc | 两形态 RESULT | 端口表判定 | ⑧′ | ⑩ | git status --porcelain 为空
# GATE: G4	ctest --test-dir build -L base
#
# ⚠️ **G1 = 引用既有护栏**（不是新口径）· **G2 = 既有 SoC 级等式** ·
# ⚠️ **G3a / G3b 都落在同一个脚本**（G3a = 静态面 · G3b = 编译级）⇒ ⇒ **G3b 的成本闸门** =
#   「只在改跨层形态 / 改共享发射层时跑」⇒ ⇒ 日常增量只跑 G3a（秒级）⇒ ⇒ 门才守得住。
#
# ── 变更面 → 必跑门（RULE）─────────────────────────────────────────────
# ⚠️ **两条通道**（`--name-only` **结构性看不见内容级判据** ⇒ ⇒ 必须两条都跑）：
#   · **通道 A · PATH**：改了什么**路径**
#   · **通道 B · CONTENT**：diff 里**新增/删除**了 `ch_in` / `ch_out` /
#     `CH_HIERARCHY_LAYER` / `ch_mem` ⇒ ⇒ **跨层连接形态**变了
#     ⚠️ **作用面 = `include/**` + `examples/**`**（**声明端口的地方**）⇒ ⇒ 「改个测试 /
#       改个脚本」**不**触发编译级门 ⇒ ⇒ **门才守得住**；且**不扫本文件自身**
#       （它文本里就写着 `ch_in<` ⇒ ⇒ 否则**自触发**）。
# RULE: PATH	src/hierarchy_analysis.cpp	src/hierarchy_verilog.cpp	src/codegen_verilog.cpp	G3a	G3b	G3c	G4
# RULE: PATH	include/axi4/	include/chlib/	examples/	G1	G2
# RULE: PATH	.rddf/checks/	G3a
# RULE: DOCS	**/*.md	docs/	.rddf/	—
# RULE: CONTENT	ch_in<	ch_out<	CH_HIERARCHY_LAYER	ch_mem<	G1	G2	G3a	G3b
#
# ⚠️ **规则语义**：
#   · 规则之间取**并集**（⇒ 一次改动命中多条 ⇒ 必跑门取并集）⇒ ⇒ **fail-closed**：
#     **未命中任何规则** ⇒ ⇒ **全量**（G1 G2 G3a G3b G4）。
#   · `DOCS` 规则 = **文档面豁免**：**只**改文档（`*.md` / `docs/**` / `.rddf/**`，
#     但 `.rddf/checks/*.tsv` 的**数据行**除外 ⇒ 那条由 `PATH .rddf/checks/` 命中 ⇒ G3a）
#     ⇒ ⇒ **无门**（⇒ 否则门第一天就对本提案自己的提交要求全量 ⇒ ⇒ 噪音 ⇒ ⇒ 被绕过）。
#   · `CONTENT` 规则 = **内容级**：只看 diff 的 `+` / `-` 行 ⇒ ⇒ 与 PATH 通道**互补**。
#
# ── N/A 规则（每条必带 `reason` + `return_condition`）────────────────────
# ⚠️ **载体 = `.rddf/checks/stream-ip-inventory.tsv` 的 `reason` + `return_condition` 两列**
#    （⇒ 列守恒由 `scripts/verify_examples_rtl_sim.sh` 的 **⑪** 判）。
# N/A: interface_not_whitelisted	接口类型 ∈ 白名单外（`ch_mem`/`ch_reg`/bundle/`ch_stream`/`inout`）⇒ ⇒ 发射器**响亮拒绝**（`ok=false`）⇒ ⇒ G3 N/A + 登记 + 回填条件：接口类型回到白名单 ⇒ ⇒ 重跑 G3
# N/A: all_inline_product	全 inline（产品退化为 hier ≡ flat 逐字节）⇒ ⇒ G3 子项 N/A（**端口表仍要**）⇒ ⇒ 回填条件：该产品被登记为 `kind=hier` ⇒ ⇒ 重跑 G3
# N/A: cross_module_ch_mem	持 `ch_mem` 的 IP 且跨模块访问（R5 拒绝）⇒ ⇒ G3 N/A（**root 持 `ch_mem` 合法 ⇒ 不在此列**）⇒ ⇒ 回填条件：改为同 module 访问 ⇒ ⇒ 重跑 G3
# N/A: no_independent_soc_layer	无独立 SoC 层（IP 自身即根）⇒ ⇒ **仅 G2** N/A（**G3 不可随之 N/A**：它仍有 `a1_exposure=yes`）⇒ ⇒ 回填条件：有独立 SoC 层 ⇒ ⇒ 重跑 G2
# N/A: no_a1_exposure	`a1_exposure=no`（该挂载点不落在「layered 输出 → inline 输入」面）⇒ ⇒ **仅集合差/驱动守恒** N/A（**端口表仍要**）⇒ ⇒ 回填条件：`a1_exposure` 变 `yes` ⇒ ⇒ 重跑集合差
#
# ── 人读版（命令速查）────────────────────────────────────────────────
# · G1（IP 级 · 引用既有护栏 + `DUAL_BACKEND_PARITY_*` 锚点守恒）
# · G2（装配级 · SoC 级终值等式 · `RESULT: checks=N fails=0`）
# · G3a（产物面 · **静态** · 端口表 + 驱动守恒 + (LHS,RHS) 集合差 + 产品级 **UNDRIVEN** 门）
# · G3b（产物面 · **两形态 TB 跑** · 编译级 ⇒ 只在改跨层形态 / 改共享发射层时跑）
# · G4（存量零回归 · 共享发射层被触碰时）
#
# ⚠️ **本文件不改变任何已签批 ADR** ⇒ ⇒ 「层次化形态升为**交付硬门**」属**决策**
#    ⇒ ⇒ **待用户 / architect 批准**（未批准前不得写成既成事实 ⇒ ⇒ 见提案的 P2）。
#
# ═══════════════════════════════════════════════════════════════════════
# ★ **实现记录（2026-12-13 · builder · P1 四件事）**
# ═══════════════════════════════════════════════════════════════════════
# ① **产品级零驱动门** ⇒ 落 `scripts/verify_examples_rtl_sim.sh` 的 **⑩**（+ ⑩-a 探针）
#    · ⑩-a **flag 语义探针**（每次调用自证 · `scripts/lib/rtl_undriven_check.py --probe`）
#      ⚠️ **实测（2026-12-13 · verilator 5.048）**：`-Wwarn-UNDRIVEN` **报** UNDRIVEN
#      （默认「告警即致命」⇒ rc=1）· `-Werror-UNDRIVEN` **抑制**该告警（既不报也不改 rc）
#      ⇒ ⇒ **用它做的门恒绿 ⇒ 禁用** ⇒ ⇒ 判据 MUST **扫日志**（`-Wno-fatal` 后 rc 不可用）。
#      ⇒ ⇒ ⚠️ **提案的「口径纪律 ①」写成了 `-Werror-UNDRIVEN` ⇒ 是反的** ⇒ ⇒ **需 planner 订正**。
#    · ⑩-b **`lint_off UNDRIVEN` 禁令**（产物文本层 ⇒ 加一行注释即可让门永久绿 ⇒ ⇒ 必判红）
#    · ⑩-c **零驱动门** = 实测未驱动信号集合 **== 基线**（`.rddf/checks/rtl-undriven-baseline.tsv`
#      · **双向等式** ⇒ 新增即红 · 失效也红）
#      ⇒ ⚠️ **基线为何必要**（实测）：全 SoC 的**源记忆体**（`ch_mem src_mem` · 程序镜像靠
#      构造期初值装载 ⇒ **按设计只读**）⇒ ⇒ verilator 报它未驱动 ⇒ ⇒ 合法例外 ⇒ 登记。
#      ⇒ ⇒ **存量基线 = 6 个 `kind ∈ {hier, soc}` 产物中 2 个各 1 条 `top_src_mem`**（其余 0 条）。
# ② **结构 fixture 补「多消费者扇出」** ⇒ 落 `tests/test_hierarchy_verilog.cpp`
#    （同一成层输出驱动**两个**父侧 inline `ch_in` ⇒ 各**恰好一个**驱动 ⇒ 扇出**同一根**网
#    ⇒ ADR-066 决策 ⑤）⇒ **19 断言**。
# ③ **挂载点清单 schema 收口** ⇒ `.rddf/checks/stream-ip-inventory.tsv` **10 列**
#    （加 `reason` + `return_condition`）⇒ 列守恒落 **⑪**（`scripts/lib/stream_ip_inventory_check.py`）：
#    ① 列声明 == 数据列数 ② `n/a` 带 `reason` + `return_condition` ③ `verified=todo` 带
#    `return_condition`（**实测 6 行 todo ⇒ 「人口为零」尚未被核**）④ `a1_exposure=yes` 的 unit
#    MUST 在期望源清单里有登记行。
# ④ **成本闸门机械分类器** ⇒ `scripts/select_integration_gates.sh --diff-base <ref>`
#    （两条通道 · fail-closed · docs-only 豁免 · `--self-test` 6 项）。
#
# ⚠️ **RHS 口径统一（B21）**：结构 fixture 比较的是**原始 RHS 子串** · 而「叶网标识符集合」
#   是脚本侧的规范化 ⇒ ⇒ **A1 形态下两者等价**（RHS 恒为**单个叶网** = 父侧落点网）
#   ⇒ ⇒ 故 fixture 的「已落」**等于**新判据的「已落」；⚠️ 若将来出现**表达式** RHS
#   （`assign x = a & b;`）⇒ ⇒ 两侧口径会分叉 ⇒ ⇒ 届时 MUST 同步。
#
# ⚠️ **A1 形态的直投毒（AC ④）· 两条证据**：
#   · **产物级**（自检投毒 24 · 永久）⇒ 删掉一条「驱动父侧 inline 输入」的 `assign`
#     ⇒ ⇒ 该输入零驱动 ⇒ ⇒ 新门（⑩）**必红**（实测：1 个未登记的未驱动信号）。
#   · **源码级**（一次性复算 · 非 CI）⇒ 逐条关掉抑制段豁免的**三条条件**（`type_input` 判定 ·
#     `landing_by_driver` 命中 · 落点网名相等）⇒ ⇒ **重建**（`cmake --build build --target
#     tb_stream_riscv_mini test_hierarchy_verilog`）⇒ ⇒ 重新发射 mini 层次化产物 ⇒ ⇒
#     跑 `verilator --lint-only --top-module top -Wno-fatal -Wwarn-UNDRIVEN` ⇒ ⇒
#     期望 **出现 UNDRIVEN**（= 门抓得住 A1 那一类）⇒ ⇒ **还原 + 全量重建** ⇒ 复绿。
#     ⇒ 复算命令见提案 `stream-soc-integration-gate-2026-12` 的 §Acceptance ⑥。

# ═══════════════════════════════════════════════════════════════════════
# ★ **责任矩阵（2026-12-14 · 用户拍板 · P3-③）**
# ═══════════════════════════════════════════════════════════════════════
# 三要素（全部门统一）：
#   · 触发时机 = **归档前**（change 归档之前必跑；与 `EVIDENCE:` 行同义）
#   · 执行者   = **verifier**（不是改动作者，也不是 CI）
#   · 拒收口径 = **评审门**（缺证据 / 证据不符 ⇒ verifier 在验收评审时拒收 ⇒
#                **不是**机器硬门 ⇒ 无自动 block，判定归 verifier）
#
# | 门 | 命令（单一真相见上 GATE 行） | 何时必跑（成本闸门） | 执行者 | 交 verifier 的证据 | 缺证据 |
# |----|------------------------------|----------------------|--------|--------------------|--------|
# | G1 | verify_dual_backend_parity.sh | 命中 RULE（含 CONTENT 端口形态） | verifier | rc + 两锚点守恒 | 评审拒收 |
# | G2 | ctest -R 'test_stream_full_diff / test_full_soc'（OR 正则，见上 GATE 行） | 命中 RULE | verifier | 各 `RESULT: checks=N fails=0` | 评审拒收 |
# | G3a | verify_examples_rtl_sim.sh（静态面） | 命中 RULE / `.rddf/checks` 数据行 | verifier | rc + 端口表判定 + ⑧′ + ⑩ | 评审拒收 |
# | G3b | verify_examples_rtl_sim.sh（编译级两形态 TB） | **仅**改跨层形态 / 改共享发射层 | verifier | 两形态 RESULT + 编译 rc | 评审拒收 |
# | G3c | verify_hierarchical_rtl.sh | 命中 `.rddf/checks` 或 hier 面 | verifier | R1–R9 + R8′ + 16 投毒 rc | 评审拒收 |
# | G4 | ctest -L base | **仅**共享发射层被触碰 | verifier | 270/270（成本 66 min · 里程碑跑） | 评审拒收 |
#
# ⚠️ **「归档前」当前无自动锚点**：归档门读取交付证据属跨仓 backlog（ADR-089 §3-C）⇒
#   本仓目前**不自动**读 `EVIDENCE:` ⇒ ⇒ 缺证据由 **verifier 评审**阶段判定 = 评审门。
# ⚠️ **成本闸门不放松**：G3b / G4 的「仅在某面被触碰时跑」由 `select_integration_gates.sh`
#   的 RULE 决定 ⇒ ⇒ 本矩阵**不新增**触发条件，只登记「谁来跑 / 何时 / 谁签字」。
# ⚠️ **verifier 只验不改**：跑门 + 取证 + 判定；失败项按 `implementation_gap` / `proposal_drift`
#   路由回 builder / planner，不在验收期改实现。
