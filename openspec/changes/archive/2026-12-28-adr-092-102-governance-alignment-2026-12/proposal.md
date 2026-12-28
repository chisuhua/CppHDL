# adr-092-102-governance-alignment-2026-12

**ac_sharing**: full
**source_improvement**: adr-092-102-governance-alignment-2026-12
**siblings**: []

## Why

11 篇 ADR 是本仓「通用可插拔互连」产品线的**唯一架构权威载体**，其下已有 6+ 个归档 change、2 个待立项 improvement、13 条常驻护栏、两张字段登记表、10 个 capability spec。体量越大，权威载体与实施事实之间的**漂移**就越贵。

三条独立通道交叉验证后确认：**决策本身是对的**（无 BLOCKER、无自相矛盾、无与已签批 ADR 冲突），**实现也是对的**（护栏实跑全绿）。唯一的失效面是**文档自身的可执行性**：

- **G-1（溯源）**：验收时无法从 ADR 找到「这次改动要满足哪条 AC」⇒ ADR 的 Verification 段退化为装饰。
- **G-2 / G-3（可追溯 / 可读）**：编号互换 + 正文无指针 ⇒ 按编号或按阅读顺序都会拿到**已被取代的规格** —— ADR-098 §5 V4/V5 正是**验收判据段**。
- **G-4（判据修订 R-2）**：判据无条件 ⇒ 在 full 落地前**恒不成立 ⇒ 无法勾选** ⇒ 「分期延后」与「静默未做」不可区分 ⇒ 违反 Zero-Debt 的「如实登记」纪律。
- **G-5（可持续）**：判据用「基线 → 浮动 HEAD」⇒ 任何后续 change 合法改动都会让它再次不成立 ⇒ **恒红的判据等于没有判据**。

为什么是**现在**：① 这批修复**零实现依赖**（全部是文档面），不占实现带宽；② 它们是**后续 2 个待立项 improvement 的上游**（full-soc / multiprotocol 会引用 ADR-098/099 的 V 面 ⇒ 判据不修则那两份的 AC 继承一个恒红项）；③ 根 `AGENTS.md` 逼近体积上限 ⇒ 文档面债不清理会持续挤占后续变更的上下文预算。
…

> 完整 Why 见 `.rddf/improvements/adr-092-102-governance-alignment-2026-12.md`

## What Changes

**In Scope**:

