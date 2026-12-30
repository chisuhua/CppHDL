---
id: feat-ch-verif-traffic-library
kind: feature
status: active
phase_refs: [phase-6]
主题: canonical MemMapped 测试流量库（ch-verif 三件套）
---

## 概述

canonical MemMapped 家族的**测试侧**激励设施（ADR-104 · Accepted 2026-12-30）：
新建 `include/ch-verif/`（namespace `ch::ch_verif` · 非 synthesizable · 不产生硬件节点 ·
不进 RTL 产物面），形态 = **三件套** —— ① `MemMappedDriver`（绑 `canonical::MemMappedMasterPorts`
面 · 扮演总线主端）② `MemMappedResponder`（绑 `canonical::MemMappedSlavePorts` 面 · 扮演总线从端）
③ 场景机制（步骤序列 + 期望声明 + 记分板）。

设计权威 = `docs/adr/ADR-104-ch-verif-traffic-library.md`（决策）+
`docs/architecture/ch-verif-traffic-library-contract.md`（契约详文）+ 审稿记录
`.rddf/reviews/ADR-104-ch-verif-traffic-library.md`（oracle 2 轮 + critic 1 轮 · 0 BLOCKER）。

⚠️ **与既有层的关系**：本库是**测试侧**设施，**不是**硬件 IP、**不是**协议层驱动器
（协议层后补）、**不**改动任何硬件 IP 行为 / canonical 端口束 / `MemMappedCore`。
`ch-*` 前缀默认语义（= 可复用组件库）**不变**；本库是 ADR-104 登记的**唯一具名验证库例外**
（Amends ①③⑤）。

实施载体 = `.rddf/improvements/ch-verif-traffic-library-2026-12.md`（planner 2026-12-30 起草并批准
· metis 第 1 轮已处置）→ 待 builder P0 立项 openspec change（new capability `ch-verif`）。

## 跨阶段拆分

### phase-6
- **S1 · L1 主端驱动器**（`MemMappedDriver`）：事务级读写 API（返回 `resp` · 容忍反压 · 逐拍
  `resp`/`corrupt` 序列 · `last` 位置与总拍数断言 · 逐笔 `id` 回显）+ 写通道两 `valid` 独立握手
  + 超时上界与异常 + 复位契约；覆盖 ch-dev RAM / RegBlock
- **S2 · L2 从端应答模型**（`MemMappedResponder`）：TB 参数化字节存储（`SW == DW/8` 小端 ·
  `wstrb` 选字节 · 无 RMW · `INCR`/`FIXED` 步进）+ canonical 协议机制（读 `len+1` 拍 · 写收至
  `last` 后发保持型 `wr_resp` · `ready==0` 时保持 `valid`+payload）+ **场景注入**的错误规则
  （库内无 `ch-dev` 语义常量）；覆盖 cache `down` / bridge `fabric`
- **S3 · L3 场景机制 + 登记面**：场景 DSL + 记分板 + 一个端到端业务场景（ch-riscv mini SoC 的
  s1 MMIO 窗口：写 RegBlock 寄存器 → 读回 → 触发 s0 RAM 写 → 读回比对 + 一条错误路径）
- **贯穿项（每批）**：依赖边界护栏三判据（C1 正向白名单 · C2 生产面反向禁令 · C3 纯库 `.d`
  闭包）+ `--self-test` 投毒 · `ci.yml` 两调用 · `guard-reachability.md` 登记 ·
  `example-only-headers.tsv` 三态登记 + `EXPECTED` 锚点 · 2-TU ODR 链接目标 ·
  位宽负例 TU + 正例对照 · 双后端 `add_dual_backend_test` + 四个计数锚点 ·
  **Amends ①②③⑤ 的 dated 回写**（ADR-098 D6 / ADR-101 D5 / `include/AGENTS.md` 分类表与
  `STRUCTURE` 目录树 / `generic-interconnect-architecture.md` §10）· `FABRIC_DENY` 增项与投毒

## 验收标准

- [ ] **V1** 两角色 + 类型绑定 + 位宽边界：`MemMappedDriver` 只收 `MemMappedMasterPorts<…>&`、
  `MemMappedResponder` 只收 `MemMappedSlavePorts<…>&`；误绑 compile-fail TU + 正例对照；
  位宽负例 TU（`DW != 8*SW` / `SW > 8` / `AW > 64` / `IDW > 64`）各 ≥1 + 边界合法正例
