# Tasks: TCM 从口与 D-L1 的死端口 / 并发窗口收口

> **立项**：2026-12-03 · 母 improvement = `.rddf/improvements/rv32i-soc-platform-2026-11.md`
> （C-B5a 的 `design.md §9.1` R1–R3）· roadmap = `.rddf/roadmap/soc-bus-changes-2026-11.md`
> **前置**：C-B5a ✅ 已归档

## 0. 开工前

- [x] T0.1 **R1 修法定案**（候选 ①/②/③，见 `design.md` §3）⇒ ⇒ 选 **①**（`ar_ready` 补
      `!w_active`）⇒ ⇒ **不停下**（候选① = `design.md` §3 的推荐 + = spec delta
      `axi-slave-conformance`「从设备 MUST NOT 在写数据在途时接受读地址」的**同一契约**
      ⇒ ⇒ 无新决策面 ⇒ ⇒ 候选② 违反单端口语义 ⇒ 未取）
- [ ] T0.2 **R2 / R3 处置定案**（甲 移除 / 乙 扶正 ⇒ ⇒ 选乙 ⇒ ⇒ **停下**（本批定位改变 ⇒ 需决策））
- [x] T0.3 影响面核对（`design.md` §5 的表）⇒ ⇒ 确认**核端口面 117 不变**
      ⇒ ⇒ 证据：`scripts/verify_riscv_soc_core_ports.sh --line riscv-full` PASS（117 逐字）

## 1. c1 —— R1（AR/W 并发窗口 ⇒ 丢 W beat ⇒ 写静默丢失）

- [x] T1.1 修 `include/axi4/tcm_axi_slave.h`（按 T0.1 的结论）⇒ ⇒ `ar_ready <<= !r_active &
      !w_active & !io().aw_valid`（`w_active` 的声明**前移**到读通路之前）
- [x] T1.2 `tests/test_tcm_axi_slave.cpp` 新增：构造「AW 已握手 · W beat 未到」窗口并发 AR
      ⇒ ⇒ 断言 W beat **不丢**（写生效）⇒ ⇒ 且从口**不死锁**（后续事务可继续）
      ⇒ ⇒ 落点 = **库层级**（1 个 `DUAL_BACKEND_TEST_PAIR` ⇒ 双后端）
- [x] T1.3 期望值**手推**（禁抄仿真输出）⇒ ⇒ 哨兵 `0xDEADBEEF`（**非零** ⇒ 「写生效」与
      「未写」在读回侧可区分）⇒ ⇒ 三个判别点：① 窗口内 `ar_ready` == 0（契约面）
      ② 窗口读回 == 哨兵（读被推迟到写之后）③ 写后读回 == 哨兵（写入生效）
- [x] T1.4 变异：还原缺陷形态 ⇒ ⇒ MUST 转红 ⇒ ⇒ 还原 + **重建** ⇒ 复绿
- [x] T1.5 吞吐影响量化（写/读交替的拍数变化）⇒ ⇒ 记进验收报告

### 1.1 c1 批进度记录（2026-12-03 · builder）

**修法**：`ar_ready` 补 `!w_active`（候选①）⇒ ⇒ 「写数据在途」窗口内读地址**不被接受**
⇒ ⇒ W beat 不可能撞上在途读 ⇒ ⇒ 写与读不得并发（TCM 单口）。

⚠️ **实测纠正立项时的因果描述（如实登记）**：立项文本（`proposal.md` 的 Why 表 +
spec delta 的 Requirement 正文）写的是「后续写数据 MUST 被丢弃 ⇒ ⇒ 从设备**永久卡死**」
⇒ ⇒ **实测不死锁**：`w_fire` 仍在 AXI 层完成（`w_ready` = `w_active` 不看 `r_active`）
⇒ ⇒ `w_active` 照常清零 ⇒ ⇒ 后续事务可继续 ⇒ ⇒ **真实后果 = 写入静默丢失**
（且 B 仍回 OKAY ⇒ ⇒ 比「卡死」更隐蔽：连响应都正常）
⇒ ⇒ 判据按「**写入是否生效**」（读回哨兵）立，**不**按「是否死锁」立
⇒ ⇒ spec delta 的 Requirement **主句**（「MUST NOT 在写数据在途时接受读地址」）仍然成立
⇒ ⇒ **不改 spec delta**（其「永久卡死」只是后果描述 ⇒ ⇒ 归档前由 `verify_openspec_delta.sh`
复核时确认是否需要订正措辞 ⇒ 本批**不**擅自改 spec 文本）。

**变异证据**（AC2 · 两后端各跑一次）：

| 判别点 | 缺陷形态（还原后）| 修复形态 |
|---|---|---|
| ① 窗口内 `ar_ready` | `1`（⇒ AR 被接受 ⇒ **违反契约**）| `0` ✓ |
| ② 窗口读回的数据 | `0x0`（⇒ 读先于写被服务）| `0xDEADBEEF` ✓ |
| ③ 写后读回（写入生效？）| `0x0`（⇒ **写入被丢弃**）| `0xDEADBEEF` ✓ |
| 不死锁（`win_done`）| ✓ 通过（⇒ **证伪**「永久卡死」）| ✓ 通过 |
| 吞吐（AW→窗口读回完）| 4 拍 | 6 拍 |