- **In Scope**（**载体 = `docs/adr/**`（13 篇 = `ADR-092`~`ADR-102` 11 篇 + `ADR-077` + `ADR-083`）**）：

  | # | 修复项 | 落点（**文件 + 改前原文锚**） | 性质 |

  |---|---|---|---|

  | **G-1a** | **8 篇 / 9 处「关联 change」指针改写** | 8 篇的 `- **关联 change**:` 字段行 + ADR-094 的 `backlog:` 指针 | 机械 |

  | **G-1b** | **3 处「AC 映射」回填**（子项级三态） | ADR-094 / ADR-098 / ADR-099 的 `- **AC 映射**:` 字段行 | 判断 |

  | **G-2** | **Amends ②/③ 标签统一**（改 ADR-098 对齐 ADR-099） | `ADR-098:210` · `ADR-098:211` | 编号互换 |

  | **G-3** | **ADR-098 §5 V4/V5 行内联指针** | `ADR-098:196` · `ADR-098:197` | 正文指针 |

  | **G-3b** | **ADR-098 dated addendum 块的失效 change 路径修正** | `ADR-098:207` | 路径（**A3 互斥的解**） |

  | **G-4** | **ADR-099 full 档分期限定 + `REGISTERED_SOC` 起点改写** | ⚠️ **两类落点形态不同，不得混写**：**① 判据行改写（Verification checkbox 正文）** = `V1⑤`（`:243`）· `V6`（`:248`）——**只有这 2 个 checkbox 行**的**判据本体**被改写；**② 决策行 / 元数据行** = D1（`:86`）· D7 ②（`:159`）· D7 ⑫（`:169`）· D7 ⑬（`:170`）· D7 ⑯（`:173`）· Amends ⑥ 行（`:16`）—— **原决策文字逐字保留**（D1 的「两个 SoC 级根」仍是**目标态**，不是首期判据）· 只在**标签 / 句末插入 `⚠️` dated 导航指针**（与 G-3 同类**读者导航** · 指向文末 dated 段）⇒ ⇒ **本批不得写成「原文逐字不改」**（行内指针本身是对该行的追加 ⇒ 那是**导航**、不是**判据本体**改动） | **验收范围收窄 ⇒ 实质变更**（两类落点均须 oracle → critic 双审） |

  | **G-4b** | **ADR-077 侧同步**（`ChRiscvFullSocTop` 延后说明）**+ `:393` 的失效 change 路径修正** | `ADR-077:393`（路径修正 · A3 的第 8 行）+ `ADR-077:388-393`（dated 补充） | dated 补充 + 路径 |

  | **G-5** | **ADR-096 保护面零 diff 判据改口径**（ADR-094 §7.2 时效口径） | `ADR-096:32`（D1）· `ADR-096:220`（V1） | 判据口径 |

  | **G-6** | **ADR-092 跨族桥接延后已解除的 dated 指针** | `ADR-092:128`（D2「跨族转换」条 · ⚠️ **不称 D2d** —— ADR-092 选项表的 `D2d` = 「物理表示」） | 指针回填 |

  | **N-1** | ADR-096 D5 L5 双后端归位状态标注 | `ADR-096:100`（D5 表 L5 行） | 状态标注 |

  | **N-2** | ADR-094 §7.1 两项自登记残留收口 | `ADR-094:42`（D1）· `ADR-094:308`（§7.1）· `ADR-094:400` 附近的 V10 | 术语 + 锚点 |

  | **N-3** | ADR-101 选项⑧ 补行号 | `ADR-101:195` | 格式 |

  | **N-4** | `REGISTERED_SOC` 起点歧义 | 已并入 G-4 | 措辞 |

  | **G-8**（裁定依据 = `.rddf/reviews/adr-099-address-map-r1-adjudication-2026-12-28.md` §5 取代段）| **ADR-083 dated 修订**：P2′ 符号清单「4 组」→ **新增第 5 组**（`ch::ch_cpu::kToHostAddr`）· `normalize()` 的命名空间归一 · **探针取值源在「库层内」扩展**（探针新增 `include/ch-cpu/riscv/rv32i_mem_map.h` 的 `kToHostAddr` 取值 ⇒ **库层内扩展**，**禁**扩为装配层取值源 · **禁** include 扩到 `examples/` 整体）· **同批原地修正 `ADR-083:27` 的失效 change 路径**（走 A5② 的 ⑩ 锚点） | `docs/adr/ADR-083-axi-address-map-single-truth-closure.md`（新增 dated 段） | **契约扩展（实质）⇒ 双审** |

  | **G-9** | **ADR-099 D1 窗口几何归属澄清**：三个 SoC 窗口 base/size 是 **SoC 产品形态的载体** ⇒ 归属**装配层**（`examples/ch-riscv-soc-common/`）⇒ **不是库层表** ⇒ 且**不得**下沉到 `ch-dev`（D4「通用性原则」明确排除） | `docs/adr/ADR-099-...md` D1 段（dated 补充） | 归属澄清 |

  | **G-10**（裁定依据同上）| **ADR-099 D7 ⑩ 口径修订**：「登记」明确为「**在 `address-map-sites.tsv` 头部盲区台账具名登记亦算登记**（并注明取值由既有 SoC 端到端 / 窗口几何判据守护）」⇒ 使第二份的 **R2 支**（三个窗口 base）可闭合 | `docs/adr/ADR-099-...md` D7 ⑩（dated 补充） | 口径澄清 |

- **G-1a 的逐条落点（8 篇 / 9 处指针 · 全部已核实存在）**：

  | ADR | 现值（`- **关联 change**:` 字段行） | 应改为 |

  |---|---|---|

  | ADR-092 | `openspec/changes/generic-interconnect-architecture-2026-12/`（P0；P1/P2 另立 change —— 原文 · 本稿改写见 G-1a · 另案（已登记：adr-092-102-governance-alignment-2026-12）） | `openspec/changes/archive/2026-12-18-generic-interconnect-architecture-2026-12/`（已归档） |

  | ADR-093 | 同上 | 同上 |

  | ADR-094 | ① `openspec/changes/interconnect-real-protocol-adapters-and-examples/`（已立项）② `backlog: axi4-legacy-retirement-2026-12`（未立项） | ① `openspec/changes/archive/2026-12-19-interconnect-real-protocol-adapters-and-examples/` ② `openspec/changes/archive/2026-12-26-axi4-legacy-retirement-2026-12/` |

  | ADR-095 | `openspec/changes/interconnect-real-protocol-adapters-and-examples/`（已立项） | `openspec/changes/archive/2026-12-19-interconnect-real-protocol-adapters-and-examples/` |

  | ADR-096 | `openspec/changes/ch-cpu-stream-native-2026-12/` | `openspec/changes/archive/2026-12-20-ch-cpu-stream-native-2026-12/` **+ gap-closure**：`openspec/changes/archive/2026-12-21-ch-cpu-stream-native-gap-closure-2026-12/`（引 ADR-096 V3/V7 子项） |

  | ADR-097 | `openspec/changes/ch-cpu-isa-independent-core-2026-12/`（**草案**） | `openspec/changes/archive/2026-12-21-ch-cpu-isa-independent-core-2026-12/`（**去「（草案）」**） |

  | ADR-098 | `backlog: ch-cache-and-ch-riscv-soc-2026-12`（尚未立项） | **5 个**归档 change：`archive/2026-12-22-ch-cache-stream-native-2026-12/` · `archive/2026-12-22-ch-cpu-mem-bridge-2026-12/` · `archive/2026-12-24-ch-riscv-mini-soc-2026-12/` · **gap-closure** `archive/2026-12-22-ch-cache-test-gap-closure-2026-12/`（引 ADR-098 D1/D5/V1/V3）· `archive/2026-12-23-ch-cpu-test-gap-closure/`（引 ADR-098 D2/V2） |

  | ADR-099 | `backlog: ch-riscv-soc-product-shape-2026-12`（尚未立项） | `openspec/changes/archive/2026-12-24-ch-riscv-soc-product-shape-2026-12/` **+ mini 回写记录指针** `openspec/changes/archive/2026-12-24-ch-riscv-mini-soc-2026-12/` |


