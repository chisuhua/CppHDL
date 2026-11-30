# ADR-084 —— D-4′：取指 master 与 DMA master 的 **I-TCM 从口共享形态**（**草案 · 待用户裁决**）

- **Status**: **Draft**（**未决定任何事** —— 本 ADR 只提供 ADR-079 AC-12 的「裁决 + 影响面清单 + 修订工具」**三件套草案**；待用户裁决后才转 Proposed/Accepted）
- **Date**: 2026-11-30
- **Author**: architect 角色（build agent）
- **Parent**: **ADR-079 的 AC-12 / N5**（D-4′ 三件套）· **ADR-078 的 D11 + D12 + 事实 ⑩⑪** · capability **`rv32i-i-l1-timing`** / **`axi-slave-conformance`**
- **关联 change**: **未立项**（落地载体 = roadmap 的 **C-B3 / C-B4**；本 ADR 裁决前 **MUST NOT** 实施）
- **取代关系（**计划** · 裁决后才生效）**: **部分取代 ADR-078 D11** —— 失效范围**随裁决路径参数化**：
  A/B/C ⇒ 失效「1 master × 1 slave」这一论证；**E ⇒ 同句 `+`「不经 full 互连」一并失效**；
  四条路径**共同保留** = 「DMA 目标 = I-TCM」（C 除外：C 改的正是这一条 ⇒ 完整取代）
- **超长自检**: 正文 < 250 行 · 无外置载体（本篇**即**裁决面）

---

## 1. 背景与问题

### 1.1 被打破的前提（以及一个**更早**的缺陷）

ADR-078 **D11**：「`AxiDma` 的**数据面** = **直连 `TcmAxiSlave` → I-TCM**（不经 full 互连）」，
论证 = 「**1 master × 1 slave** ⇒ 无需互连 IP」（事实 ⑩）。
⚠️ 两个独立问题叠在一起：

1. **前提已不成立**：`ba66c70` 把 I-L1 的 AXI 侧升为 **AXI4-full 读通道**（11 根 · 无 ID）⇒ 取指侧**也是 master** ⇒ 与 DMA 争同一从口。
2. ⚠️ **D11 描述的路径当前根本走不通**：`TcmAxiSlave` 的 `bvalid` 是**单拍脉冲**，而 `AxiDma` 的 `bready`
   **晚一拍**才置起 ⇒ **DMA 写 I-TCM 必然死锁**（事实 ⑨）⇒ ⇒ 该路径**从未被装配、也从未被测**（ADR-078 **D12** 正是这条前置）。

### 1.2 已钉死的事实（可复核）

