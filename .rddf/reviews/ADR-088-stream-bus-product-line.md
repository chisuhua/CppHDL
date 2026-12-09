# ADR-088 审稿记录 —— stream-bus 产品线（并行轨）

> 载体 = architect 产出形态契约「ADR 完成的标志」第 5 条。过程日志集中于此，ADR 正文只留指针。
> 产物：`docs/adr/ADR-088-stream-bus-product-line.md`
> 审查链：oracle ×2（首轮 BLOCK → 复审 APPROVE）· critic ×2（首轮 REJECT/1 BLOCKER → 复审见文末结论）

---

## 0. oracle 调用前的意图检查点（architect 路径）处置

- 意图陈述齐备且只有 1 种合理解读（问题 = 引擎进产品被 ADR-086 D1 挡住；边界 = 仅适配器/装配，不改 IP 内部）⇒ 按检查点表第 1 行**直接调 oracle**，未触发 metis 轮。
- 审查域：项目 ADR（`docs/adr/**` 非治理面）⇒ 按「其他审查/架构审查」口径，不需要 `审查域: 治理面` 声明。

## 1. oracle 首轮（会话 ses_da4706ba7ffeT3ezs9g3Yko5Sy）

**判定: REJECT（BLOCKER）**

| # | 级 | finding | 处置 |
|---|---|---|---|
| B1 | BLOCKER | 新地址表与 EngineMS ERR 哨兵未闭合：`decode` 未命中返回 N、引擎判 `tgt!=S`，无 `N==S` 守卫；`N<S` ⇒ 静默错路由落 L2（恒 OKAY+地址回绕 ⇒ 写坏主存）、`N>S` ⇒ 挂死/误判 | ✅ D3 增「硬不变量」条 + V8 编译期守卫（`static_assert(N==S)` + `N<S`/`N>S` 编译失败反例）；长期修法（decode 返回 {target,mapped}）立改进 backlog |
| B2 | BLOCKER | D5/V2 观测面漏真实丢写：`store_count`=核提交事件对路由盲；末 store 无读回；根端口面无 rdata/resp/ID；「逐值」表述不可执行 | ✅ D5 重写：结论收窄（互连+适配器层回归证据）+ 写路径落点证据（读回哨兵/test-only 监视）+ 变异「末次 store W 拍删 ⇒ 红」+ 观测矩阵（精确/下界/集合）+ `kCycles`=超时上限 + 「终值+连续 K 拍稳定」完成条件 + 语料激励层排除 `kReserved` |
| B3 | BLOCKER | D3/V3 混淆总线完成 DECERR 与系统不挂死；V3 只测引擎 fixture 不能证明产品适配路径；`arlen` 误 tie 时「只回一拍」测不出 | ✅ D3 拆「总线层 / ISA 层」；V3 重写 = 穿透实际交付 wrapper/FullAdapter + `arlen+1` 拍 + 逐拍 DECERR + 末拍 + ID 回显 + 末 W 后保持型 B |
| SF4 | SHOULD_FIX | D3 派生口径 + MMIO 归属两种读法（保留 Lite 互联 vs EngineMS-Lite） | ✅ 拍板 = **单一 EngineMS 统一路由**（axil 经 LiteAdapter 作 M、`AxiDmaLiteRegs` 作 S、未实现段 ERR）。⚠️ 与 oracle 建议（保留 Lite 互联）相左——显式分歧记入 D3/§6，复审通道 = V7 失控（已给可判定定义）⇒ oracle 复审认可为「可接受的显式分歧」 |
| SF5 | SHOULD_FIX | kCycles 自我调节 / 排除段扩大化 / 时序程序不能一律逐值 | ✅ 并入 D5（下界/集合关系 + 排除面精确到 `[kReserved.base, +size)` + 其它故意差异逐项登记） |
| SF6 | SHOULD_FIX | D1 允许 bugfix 与 V1 diff 为空矛盾；目录冻结冻不住传递依赖；两 TB 复制演化风险 | ✅ D1 manifest 化（基线 commit/固件哈希/期望/允许变更面 + 传递依赖入约束 + 共享语料单一真相） |
| SF7 | SHOULD_FIX | V4 文本形态 ≠ 连通证明；V5 登记表 R2 只扫 include/** 的 examples 缺口；V6 「跑通」未指定形态/命令/期望 | ✅ V4 逐字段契约+行为反例；D6 登记落点缺口归设计步裁定；V6 两形态同一独立 SV TB + 固定判据集 + 端口表手推期望 + 层次化非退化 |
| NIT | NITS | `stream_interconnect_s6.h:13-17` / `stream_interconnect.h:14-15` 陈旧 ERR 注释与实现矛盾 | ➡️ 移交 builder tasks（代码面，不入 ADR）；已登记本会话事实面板 |

## 2. oracle 复审（同会话）

**判定: APPROVE** — B1 CLOSED（`ADR-088:45-50,120`）· B2 CLOSED（`:69-76,114`）· B3 CLOSED（`:55-58,82,115`）· SF4 分歧「可接受，非新 BLOCKER」（`:51-54,119,126`）。

## 3. critic 首轮（会话 ses_da45a5cafffet9aBvyPv7ci3ix）

**审查结论: REJECT · mergeable: no · scope_exceeded: false**

| # | 级 | finding | 处置 |
|---|---|---|---|
| C-B1 | BLOCKER | D3/D6「取指侧 DECERR ⇒ **核冻结**（非 trap；DECERR→trap 属 core 内部改动需另立 ADR）」与 **ADR-071 v1.3（Accepted）**冲突且未走取代流程：`reason∈{2,3}` 已改**陷入**；trap 通路已接线（`rv32i_full_pipeline.h:188,631`）⇒「需另立 ADR」的范围前提不成立；真实终态 = 陷入 ⇒ trap loop/handler | ✅ 已复核证据链成立后全文改写（§2.3 ISA 层条 / §2.6 / §6 末条）；「不挂死」限定总线协议活性；数据侧不可见仍为已知边界。⚠️ 连带发现：`.rddf/handoffs/next-session-2026-12-09-stream-bus.md` 与 `include/axi4/AGENTS.md` 须知段的「取指冻结」表述同源过时 ⇒ 已登记 builder/design 步文档订正义务 |
| CSF1 | SHOULD_FIX | D2「mini 核复合体」术语错（核复合体=full 线 117 端口；mini 无对外 full 面 ⇒ 照字面不可装配） | ✅ 改「full 核复合体」+ mini stream 变体 = 新顶层重装配（不动 `Rv32iCoreTop`），端口取舍归设计步 |
| CSF2 | SHOULD_FIX | D4「MUST NOT 内联」缺对象且引用错段（ADR-087 D3.1 无此条、D5 反称引擎为内联组合 helper） | ✅ 恢复限定语「端口结构体 MUST NOT 脱离 `__io`」+ 出处 D3.1+D5 |
| CSF3 | SHOULD_FIX | D4 契约表缺 DMA 数据面腿（是否上引擎未裁定 ⇒ ADR-084 关联悬空） | ✅ 裁定 = 不上引擎（legacy 同型 · ADR-084 不变），上引擎列为非目标 |
| CSF4 | SHOULD_FIX | 库层表 `rv32i_mem_map.h:114-119` 的 s2 挂死描述与 stream 线不继承语义并存 ⇒ 单一真相表承载两套路由语义 | ✅ change 带 dated 订正义务（D3 派生口径段） |
| CSF5 | SHOULD_FIX | V1「基线」随 bugfix 推进未定义（恒红/恒真两难） | ✅ 基线 = manifest 登记态，随已过审变更推进 |
| CSF6 | SHOULD_FIX | V7「失控」不可客观判定 | ✅ 口径修改需求出现即 design_drift；重试 >3 轮同 verifier 预算 |
| CSF7 | SHOULD_FIX | §4 缺回滚路径（对照 ADR-086/087 均有） | ✅ 补「回滚路径」小节 |
| CSF8 | SHOULD_FIX | D3 ADR-081 引用宜点名断言分工（派生断言 vs 复用重叠守卫，禁第二份判据） | ✅ 已写死 |
| CNIT | NITS | 根数 22/29/19 钉入 V4 · `s6.h:197`/`full_soc_l2.h:232,308`/`:192-196` file:line 补钉 | ✅ 已钉 |

## 4. critic 复审（同会话 · 只验闭合）

**审查结论: APPROVE_WITH_CONDITIONS · mergeable: yes · scope_exceeded: false**

- 首轮 BLOCKER（ADR-071 v1.3 冲突）= **CLOSED**：闭合链逐环复核通过（`ADR-088:62` ↔ `rv32i_full_pipeline.h:623-625,631,659,188`）；错误范围前提已删；隐性反转消除。
- 首轮 8 条 SHOULD_FIX 处置**逐条已核、均闭合、未引入新冲突**；复审带出 2 条新 SHOULD_FIX + 2 NIT，**均已在本 patch 收口**（预算规则：SHOULD_FIX 不触发第 3 轮，改动登记于此）：

| # | 级 | finding | 处置 |
|---|---|---|---|
| R-SF1 | SHOULD_FIX | D2 mini 段范围口径不闭合（在不在本 ADR 内未声明 · 与 §4「两套/两线」不咬合 · 无 V 判据 · ADR-078 D1 触界风险） | ✅ 采「纳入」口径：mini stream 变体 = IP 级第三形态（本 ADR 范围内 · 交付可后置）；「变体≠产线」边界钉死（承重不住 ⇒ design_drift 交回）；补 V9 + §3-D 选项行 + §4 负面口径同步 |
| R-SF2 | SHOULD_FIX | D6 悬空交叉引用（「V3/V7 只测既有语义」但两判据正文无取指侧条目 ⇒ 陷入/trap loop 无验收载体） | ✅ 取指侧联动判据并入 V3（`dbg_illegal_reason=2` + mepc/mcause + PC→mtvec）；D6 改为「判据落在 V3，本线不新增 ISA 判据」 |
| R-NIT1 | NITS | V1 diff 机械对象未钉（登记态 ≠ 代码快照） | ✅ V1 补「diff 对象 = manifest 基线 commit + 已登记偏差单列」字段定义义务 |
| R-NIT2 | NITS | trap loop 未进 §4 风险栏 | ✅ 已补一行 |

**最终判定（arch 档）**：BLOCKER = 0 · mergeable: yes ⇒ Status 转 **Accepted**。

## 5. 遗留移交清单

| 项 | 归属 |
|---|---|
| `stream_interconnect_s6.h:13-17` + `stream_interconnect.h:14-15` 陈旧 ERR 注释同步 | builder tasks |
| `rv32i_mem_map.h:114-119` s2 描述 dated 订正（限定 legacy 装配语义） | change 交付项 |
| handoff/AGENTS「取指冻结」过时表述订正 | 设计文档 + builder |
| `decode` 返回 `{target,mapped}` 的类型级修法 | 改进 backlog（不入本线） |
| 数据侧 DECERR→ISA 可见化 | 非目标 · 另立决策 |