### 关键场景

- **GIVEN** 任一已签批 ADR 的 Verification 段存在一条**判据** · **WHEN** 实施完成并有可复现证据（命令 / ctest target / 已落盘的验收报告） · **THEN** 该判据被打勾 `- [x]` 并附证据出处 ⇒ ⇒ **未打勾 ⇒ 未满足**（不得凭「change 已归档」推断）。
- **GIVEN** 某条判据**无法执行**（如浮动基线恒红）或**与其它已签批 ADR 矛盾** · **WHEN** 审查该判据 · **THEN** 才修订判据，且**必须逐条给出理由** ⇒ ⇒ 本稿**判据修订仅 2 条**（§判据修订与状态标注清单 R-1 / R-2）· **另 1 条为状态标注**（R-3 · 背景陈述的时效修正 · 落点 `ADR-092:128` · 非 Verification checkbox）⇒ 其余 **92 条判据内容零改动**。
- **GIVEN** 某条判据对应的实现**按计划分期延后**（有具名 improvement / change 承接） · **WHEN** 收口该判据 · **THEN** 保持未勾 + **逐条标注真实原因** ⇒ ⇒ 不得为「看起来已完成」而打勾。
- **GIVEN** 用户问「这批 ADR 的判据到底做完了没有」 · **WHEN** 查本稿的验收报告 · **THEN** 能逐条看到每条判据的**最终状态 + 证据或未满足原因** ⇒ ⇒ 而非只看 change 是否归档。

**Out of Scope**:

- **ADR 正文之外的任何载体**（`.rddf/checks/**` · `scripts/**` · `tests/**` · `src/**` · `include/**`）⇒ **本稿零改动**。
- **ADR-099 D7 ⑩ 地址常量登记的「实现」** ⇒ 归 `interconnect-address-map-sites-registration-2026-12`（builder 侧）⇒ **但其两处 dated 修订（G-8 / G-10）由本稿执行**（architect 落笔）⇒ 第二份的 P0 前置由本稿交付（见 §上游依赖 ①）。
- **ADR 决策内容变更**（Option 结论 / 取舍理由）⇒ 本稿只改**措辞 / 编号 / 指针 / 判据口径 / 验收范围限定** ⇒ **G-4 因属「验收范围收窄（实质变更）」⇒ oracle → critic 双审**；其余项**同批 patch 一并双审**（不整批豁免 —— `build.md:593` 的豁免要求「不增删 bullet / 不改表格行 / 不动 Verification 章」，本批改的正是这些 ⇒ 不满足豁免）。
- **full SoC 档位的实现** ⇒ 归既有 improvement `ch-riscv-full-soc-2026-12`（`approved（待 builder P0）`）⇒ 本稿**只登记分期事实 + 定义撤销触发点**。
- **ADR-096 D5 L5 的双后端归位本身** ⇒ 延后登记（`另案（backlog：ch-cpu-dual-backend-parity-2026-12）`）⇒ 本稿只做**状态标注**。
- **既有 AC 映射的「顺带纠错」** ⇒ 本稿**不擅自改** ⇒ 若顺带发现，**另记**（落点见 A7）。

## Capabilities

- **不改任何 capability spec**：11 篇 ADR 的**决策内容**不变（G-4 改的是**验收范围限定**，并在 ADR 侧以 dated addendum 标注「含实质变更」；**不改任何 capability 的 Requirements**）⇒ `openspec/specs/**` **零 delta** ⇒ **不写** `**delta**` / `**语义要求**` 头行（P0 按 opt-in 跳过 delta，不是失败）。
- **既有 capability 的可执行性提升**（**间接**）：`generic-interconnect-contract` · `ch-cpu-isa-contract` · `ch-cpu-mem-bridge` · `ch-cache-stream-semantics` · `ch-memmapped-device` · `ch-riscv-soc-mini` · `interconnect-fabric-assembly` · `noc-routing-contract` · `ch-stream-component-contract` 这 9 个 spec 的**上游 ADR** 的验收判据从「恒红 / 悬空」恢复为可执行 ⇒ **spec 内容不变**，可验收性提升。
- **新增 capability**：**无**。