| # | 事实 | 证据 |
|---|---|---|
| ① | `TcmAxiSlave` 是**完整 full AXI4 从口**（五通道 + burst + ID 字段 + 支持写）| `include/axi4/tcm_axi_slave.h`（全文件）|
| ② | `AxiDma` 的 master 面**已带 ID**（`arid/awid/wid/rid/bid`）⇒ ID 侧零新符号 | `include/axi4/peripherals/axi_dma.h:23-35` |
| ③ | `ICacheSync` 的 AXI 面 = **11 根 · 无 ID** | `include/cpu/cache/i_cache_sync.h:109-121` |
| ④ | 仓内**没有 2:1** full mux；但有 **`AxiInterconnect4x4`**（full · ID · `rst_n` · 读/写各一套 round-robin · 在途门控 · 幻影防护 + 23 对双后端测试）⇒ ⇒ **「复用 4×4」是可比较的候选，不是自动排除** | `include/axi4/axi_interconnect_4x4.h:22-28,154-158` |
| ⑤ | ⚠️ **`TcmAxiSlave` 每个方向只跟踪一笔事务**（`r_active` / `w_active` 各一份）⇒ **内存侧天生单 outstanding** ⇒ ⇒ 「靠 ID 做并发」在内存侧**无路由对象** | `tcm_axi_slave.h:116-123`（`r_active`/`r_pending` 单份）|
| ⑥ | ⚠️ **读被写挡**：`ar_ready = !r_active & !aw_valid`；`aw_ready = !r_active & !w_active` ⇒ ⇒ DMA 在整个写相保持 `awvalid` ⇒ **写相期间 fetch 的 AR 恒被挡**（对「串行」方案是既有事实，不是新增代价）| `tcm_axi_slave.h:113,150` · `axi_dma.h:162` |
| ⑦ | ⚠️ **写 beat 可被静默丢弃**（**不是**「读拿到写地址」——后者在代码里不可达：`tcm_wr_valid = w_active & w_fire & !r_active`，`tcm_addr` 的写优先 select 在 `r_active` 时**永不命中**）：`w_ready = w_active` **恒收** W beat，但读活跃时 `tcm_wr_valid = 0` ⇒ **该 beat 不进 TCM 且无任何报错**。可达性 = master 在 AW 握手后**撤销 `awvalid`** 且随后拉 AR（`ar_ready = !r_active & !aw_valid` ⇒ 此时可授读）⇒ ⇒ `AxiDma` 因整写相保持 `awvalid`（事实 ⑥）**暂不触发**，但这是 mux 必须遵守的隐含前提 | `tcm_axi_slave.h:113,116,152-153,162-171` |
| ⑧ | ⚠️ **`bvalid` = 单拍脉冲**（`w_active & w_fire & w_last`），下一拍 `w_active` 已清零 ⇒ **不满足 AXI「`bvalid` 保持到 `bready`」** | `tcm_axi_slave.h:155-156,178` |
| ⑨ | ⚠️ **`AxiDma.bready = is_wr_resp`** ⇒ 在 `w_last` 握手**之后**一拍才置起 ⇒ ⇒ 与事实 ⑧ 组合 = **写死锁**。仓内两处恒 `bready=1`（`d_cache_sync.h:314` · `tests/test_tcm_axi_slave.cpp:146`）**掩盖**了它 | `axi_dma.h:135-146,168` |
| ⑩ | **mini 线不实例化 `ICacheSync`**（I 侧 ITCM 直连）⇒ 端口面变化的回归面只在**测试 + full 线** | `grep ICacheSync examples/riscv-mini/src/rv32i_core_top.h` = 空 |
| ⑪ | **full 线 SoC 顶层尚未装配** cache/slave（C-B3 才做）⇒ 端口面变化此刻无既有产物基线可破坏 | `examples/riscv-full-soc/src/rv32i_full_soc_top.h` |

### 1.3 为什么现在必须裁

C-B2（b1）在飞、C-B3（b2 核装配 + 两级顶层）等这一裁：**端口面在 b2 定稿**，之后再改 = 改产物顶层端口表 +
双后端 parity + 层次化 R8 基线 ⇒ ⇒ 越晚越贵。且事实 ⑨ 意味着**必须先修 slave 才谈得上 D11 的任何形态**。

---

## 2. 候选路径（**待裁决 · 本 ADR 不选**）

| # | 路径 | 机制 | I-L1 端口面 | 真实并发度 | 结论（**供裁决参考，非已决**）|
|---|---|---|---|---|---|
| **A** | 共口 + **ID 路由** | 2:1 mux，按 `ar_id` / `rid` 路由 | **11 → 13** | ❌ **仍串行**（事实 ⑤：slave 单 outstanding）⇒ A = 「B + 2 根端口 + 一段无路由对象的 ID 逻辑」 | **不推荐**（除非**同批**把 slave 升级为多 outstanding —— 那是另一个量级的改动）|
| **B** | 共口 + **单事务串行 mux** | 2:1 mux，grant 持到**完成握手** | **11 不变** | = slave 固有串行度（不多也不少） | **推荐** |
| **C** | **不共口** | DMA 不写 I-TCM（改 D-TCM / 外部 RAM） | 11 不变 | 各有其口 | 仅在 **Q1 = 否** 时成立（改 boot 装载路径 + 地址映射）|
| **D** | **TCM 双从口 / 双实例** | 给 I-TCM 两个 AXI 从口 | 11 不变 | 真并发 | ❌ **排除**：双实例 = 两份内存（语义错误）；真双口要改 `ch_mem`（无多口 API）+ 全部 TCM 消费者 |
| **E** | **复用 `AxiInterconnect4x4`**（⚠️ **可行性待实测**）| 两 master 映射到同一 slave、其余端口 tie-off | 11 不变 | = slave 固有串行度 | **与 B 并列的候选**：语义同 B，但有**既有 23 对双后端测试**背书；代价 = 面积 + tie-off + 层次化 module 集变化；⚠️ 复用**走 full 互连** ⇒ 取代范围须连同「不经 full 互连」一起失效（见元数据）|

