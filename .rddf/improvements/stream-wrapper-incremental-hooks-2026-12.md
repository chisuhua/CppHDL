---
name: stream-wrapper-incremental-hooks-2026-12
priority: P2
source: >-
  change `stream-interface-hw-and-soc-2026-12` 的 2026-12-10 **覆盖审计**建议（G-c / G-d / G-e）
  ⇒ 归档 tasks ⑦（用户 2026-12-11 裁决**一并分期**）—— 封装增量面三钩子
  （建议一个 D6 用例覆盖）· ⚠️ 契约原文 = 设计文档 §2.5 **I2「per-leg 单 outstanding」**
  （**不是** per-master）⇒ 本稿据契约订正。
phase: phase-6
category: axi4
type: feature
状态: "✅ **已完成并归档**（2026-12-15 归档） · 原记录：draft（planner 起草 2026-12-12 · metis 第 1 轮已处置）"
created_at: 2026-12-12
evidence: unmeasured
---

# Improvement: stream 线**封装增量面**的三钩子判据（D6 用例）

**主题**: stream-bus 产品线并行轨（ADR-088 · FullAdapter · stream SoC · golden 差分）
- **关联 ADR / 设计**: ADR-088 D5（并发 / 映射语义）· **设计权威 §2.5 I2「per-leg 单 outstanding」**
  （`docs/architecture/stream-bus-product-line-design.md:57`）· ADR-060（端口策略）
- **上游 change**: `stream-interface-hw-and-soc-2026-12`（已归档 2026-12-11 · b6.5 ⑦ 分期）

> ⚠️ **本稿的初版口径已被 metis 复核推翻**（2026-12-12）：初版把钩子③写成「**同 master** 在途时
> 第二笔 MUST 不转发」⇒ ⇒ **与契约原文冲突** —— §2.5 I2 写的是「**per-leg** 单 outstanding」，
> 且明确「**接入多 outstanding master ⇒ design_drift**」（不在本线范围）⇒ ⇒ 已按契约订正。

## 架构依据

- **契约原文（设计权威 §2.5 I2 · 逐字）**：
  > **I2 per-leg 单 outstanding**：引擎 ERR 平面与 act 平面**并行**、`er_ar` 只查
  > `act==0 && er_act==0`（`s6.h:365`）⇒ 同 master 多 outstanding 会 R 平面串流。
  > **本线三腿均单 outstanding**（D-L1 req 单发 · I 腿 mux 串行 · Lite 腿 tie）；
  > **接入多 outstanding master ⇒ design_drift**。
  ⇒ ⇒ 钩子③ = **per-leg**（腿级）单 outstanding，**不是** per-master。
- **覆盖审计结论（2026-12-10）**：stream SoC 的**封装（wrapper）层**缺三组判据 ——
  ① **mapped 写的 B 转发**（从侧回 `bvalid` ⇒ 回传到 master）
  ② **S 侧非 OKAY（SLVERR）透传**（下游报错 ⇒ wrapper **原样透传**，不吞不改）
  ③ **per-leg 单 outstanding 门控**（同一腿上一笔在途时，第二笔 MUST **不转发**）。
- **既有判据面**：`examples/stream-full-soc/tests/test_stream_full_decerr.cpp` 已有
  D1 / D1b / D2 / D3 / D4 / D5 + v7A / v7B / v7C ⇒ ⇒ **三钩子不在其中**。
- **引擎侧已实现的依据（实测行号 · 性质 = 回归防护）**：
  · B 转发平面：`include/axi4/stream_interconnect_s6.h:240-261`（`br = select(sel, s[j]->bresp, br)` ·
    `m[i]->bresp = select(act_i, br, ...)`）· 写事务完成 = **B 握手**（`:203-204` `b_fire`），
    **不是** `wlast`。
  · R 透传平面：同文件 `:405-419`。
  · 在途门控：`:182`（AW 放行 = `act[i]==false && ew_act[i]==false`）· `:183`
    （`m[i]->awready = aw_fire | err_aw`）· 读侧 per-slave busy `:123`。
  · ERR 分支给 DECERR：`:253`（`bresp = select(act_i, br, select(bp, 3_d, 0_d))` ⇒ **DECERR = 3**）
    ⇒ ⇒ **SLVERR = 2**（AXI 响应码：OKAY 0 / EXOKAY 1 / SLVERR 2 / DECERR 3）。