## Impact

- **正面**：
  - 8 篇 ADR 恢复「可追溯 + 可执行」⇒ 后续 2 个待立项 improvement 继承的 AC 面不再是恒红项。
  - 验收判据从「**无条件 ⇒ 恒红、不可勾选**」转为「**有条件且可执行 ⇒ 可勾选，或如实标注未满足原因**」⇒ 护栏纪律恢复可信度。
  - 零实现改动 ⇒ 零回归风险；零 spec delta ⇒ 无 openspec 合并面。
- **负面 / 风险**：
  - **G-1b 的映射裁决不是抄写**（3 处 · 约 18 条 V）⇒ 需要人工判断「哪个承接方的哪条 A 覆盖 ADR 的哪个 V 子项」，且**可能发现「某些 V 从未被任何 A 承接」**（已知：ADR-098 的 V4/V6/V7 full 部分 + ADR-099 的 V4）⇒ 这些按**形态 ③** 转延后登记，**不得**硬凑 ⇒ 本 change 的产出**包含一条新发现**（`proposal_drift` 口径）。
  - **G-4 的「首期仅 mini」限定语会被 full 档落地时的 dated 修订撤销** ⇒ 撤销触发点已落到 `ch-riscv-full-soc-2026-12` 的 **A9**（同批撤销）⇒ **不再空挂** ⇒ 但**该撤销义务落在另一份 improvement 上** ⇒ 跨 improvement 的原子性风险（须靠 A9 + A5 双向指向 + full 归档批次的验收报告三方对齐）。
  - **G-5 的历史承诺核验需固定右端点**（该 change 实施终点归档 commit）⇒ 需在执行时记录该 commit SHA。
- **延后项登记**（deferral 登记约定 · 无目标的延后不算立项）：
  - **ADR-096 D5 L5 的双后端归位实施** ⇒ `另案（backlog：ch-cpu-dual-backend-parity-2026-12）`。
  - **full SoC 档位的实现** ⇒ `另案（已登记：ch-riscv-full-soc-2026-12）`。
  - **ADR-099 D7 ⑩ 地址常量登记** ⇒ `另案（已登记：interconnect-address-map-sites-registration-2026-12）`。
  - ⚠️ **延后目标的判据口径**：「具名」= **文本具名**（`另案（backlog：<slug>）` 形态可 grep）⇒ **不要求**同名 improvement 文件已存在；`rddf doctor --category deferral-registration` 的命中数是**已知警告类别**（基线 57 条）⇒ 本稿判据 = 「**不新增**计数」（**已实测：doctor 11 → 4，纯基线**）。
  - ⚠️ **`另案（已登记：…）` 只表示 improvement 文件存在，**不代表已 approved**（两份 improvement 可并行 attach，但批准状态须分别核对）。

## 用户可见变更

- **13 篇已签批 ADR 的元数据与 Verification 段收口**（载体 = `docs/adr/**` · `ADR-077` · `ADR-083` · `ADR-092`~`ADR-102`）⇒ **决策内容零变更**（Option 结论 / 取舍理由 / Status 行逐字不动）：
  - **溯源**：8 篇 / 9 处 `- **关联 change**:` 指针改指**实际存在**的 `openspec/changes/archive/<date>-<name>/` 路径（失效路径 6 串清零）⇒ ADR-092 / 093 / 094 / 095 / 096 / 097 / 098 / 099。
  - **AC 映射回填**：ADR-094 / ADR-098 / ADR-099 的 `- **AC 映射**:` 字段行按**子项级三态**重写（已被归档 change 的 AC 覆盖 ⇒ 精简指针 + 指向逐条证据表；仅 approved improvement 覆盖 ⇒ 引用其 `## Acceptance` 条目 + 「change AC 待 P0 后回填」；无承接 ⇒ 形态③ 标注）。
  - **判据可执行性**：ADR-092~ADR-102 的 Verification 段 **94 条既有判据 + 5 条 dated 判据**逐条收口 ⇒ 终态 **已勾 89 / 未勾 10**；每条未勾行均带**三态之一**的真实原因（`分期延后：<slug>` / `未实施：<缺口>`）⇒ **不把未实现写成已实现**。
  - **dated 段**：ADR-099 文末新增 `dated addendum（2026-12-28 · G-4 / G-9 / G-10）`（full 档分期限定 + 窗口几何归属澄清 + 地址常量登记口径澄清）+ ADR-077 / ADR-083 侧**对称 dated 补充**；ADR-092 新增 `dated addendum（2026-12-28 · 状态标注）`（跨族桥接「延后」已由 ADR-098 承接落地）；ADR-098 §5 V4/V5 行内加**读者导航**指针、Amends ②/③ 标签统一。
