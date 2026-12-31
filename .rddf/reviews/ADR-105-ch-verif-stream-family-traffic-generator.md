# ADR-105 审稿记录 —— ch-verif 第二族：边界流族流量发生器与面语义 traits

- **产物**：`docs/adr/ADR-105-ch-verif-stream-family-traffic-generator.md`（Status = **Accepted** · **2026-12-31 用户签批**）
- **契约详文**：`docs/architecture/ch-verif-traffic-library-contract.md`（§10 = 边界流族预告 · 尚未实施）
- **来源请求单**（材料 · 非决策记录）：`.rddf/reviews/ch-verif-stream-family-gap-and-adr-outline-2026-12.md`
- **审稿轮次**：oracle **2 轮**（第 1 轮 + 1 次复审 —— **oracle 额度已用尽**）→ critic **1 轮**（arch 档）= 本 ADR 的全部额度
- **最终结论**：critic `APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER** · 4 SHOULD_FIX + 3 NITS **全部收编**
- **签批**：**2026-12-31 用户签批**（Status → **Accepted**）⇒ 收口项：① 四要素齐 ② 双审完成（critic **0 BLOCKER** ⇒ 不触发「BLOCKER 全闭合 + 复审确认」条款）③ Status 已转已决 ④ 关联 change = `backlog: ch-verif-stream-family-2026-12`（**已登记**占位 · change 尚未立项 ⇒ `AC 映射` 与路径待立项后回填）⑤ 本文件即审稿指针载体（ADR 元数据已指向）
- **誊写人**：architect（build agent 主会话）· 誊写日期 2026-12-30 · 签批收口 2026-12-31

---

## 0. 意图检查点处置记录（oracle 调用前的闸门）

| 项 | 处置 |
|---|---|
| 意图是否已定 | ✅ 已定。意图陈述由**用户三项裁决**（2026-12-30）直接给定：① 覆盖面**按端口组性质**划分（纳入协议/边界流面 · 排除核内 stage token 流口与 `ch_flow` 族）② **批准**修订 ADR-104 :24 裁决④「只做 canonical 层」以纳入流族面，**同时** §6② / §6③ **不关闭** ③ 「级间 stage」的排除单位 = 端口组性质；范围边界（不改硬件 IP 行为 · 不改 canonical 端口束 · 不动 `MemMappedCore` · 不做协议层驱动器 · 不做随机化 · 不做功能覆盖率闭环选型 · 不迁移存量用例语义 · 生产面零 diff）亦由用户给定 |
| 是否存在 ≥2 种合理解读 | ✅ 曾有 1 处歧义（排除单位）⇒ **已用 `question` 工具问用户**（用户答「按端口组性质划分」）⇒ 闭合；其余分歧由 oracle 两轮枚举并闭合 |
| 是否调用 metis | ❌ 未调用（意图由用户权威给定；metis 的「隐藏意图」是模型猜测，**不构成**决策依据）—— 本 ADR 的 plan 侧缺口分析在 **planner 立项时**由 `metis` 承担（见 §5） |
| 是否问用户 | ✅ 是 —— 一次（覆盖口径的排除单位二选一）⇒ 已裁决并写入 ADR 元数据「用户裁决记录」 |
| 判定行状态 | oracle 第 1 轮：`判定: REJECT`（9 BLOCKER + 5 SHOULD_FIX + 1 NITS）· oracle 复审轮：`判定: REJECT`（B3/B4/B9 已闭合；B1/B2/B5/B6/B7/B8 未闭合 + S1/S2 引入 2 个新 BLOCKER）· critic：`APPROVE_WITH_CONDITIONS` + `mergeable: yes`（**无** `判定:` 行 —— critic 的裁决信号是 `mergeable` + BLOCKER 数） |

---

## 1. oracle 第 1 轮（`判定: REJECT` · 9 BLOCKER + 5 SHOULD_FIX + 1 NITS）

**根因**：方向选择成立，但契约层把「协议通道不变量」「TB 预装载激励期望值」「器件特定事务真值表」混成一组不变量，又用**文本 grep / 注释标记解析 / 裸行号 / 文件名宏匹配**去证明 C++ 类型方向、脚本语义、组件清点与模板失败成因 ⇒ 多条判据在真实代码与 CMake/CI 结构上**必红**或**恒绿**。

| finding | 严重度 | 处置 | 闭合证据 |
|---|---|---|---|
| **B1** D6 反向命名逃逸规则立即误红 41 个存量测试；「补标记」救不了 | BLOCKER | **删除**该规则与 `test_*_scenario.cpp` 新命名族；扫描面回到 ①∪②；逃逸防线改**依赖触发**（ch-verif 依赖 ⇒ 红；无依赖 ⇒ 绿正例对照） | ADR §2.6 D6 + §5 V6 · 护栏 `scripts/verify_ch_verif_oracle_whitelist.sh` 判据 ④ |
| **B2** 五条不变量混用（跨请求-响应套「计数相等/payload 相等」必红；「值无重复」误杀合法重复；④ 未区分谁驱动 `ready`） | BLOCKER | 拆 **L1 通道局部**（DUT 输出反压保持 / 源端自检保持 · 标注证据归属）+ **L2 拓扑匹配**（1:1 / bridge / core / mux 四类）；删「值无重复」「任意时刻 payload 相等」；笔数在 drain+quiescence 后判；复位豁免 | ADR §2.3 D3 + §5 V5 |
| **B3** 「判据①校验 `@observe` 可解析为 `ch_out`」超出文本护栏能力且会误红存量 | BLOCKER | **删除**该义务；方向约束改由**编译期 `static_assert`** + 期望/观测**分通道**承担 | ADR §2.2 D2 · §2.3 · §2.6 · §5 V3 |
| **B4** 「不经 `get_port_value` 回读」堵死合法观测通道；脚本规则互撞；缺单调度器相位契约 | BLOCKER | 明确「禁自驱 `ch_in` 当期望，不禁读 DUT `ch_out`」；期望 = **不持 `Simulator&`** 的纯 C++ 函数；脚本改**纯值回调**（`StallScript` 只返回 ready 位且禁改 `valid`）；流族角色复用 `MemMappedBfm` 相位契约 + 同一 `MemMappedScheduler` | ADR 事实⑤ · §2.2 · §2.4 D4 · §5 V4 |
| **B5** M1–M6 恒绿/信号不成立；只变异 BFM 自身 | BLOCKER | 基线先绿 + 握手计数 > 0；M1–M6 逐条给**指定 token**；M3/M4 改 scoreboard 合成单测；M5 = 已握手但漏记；M6 = submit 后篡改发往 DUT 的 payload；**每族 DUT 侧负向夹具** | ADR §5 V5 |
| **B6** `add_dual_backend_test` 在 examples 不可见；CI 证据步恒绿 | BLOCKER | **按域分别注册**（根 tests 用 `add_dual_backend_test`；examples 手工四件套 · 禁 `add_dual_backend_test`）+ `mark_verilator_ran()` + CI **逐 target** 核验 | ADR §1.2 事实⑪⑫ · §2.6 · §5 V7 · `.github/workflows/ci.yml` 证据步 |
| **B7** 覆盖面不闭合（行 8「11 个 `__io`」不实 · 漏 `ChStreamICache` · 漏 fabric 应答前提）；V9/V10 恒绿/不可机判 | BLOCKER | 三表分离（表 A 基线 / 表 B 新增 / 表 C 排除）；补 `ChStreamICache` · bridge `fabric` Responder 前提 · `kWriteCapable=false` 无 DW 口 · fetch/data 外部腿纳入（用户裁决理由）；表 C 机判式重开谓词；V9 精确集合相等 + 载体禁通配；V10 给出清点域与双向校验 | ADR §2.1 D1 · §5 V9/V10 |
| **B8** traits 携带编解码回调会与 HDL `payload_codec.h` 混用并绕白名单；grep 与判据③证不了「库内无业务语义」 | BLOCKER | traits = **纯端口叶映射**（不持 `Simulator&`、不返回硬件节点类型）；宿主 codec 归 `tests/`；**收紧** C1 尖括号洞 + C3 禁表；恢复 **节点集合 + 扁平 Verilog sha256 + `ch_reg` 投毒**双防线 | ADR §2.2 D2 · §5 V1/V3/V8 |
| **B9** V2 三类误绑物理同构，按字面写不出「固定 `static_assert` token 三件套」 | BLOCKER | 改**三物理维度**（面形状 / 角色方向 / 叶位宽）+ 三个固定 token + `if constexpr` 防级联 + 正例显式实例化 + **静态断言诊断行匹配** | ADR §5 V2 |
| **S1** Amends 行号错位（`:86-101` 越界入 §2.3 · 插行移位 `:136`）· 漏改 `:91` | SHOULD_FIX | 落点改**章节号 + 原文精确引文**；补「三件套」条修订；区分「覆盖清单台账」与 §6① 功能覆盖率选型 | ADR 元数据 Amends ①–⑤ |
| **S2** V12 纯文字否定命题恒绿；术语有二义 | SHOULD_FIX | V12 改三条机判 + §6②③零 diff + proposal 范围段；D5 给出「协议层驱动器 vs 单通道传输角色」术语区分 | ADR §2.5 D5 · §5 V12 |
| **S3** 头登记三态 / 描述副本 / 护栏清单与锚点口径漏项 | SHOULD_FIX | 头登记判定顺序写死；描述同步面列全；V11 补护栏清单；锚点改「按实际变动同步」+ 快照表同步 | ADR §2.6 D6 · §5 V11 |
| **S4** 一文档一决策：canonical examples 交付混进验收；命名改革不必要；未来复用承诺过满 | SHOULD_FIX | X1 示例**移出**本 ADR（归独立 change）；**删除**命名改革；复用前提收敛（bundle 多叶须调用方打包夹具转接 + 跨族桥接不放开） | ADR §3 选项 21 · §6②③ |
| **N1** 公开类型名漂移风险 | NITS | 固定 `StreamProducer` / `StreamConsumer` / `StreamScoreboard` + 头 `ch_verif_stream.h`（避开 `ch_stream` 子串） | ADR §2.2 D2 · §2.3 D3 |

## 2. oracle 复审轮（`判定: REJECT` · B3/B4/B9 已闭合 · B1/B2/B5/B6/B7/B8 未闭合 · S1/S2 引入 2 个新 BLOCKER）

**判定摘要**：B3（`@observe` 类型解析义务删除）、B4（`get_port_value` 禁令改回 ADR-104 原意 + 纯值脚本 + 单调度器相位契约）、B9（V2 三物理维度）**已闭合**；S3/S4/N1 未引入新 BLOCKER；**S1/S2 引入新 BLOCKER**（Amends 引文自身不满足「唯一匹配」；V12① 的「字段布局常量表」无可机判模式且无宿主脚本）。

| finding | 严重度 | 处置 | 闭合证据 |
|---|---|---|---|
| **B1**（再）逃逸防线误伤既有纯库 TU（`tests/ch_verif_pure_lib_tu.cpp` 合法 include ch-verif） | BLOCKER | 豁免集加**精确路径** + 「豁免文件 MUST 含 0 个测试宏」；`--self-test` 增 2 例 | ADR §2.6 · §5 V6 · 护栏 `escape_candidates` / `scan_escape` / `--self-test` ④d·④e |
| **B2**（再）L2 给 bridge/core 共用一条在核/单元上必红的期望公式（`opcode_err` 恒 0 · 无 `r_out`） | BLOCKER | 「`opcode_err` + 无 `r_out`」**仅限 bridge**；core/fetch/data 另写期望来源（TB 响应计划 + 器件真实观测口）；表 B **拆 5 行**（fetch/data 分列 · `dw_out` 只在 data 单元） | ADR 事实⑬⑭ · §2.1 D1 表 B · §2.3 D3 L2 |
| **B5**（再）`REQUIRE_THROWS_WITH` 在本仓 Catch2 v3.7 走 `Matchers::Equals` **全串相等**；M3 与单通道 scoreboard 模型不符 | BLOCKER | 改**子串匹配**（`REQUIRE_THAT(e.what(), Catch::Matchers::ContainsSubstring(token))`）；token 两两互不包含（`stream-hold` / `stream-xchan` / `stream-reorder` / `stream-count` / `stream-value`）；`StreamScoreboard` **携带通道句柄**（`expect(ch,…)` / `on_complete(expected_ch, observed_src_ch, …)`） | ADR §2.3 D3 · §5 V5 |
| **B6**（再）CI 命令缺 `-V`；「预期 verilator 用例数」未定义 | BLOCKER | 命令写全 `ctest --test-dir build -V --no-tests=error -R "^<target>$"`；**手钉**常数表（下界不动态推导）；清单完整性检查；WARN-skip 检查**大小写不敏感**且覆盖 5 个分支 | ADR §5 V7 · `.github/workflows/ci.yml` 证据步 |
| **B7**（再）V10「类名集合精确相等」在当前仓必然为假（26 个 `__io` 类 vs 8 个登记）；表 B3 行的 `dw_out` 不存在；V9 无自证 | BLOCKER | 判等对象改 **(`__io` 所属类, 具名端口组) 划分守恒**；内部实现类**逐一登记**；扫描根改 `include/ch-*`；台账行集/载体/具名用例/通配/「同上」/`—` 触发各有投毒负例；实跑分离到 `ci.yml` build 之后 | ADR §2.1 D1 注 · §2.6 D6 · §5 V9/V10 |
| **B8**（再）剥字符串后引号 include 路径消失（判据自毁）；新禁词无宿主脚本 | BLOCKER | include 类检查改**只剥注释、保留字符串**；V8③/V12① 的词法禁项**落进既有脚本** `verify_ch_verif_oracle_whitelist.sh`（已在 CI）并各配投毒负例；V12① 第三项改「禁 `PacketChannelPayload` 字样 + 点名测试侧 codec 支持头导出符号」 | ADR §2.6 D6 · §5 V3/V8/V12 |
| **S1**（新）Amends 引文 0 匹配 / 含省略号 / 台账交叉引用指错 / 规则①缺限定语 | BLOCKER | 引文改 `④ **只做 canonical 层**`（实测唯一匹配）；「三件套」条改**双锚点**（起点 + 终点，无省略号）；台账指向改「§2.6 D6 / V9」；规则①括注补「仅校验 BFM 自己要驱动的 `ch_in` 叶」 | ADR 元数据 Amends ①②③ · **实测 5 条引文各 = 1 匹配** |
| **S2**（新）V12① 第三项无可机判模式且无 `--self-test` 宿主 | BLOCKER | 删「字段布局常量表」；三项禁词全部落进既有脚本（判据③扩展 + `--self-test` 投毒） | ADR §2.6 D6 · §5 V12 |
| 中/低影响 | SHOULD_FIX | 绑定空闲值 ready 默认 **1**；「第三个消费者」计数单位 = 具名器件族；`axvalid` → `awvalid`/`arvalid`；V5 负向夹具分配到 B1–B5 具体行 | ADR §2.2 D2 · §2.5 D5 · §5 V5 |

## 3. critic 第 1 轮（arch 档 · `APPROVE_WITH_CONDITIONS` · **0 BLOCKER**）

**结论要点**：四个 Amends 引文锚点经 `grep -Fc` 实测**各 = 1**（`:24` 裁决④ · §2.2 标题 · 「三件套」条双锚点 · §2.6 末条）⇒ **Amends 法律关系成立**；表 B 五行恰好 = 用户裁决①③的「协议/边界流面」（B3/B4 取的是 fetch/data 的**外部访存腿**而非全 `__io` ⇒ 正确避开被否决的 A4）；表 C 三行确为纯排除且带机判谓词；`include/ch-stream/` 仅一个组件 ⇒ B5 不漏；BFM 接口形状确认可承载流族角色（「不新建第二套 `tick()` 循环」可实现）；CI 的 WARN-skip 正则对照 `dual_backend_fixture.h` 的 5 个分支**逐分支核实全覆盖**。

| finding | 严重度 | 处置 | 闭合证据 |
|---|---|---|---|
| **S1** ADR §2.1 清点域注（内部实现类**逐一登记**）↔ 契约详文 §10.1「排除项也计数（3）」自相矛盾 ⇒ 实施方按契约建 3 行台账 ⇒ V10 必红 | SHOULD_FIX | 契约 §10.1 表 C 计数口径改为「3 个排除类 + 内部实现类逐一展开（N = V10 清点差集行数）」；D6 补 **per-class 行模板**（`类名 \| 端口组名 \| 类别 \| 理由 \| 重开谓词 \| 基线快照`） | ADR §2.1 注 · §2.6 D6 · §5 V9 · 契约 §10.1 |
| **S2** C2 重开谓词扫描域只扫 `include/ch-*/**` ⇒ `ch_flow` 定义与现存实例化点在 `include/bundle/` · `include/chlib/**` ⇒ 域外 ⇒ 触发条件可被静默绕过 | SHOULD_FIX | 谓词扫描域改 `include/**`（除 `include/ch-verif/**`）；`--self-test` 投毒负例放 `bundle/` 下 | ADR §2.1 表 C C2 · §2.6 D6 · §5 V10 · 契约 §10.4 |
| **S3** Amends ② 未规定 §2.2 **标题自身**的改写 ⇒ 改写后「三件套，两角色」与增行后的角色面自相矛盾 | SHOULD_FIX | Amends ② 变更内容补「标题同步改为『首版 canonical 两角色；流族角色由 ADR-105 扩展（面 traits）』」 | ADR 元数据 Amends ② |
| **S4** X1 交付物的 change 归属写错（3 处注释写 `ch-verif-stream-family-2026-12`，与 ADR-105 §6② + 选项 21 的**独立 change** 矛盾） | SHOULD_FIX | 3 处注释改独立 change 名 | `examples/CMakeLists.txt` · `examples/ch-dev/CMakeLists.txt` · `examples/ch-cache/CMakeLists.txt` |
| **N1** 判据④ 逃逸候选域比 ADR 文本窄（脚本只扫 `tests/` + `examples/`） | NITS | 候选域改**全仓 `.cpp`**（含 `samples/` 等；排除 `build/` · `.git/` · `third_party/`）+ `--self-test` 增 `samples/` 逃逸负例 | 护栏 `escape_candidates` / `scan_escape` · `--self-test` ④f |
| **N2** 契约 §10 头部「决策已定」与 ADR-105 Status=Draft 并存（超前于用户签批） | NITS | 措辞改「决策面已定稿、**待用户签批**；实现未开始」+ 提示若 ADR 被修订本节须同步 | 契约 §10 头 · ADR Status = Proposed |
| **N3** D2「第三个消费者」计数单位未定义 ⇒ 泛化上限判据空转 | NITS | 契约 §10.2 定义 = **具名器件族**（同一器件多通道组算 1 个消费者） | 契约 §10.2 · ADR §2.2 D2 |

---

## 4. 遗留（未在本 ADR 内解决，转后续）

| # | 遗留 | 归属 |
|---|---|---|
| ① | **oracle 额度用尽**：oracle 跑了 2 轮（1 + 1 复审）且复审仍判 REJECT（6 BLOCKER + 2 新 BLOCKER 未闭合）⇒ 本轮按其 7 条修法**逐条落地**（闭合证据见 §2 表），但**未获 oracle 的第 3 轮 APPROVE**（超出 ADR 级 oracle 额度）⇒ 收口依据 = **critic 第 1 轮 `APPROVE_WITH_CONDITIONS` + 0 BLOCKER** + §2 逐条闭合证据 | 下次若要再动本 ADR ⇒ 需**用户批准**追加 oracle 轮次 |
| ② | **Debug 构建下 `ChMemMappedRamSlave::describe()` abort**（`ch_uint<AW>(~mask)` 在 `AW < 64` 时越界 ⇒ `CH_CHECK` 触发；Release 的 `-DNDEBUG` 下静默截断）—— **既有缺陷，非本批引入** | 独立 work item（`include/ch-dev/ch_mem_mapped_ram_slave.h:165-172` 的窗口掩码构造） |
| ③ | 新护栏 `scripts/verify_ch_verif_coverage.sh` + 覆盖台账 `.rddf/checks/ch-verif-coverage.tsv` **尚未创建** | 随流族 change 实施（本 ADR 只定判据口径） |
| ④ | 库内词法禁项（V3① / V3② / V8③ / V12①）的**脚本扩展**尚未实施（口径已定，宿主 = `verify_ch_verif_oracle_whitelist.sh`） | 随流族 change 实施 |

## 5. plan 侧缺口分析（planner 立项时）

- **metis**：本 ADR 的 plan 侧缺口分析（隐藏意图 / 歧义 / AI slop / 缺失的验收标准 / 边界情况）在 **planner 立项**时承担 ⇒ 载体 = `.rddf/improvements/ch-verif-stream-family-2026-12.md` 的「metis 结论」段。
- **AC 映射**：ADR §5 的 `V1`–`V12` ↔ change AC 编号，待立项后回填 ADR 元数据。