- **缺口性质**：覆盖审计的**建议性增量面** · **非**上游 change 的 AC 点名项 ⇒ 用户 2026-12-11
  裁决**分期**（不并入已归档 change）。

## 范围

- **In Scope**:
  - 一个 **D6** 用例覆盖三钩子（建议同一 `TEST_CASE` 内三个**独立 SECTION**）：
    ① mapped 写的 **B 转发**（从侧回 `bvalid` ⇒ master 侧可见）
    ② **S 侧 SLVERR 透传**（从设备返回非 OKAY ⇒ wrapper 原样透传 `bresp` / `rresp`）
    ③ **per-leg 单 outstanding 门控**（同一腿上一笔在途 ⇒ 第二笔 MUST 不转发）
  - **每钩子独立 Rig**（独立复位 / 独立建模）⇒ ⇒ 避免「上一钩子的在途」污染下一钩子。
  - **观测窗口**：先把 `m*.bready` / `m*.rready` **拉 0**（Rig 默认 **tie 1**）⇒ 再采样
    `bvalid` / `rvalid` ⇒ ⇒ 否则响应可能**同拍被消费** ⇒ 采样漏掉（假绿）。
  - **地址 / 从口矩阵写死**：用哪条腿、哪个从口、**mapped 地址**（非 ERR 段）⇒
    判据不随夹具默认值漂移。
  - 判据落点：`examples/stream-full-soc/tests/test_stream_full_decerr.cpp`（**同文件**新增
    ⇒ ⇒ 不新增 ctest target ⇒ 锚点不变）。
- **Out Scope**:
  - 引擎实现（`include/axi4/stream_interconnect_s6.h` 一律不改 —— 本项是**判据面**）。
  - **多 outstanding master**（契约明示 = **design_drift**，不在本线范围）⇒ ⇒ 钩子③**不做**该形态。
  - 层次化形态（属独立项 `hier-struct-port-member-direction-2026-12`）。
  - lite 线 / mini 线。
  - **若**三钩子实测暴露实现缺陷 ⇒ 缺陷**另案**（`backlog: stream-wrapper-hooks-impl-defect`，
    不在本项内修）⇒ ⇒ 但处置路径见 §Acceptance 的「缺陷暴露怎么办」条（**不静默死锁**）。

## Why

- **现状**：封装层是 stream 线对外的**第一道门面**（master 只看得到 wrapper 的端口）⇒ ⇒
  门面上的三个语义钩子（写响应回来 / 从侧错误透传 / 同腿不并发）恰恰是**产品面用户会踩**的，
  而当前判据面**一个都没钉**。
- **漏了会怎样**：① B 不回传 ⇒ master 的写事务**永久挂起**（典型死锁）
  ② SLVERR 被吞 ⇒ master 看到 OKAY ⇒ **静默数据错误**（比挂死更危险）
  ③ 同腿并发 ⇒ 响应**错配**（把 A 的响应给 B）⇒ 数据错乱。
- **为什么不是 P1**：三者都**不是**上游 AC 的点名项（覆盖审计的建议性增量面）⇒ ⇒ 覆盖面补齐；
  且**当前未观察到故障**（无实测红）⇒ 与「层次化 bundle 接口裁决」（P1 · 产物不可用）不同档。
- **本项的真实目的（不只是「补覆盖」）**：在产品面发布前把封装层三处用户可踩语义**钉住**；
  ⇒ ⇒ 因此「判据必须绿」与「抓到缺陷怎么办」必须**同时**有路径（否则二者死锁）。

## What Changes

1. **钩子①（B 转发）**：发一笔 **mapped 写** ⇒ 从侧回 `bvalid` / `bid` ⇒ ⇒ 断言
   **master 侧**在**有界拍内**看到 `bvalid` 拉高 + `bid` 回显正确。
   ⚠️ 写事务完成 = **B 握手**（引擎 `b_fire`，`s6.h:203-204`）⇒ ⇒ 判据以 B 握手为完成点，
   **不是** `wlast`。