### 2.1 为什么 B（或 E）是推荐 —— 以及 A 为什么不是

1. **功能充分**：D-4′ 的目的 = 「DMA 装镜像进 I-TCM ⇒ 核启动」⇒ 该流程**天然串行**。
2. **事实 ⑤ 决定了 A 没有收益**：slave 单 outstanding ⇒ ID 不会带来第二笔并行；只在「mux 层少等一次 grant 切换」。
3. **0 端口面变化**（B/E）⇒ 不动 `ICacheSync` 的公开面、不动 parity、不动未来 R8 基线。
4. ⚠️ **B 引入一条新的时序不变量**（「同一时刻至多一个 master 有 outstanding」）
   ⇒ MUST 有探针 + 变异（§6 V2/V6），否则「串行被静默破坏」不可观测。

**mux 合同（裁决为 B/E 后 MUST 写进 design）**：
- **grant 区间** = 从**首个有效握手**持到**完成握手**：读 = `r_valid & r_ready & r_last`；写 = `bvalid & bready`。
  ⚠️ **MUST NOT 用 `w_last` 当代替完成条件**（会丢 B 响应，且正好踩中事实 ⑧）。
- **未授予侧的 `*_valid` / `*_ready` MUST 双向 mask** ⇒ 否则共享 ready 会造成**双 master 幻影握手**。
- **`rst_n` 与下游 slave 同窗口复位**（互连层规范：未接线 = 永久复位）。
- **仲裁粒度 + 饥饿上界 MUST 显式写**（见 Q3）：仓内**无总线超时/watchdog** ⇒ 不能靠超时兜底。

---

## 3. 影响面清单（路径差异 + **共性必修项**）

**⚠️ 共性必修（与选哪条无关）**：

| 文件 / 载体 | 必修内容 |
|---|---|
| `include/axi4/tcm_axi_slave.h` | **`bvalid` 保持到 `bready`**（事实 ⑧）——否则任何「DMA 写 I-TCM」路径**死锁** |
| `tests/test_tcm_axi_slave.cpp` | 现 `bready` 恒 1（`:146`）**掩盖**事实 ⑧ ⇒ MUST 加「`bready` 延迟 1–2 拍」的用例 |
| `d_cache_sync.h:314` | `b_ready <<= true` 也是掩盖项 ⇒ 至少登记为已知前提 |
| `include/axi4/peripherals/axi_dma.h` | `bready = is_wr_resp` 与 slave 的 B 保持时序 MUST **同批验证**（否则 ADR-078 **D12** 的行为测试写不出来）|
| `docs/adr/ADR-078` | **§2.11 D11** 加**版本化注记** + **§7.4 dated 订正**（见 §4）|
| `docs/adr/ADR-079` | AC-12 / N5 的**闭环载体**（§7.x dated addendum）|
| `openspec/specs/axi-slave-conformance/spec.md` | 现只有 **Lite slave** 的「写响应 MUST 保持到 BREADY」（`:147`）⇒ ⇒ 需**扩展/新增**覆盖 **full `TcmAxiSlave`** 的同一要求（缺这条 delta ⇒ Q4 的修复无 spec 载体）|
| `.rddf/checks/public-api-surface.md` + `docs/CHANGELOG.md` | 若 A：`ICacheSync` 的 **+2 公开端口** = 公开面变更，MUST 登记 |

**按路径的差异**：