- **新增验收台账**：`.rddf/reviews/adr-092-102-governance-review-2026-12-28.md`（94 条判据的**逐条证据表** + 覆盖闭环表 + 审稿判定行）⇒ 回答「这批 ADR 的判据到底做完了没有」时可逐条复核，而非只看 change 是否归档。
- **零公开 API 变化**（无新增 / 移除 / 改名的公开符号）· **零 capability spec delta**（`openspec/specs/**` 零改动）· **零实现改动**（`include/**` · `src/**` · `tests/**` 零 diff）。

## Acceptance

> **执行前置**：本批由 **architect session** 落笔（见「执行机制」）。**基线 SHA 由派发/执行前记录**（`<BASE>` 占位，执行时填入实测值并写入验收报告）⇒ **所有 diff 判据 MUST 以 `<BASE>` 为左端点**，**不得**用浮动 HEAD。

- [ ] **A1（验收收口 · 逐条核对 + 勾选 · 用户 2026-12-28 语义澄清后的核心判据）** 对本稿涉及的 **11 篇 ADR 的 Verification 段全部 94 条判据**（ADR-092 7 · 093 8 · 094 11 · 095 6 · 096 8 · 097 6 · 098 8 · 099 8 · 100 8 · 101 10 · 102 14）逐条执行：
  ① **代码满足 ⇒ 打勾 `- [x]`** ⇒ 证据 = 可复现命令或 ctest target 名（**优先引用该 V 子项映射到的 change / improvement 的验收报告**：`.rddf/reviews/<change>-verify.md`）⇒ **不得**凭「change 已归档」推断（归档 ≠ 判据满足）⇒ ⚠️ **多报告核对规则**：同一 V 子项有多份关联验收报告（主 change + `gap-closure` / `test-gap-closure`）时 ⇒ **按时间序核对全部相关报告 + 当前代码** ⇒ **既不得只凭首份报告的 `partial` 判未满足**，**也不得只凭归档判满足**；⚠️ **历史零 diff 判据的取证规则**：核验区间 = 该判据所属 change 的**实施基线 commit → 实施终点 commit**，命令一律 `git diff <c1> <c2> -- <paths>`（**双 commit**）⇒ **禁止**单 commit `git diff <base>`（比的是工作区）· **禁止**拿当前 HEAD 或本批 `<BASE>` 当右端点；
  ② **未满足 ⇒ 保持未勾** 且在该条**末尾追加**真实原因（`分期延后：<improvement/change>` / `未实施：<缺口>` / `已知缺口：<登记出处>`）⇒ **禁止**把未满足写成满足；⇒ ⚠️ **两类信息必须分流，不得混写进 ADR**：**代码状态**（判据是否被代码满足）⇒ **进 ADR**（满足 ⇒ `- [x]`；未满足 ⇒ `- [ ]` + 行尾**三态之一**的原因后缀 ⇒ **不得**出现「审稿中 / 待复核 / 取证中 / 部分满足」等**进度语**）；**审稿进度**（取证到哪一步 / 证据链状态 / 复审轮次 / 审稿结论）⇒ **只进账本 §7**（`.rddf/reviews/adr-092-102-governance-review-2026-12-28.md`）⇒ ⇒ **ADR 正文零进度语**；
  ③ **判据本身不可执行 / 与其它已签批 ADR 矛盾 ⇒ 才修订判据**，且**必须逐条给出理由**（见 §判据修订与状态标注清单：**判据修订 2 条**（R-1 / R-2）· **状态标注 1 条**（R-3））；
  ④ **收口产出**：每条判据的最终状态（`- [x]` / `- [ ]` + 原因）**逐条可复核** ⇒ 验收报告落 `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` 的「逐条验收收口」节。