2. **钩子②（SLVERR 透传）**：从侧返回 **SLVERR(2)** ⇒ ⇒ 判据 = **逐值相等**：
   从侧注入的 `bresp` / `rresp` 值 **==** master 侧观测值（⚠️ 不是「master 看到非 OKAY 即可」
   —— 那会放过「吞成 DECERR / 改成 OKAY / 取反」三类错误）。
   ⇒ ⇒ **前提**：**mapped 地址**（否则走 ERR 分支 ⇒ 引擎给 **DECERR(3)**，混进断言）
   + **写 / 读两向**（`bresp` 与 `rresp`）+ 读方向**逐 beat** 判 `rresp` 且 `rlast` 只在末拍。
   ⇒ ⇒ **slave 侧观测**（防止「wrapper 自己造了个好码」）。
3. **钩子③（per-leg 单 outstanding）**：同一腿发起第一笔（保持在途）⇒ 再发第二笔 ⇒ ⇒
   - 第二笔 MUST 打**同一腿的另一个空闲从口**（⚠️ 打同一从口 ⇒ 被 **per-slave busy**
     （`s6.h:123`）挡住 ⇒ ⇒ 「删掉 per-leg 门控」的变异**仍绿** ⇒ ⇒ 判别力为零）
   - 判据 = 在途期间 **master 侧 `awready == 0`**（⚠️ 「从侧看不到第二笔」**弱于**契约 ——
     「接受后丢弃」会造**幻影 AW**）**且** 目标从口侧**零 AW 握手**
   - **B 握手**后第二笔才被转发
   - ⚠️ **方向写死 = 写方向**（引擎的写侧 `act[i]` 与读侧 `act[i]` 是**两套寄存器**
     ⇒ 「同腿单 outstanding」只对同方向成立 ⇒ ⇒ 读方向**另案**（`backlog: stream-wrapper-hooks-read-direction`）或明示不判）。
4. **观测窗口**：每钩子先把 `m*.bready` / `m*.rready` 拉 **0** ⇒ 再采样 ⇒ ⇒ Rig 默认 **tie 1**
   ⇒ 否则响应可能同拍被消费。
5. **缺陷暴露的处置路径（不静默死锁）**：三钩子**先写探针**（不进 ctest，或加 `[probe]` 标签）
   ⇒ ⇒ 若探针红 ⇒ 本项产出 = **新 improvement**（`backlog: stream-wrapper-hooks-impl-defect`）
   + 探针保留 ⇒ 若探针绿 ⇒ 探针**转正式判据** ⇒ ⇒ ⇒ **禁止**「判据 MUST 绿」与「缺陷**另案（backlog: stream-wrapper-hooks-impl-defect）**」
   同时成立而无路径。

## Acceptance

- [ ] **缺陷暴露怎么办（先于三条钩子）**：探针先行路径已写定（探针 → 红 ⇒ 新 improvement +
      探针保留 / 绿 ⇒ 转正式判据）⇒ ⇒ 无「必须绿 vs 缺陷**另案（backlog: stream-wrapper-hooks-impl-defect）**」死锁。
- [ ] **钩子①**：mapped 写 ⇒ B 响应**回传到 master**（`bvalid` 在有界拍内拉高 + `bid` 回显正确）
      —— 判据直接观测 **master 侧端口**；完成点 = **B 握手**（非 `wlast`）。
- [ ] **钩子②**：**mapped 地址** + 从侧返回 **SLVERR(2)** ⇒ wrapper **原样透传** `bresp` / `rresp`
      —— 判据 = **从侧注入值 == master 侧观测值**（逐值相等 ⇒ 负向：不得吞掉 / 不得改写为
      OKAY 或 DECERR / 不得取反）；读方向逐 beat 判且 `rlast` 只在末拍；**slave 侧同时观测**。
- [ ] **钩子③**：同一腿第一笔在途 ⇒ 第二笔（打**同一腿的另一空闲从口**）MUST **不被转发** ⇒
      判据 = 在途期间 **master 侧 `awready == 0`** + 目标从口侧**零 AW 握手** + **B 握手后**
      第二笔才被转发。**方向 = 写方向**（读写两套 act 寄存器）。