| 文件 / 载体 | A（ID）| B（串行 mux）| E（复用 4×4）| C（不共口）|
|---|---|---|---|---|
| `include/cpu/cache/i_cache_sync.h` | **+2 端口** + ID 透传 | 0 | 0 | 0 |
| `include/cpu/cache/i_cache_prefetch.h` | 转发面 +2 | 0 | 0 | 0 |
| 新组件 vs 复用 | 新写 2:1 mux | 新写 2:1 mux | **复用** `AxiInterconnect4x4` | 不需要 |
| `examples/riscv-full-soc/src/rv32i_full_soc_top.h` | mux + ID 接线 | mux 接线 | 4×4 接线 + tie-off | DMA 改接 |
| `tests/chlib/test_cache_sync.cpp` · `test_cache_complete.cpp` · `test_cache_pipeline_integration.cpp` | +2 端口驱动 | 0 | 0 | 0 |
| `examples/riscv-mini/tests/test_cache_smoke.cpp` · `test_rv32i_soc_dual_parity.cpp` | 同上 | 0 | 0 | 0 |
| capability `rv32i-i-l1-timing` | 端口面 + ID 语义 | 不变 | 不变 | 不变 |
| capability `axi-slave-conformance` | — | — | — | — |
| 产物端口表 / 层次化 **R8** | +2（前瞻）| **不变** | **module 集可能变**（4×4 的内部层次）| 不变 |
| `CTEST_TOTAL` | +1 | +1 | **≥ +1**（复用组件已有测试，但**串行不变量探针 = 新测试**）| 0 |
| `DUAL_BACKEND_PARITY_TOTAL` / `PAIRS` | 若新单测用 `DUAL_BACKEND_TEST_PAIR(` ⇒ 同步 | 同 | 0 | 0 |
| `VERILATOR_E2E_TOTAL` | 若打 `verilator_e2e` 标签 ⇒ 同步 | 同 | 0 | 0 |
| `scripts/verify_port_naming.sh` | 新 mux 的 `__io` 端口 MUST 具名 | 同 | 0 | 0 |
| `scripts/verify_rst_n_wiring.sh`（`COMPONENTS_W_RST_N`）| 新 mux 带 `rst_n` ⇒ 登记 + 实例化点接线 | 同 | 已有 | 0 |
| `scripts/verify_input_port_additions.sh` | 新增 `ch_in` ⇒ 列全部实例化点，人工核对驱动 | 同 | 0 | 0 |
| `scripts/verify_component_naming.sh` / `verify_chlib_naming_honesty.sh` | 新组件命名 | 同 | 0 | 0 |
| `examples/riscv-full-soc/CMakeLists.txt` + `EXAMPLES_TEST_SOURCES` | 若测试放 examples ⇒ 锚点同步 | 同 | 0 | 0 |
| `.rddf/roadmap` 的 C-B3 / C-B4 + 架构台账 | 登记本 ADR 与落地批 | 同 | 同 | 同 |

---

## 4. 修订工具选择（AC-12 第三件）

⚠️ **`AxiInterconnect4x4` 是否真能 tie-off 成 1-slave** 需实施前实测（`Map` 模板的 slave 数）；本表只写**契约形态**。

- **D11 = 决策** ⇒ **MUST 走「部分取代」**，照 **ADR-071 v1.3 的先例**（`ADR-071:13` + `:90`）：两处都留注记，缺一不可。
  1. 本 ADR 转 `Accepted` 时，头部写
     `取代关系: 部分取代 ADR-078 D11（失效 = 「1 master × 1 slave」这一论证 [+ 若选 E ⇒ 连「不经 full 互连」一并失效]；保留 = 「DMA 目标 = I-TCM」；⚠️ 若选 C ⇒ 完整取代，不是部分取代）`；
  2. **ADR-078 §2.11 D11 处**加一行**版本化注记**指向 ADR-084。
     ⚠️ 只在**新 ADR** 里写「我取代它」**不算**——`grep D11` 会继续命中旧决策文本 ⇒ ⇒ 判据见 §6 V3。
- **§7.1 = 实现形态** ⇒ 在 ADR-078 加 **`§7.4 dated 订正`**（照 §7.2 / §7.3 形态：日期 + 前值 + 后值），**不触** §2 决策文本。
- **ADR-079 AC-12 / N5** ⇒ 在 ADR-079 加 §7.x dated addendum 记「三件套已闭」。
- ⚠️ **不需要另立 ADR-085**（并列载体 = 载体分裂）。

---

## 5. 裁决项清单（**按依赖顺序**，Q0 未答则 Q1–Q3 不成立）