- [ ] **A2（判据修订 2 条 + 状态标注 1 条 · 逐条带理由 · 见 §判据修订与状态标注清单）** **判据本体（要检查的条件）被改的仅 2 条**（R-1 / R-2），**其余 92 条的判据本体零改动** —— 仅允许三类非本体改动：① `- [x]`/`- [ ]` **勾选状态**变更 ② 未勾行**行尾原因后缀**（A1②）③ **G-3 指定位置**（`ADR-098:196/197`）的**读者导航片段**插入（该两条属 92 条之内，但插入的不是判据本体）⇒ ⚠️ **G-4 在 6 处决策行 / 元数据行插入的 `⚠️` dated 导航指针不属本条三类** —— 那些行**不在 94 条判据之内**（是决策条款 / 元数据行）⇒ 其允许形态见 §范围 G-4 的落点形态（**原决策文字逐字保留 + 只加导航指针**）⇒ ⇒ **两个「3」必须解耦读**：**修订条目 = 3 条**（R-1 / R-2 / R-3 · 其中 **R-3 是状态标注**）· **承载修订后判据本体的 checkbox 行 = 3 个**（`ADR-096` V1 · `ADR-099` V1 · `ADR-099` V6）⇒ **两者不是一一对应**（R-1 覆盖 1 行 + R-2 覆盖 2 行 + **R-3 覆盖 0 行**）⇒ ⇒ **不得**混为一谈；附带的 D1 / D7② / `ADR-092:128` **不是 94 条之一** ⇒ 不计入 2/92 分母：
  ① **【判据修订 · R-1 · 文本核验口径澄清】ADR-096 V1**「以基线 `83380118` 为基准 … diff 为空」（**D1 `:32` 的同口径表述原文保留** ⇒ 其口径由 dated 段澄清）⇒ 改为「**固定双端点**核验 `git diff 83380118 86faeed3 -- <保护路径>`（该 change 实施基线 → 实施终点）+ 长期守护归常驻护栏 `verify_ch_cpu_no_cpu_dep.sh`」⇒ **理由**：该判据不由任何 CI 门执行（`grep -rn '83380118' scripts/ .github/ tests/` = 0 命中）⇒ 是**一次性历史承诺**；其**右端点未钉死** ⇒ 存在「对浮动 HEAD 的永久断言」的读法 ⇒ 该读法在多 change 并行推进下**必然失败**（实测 `83380118..86faeed3` 保护面 diff = **空**；`83380118..HEAD` 保护面 **10 个文件**非空 ⇒ **10 个全部**是 `86faeed3` 之后的改动）⇒ **恒红的判据无法勾选**；⚠️ **性质 = 文本核验口径修订（口径澄清 · 非范围收窄）**：只把右端点**钉死为固定双端点**，**不扩大也不缩小** **ADR-094 §7.2**（`:376-378`）**已签批**的实施期义务（该条本就明文「限**自身 change 的实施 / 验收范围** · 不被后续 change 继承 · 不授予新例外」）⇒ ⇒ **同族处理**：`ADR-092` V4 / `ADR-093` V7 / `ADR-094` V3 **未改判据本体**、按同一实施期承诺**直接打勾**；⇒ **仍须 dated addendum + oracle → critic 双审**（本批改的是 **Verification 段文本** ⇒ 不满足 `build.md:593` 豁免条件）；**不新增决策**（D1 的保护面清单与范围一字未动）。
  ② **【判据修订 · R-2 · 验收范围收窄（实质变更）】ADR-099 V1⑤ / V6**（两个 SoC 级根 / 每个 SoC 级根恰好一行 / `REGISTERED_SOC` 2→4）⇒ 改为「**首期仅 mini**；full 档随 `ch-riscv-full-soc-2026-12` 落地后补齐」⇒ **理由**：full 档**已正式登记为分期延后**（状态 `approved（待 builder P0）`）⇒ 判据无条件 ⇒ 恒不成立、无法勾选，且无法区分「按计划分期」与「静默未做」；⚠️ **核验区间被收窄**（首期只核 mini 档恰好一行 + `REGISTERED_SOC` == 3 ⇒ **full 档的核验义务被移出首期**）⇒ ⇒ **不是纯措辞改写**；性质 = **验收范围收窄（实质变更）** ⇒ **须 dated addendum + oracle → critic 双审**。⇒ ⚠️ **D7 ② 不是判据行**（决策表行）⇒ **不在本条的「改为」目标内** ⇒ 它的口径修订 = **文末 dated 注记 + 行内 `⚠️` 导航指针**（同 §范围 G-4 的落点形态）⇒ **不得**在本条把它写成「改为」；⇒ ⚠️ **V6 的「首期口径」只解决 `REGISTERED_SOC` 一项** —— V6 的其余子项（覆盖表 `soc` 桶 4 行 · `.non-product-lines` 增 3 行 · `CH_TRACKED_EXAMPLE_TARGETS` 增 2 个 TB · ADR-077 D4′ 枚举增 2 项 · `address-map-sites.tsv` 增 4 个地址常量）**未随首期落地** ⇒ ⇒ **V6 整体仍不可勾选**（⇒ 落笔时 V6 保持 `- [ ]` + 行尾三态原因 · 见 §7.3 `99-6`）；⇒ ⚠️ **G-4b（`ADR-077` 侧对称 dated 补充）** = 本条的**载体面之一**：G-4b 的 dated 段 MUST 写明 ① `ChRiscvMiniSocTop` **已随 mini 批落地**（2026-12-24）② `ChRiscvFullSocTop` **未随该批纳入**（延后）③ **增补时点** = full 档落地**同批** ④ **撤销触发条件** = 与 ADR-099 侧 G-4 清单的 `Amends ⑥` 行**同批撤销** ⇒ ⇒ **两侧口径必须一致**（同批双审）⇒ **G-4b 的落点 = 本条 A2②（dated 载体与内容）+ A3③（`ADR-077:393` 失效路径修正）**。
  ③ **【状态标注 · R-3 · 不属判据修订】ADR-092 D2「跨族转换…延后另立 ADR」** ⇒ 它是**背景陈述**、落点在**决策表行**（`ADR-092:128`）⇒ **不是 94 条之一** ⇒ 处置 = 加 dated 注记说明「**已由 ADR-098 承接并落地**（`ChCpuMemBridge`）」，**`ADR-092:128` 原文逐字保留**（照仓内 `ADR-092:42,50` 的 dated 体例）⇒ **理由**：该前提已被满足（`include/ch-cpu/core/mem_bridge.h` + 字段契约表 29 行 + `test_ch_cpu_mem_bridge` 双后端验收通过）⇒ 继续写「延后」= **与实施事实不符**；**不改任何决策条款**。⚠️ dated 注记**不得**冒称 `ADR-098:12` 反向引用了 ADR-092 D2（实测 `ADR-098:12` 的反向引用对象**含 ADR-093 V8**（另有 ADR-094 D3））⇒ 由 ADR-092 **自行**注记。