- [ ] **观测窗口**：每钩子先把 `m*.bready` / `m*.rready` 拉 0 再采样（防同拍消费 ⇒ 假绿）。
- [ ] **每钩子独立 SECTION + 独立 Rig**（三钩子都是多拍握手 + 状态寄存器残留 ⇒ 串联会互相污染）。
- [ ] **手推期望**：三钩子的期望值**手推**（禁抄仿真输出）⇒ 期望与断言分离。
- [ ] **变异自证**：三钩子**各有一条**变异自证 ⇒ 分别打掉 ① B 转发 / ② 吞掉 SLVERR /
      ③ 放开 per-leg 门控 ⇒ 对应判据 MUST 变红 ⇒ 还原后复绿。
      ⚠️ 变异在**库层**（`stream_interconnect_s6.h`）⇒ **还原后 MUST 全量重建**（二进制也是状态）。
      ⚠️ 钩子③ 的变异必须打掉**per-leg 门控**（`:182`）⇒ **不是** per-slave busy（`:123`）
      ⇒ ⇒ 否则变异恒绿（无效变异 MUST 如实登记）。
- [ ] **不回归**：既有 D1–D5 + v7A/B/C 零回归；`ctest -L base` 全绿。
- [ ] **后端范围登记**：本 target **无** `verilator_e2e` 标签（`examples/stream-full-soc/CMakeLists.txt`
      的 `LABELS "base"`）⇒ ⇒ 三钩子 = **interpreter-only** ⇒ ⇒ **锚点不变**
      （`CTEST_TOTAL` / `EXAMPLES_TEST_SOURCES` / `DUAL_BACKEND_PARITY_*` / `VERILATOR_E2E_TOTAL`）；
      ⚠️ 若改双后端 ⇒ 上述锚点**必须**同步。

## Capabilities

- **既有 capability 扩面**：`stream-bus-product-line` —— 封装增量面三钩子进判据面
  （**不改** A7 / A8 原文，只增覆盖）。
- **既有 capability 对齐**：§2.5 **I2（per-leg 单 outstanding）** —— 本项把 I2 从「**本线三腿
  均单 outstanding**」的**现状声明**升级为**机械判据**（⇒ 契约从「注释」变「可执行」）。
- **不新增 capability**：只补判据，不引入新的对外能力面。

## Impact

- **影响面**：**仅测试面**（同文件新增 `TEST_CASE`）⇒ ⇒ 无产品行为风险、无库层改动。
- **性质 = 回归防护**（而非缺陷修复）：引擎侧三条**已实现**（B 转发 `:240-261` · R 透传 `:405-419` ·
  在途门控 `:118-125,171-183`）⇒ ⇒ **若实现已正确则首跑全绿** ⇒ ⇒ **判别力全部由变异自证承担**
  ⇒ ⇒ 这正是「变异自证」在本项里**不可省**的原因（不是形式要求）。
- **风险**：低。需注意 ① 三钩子串联 ⇒ 状态残留污染（⇒ 独立 Rig）② Rig 默认 tie 1 ⇒ 同拍消费
  ⇒ 假绿（⇒ 观测窗口）③ 钩子③ 打同一从口 ⇒ per-slave busy 掩盖 ⇒ 变异恒绿（⇒ 换从口）。
- **收益**：① 封装层三处「用户会踩」的语义被钉住 ② I2 从「注释声明」变成「机械判据」
  ③ 覆盖审计的 G-c / G-d / G-e 三条建议**闭环**（可追溯到具体判据）。
- **不做会怎样**：门面语义无判据 ⇒ 出问题时**只在产品面暴露**（挂死 / 静默数据错误 / 响应错配）
  ⇒ 定位成本高。

## metis 结论

> **planner 的固定审查者** = `metis`（新建 improvement ⇒ 1 轮）⇒ 下表**逐条**应答
> （每条要么已落进本草案，要么写明「不采 + 理由」）⇒ ⇒ **无一条「只列不改」**。
> ⚠️ **本轮 metis 的最重要产出 = 钩子③ 与契约原文冲突**（见 #29）⇒ ⇒ 本稿已按契约订正。

### metis 第 1 轮处置记录（2026-12-12 · 30 条 finding 全处置）

