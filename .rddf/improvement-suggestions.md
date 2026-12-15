# improvement-suggestions —— 改进提案索引

> **本文件** = `.rddf/improvements/` 下 improvement 草稿的**索引**（一行一条）⇒ ⇒ ⇒
> 提案本体在 `.rddf/improvements/<name>.md`（★ **5 段 / 7 段**草稿 ⇒ 创建前 MUST 过
> `skills/rdd-workflow-brainstorm/scripts/pre_create_brainstorm_check.sh` 的 HARD-GATE 校验）。
>
> ★ **生命周期**：本文件（提案池 · 待审查）⇒ ⇒ **审查批准** ⇒ ⇒ `improvement-approved.md`（已批准 · 待实施）
> ⇒ ⇒ ⇒ 实施 / 归档后从本表移除。
>
> ⚠️ **本文件托管在 `.rddf/`** ⇒ ⇒ 表内链接按**相对本文件**解析（`improvements/<name>.md`）
> ⇒ ⇒ 与产品侧 `_lib/core/rddf_paths.py::link_prefix()` 同口径。

| 提案 | 优先级 | 来源 | 添加时间 | 状态 |
|---|---|---|---|---|
| [rv32i-dead-component-consolidation-2026-11](improvements/rv32i-dead-component-consolidation-2026-11.md) | P2 | 用户 2026-11-10 拍板「#6 按你建议」+ 实测消费点普查（⚠️ 订正：非零消费者，是「被测但未被交付」） | 2026-11-10 | 🟡 **in-progress**（**B0 5 项已验收** · C1–C4 ⇒ **B4**） · 📋 **2026-11-13 planner 独立复核**：**B0 五项确认落地**（3 组件物理删除 · SLTU 已修 · `mem_is_load` tie-off ⇒ 顶层 input 8→7）· **C1–C4 确认未开工** ⇒ 状态自述**准确** |
| [rv32i-soc-platform-2026-11](improvements/rv32i-soc-platform-2026-11.md) | P1 | 用户 2026-11-22「核做成真实可替换单元 + L1/L2/MMU/内存控制器/总线」· S1–S7（**总线化 S3/S4 是地基** · S5 IRQ 待 privilege） | 2026-11-22 | 🟡 **in-progress**（✅ S0 已闭 = ADR-077 · ✅ S1 已实施并验收 **13/13** · 🔜 下一批 = S4b（S4a 已归档 · IP 冻结批已闭）） |
| [rv32i-arch-test-certification-2026-11](improvements/rv32i-arch-test-certification-2026-11.md) | P2 | 用户 2026-11-25 三问（arch-test 可行性 / 落核级还是 SoC 级 / 后续任务规划）+ planner 实测（ACT4 上游事实 · 本机工具就绪度 1/4 · 核级 vs SoC 级观测面对比 · 现有门禁基线复跑 4/4 绿） | 2026-11-25 | 📝 **draft**（⚠️ **第一步 = S-A.0 环境 spike**（owner + 时限 ≤ 0.5 天 + 产出 = 可复现命令 + 成功/失败记录）→ **S-A.0 五条 go/no-go** ⇒ ⇒ **未过前不得铺开** ⇒ ⇒ 特权面被 `rv32i-privileged-csr-2026-11` 阻塞 ⇒ ⇒ 判定主干落**核级**（SoC 级看不到 `obs_data_*`）· HARD-GATE ✅ · **metis 第 1 轮 18 条全处置**） |
| [axi4-submodule-port-naming-2026-11](improvements/axi4-submodule-port-naming-2026-11.md) | P2 | `rtl-verification-single-source-2026-11` 的移交项 W2（子 module 端口名具名化）+ ADR-075 §2.1「若要扩 MUST 单独立项」 | 2026-11-27 | 📝 **draft**（**登记型** · HARD-GATE ✅ · 对象 = `AxiLiteTestMaster` 23 条内层端口 · 触发 = 下一次 AxiSoc 产品面变更同批） |
| —（**不立项**） | — | **ADR-082 Accepted（2026-11-29）= 不采纳**：候选 A（单窗口 + 二级译码）复活了 G-6 ② 已否决拓扑 · 候选 B（窄寄存器总线）Deferred（协议语义未定 ⇒ 预算 ≈13 根非 9~10 · 改动面含 90 个双后端 TEST_CASE + 重建双后端等价性 · 收益只在内部面）· LiteX 5 信号拒 | 2026-11-29 | ❌ **已评估 ⇒ 不采纳**（触发条件三条见 ADR-082 D2：① Lite 互连在 D10 之后**再次**加口 ② 外设数超阈值（待用户给数）③ 具体维护性痛点） |
| [guard-tmpdir-and-archive-preflight-2026-12](improvements/guard-tmpdir-and-archive-preflight-2026-12.md) | P2 | change `ci-runtime-u2404-2026-12` 验收发现：46 处 `${TMPDIR:-/tmp/opencode}` 默认值（runner 上 `mktemp` 失败 · 靠别的脚本 `mkdir -p` 副作用掩盖）· `verify_chlib_naming_honesty.sh` 硬编码 fails 路径 · `verify_public_api_visibility` R1 归档后才生效（归档那一刻 CI 红一次） | 2026-12-05 | 📝 **draft**（builder 代登记 · 未过 planner 的 metis 轮） |
| [stream-bus-compose-full-soc-cutover-2026-12](improvements/stream-bus-compose-full-soc-cutover-2026-12.md) | P1 | ADR-087 D5 价值兑现 + change A/design §5.2 命名 follow-up：full SoC 用 `AxiInterconnect4x4`（116 端口），预留 w2/w3 tie 0 ⇒ 访问 0xF000_0000/0xF001_0000 **挂死（非 DECERR）= 违反主 spec** | 2026-12-09 | 📝 **superseded**（**已被 ADR-088 并行轨取代** · 本 change 不实施 · ✅ 硬前置 change A + mapped-fixes + compliance 均已归档） |
| [stream-soc-integration-gate-2026-12](improvements/stream-soc-integration-gate-2026-12.md) | P1 | A1 缺陷实测教训（2026-12-12）：**IP 级单测全绿**而缺陷出在 **SoC 装配层**（inline × 成层跨层连接）· 缺陷**只在层次化形态暴露**（同设计 扁平 `8/0` · 层次化 `4/8`）· 缺陷为**整类 19 条** ⇒ ⇒ 「全建完再组装」对装配类/层次化类缺陷**结构性失明** ⇒ ⇒ 改为**逐 IP 增量验收（vertical slice）+ 固定四门（G1 IP 双后端单测 / G2 SoC 端到端 / **G3 两形态产物面** / G4 存量零回归）+ 成本闸门** ⇒ 路径规划 = `.rddf/roadmap/stream-soc-integration-track-2026-12.md` | 2026-12-12 | 🚧 **partial**（planner 起草 · HARD-GATE ✅ · metis 第 1 + 第 2 轮均已过（2026-12-13 · 预算 2/2）⇒ 收窄为「防复发的四件事」；**P1 四件事已实施并验收**（`a03eb5f1` 护栏/登记 + `26846bb3` fixture）⇒ ① 产品级零驱动门 **⑩**（`-Wno-fatal -Wwarn-UNDRIVEN` + 扫日志 + 基线双向等式；⚠️ 提案原写的 `-Werror-UNDRIVEN` 被实测证伪 ⇒ 已订正）+ 门定义文件 ② 结构 fixture 补「多消费者扇出」（19 断言）③ tsv schema 收口（10 列 + 列守恒 ⑪）④ 成本闸门机械分类器（两通道 + fail-closed + docs 豁免）⇒ 四门降为 **P3 叙述性清单** ⇒ ⇒ **残余**：**P2 已决**（ADR-089 **Accepted** 2026-12-13 · 交付证据义务）⇒ 落地 = spec Requirement + R8′ 参数化 + 3 个单元手推端口表（由 change 承载，待立项）；P3 = 第二个根输出 fixture · 逐 IP 接入登记 · 四门责任矩阵（见 frontmatter `残余:`）· 验收：ctest -L base 270/270 · run_all_ported_tests 32/32 · 自检 24 条投毒全红 |