- [ ] **V2** 绑定校验 + 面外输入归属：内部驱动口绑定 ⇒ 抛 `std::logic_error`（非 `assert`）；
  本角色驱动的 `ch_in` 叶全部初始化为确定值；`rst_n` 与 RAM `direct_*` 由场景 harness 驱动
- [ ] **V3** Driver 事务语义：返回 `resp` · 容忍反压（等 `ready`，不丢拍不重发）· 逐拍
  `resp`/`corrupt` · `last` 恰在第 `len` 拍且总拍数 == `len+1` · 逐笔 `id` 回显 · 写通道两
  `valid` 独立握手（W 先呈递不 deadlock）· 超时抛异常
- [ ] **V4** Responder 语义：字节存储按 `wstrb` 选字节（无 RMW · 邻字节保持）· 字节道地址
  `(beat_addr & ~(SW-1)) + i` · 读 `len+1` 拍末拍 `last=1` · 写收至 `last` 后发保持型 `wr_resp` ·
  `ready==0` 保持 `valid`+payload · 复位清在途但保留字节存储 · 错误由场景注入
- [ ] **V5** 判别力成对对照：`corrupt=0` vs `corrupt=1`（桥 `norm`：`Okay && corrupt ⇒ SlaveErr`；
  cache：遇 `corrupt` ⇒ 行失效并重发同址读）+ 各自反向对照（改错期望必红）
- [ ] **V6** 库内无业务语义：无业务寄存器偏移 / SoC 地址魔数 / `ch-dev` 合法性常量；无
  `__io(` / `ch_reg<` / `ch_mem<` / `ch_module<` / `public ch::Component`；反向判据：注入业务魔数必红
- [ ] **V7** 复用覆盖 + 并发形态：同一套 Driver/Responder 复用覆盖 ≥3 个具名 DUT
  （`ChMemMappedRamSlave` + `ChMemMappedRegBlock` + `ChStreamDCache`【同实例 `up` Driver +
  `down` Responder】或 `ChCpuMemBridge`【`fabric` Responder】）；含分层错误期望真值表
  （Core `DecErr` / RAM `SlaveErr` / RegBlock RO `Okay`）· 同实例并发 · ≥2 Driver 争用 ·
  正常多拍只在 Driver↔Responder 回路测 · RAM/RegBlock/cache `up`（窗口内）的 `len=1` 作错误
  多拍 framing 判据
- [ ] **V8** 非 RTL 产物面 + 不恒绿：接入 BFM 后确有事务握手（计数非零变化）+ 绑定前后 context
  节点集合与扁平 Verilog 产物逐字节相同（配 1 次故意加 `ch_reg` 的投毒证明必红）+ 静态负向
- [ ] **V9** 期望/观测双白名单可核：逐场景登记期望来源（手推字面量 / 预装载图案 / 协议不变量）+
  期望容器赋值右值不得引用 `get_port_value` 结果 + 观测端口显式列出且属 DUT 输出侧
- [ ] **V10** 护栏三判据 + CI 可达：`verify_ch_verif_no_forbidden_dep.sh` 的 C1/C2/C3 齐 +
  `--self-test` 投毒必红 / 还原复绿 + git mode `100755` + `ci.yml` 主判据与 `--self-test` 两调用 +
  `guard-reachability.md` 同步 + 目标名不含子串 `ch_dev`
- [ ] **V11** 既有护栏不回归：`verify_agents_size` · `verify_docs_links` ·
  `verify_header_self_contained` · `verify_public_api_visibility` · `verify_guard_reachability` ·
  `verify_interconnect_fabric_boundary` · `verify_example_only_headers` · `verify_test_counts` ·
  `verify_dual_backend_parity` · `verify_rst_n_wiring` · `verify_input_port_required_registry` 全绿
  + 新增 2-TU ODR 链接目标 + 根 `AGENTS.md` 实测 ≤ 73,728 B（只原地改数字，变更记录落
  `.rddf/checks/`）
- [ ] **V12** 双后端真实执行：新测试一律 `add_dual_backend_test` 注册 ⇒ 证据取自 verilator 可用的
  CI job 中 `ctest -L verilator_e2e -R <name>` 实际执行且非 WARN-skip；四个计数锚点同步