⇒ ⇒ **三个判别点全部转红**（`CHECK` × 2 + `REQUIRE` × 1 ⇒ 一次变异运行暴露全部）
⇒ ⇒ 还原 + **重建** ⇒ 复绿（8 用例 / 74 断言）。

**吞吐代价（T1.5 · 手推 + 实测双记）**：写/读交替场景（AR 在「AW 已握手 · W 未到」窗口内
发起）⇒ ⇒ **AW → 窗口读回完**：修复前 **4 拍** / 修复后 **6 拍** ⇒ ⇒ **代价 = 2 拍**
（读被推迟到写完成之后：AR 接受推迟 1 拍 + TCM 读启动延迟 1 拍）。
⚠️ 修复前的 4 拍是**以丢失写入为代价**的 ⇒ ⇒ 两者**不可比**
⇒ ⇒ 表述口径 = 「修复后多等 2 拍，换回写入不丢」，**不是**「修复让读变慢 2 拍」。

**顺带登记面**：`include/axi4/tcm_axi_slave.h` 的 `rst_n` 补进
`.rddf/checks/port-naming-exempt.tsv`（该头被本批触及 ⇒ ⇒ 登记面 MUST 与树同源）
⇒ ⇒ 锚点 `EXPECTED_EXEMPT_PORTS` **1357 → 1358**（未登记债 79 → 78）。
⚠️ `verify_port_naming.sh` **仍红**（**78 条未登记端口** ⇒ 全部来自 full 线流水线头
`rv32i_full_pipeline.h` / `full_if_stage.h` / `if_stage.h` ⇒ ⇒ **别的 change 的债**
⇒ ⇒ 本批**不顺手清理**（范围外）⇒ ⇒ 如实登记为预存红。


## 2. c2 —— R2 / R3（死输入 / 死端口 ⇒ 移除）

- [ ] T2.1 移除 `TcmAxiSlave::tcm_ready` + 同步所有实例化点与测试
- [ ] T2.2 移除 `DCacheSync` 的 `b_resp` / `b_valid` / `b_ready` + 同步实例化点与测试
- [ ] T2.3 `.rddf/checks/public-api-surface.md` 的「已移除 / 已改名的公开符号」MUST 加两行
- [ ] T2.4 `.rddf/checks/public-api-removals.tsv` MUST 加对应**机械探针**
- [ ] T2.5 `scripts/verify_public_api_visibility.sh` 的锚点（`EXPECTED_PROBES` /
      `EXPECTED_REMOVAL_ROWS`）MUST 同批重算 ⇒ ⇒ 护栏 MUST 自行转红过一次（棘轮）
- [ ] T2.6 `docs/CHANGELOG.md` MUST 加「用户可见变更」条目（下游迁移指引）
- [ ] T2.7 零消费者核对（仓内 grep + **判据**：`verify_public_api_visibility` 的 `removed` 探针）
- [ ] T2.8 ⚠️ **核端口面 MUST 逐字不变（117）** ⇒ ⇒ `verify_riscv_soc_core_ports --line riscv-full` 绿

## 3. c3 —— 收口

- [ ] T3.1 零回归：`test_cache_sync` · `test_cache_pipeline_integration` · `riscv_mini_cache_smoke`
      · 核级三条 · `test_dma_boot` · 双后端覆盖锚点**逐字不变**
- [ ] T3.2 受影响锚点 / 期望源 / 护栏全绿
- [ ] T3.3 验收报告（逐条 AC + 工具证据 + 遗留清扫 + 已用轮次）
- [ ] T3.4 归档 + 回填母 improvement + roadmap 行

## 4. 预存红

| # | 护栏 | 现象 |
|---|---|---|
| ① | `verify_port_naming.sh` | ⚠️ **实测 78 条未登记端口**（立项时写「5 条」⇒ **陈旧** ⇒ 如实订正）⇒ ⇒ 全部来自
      **full 线流水线头**（`rv32i_full_pipeline.h` / `full_if_stage.h` / `if_stage.h`）⇒ ⇒
      **别的 change 的债** ⇒ ⇒ 本批**不顺手清理**（范围外）⇒ ⇒ 本批只做**自己触及的那个头**
      （`include/axi4/tcm_axi_slave.h` 的 `rst_n` ⇒ 补登记 ⇒ 79 → 78）⇒ ⇒ 护栏**仍红** |
| ② | `verify_example_assertion_quality.sh` | `test_rv32i_soc_dual_parity` 逐用例 14 ≠ 15 |
| ③ | `verify_example_test_wiring.sh` / `run_all_ported_tests.sh` | 退出码 124（机器速度）|
| ④ | `update_test_count_anchors.sh --check` | **空转**（分组锚点下「跳过」而绿）⇒ ⇒ 归 **C-D2** 的 g1 批修 |
