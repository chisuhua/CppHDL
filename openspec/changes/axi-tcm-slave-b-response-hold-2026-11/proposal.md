# Proposal: `TcmAxiSlave` 的**写响应保持**（B 通道合规修复 · D-4′ 的硬前置）

> **来源**：`.rddf/improvements/axi-tcm-slave-b-response-hold-2026-11.md`（用户 2026-11-30 批准）
> **架构依据**：`docs/adr/ADR-084-d4prime-i-tcm-port-sharing.md`（**Accepted** 2026-11-30）的 **D3**
> **spec 变更**：`axi4-full-slave-burst` **ADDED ×1**（把 `TcmAxiSlave` 纳入既有的「相位分离 + 响应保持」契约）
> **性质**：**bugfix**（`include/axi4/AGENTS.md` ANTI-PATTERNS 已明禁「组合驱动 `bvalid`」⇒ 本项是回归到已声明规则）

## Why

`TcmAxiSlave` 的 `bvalid` 由组合握手单拍产生（`tcm_axi_slave.h:178`），而 `AxiDma.bready` 在 `w_last`
之后一拍才置起 ⇒ ⇒ **任何未来的 DMA 写 I-TCM 都会死锁**（ADR-084 事实 ⑧⑨）。且 B 通道**从未被观测**：
`d_cache_sync.h` 声明了 `b_resp`/`b_valid` 却不读，`tests/test_tcm_axi_slave.cpp` 从不断言 `bvalid`。

## What Changes

1. `include/axi4/tcm_axi_slave.h`：
   - 新增 `b_valid` 寄存器（置位 = 末拍 W 被接受；清除 = `b_valid & bready`；**置 1 优先**）；
   - `aw_ready` 增加 `!b_valid` 门控（写方向单 outstanding **跨 B 握手**）；
   - `bvalid <<= b_valid`（不再组合）。
2. `openspec/changes/axi-tcm-slave-b-response-hold-2026-11/specs/axi4-full-slave-burst/spec.md`：
   **ADDED** 一条 Requirement（`TcmAxiSlave` 的适用对象扩展）+ 3 个 Scenario。
3. `tests/test_tcm_axi_slave.cpp`：新增 1 个双后端用例（保持 / 握手计数 / `aw_ready==0` / `bid` 稳定 / DMA 形态）。
4. 新护栏 `scripts/verify_tcm_axi_slave_bvalid.sh`（组合驱动 `bvalid` ⇒ 红）+ `guard-reachability.md` / `ci.yml` 同步。
5. 文档/登记：`include/axi4/AGENTS.md` 补 `tcm_axi_slave.h`；`public-api-surface.md` 行为变更一行；`docs/CHANGELOG.md` 一行。
6. 锚点：`CTEST_TOTAL` 不变；`DUAL_BACKEND_PARITY_PAIRS` **+1** ⇒ 根 `AGENTS.md` 同步。

## Out of Scope

- **不加 `rst_n`**（公开端口面变更，另立项）；**不加 ID 路由 / burst 长度校验**（ADR-084 已否决 A 案）；
- 不改 `d_cache_sync.h` / `axi_dma.h`；不动读侧 `r_pending`；
- **不重基线** mini 线 golden（若 `store_cycles` 漂移 ⇒ 停批交用户裁）。

## 验收标准

- [ ] **AC1** `bready` 持续为低 K 拍（K ≥ 2）内 `bvalid` **每拍**为 1（循环有界，超时显式 FAIL）。
- [ ] **AC2** `bready` 拉高那一拍完成握手 ⇒ 下一拍 `bvalid == 0`；同一笔写 **B 握手计数 == 1**。
- [ ] **AC3** `bvalid == 1` 期间 `aw_ready == 0` 且 `bid` 逐拍不变。
- [ ] **AC4** 保持期 `bresp` 恒 OKAY；`bvalid` MUST NOT 在 W 收完前拉高。
- [ ] **AC5** DMA 形态（`bready` 在 `w_last` 后一拍）握手成功（修复前必红）。
- [ ] **AC6** delta 门 = `verify_openspec_delta.sh`（R1–R4）+ `openspec validate --specs`（非 strict）不新增红项。
- [ ] **AC7** `CTEST_TOTAL` 不变 · `DUAL_BACKEND_PARITY_PAIRS` +1（根 `AGENTS.md` 已同步）· 两条护栏绿。
- [ ] **AC8** mini 线/产物级回归：`ctest -R test_rv32i_soc_dual_parity` · `tb_rv32i_soc` · `rv32i_rtl_sim_env.sh` · `verify_rv32i_official_rtl.sh`。
- [ ] **AC9** 变异：① 恢复组合写法 ② 去掉 `!b_valid` 门控 ⇒ 各自必红；还原后重建复绿（无效变异如实登记）。
- [ ] **AC10** 新护栏锁「组合驱动 `bvalid` ⇒ 红」+ `verify_guard_reachability.sh` 绿。
- [ ] **AC11** 诚实边界：① `TcmAxiSlave` 无 `rst_n`（保持态仅由框架 `default_reset` 清除）→ 登记为 C-B3 缺口；
      ② mini 线 store 拍位若漂移 ⇒ **停批交用户裁**，MUST NOT 重基线掩盖。

## 用户可见变更

**无破坏性变更**：`TcmAxiSlave` 的端口面**逐字不变**（不加 `rst_n` / 不加 ID）。
**行为修正**：写响应 `bvalid` 由「组合单拍脉冲」改为「下一拍拉高并保持到 `bready`」——
对恒 `bready=1` 的既有消费方（`DCacheSync`）语义不变，仅 B 相位后移 1 拍；
下一次 AW 的接受窗口相应后移 1 拍。