| # | 问题 | 影响 |
|---|---|---|
| **Q0** | **DMA 的源与目标分别是谁**？（D11 只写目标 = I-TCM；**源**是否也在 I-TCM？）| mux 的通道账：fetch **必占** AR/R（2）· DMA 写 I-TCM 占 AW/W/B（3）⇒ **共 5 通道**；若 DMA **也从** I-TCM 读 ⇒ 再加 AR/R ⇒ **7 通道**（端口/tie-off/仲裁都要重估）。是 Q1–Q4 的前提 |
| **Q1** | **I-TCM 是否必须由 DMA 写入**（boot 镜像装载）？ | 否 ⇒ **C** 变可行且最省；是 ⇒ 只剩 A / B / E |
| **Q2** | fetch 与 DMA **是否需要并发**（稳态同时有 outstanding）？ | 需要 ⇒ **必须先升级 `TcmAxiSlave` 为多 outstanding**（事实 ⑤）⇒ 那是独立大项；不需要 ⇒ **B / E** |
| **Q3** | 若 Q2 = 不需要：**仲裁粒度 = 每 burst 还是每 DMA 命令**？**fetch 可接受的最大停摆拍数**？ | 仓内**无总线超时** ⇒ 停摆上界 MUST 由设计给出（整幅镜像装载 = 4 GiB 级上限，**不可接受**；每 burst ≤ 16 beats 才可判）|
| **Q4** | 是否接受「**先修 `TcmAxiSlave` 的 B 保持**」作为本项的前置批（事实 ⑧⑨）？ | 修法 = `bvalid` 保持到 `bready` ⇒ 触 `axi-slave-conformance` capability + 其测试 |

⇒ ⇒ **我的推荐**：Q0 = 写目标 I-TCM / 源在外部；Q1 = 是；Q2 = 不需要（并接受 **先修 slave**）；Q3 = 每 burst、停摆 ≤ 1 burst；Q4 = 接受 ⇒ **B（或 E）**。

---

## 6. Verification（**裁决后**落地的前瞻判据）

- [ ] **V1（端口面）**：`ICacheSync` AXI 面根数 = **11**（B/E/C）或 **13**（A）；`i_cache_prefetch.h` 转发面一致。
- [ ] **V2（串行不变量 · B/E）**：同一拍**至多一个** master 有 outstanding；**未授予侧的 `*_valid` MUST 被 mask 成 0**
      （否则共享 ready ⇒ 双 master 幻影握手）⇒ 探针 MUST 用**寄存器驱动**（TB 直驱受仿真时序陷阱 T2 限制）。
- [ ] **V3（D11 有可见取代注记）**：`grep -n 'ADR-084' docs/adr/ADR-078-*.md` MUST 命中 **§2.11 D11 处**那一行
      ⇒ ⇒ 只在新 ADR 里声明**不满足**本条。
- [ ] **V4（§7.4 dated 订正）**：含「日期 + 前值 + 后值」，且 `git diff` 不触 ADR-078 §2 的任何决策条目**正文**
      （D11 处只允许**追加**注记行）。
- [ ] **V5（零回归）**：mini 线产品端口表**逐字不变**（事实 ⑩）；`ctest -LE perf` 全绿；`CTEST_TOTAL` 按新增单测同步。
- [ ] **V6（判别力 · B/E）**：把「grant 持到完成握手」变异成「grant 一拍即释放」⇒ **必红**；把「未授予侧 mask」
      变异成「直通」⇒ **必红**（V2 的探针抓）。
- [ ] **V7（B 保持 · 事实 ⑧⑨）**：DMA→`TcmAxiSlave` 写用例 MUST 让 `bready` **延迟 1–2 拍**
      （现 `test_tcm_axi_slave.cpp:146` 恒 1 ⇒ 假绿）⇒ 该用例在修复前**必红**、修复后**绿**。
- [ ] **V8（写 beat 不丢失 · 事实 ⑦）**：写 burst 进行中（`awvalid` 已撤销）发起 AR ⇒ 断言 **每个 W beat 都真的落到 TCM**
      （逐拍核 `tcm_write` 脉冲数 == beat 数 · 内存终值 == 手推）—— ⚠️ **不是**「读是否被污染」（那条在现实现里恒真 ⇒ 平凡通过）。

---

## 7. 未决项与边界（**如实登记**）

1. ⚠️ **本 ADR = Draft**：**未裁决、未实施**；据此开工 = 越权。
2. ⚠️ **事实 ⑨ 的推论**：ADR-078 D11 描述的路径**从未跑通** ⇒ ⇒ 「D11 已定所以只差接线」是**错的**；
   真正的第一批是 **`TcmAxiSlave` 的 B 保持修复 + 其行为测试**（与 D12 同精神）。
3. **E 路径的可行性未实测**：`AxiInterconnect4x4` 的 `Map` 是否能表达「2 master → 1 slave」需在决策后实测；
   不成立则 E 退化为 B。
4. **事实 ⑩ 的代价**：mini 线不覆盖本次改动 ⇒ 判别力 MUST 由 V2 / V6 / V7 / V8 的探针承担，不能靠 mini 回归绿自证。
