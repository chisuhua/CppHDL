# 新一轮会话提示词 —— 推进 C-B5a 之后的四个已立项 change

> **落点**：`.rddf/handoffs/next-session-2026-12-03.md` · 生成于 2026-12-03 · 生成者 = build agent（builder 面）
> **用法**：把下面「提示词正文」整段复制给新会话的 agent（**连同仓库路径与角色**一起给）。

---

## 提示词正文（复制这一段）

```
【任务】推进 C-B5a 归档后的四个已立项 change（full 线平台化）。
【仓库】本仓根目录（`git rev-parse --show-toplevel` · main · 工作树干净 · HEAD 见 `git log -1`）
【角色】builder（本轮直接以 builder 开工；若要动 ADR ⇒ 先请用户切 architect）

## 一、状态快照（已完成，不要重做）
- **C-B5a（full 互连落地 + 核纯化）已归档**：openspec/changes/archive/2026-12-03-rv32i-full-interconnect-2026-12/
  · 验收 .rddf/reviews/rv32i-full-interconnect-2026-12-verify.md（AC1–AC7 全过 · 轮次 1/3）
  · 架构审稿 .rddf/reviews/rv32i-full-interconnect-2026-12-arch-review.md（critic 2 轮：REJECT → APPROVE）
- **ADR-085**（运行时护栏的预算与超时口径 · Accepted）+ **A1**（ADR-078 §7.5）+ **A2**（ADR-077 §5 末尾 addendum）
  · 记录 .rddf/reviews/ADR-085-runtime-guard-budget-and-timeout-semantics.md（oracle 2 轮 + critic 2 轮全闭）
  · 用户裁决：运行时预算不足 ⇒ **优化用例**（不是抬预算）
- **三个裁决项已有 architect 推荐（待用户采纳）** ⇒ ⇒ 载体 =
  **.rddf/reviews/decision-recommendations-c-b6-c-b7-c-d3-2026-12-03.md**（oracle 2 轮：REJECT → APPROVE）
  · ① **C-B6 的 Q1**（DRAM 初值装载通道）⇒ 推荐 **①′** = full 线采用 mini 2026-11-11 的装载语义裁决
    （`prog_addr` = **绝对字节地址** + SoC 侧按**同一张映射表**译码装载目标 ⇒ ⇒ 端口面 9 不变 ⇒ ⇒ 不触 ADR-077 D3）
  · ② **C-B7 的 Q1**（如何观测「命中哪一路」）⇒ 推荐 **①** = 接受边界（根端口面 **9 不变** ·
    **命中侧**哨兵闭环 + **DECERR 活性侧** liveness（mini A8 同型）· **码值 / ID 回显 / `rlast`** 归互连层）
  · ③ **C-D3**（full 线 SoC 根的 `kind` 归属）⇒ 推荐 **A** = 原则先行 + 盘点后改（**「恰好一行」**落 `soc` 桶 ·
    floor/ceiling 都钉死）⇒ ⇒ 需要 **ADR-077 的 D4′ dated 订正**（下一轮 architect 回合单独做）
  · ⚠️ **三项都「已推荐待裁决」** ⇒ ⇒ **change 文本里 MUST NOT 写成结论**（已按此写）⇒ ⇒ 采纳与否由用户裁决
- **四个 change 已立项**（各带 improvement 草稿 + proposal/design/tasks + spec delta）

  | change | roadmap | task | 开工阻塞 |
  |---|---|---|---|
  | rv32i-tcm-slave-cache-port-cleanup-2026-12 | C-B8 | 0/20 | **无** ⇒ 可直接开工 |
  | guard-ci-red-debt-2026-12 | C-D2 | 2/27 | 无（Q3 已裁决 = ADR-085 D2）|
  | rv32i-full-interconnect-parity-2026-12 | C-B7 | 0/15 | p1 盘点可先做（p2 待 Q1 采纳）|
  | rv32i-full-l2-dram-2026-12 | C-B6 | 0/20 | **待 Q1 采纳**（未采纳不得进 b1）|

## 二、建议推进顺序（先做不依赖任何裁决的那条）
1. **C-B8 的 c1 批** —— 库层 R1：`TcmAxiSlave` 的 AR/W 并发窗口（AR 落在「AW 已握手、W beat 未到」
   ⇒ `r_active` 置位 ⇒ 后续 W beat 被 `!r_active` 门控**全部丢弃** ⇒ **从口永久卡死**）
   · 判据 MUST **库层级构造**（C-B5a 的 U7 在 SoC 端到端**测不到** ⇒ 别靠「碰巧不触发」）
   · 修法候选见 design.md §3（推荐 ① `ar_ready` 补 `!w_active` ⇒ 保单端口语义；② W 与 R 并行（**违反**单端口，不可选））
   · 变异：还原缺陷形态 ⇒ 必红 ⇒ 还原 + **重建** ⇒ 复绿
2. **C-D2 的 g1 批** —— ④ 空转护栏改 fail-closed（`update_test_count_anchors.sh` 只认标量锚点 ⇒ 分组形态下
   五锚点全「跳过」而**绿** ⇒ 它被验收报告当证据引用）+ 投毒自证
3. **C-B7 的 p1 批** —— 三层覆盖盘点（**MUST NOT** 新建与库层 `test_axi_interconnect_4x4` 同型的用例）
   · ⚠️ p1 的**三个必答项**已在 tasks.md（T1.1）：① full 核 D 侧吃 DECERR 后「继续 vs trap」
     ② `tb_riscv_full_soc` 对**未知 CLI flag** 的解析行为 ③ 哨兵值 MUST 非零
4. **C-B6** —— 等 **Q1 采纳**（采纳后 b1 批还要先定「设备与窗口的绑定」+ 核实 `verilator-rv32i-e2e:185` 的归属）

## 三、要先问用户 / architect 的三件事
① **三个裁决项的采纳**（建议书 §1/§2/§3）⇒ ⇒ 采纳后：dated 行追加到建议书 + roadmap 三行状态更新
   + 两个 change 的 design.md §3 Q1 改写为「已采纳」
② **C-B7 的 Q1 的读法**：按「**产物面**判据的边界」读（建议书 §7 末）；若用户原意是「含库层的全部
   DECERR 覆盖是否充分」⇒ ⇒ 结论不同（库层已覆盖码值面 ⇒ 无需动作）
③ **C-D3 的 D4′**（ADR-077 dated 订正）⇒ ⇒ 建议下一轮 architect 回合单独做（oracle → critic · arch 档）

## 四、仓内硬纪律
- 改 `include/**` 或 `src/**` 后 MUST **全量重建**再跑 ctest（ctest 不会自动重建 ⇒ 旧二进制假绿）
- **期望值 MUST 手推**（禁抄仿真输出）；「两后端一致」**不是**正确性证据（同源 C++ ⇒ 同构缺陷两后端一致地错）
- 变异：先确认**可编译** ⇒ 跑判据 ⇒ 还原 ⇒ **重建** ⇒ 复绿；**无效变异如实登记**（编译失败 ⇒ 该次运行作废）
- 硬件值 MUST NOT 参与 C++ 控制流；每个 `ch_out` MUST 被无条件驱动；tie-off MUST 用该口真实位宽
- `git add` **逐条显式路径**（禁 `git add -A`）；`git commit` **单独成一次 shell 调用**（禁 `cd … &&` 前缀 / 合段）
- 每批一提交、每批自身站住绿；验收落 `.rddf/reviews/` + 归档（`openspec archive` + `rddf archive-sync`）
- ⚠️ **测试文件注释里不得提及带 `rst_n` 的组件类名**（`verify_rst_n_wiring` 按文本提及判定）

## 五、已知的坑
- 本机 4 核 · load 常在 8–19 ⇒ **计时类证据不可信**（`run_all_ported_tests` 的 124、官方 RTL）⇒ 判定只认正确性
- CI `main` 全红是**三条独立原因**：Debug job 的 ctest **9 条 `TIMEOUT 300`**（本地同 TIMEOUT 全绿 ⇒ 差异 =
  Debug -O0 + CI runner）· Examples Runtime Guard 的 `tb_riscv_soc` >30 s · Release job 的
  `verify_address_map_single_truth` **20 项违规**（真实漂移 `.verif` 半迁态 + **护栏自检 fixture 输出混入**）
- `update_test_count_anchors.sh --check` 目前**空转** ⇒ 别引用它的绿当证据
- C-B8 动 `tcm_axi_slave.h` ⇒ ⚠️ `verify_rst_n_wiring` 按**文本提及**判定
- ⚠️ **s2/s3 归属已在建议书 §5 的 dated 行定案**：**s2 = L2 · s3 = DRAM**（内存层次顺序）⇒ ⇒ 实现注释已订正
  ⇒ ⇒ C-B6 的 artifacts 保持具体（**不写「待定」**）⇒ ⇒ 结构性事实 = 窗口下标 == 从口下标

## 六、常用命令
cmake --build build -j$(nproc)                          # 改 include/src 后必须全量
ctest --test-dir build -LE perf --output-on-failure     # ≈50 min ⇒ 建议后台
bash scripts/verify_examples_rtl_sim.sh                 # ≈20 min ⇒ 建议后台
bash scripts/verify_openspec_delta.sh                    # 4 个 active change ⇒ 有信号
bash scripts/verify_examples_rtl_sim_coverage.sh
bash ~/.config/opencode/scripts/role-switch.sh <role> --by user --session "$OPENCODE_SESSION_ID"

## 七、每批结束时
1. 勾 `tasks.md` 对应项 + 写进度 / 变异记录
2. 跑受影响护栏（至少：openspec delta · test_counts · 双后端 parity 锚点 · 受影响的 example 护栏）
3. 显式路径 `git add` ⇒ **单独一次** `git commit -F -`
4. 收口批写 `.rddf/reviews/<change>-verify.md`（逐条 AC + 工具证据 + 遗留清扫 + 已用轮次）⇒ 归档
   + 回填母 improvement + roadmap 行
```

---

## 附：本提示词的生成上下文（供追溯，不必粘给新会话）

- 生成于 2026-12-03，承接：C-B5a 归档（`openspec/changes/archive/2026-12-03-rv32i-full-interconnect-2026-12/`）
  + ADR-085 / A1 / A2 + 四个 change 的立项 + 三个裁决项的 architect 推荐
- 推荐书：`.rddf/reviews/decision-recommendations-c-b6-c-b7-c-d3-2026-12-03.md`（第 2 版 · oracle 2 轮全闭）
- ADR 审稿记录：`.rddf/reviews/ADR-085-runtime-guard-budget-and-timeout-semantics.md` ·
  `.rddf/reviews/rv32i-full-interconnect-2026-12-arch-review.md` ·
  `.rddf/reviews/rv32i-full-interconnect-2026-12-verify.md`
- 母 improvement：`.rddf/improvements/rv32i-soc-platform-2026-11.md`（残余段 = 残余①–⑤）
- roadmap：`.rddf/roadmap/soc-bus-changes-2026-11.md`（**C-B6 / C-B7 / C-B8 / C-D2 / C-D3** 五行）