- [ ] **A3（元数据回填 · 非判据）** ① 8 篇 ADR 的 `- **关联 change**:` 字段行改指**实际存在**的 `openspec/changes/archive/<date>-<name>/` 路径（**8 篇 / 9 处指针**；逐条 `test -e`）② ADR-094 / 098 / 099 的 `- **AC 映射**:` 字段行按**子项级三态**回填（① 已被归档 change 的某条 AC 覆盖 ⇒ **精简指针** `承接方全名/AC-id`（**AC 标题与 proposal 行号不在字段行内联** ⇒ 统一见主审账本 **§7.6 索引**）· 逐条取证见 **§7.3**）；② 已被 approved improvement 覆盖但其 change 未 P0 ⇒ 引用该 improvement 的 `## Acceptance` 条目 + 「change AC 待 P0 后回填」；③ 连既有 improvement 的 A 都不覆盖 ⇒ 「暂缺（未承接）」+ 延后登记③ **9 行失效路径清单（6 个不同缺失路径字符串 / 9 行发生位置 · 2026-12-28 实测）**：`ADR-092:7` · `ADR-093:7`（`generic-interconnect-architecture-2026-12/`）· `ADR-094:7` · `ADR-095:7`（`interconnect-real-protocol-adapters-and-examples/`）· `ADR-096:7`（`ch-cpu-stream-native-2026-12/`）· `ADR-097:7`（`ch-cpu-isa-independent-core-2026-12/`）· **`ADR-098:207`**（`ch-riscv-mini-soc-2026-12/` ⇒ **G-3b** ⇒ 改指 `openspec/changes/archive/2026-12-24-ch-riscv-mini-soc-2026-12/`）· **`ADR-077:393`**（同串 ⇒ **G-4b** ⇒ 改指同一 archive 路径）· **`ADR-083:27`**（`axi-address-map-single-truth-closure-2026-11/design.md` ⇒ **G-8** ⇒ 改指 `openspec/changes/archive/2026-11-30-axi-address-map-single-truth-closure-2026-11/design.md`）④ **残留校验 MUST 用「带 `openspec/changes/` 前缀的完整旧路径」**（**不得**用裸目录名）—— 原因：新的 archive 路径**以旧目录名作子串**（`openspec/changes/archive/2026-12-24-ch-riscv-mini-soc-2026-12/` 内含 `ch-riscv-mini-soc-2026-12/`）⇒ 用裸串 grep 会**自噬假红**；⇒ 校验式 = 对下列 **6 个完整旧路径串**逐条 `grep -rnF -- '<完整串>' <文件>` **命中数 = 0**：`openspec/changes/generic-interconnect-architecture-2026-12/` · `openspec/changes/interconnect-real-protocol-adapters-and-examples/` · `openspec/changes/ch-cpu-stream-native-2026-12/` · `openspec/changes/ch-cpu-isa-independent-core-2026-12/` · `openspec/changes/ch-riscv-mini-soc-2026-12/` · `openspec/changes/axi-address-map-single-truth-closure-2026-11/design.md`；⇒ 且**必须覆盖全部 9 个涉及文件**（`ADR-077` · `ADR-083` · `ADR-092` · `ADR-093` · `ADR-094` · `ADR-095` · `ADR-096` · `ADR-097` · `ADR-098`）⇒ **不得**只查其中一部分（漏查 = 判据形同虚设）⑤ 改后 9 处指针路径**逐条 `test -e` 存在** ⑥ **AC 编号 MUST 带承接方全名限定**（因 ADR-098 的 5 个 change 同用 `A1`–`A8`）⑦ **执行前 MUST 逐一核实**每个来源 proposal 的**实际验收标准段名**（`## Acceptance` / `## 验收标准` / `## Acceptance Criteria` 三种可能）**不得假设统一** ⑧ **不修订「ADR 完成标志第 4 条」**（形态 ② 恰好满足其「已登记」分支）。
- [ ] **A4（术语 / 编号 / 导航 · 非判据）** ① **G-2**：ADR-098:210-211 的 Amends ②/③ 标签与 ADR-099:12-13 对齐（**改标签，不动条款正文**）② **G-3**：ADR-098:196（V4）/ :197（V5）各加**读者导航**片段（在**同一 `- [ ]` 行内**、紧跟 `**V4 …**：` / `**V5 …**：` 前缀之后；V4 → 「Amends ④/⑤」、**V5 → 只标「Amends ⑤」**；**checkbox 行数不变**）③ **N-2**：ADR-094:42 与 :308 两处「标记弃用」→「公开弃用」+ §7.1 表 #1 与 V10 锚点**取齐**（`test_axi_lite_verilator_e2e.cpp` 的覆盖被显式说明）④ **N-3**：ADR-101:195 补 `ADR-100:154-162` 行号 ⑤ **N-1**：ADR-096:100（D5 L5）加「归位条件**至今未兑现**（**2026-12-28 实测** `tests/test_ch_cpu.cpp` 的 `DUAL_BACKEND_TEST_PAIR(` 调用数 = **0**）」——**只写这一个必要事实**，对比数字不进 ADR 正文（防漂移）。 ⚠️ **MUST NOT 修改 V10 判据行**（`ADR-094:400-405` 属 92 条之一，「机判口径唯一」是判据本体）⇒ 只在 §7.1 表 #1 **或说明文字**中注明 `test_axi_lite_verilator_e2e.cpp` 为**补充证据** ⇒ **不构成第 3 处判据修订**。
- [ ] **A5（architect 契约扩展 · 3 处 dated · 归本稿执行）** ① **G-8**（ADR-083 dated）：P2′ 符号清单「4 组」→ **新增第 5 组**（`ch::ch_cpu::kToHostAddr`）· `normalize()` 的命名空间归一 · **探针取值源仅在「库层内」扩展**（新增 `include/ch-cpu/riscv/rv32i_mem_map.h` 的 `kToHostAddr`）⇒ **硬禁止**：探针 include 扩到 `examples/` 整体 / 成为**任意装配层取值源** / 以 glob 扩展符号集 · **同批原地修正 `ADR-083:27`** 的失效 change 路径（改指已实测存在的 `openspec/changes/archive/2026-11-30-axi-address-map-single-truth-closure-2026-11/design.md`）② **G-9**（ADR-099 D1 dated）：三个 SoC 窗口 base/size 属 **SoC 产品形态载体** ⇒ 归**装配层**（`examples/ch-riscv-soc-common/`）⇒ **不是库层表** ⇒ 且**不得**下沉到 `ch-dev`（D4 通用性原则明确排除）③ **G-10**（ADR-099 D7 ⑩ dated）：「登记」口径明确为「**在 `address-map-sites.tsv` 头部盲区台账具名登记亦算登记**（并注明取值由既有 SoC 端到端 / 窗口几何判据守护）」⇒ 使第二份的 R2 支可闭合。
- [ ] **A6（双审 + 审稿落点）** ① 本批 **oracle → critic（arch 档）双审**（**无条件双审 · 不整批豁免 · 无分支** —— `build.md:593` 的豁免要求「不增删 bullet / 不改表格行 / 不动章节标题 / 决策条目 / 选项对比表 / 后果章 / **Verification 章** / Status 行」，而本批**改 Verification 章的勾选状态**（判据**内容**未改、仅**勾选状态**变更）⇒ ⇒ **豁免条件不成立 ⇒ 一律走 oracle → critic 双审路径**；批内随审稿材料逐条说明「判据**内容**未改、仅**勾选状态**变更」即可，**不得**再把「是否属豁免」作为分支留给 critic）② 审稿记录**追加**到各 ADR **既有** `.rddf/reviews/ADR-*.md` 末尾（既有行零删改）③ ADR-077 的元数据字段名为 `- **审稿记录**:`（**不是** `- **审稿指针**:`）⇒ 若需追加指针则该字段行属本稿的改动面。
- [ ] **A7（护栏 + 簿记 + 计数锚点）** `bash scripts/verify_docs_links.sh` 绿 · `bash scripts/verify_agents_size.sh` 绿 · `bash scripts/verify_guard_reachability.sh` 绿 · `bash scripts/verify_examples_rtl_sim_coverage.sh` 绿；**本稿不新增护栏、不新增测试** ⇒ 根 `AGENTS.md` 四个 CI 锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES`）**零 diff**。