> ⚠️ **本轮 metis 的最重要产出 = 钩子③ 与契约原文冲突**：初版写「**同 master** 在途时第二笔
> MUST 不转发」⇒ ⇒ 而设计权威 §2.5 **I2 = 「per-leg 单 outstanding」**，且明示
> 「**接入多 outstanding master ⇒ design_drift**」⇒ ⇒ 本稿已按契约订正。

| # | finding（metis） | 处置 |
|---|---|---|
| 23 | **P0** 钩子③ 重写：第二笔 MUST 指向**另一个空闲 slave**（否则 per-slave busy 已挡住 ⇒ 变异恒绿）；判据 = 在途期间 **master 侧 `awready == 0`**（不得「接受后丢弃」）+ 目标 slave 侧**零 AW 握手**；B 握手后第二笔才转发 | **采**：What Changes 第 3 条重写 + Acceptance 钩子③ 条；并**订正方向**：引擎写侧 `act[i]` 与读侧 `act[i]` 是**两套寄存器** ⇒ ⇒ 判据**写死「写方向」**；**已核对** `s6.h:182`（AW 放行 = `act==0 && ew_act==0` · per-leg 门控）与 `s6.h:123`（读侧 per-slave busy）|
| 24 | **P0** 钩子② 补前提与形态：**mapped 地址**（否则 ERR 分支给 DECERR）+ **写/读两向** + 不等式化判据 `resp == SLVERR(2)` + slave 侧观测 | **采**：What Changes 第 2 条 + Acceptance 钩子② 条；**已核对** `s6.h:253`（ERR 分支给 `3_d` = DECERR）⇒ ⇒ **SLVERR = 2** 成立；读方向「逐 beat 判 `rresp` + `rlast` 只在末拍」已落 |
| 25 | **P0** 观测窗口：先把 `m*.bready` / `m*.rready` 拉 0（Rig 默认 **tie 1**）⇒ 再采样 `bvalid`/`rvalid` | **采**：What Changes 第 4 条 + Acceptance「观测窗口」条 + In Scope；**已核对** `test_stream_full_decerr.cpp` 的 Rig 确实 `bready=1` / `rready=1` tie 1 |
| 26 | **P0** 缺「若暴露实现缺陷怎么办」的闭合路径（否则「判据 MUST 绿」与「缺陷另案（backlog: stream-wrapper-hooks-impl-defect）」死锁） | **采**：What Changes 第 5 条（探针先行：红 ⇒ 新 improvement + 探针保留 / 绿 ⇒ 探针转正式判据）+ **Acceptance 首条**（先于三条钩子）|
| 27 | **P1** 登记后端范围：`test_stream_full_decerr` **无** `verilator_e2e` 标签 ⇒ 三钩子 = interpreter-only；若改 dual ⇒ 锚点必同步 | **采**：Acceptance「后端范围登记」条；**已核对** `examples/stream-full-soc/CMakeLists.txt` 的 `set_tests_properties(... LABELS "base" TIMEOUT 300)` ⇒ **无** `verilator_e2e` ⇒ ⇒ 锚点不变成立；改动 dual 的连带锚点已列名 |
| 28 | **P1** 每钩子**独立 SECTION + 独立 Rig**（Impact 提了但 Acceptance 没落） | **采**：Acceptance「每钩子独立 SECTION + 独立 Rig」条 + In Scope |
| 29 | **P1** 「I2」编号**无出处** ⇒ 审稿无法核对契约原文 | **采（并订正措辞）**：架构依据段给出**逐字原文**（`docs/architecture/stream-bus-product-line-design.md:57`）⇒ ⇒ 并**纠正本稿初版的措辞错误**：初版写「per-master」，契约原文是「**per-leg**」⇒ 已订正（见下 #隐藏意图）|
| 30 | **P2** Impact 补「引擎已实现三条」的代码依据 ⇒ 本项性质 = **回归防护**（首跑全绿 ⇒ 判别力全由变异自证承担） | **采**：架构依据段列 4 处实测行号（`:240-261` B 转发 · `:405-419` R 透传 · `:118-125,171-183` 在途门控 · `:203-204` `b_fire` = B 握手）+ Impact 段写明「性质 = 回归防护 ⇒ 变异自证不可省」|
| 隐藏意图 | 真目的 = **在产品面发布前把封装层三处用户可踩语义钉住**（不是「补覆盖」）⇒ 且「判据必须绿」一旦抓到缺陷就死锁 | **采**：Why 段改写（加「本项的真实目的（不只是补覆盖）」+ 死锁风险）+ Acceptance 首条的探针路径 |
| 歧义 1 | 「wrapper 原样透传」的**实现主体是引擎**（wrapper 只是直连）⇒ 措辞会把修法指向 wrapper | **采（部分）**：本项是**判据面**不修实现 ⇒ 措辞改为「**master 侧观测值 == 从侧注入值**」（观测点固定在 master 侧 ⇒ 与实现主体无关）；架构依据段同时列出引擎侧实现位置 ⇒ 避免误指 |
| 歧义 2 | 「I2 per-master 单 outstanding」措辞无契约可对 | **采**：见 #29（逐字原文 + 订正为 per-leg）|
| 歧义 3 | 「同 master 在途 ⇒ 第二笔 MUST 不转发」弱于契约（真正的安全属性是**不得静默吞掉**：`awready` 在途期间 MUST 为 0，否则 master 以为被接受 ⇒ 幻影 AW） | **采**：见 #23（判据改为 `awready == 0` + 目标从口零 AW 握手 + B 握手后才放行）|
| slop 1 | 钩子②「不得吞掉 / 不得改写为 OKAY/DECERR」**可机判**（不是 slop）⇒ 但须补「mapped 地址」前提 | **采**：见 #24|
| slop 2 | 钩子③「从侧看不到第二笔」判别力不足（打同一 slave ⇒ per-slave busy 已挡 ⇒ 变异仍绿） | **采**：见 #23（改打**同一腿的另一空闲从口**）|
| slop 3 | 三钩子同一 TEST_CASE ⇒ 状态残留互相污染 | **采**：见 #28|
| 缺失 AC | 缺「不静默吞掉」的判据 | **采**：见 #23|
| 缺失 AC | 缺每钩子的观测窗口 | **采**：见 #25|
| 缺失 AC | 缺「暴露缺陷怎么办」的闭合路径 | **采**：见 #26|
| 缺失 AC | 缺地址 / 从口矩阵（用哪个 slave、哪条腿、mapped 地址、哪两个不同 slave） | **采**：In Scope「地址 / 从口矩阵写死」条 + 钩子② / ③ 的前提条件（mapped 地址 / 同一腿的另一空闲从口）|
| 边界 1 | 写侧 `act[i]` 与读侧 `act[i]` 是**两套寄存器** ⇒ 「同腿单 outstanding」只对同方向成立 | **采**：钩子③ 判据**写死「写方向」**（读方向**另案（backlog: stream-wrapper-hooks-read-direction）**或明示不判）|
| 边界 2 | 写事务完成 = **B 握手**（不是 `wlast`） | **采**：钩子① 完成点 = B 握手（`s6.h:203-204`）；钩子③ 的「消费第一笔」同样以 B 握手定义 |
| 边界 3 | Rig 的 `bready`/`rready` tie 1 ⇒ 观测窗口问题 | **采**：见 #25|
| 边界 4 | SLVERR 必须在 **mapped 地址**（否则 ERR 分支给 DECERR）；读方向逐 beat 判 `rresp` 且 `rlast` 只在末拍 | **采**：见 #24|
| 边界 5 | slave 保持 `awvalid` 但不给 `wready`/`awready` 的窗口（live-until-locked）⇒ 第二笔的判定点在 AW 握手还是 `awvalid` 拉高，必须明确 | **不采（不另案（backlog: stream-wrapper-hooks-livelocked-window）判据）**，理由：钩子③ 已钉「在途期间 master 侧 `awready == 0` + 目标从口侧**零 AW 握手**」⇒ 该窗口由同一判据覆盖 ⇒ ⇒ 另立会与钩子③ 重叠且使判据面重复 |
| 边界 6 | 变异在库层 ⇒ 还原后 MUST 全量重建 | **采**：Acceptance「变异自证」条已注明「变异在**库层** ⇒ **还原后 MUST 全量重建**」|
