# stream-wrapper-incremental-hooks-2026-12

**ac_sharing**: full
**source_improvement**: stream-wrapper-incremental-hooks-2026-12
**siblings**: []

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

## What Changes

**In Scope**:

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

**Out of Scope**:

- 引擎实现（`include/axi4/stream_interconnect_s6.h` 一律不改 —— 本项是**判据面**）。
- **多 outstanding master**（契约明示 = **design_drift**，不在本线范围）⇒ ⇒ 钩子③**不做**该形态。
- 层次化形态（属独立项 `hier-struct-port-member-direction-2026-12`）。
- lite 线 / mini 线。
- **若**三钩子实测暴露实现缺陷 ⇒ 缺陷**另案**（`backlog: stream-wrapper-hooks-impl-defect`，
    不在本项内修）⇒ ⇒ 但处置路径见 §Acceptance 的「缺陷暴露怎么办」条（**不静默死锁**）。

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

## 用户可见变更

- 无公开 API / 产品行为变更：仅补封装层三钩子回归判据（B 转发 / SLVERR 透传 /
  per-leg 单 outstanding · 同文件新增 `TEST_CASE`）；引擎与库层不改，既有行为语义不变。

