# ch-verif-traffic-library-2026-12

**ac_sharing**: full
**source_improvement**: ch-verif-traffic-library-2026-12
**siblings**: []

## Why

- **为什么不是「再加一个测试文件」**：三份 ad-hoc 原型已证明逐拍驱动 `valid/ready` 的写法会**重复三遍且各不相同**（一份不容忍反压、一份不容忍请求通道反压、一份手写状态机）⇒ 缺陷族（未驱动端口 / 协议违规 / 恒绿）反复出现在**每个新 DUT** 上 ⇒ 收口点必须是**库**而不是文件。
- **为什么必须是两个角色**：canonical 端口束按对端视角命名 ⇒ 单个「发生器」无法同时覆盖从端器件与主端器件 ⇒ 而诉求「读写**所有** ch-* IP」**同时**包含这两类 ⇒ 少一个角色就有一半的 ch-* IP 不可测。
- **为什么必须有参考模型**：没有它，「写后读回」无人判 ⇒ 库退化为「把流量打进去」= 协议冒烟；有了它（且严格分层错误码）⇒ 错误路径族才可测 ⇒ 这是「更接近业务场景」的**前提**。
- **为什么不是扩 `.verif`**：`.verif` 的 IR **无运行期变量 / 无读值返回槽 / 无地址索引存储** ⇒ 表达不了「按 DUT 运行期地址从存储模型取数应答」的通用 Responder 与动态记分板；再加事务原语须在 `.verif` 两执行后端各实现一遍状态机（≠ Simulator 双后端）⇒ **详见 ADR-104 §2.6**。
- **为什么必须先落 ADR**：新库落在 `include/` 且带 `ch-` 前缀 ⇒ 触碰 4 处既有口径 + 2 处同文副本 ⇒ 不先立决策就落盘 = 越界 + 口径漂移（ADR-104 已把 5 项 Amends 显式化）。

> 完整推导见 `docs/adr/ADR-104-ch-verif-traffic-library.md` §1（事实基线 25 条 · 逐条带出处）+ `.rddf/reviews/ADR-104-ch-verif-traffic-library.md`（oracle 2 轮 + critic 1 轮审稿记录）。本节只留**本稿增量**。
…

> 完整 Why 见 `.rddf/improvements/ch-verif-traffic-library-2026-12.md`

## What Changes

**In Scope**:

- 新建 `include/ch-verif/`（namespace `ch::ch_verif`）**3 个头 + `AGENTS.md`**（清单见 What Changes）；**非 synthesizable · 不产生硬件节点 · 不进 RTL 产物面**；
- 依赖边界护栏 `scripts/verify_ch_verif_no_forbidden_dep.sh`（C1 正向白名单 / C2 生产面反向禁令 / C3 纯库 `.d` 闭包 + `--self-test` 投毒）+ `ci.yml` 两调用 + `guard-reachability.md` 登记；
- **期望/观测白名单护栏** `scripts/verify_ch_verif_oracle_whitelist.sh`（V9 判据 ①登记注释集 ②期望赋值右值禁 `get_port_value(` + V6 业务魔数正则 + `--self-test` 正反 fixture）+ `ci.yml` 调用 + `guard-reachability.md` 登记；
- `FABRIC_DENY` 增 `ch-verif/` + 其 `--self-test` 投毒；
- 公开面登记：`example-only-headers.tsv` **登记 1 条**（`include/ch-verif/ch_verif.h` · 聚合头 · 库侧零消费者）⇒ **`EXPECTED` 70 → 71**（被库内聚合头 include 的子头 **MUST NOT** 登记 ⇒ 否则 R5 必红）+ **2-TU ODR 链接目标**（补 `verify_header_odr.sh` 只测 `ch.hpp` 面的盲区）+ 位宽负例 TU 与正例对照；
- **Amends ①②③⑤ 的 dated 回写**：ADR-098 §2.6 D6 允许清单 · ADR-101 §2.5 D5 dated 段 · `include/AGENTS.md` 分类表与 `STRUCTURE` 目录树 · `docs/architecture/generic-interconnect-architecture.md` §10 库族分类表；
- 双后端：全部新测试按**根 `tests/` 用 `add_dual_backend_test`**、**`examples/**/tests/` 用同款 `set_tests_properties`**（`LABELS base;verilator_e2e` + `RESOURCE_LOCK verilator_backend` + PATH env + `TIMEOUT`）注册 + **五个**计数锚点同步（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` / **`EXAMPLES_TEST_SOURCES`**）+ `verify_test_counts.sh` / `verify_dual_backend_parity.sh` / `verify_example_test_wiring.sh` 绿；
- 场景内容落 `examples/**/tests/`（≥1 个端到端业务场景）；**器件合法性真值表落测试侧具名文件**，且**同一张表同时生成激励与期望**（禁两处各写一份）；
- capability `ch-verif` 的 change-local spec delta（`added ch-verif`）。

### 关键场景

- **GIVEN** 一个 `ChMemMappedRamSlave`（独立夹具实例）· **WHEN** 用 `MemMappedDriver` 写 `0x8000_0008`（整字）后读回 · **THEN** 读回值 == 手推期望（`0xA1B2C3D4`）· 非法 `size/len/burst/opcode` **返回** `kRespSlaveErr`（不抛断言失败）· `id` 回显一致。
- **GIVEN** 一个 `ChStreamDCache`（同一 DUT 实例）· **WHEN** `MemMappedDriver` 驱动 `up`、`MemMappedResponder` 应答 `down` · **THEN** 冷 miss 的 4 笔下游读被逐笔观测 · 温命中 0 笔 · 写命中合并（`resp==Okay && !corrupt`）· 注入 `corrupt=1` 时该行失效并重发同址读。
- **GIVEN** 一个 `ChCpuMemBridge` · **WHEN** `MemMappedResponder` 在 `fabric` 面注入 `(resp=Okay, corrupt=1)` · **THEN** 桥 CPU 侧输出 `R.status == kRespSlaveErr`（`norm(resp, corrupt)` 映射）· 对照组 `(resp=Okay, corrupt=0)` ⇒ `R.status == kRespOkay`。
- **GIVEN** 一个 `MemMappedCore`（≥2 master）· **WHEN** 两个 `MemMappedDriver` 实例在同一拍序列同时活动 · **THEN** 请求最终都被服务 · 同从口不并发 · 异从口可并发（**不比较 grant 序列** —— canonical 不承诺）。
- **GIVEN** ch-riscv mini SoC 的 s1 MMIO 窗口（**顶层外引口**）· **WHEN** 场景「写 RegBlock 寄存器 → 读回 → 触发 s0 RAM 写 → 读回比对」· **THEN** 每步期望值来自**手推字面量**、观测点取自 **DUT 输出端口**；另加一条错误路径（窗口外访问 ⇒ `SlaveErr`）。
- **GIVEN** 任何绑定 BFM 的 DUT · **WHEN** 发射扁平 Verilog · **THEN** 产物与未绑定时**逐字节相同**（sha256 A == B）⇒ 证明「库不产生硬件节点」。

**Out of Scope**:

- 协议层驱动器（AXI4-Lite / APB / …）—— 后补（ADR-104 §6②）；
- 随机化流量 —— 后补（ADR-104 §6③）；
- 覆盖率闭环的**机制选型**（登记面 `.tsv` + 护栏 idiom ⟷ 通用 functional coverage）—— 后补（ADR-104 §6①）；
- **不动存量测试**：不删/不改名被 `.rddf/checks/interconnect-adapter-field-contracts.md` 引用的捕获 `TEST_CASE`（否则触发 `scripts/lib/interconnect_field_contracts.py` R3 白名单问题与 parity 锚点缩面）；
- **不改任何硬件 IP 行为**、不改 canonical 端口束、不改 `MemMappedCore`；
- **不改 ADR-104 的任何决策**、不改契约详文正文（实现层细化落 change `design.md`，见「契约细化项」）；
- `ch-dev` 的 4B 字节道 / 错误码真值表**不**进库（留在测试侧手推期望）；
- **已装配 SoC 内网口一律拒绑**（`ChRiscvSocCore::s2` / `ChRiscvSocIpBlock::i_fabric,d_fabric` / `ChSocDirectPath::up` 等 `num_srcs()>0` ⇒ V2 抛 `std::logic_error`）⇒ 本库覆盖面 = **独立夹具 / 未连线子口 / SoC 顶层外引口**上的 ch-* IP，**不是**装配体内网；
- **后补项 MUST NOT 被首版 API 形态阻断**：同方向多 outstanding、协议层、随机化均为**可叠加扩展** ⇒ Driver/Responder 的构造签名与热点接口 MUST NOT 写死单 role 特例。

## Capabilities

- **新增 capability `ch-verif`**（change-local delta · `added ch-verif`）—— canonical MemMapped 家族的测试侧激励设施：
- **Requirement: 两角色与端口束绑定（req-roles）** —— Driver 绑 `MasterPorts` 面、Responder 绑 `SlavePorts` 面；误绑编译期失败；同一端口叶唯一绑定
- **Requirement: 绑定校验与面外输入职责（req-binding）** —— `num_srcs()==0` + `data_map()` 存在性校验（失败抛异常）；逐叶空闲值表；`rst_n` 与面外输入归 harness；只绑未连接边界口
- **Requirement: 单调度器与通道握手契约（req-timing）** —— 一拍微步（驱动 → eval → 沿前采样 → 仅调度器 tick → 沿前快照更新）；五通道握手 / 反压保持 / `last` framing / 超时上界 / 复位契约
- **Requirement: 异常类型与断言纪律（req-errors）** —— 协议违例一律抛具名异常（禁 `assert`/Catch2）；超时 / 绑定失败 / 非法运行时参数各用明确类型；消息含端口前缀 + 事务描述 + expected/actual
- **Requirement: 事务语义与顺序契约（req-transaction）** —— 完整参数面 + 低层原始入口；`resp` 逐拍可见；按方向单 outstanding、按方向按序、读写可并行；`total_single_outstanding` 场景显式开启
- **Requirement: Responder 字节存储与协议机制（req-responder）** —— 稀疏存储 + `preload`/`peek`；`wstrb` 选字节；`beat_addr` INCR/FIXED；读写 framing；默认可服务判定 + 注入优先
- **Requirement: 依赖正向白名单与生产面反向禁引（req-dependency）** —— 只依赖 canonical + core + simulator + utils；标准库头豁免；`include/**`（除自身）与 `src/**` 不得引 `ch-verif/`；三判据常驻护栏
- **Requirement: 零硬件库与非 RTL 产物面（req-not-hardware）** —— 不产生硬件节点；绑定前后扁平 Verilog sha256 相同；位宽编译期约束 + 负例 TU
- **Requirement: 期望来源与观测点双白名单（req-oracle）** —— 期望来源白名单 + 观测点白名单 + 登记注释集 + 机械判据
- **Requirement: 场景机制与语料分离（req-coverage-form）** —— 库只提供机制（步骤类型 / 失败即停 / 诊断）；业务语料与器件真值表在测试侧；并发用例走句柄 API

## Impact

- **正面**：canonical MemMapped 家族的**全部** ch-* IP 获得统一的事务级激励 + 参考模型 + 错误码分层 ⇒ 错误路径族从「几乎不可测」变为「一等功能」；新 DUT 不必再手写逐拍 `valid/ready`；三份 ad-hoc 原型有了收敛落点（**不强制迁移** —— 存量测试不动）。
- **负面**：新增一个公开面（`include/ch-verif/`）⇒ 连带 **5 项 Amends** + **3 处登记面**（`example-only-headers.tsv` / `guard-reachability.md` / `ci.yml`）+ **2 个新护栏** + 根 `AGENTS.md` **五个**计数锚点；**根 `AGENTS.md` 余量仅 682 B**（实测 73,046 B / FAIL 73,728 B）⇒ 只能原地改数字（变更记录落 `.rddf/checks/`）。
- **风险**：`ch-*` 前缀语义被开「具名例外」⇒ 后续若有人以为 `ch-` 前缀可自选归类 ⇒ 由「默认语义不变 + 唯一具名例外 + 分类登记」三句约束 + ADR-101 D5 dated 段兜住；库与 `ch-dev` 的 4B 语义**两处并存**（有意为之：库不持器件语义）⇒ 由测试侧**同一张**真值表承接，不是漂移源；**共享文件竞态**（与另两条 ch-riscv change 并行）⇒ 已登记合并顺序。
- **不做**：不改任何硬件行为 ⇒ 对既有 RTL 产物面**零影响**（V8 的逐字节相同判据即证据）。

## Acceptance

> 与 ADR-104 的 V1–V12 **逐条对应并已补齐 metis 指出的等强度缺口**（补齐清单见 metis 结论 A15 / M9）��change 立项后由 planner 回填 ADR 的 AC 映射占位。

- [ ] **V1（两角色 + 类型绑定 + 位宽边界）**：两个角色各自只收对应端口束对象类型；误绑 compile-fail TU + 正例对照；**库头顶部含「canonical 端口束视角对照表」**；位宽四类负例 TU（`DW != 8*SW` / `SW > 8` / `AW > 64` / `IDW > 64`）各 ≥1 + 边界合法正例编译通过
- [ ] **V2（绑定校验 + 面外输入归属）**：内部驱动口绑定 ⇒ 抛 `std::logic_error`（非 `assert`）；**同一端口叶被第二个 BFM 绑定 ⇒ 同样抛 `std::logic_error`**；初始化后**逐叶读值 == 契约 §2.3 表定常量**（5 个 `*_ready=1` · `valid=0` · `wr_beat_last=1`）；`rst_n` 与 RAM `direct_*` 由 harness 驱动且有判据（正常路径置空闲值后读回不变；故意 `direct_we=1` 一次 ⇒ 存储被污染 ⇒ 反证未驱动端口读到未定义值）
- [ ] **V3（Driver 事务语义）**：返回 `resp` · 容忍反压（等 `ready`，不丢拍不重发）· 逐拍 `resp`/`corrupt` · `last` 恰在第 `len` 拍且总拍数 == `len+1` · 逐笔 `id` 回显 · 写通道两 `valid` 独立握手（同拍皆 `ready` 各算一次 · W 先呈递不 deadlock）· **协议违例抛 `protocol_error` 且消息含端口前缀 + 事务描述 + expected/actual**（不抛断言）· 超时抛异常（消息含端口前缀与事务描述）· 同方向二次 submit 排队不抛错
- [ ] **V4（Responder 语义）**：稀疏字节存储 + 默认读 0 + 越界自动扩展 · `preload` / `peek` 公共 API · 按 `wstrb` 选字节（无 RMW · 邻字节保持）· `beat_addr(k)` **INCR 步进 `1<<size_log2` / FIXED 不变**（各配一条用例）· 字节道地址 `(beat_addr & ~(SW-1)) + i` · 读 `len+1` 拍末拍 `last=1` · 写收至 `last` 后发保持型 `wr_resp` · `ready==0` 保持 `valid`+payload · `wstrb=0` ⇒ 无字节变更但回 `Okay` · 默认可服务判定（未知 opcode / 保留 burst / `size_log2 > log2(DW/8)` / `len > 255` ⇒ 默认 `SlaveErr`，**注入规则优先**）· 复位清在途但保留字节存储
- [ ] **V5（判别力成对对照）**：`corrupt=0` vs `corrupt=1` 成对用例（桥 `norm` / cache 行失效重读）+ 各自反向对照（改错期望必红）—— **证据挂 V13 自证清单**
- [ ] **V6（库内无业务语义）**：只扫 `include/ch-verif/**` 剥注释后：无业务寄存器偏移 / SoC 地址魔数（**正则 = 十六进制 ≥ 16 位地址字面量 + 黑名单符号 `ch_dev`/`RamSlave`/`RegBlock`**）· 无 `ch-dev` 合法性常量；无 `__io(` / `ch_reg<` / `ch_mem<` / `ch_module<` / `public ch::Component`；**反向判据**：注入 `0x8000_1234` 或 `ch_dev` 符号后该判据**必红**（合法 `0`/`SW`/`DW` 常量不误报）—— **判据落 `verify_ch_verif_oracle_whitelist.sh` 的 `--self-test`**
- [ ] **V7（复用覆盖 + 并发形态）**：**具名 DUT**（`ChMemMappedRamSlave` + `ChMemMappedRegBlock` + `ChStreamDCache`【**同一实例** `up` Driver + `down` Responder】**或** `ChCpuMemBridge`【`fabric` Responder】，**均为独立夹具实例**）；分层错误期望真值表（Core `DecErr` / RAM `SlaveErr` / RegBlock RO `Okay`）· 同实例 Driver+Responder 并发 · ≥2 Driver 争用（不比较 grant 序列）· 正常多拍只在 Driver↔Responder 回路测 · **RAM / RegBlock / cache `up`（**仅窗口内**）** 的 `len=1` 作错误多拍 framing 判据（恰收 `len+1` 拍 `SlaveErr` · 末拍 `last=1` · `id` 回显 · 随后下一笔正常读仍成功）· **cache `up` 窗口外** = 1:1 透传不校验 `len` ⇒ **不属**该判据 · **bridge 不属 `len=1` 载体**（`fabric` 是主端面不能用 Driver；CPU 侧非法帧本地消费 ⇒ 期望 = `opcode_err` 单拍脉冲 + 下游请求计数不增 + 无 `r_out` 响应 ⇒ 按「等响应」写必超时）
- [ ] **V8（非 RTL 产物面 + 不恒绿）**：**测量程序**：同一测试内 DUT 构造 → 第一次 `toVerilog`（sha256 A）→ 构造 Simulator + 绑定 BFM + 跑 N 拍 → 第二次 `toVerilog`（sha256 B）→ 断言 A == B（**以扁平 Verilog 文件字节为准**；「context 节点集合」无公共 API ⇒ 不作判据）；另加「绑定 BFM 后确有事务握手（Driver/Responder 计数与 DUT 输出均非零变化）」+ 静态负向；投毒（临时注入 `ch_reg`）⇒ A ≠ B —— **证据挂 V13**
- [ ] **V9（期望/观测双白名单可核）**：**载体 = `scripts/verify_ch_verif_oracle_whitelist.sh`**（判据 ① `tests/test_ch_verif_*.cpp` 与 `examples/**/tests/test_ch_verif_*.cpp` 每个 `TEST_CASE` 含 `@expect-source:` 标记（hand-derived / preloaded-pattern / protocol-invariant）+ `@observe:` 标记（DUT 观测端口名），各 ≥1 条；判据 ② 期望赋值右值不得含 `get_port_value(`（剥注释后））+ `--self-test` 正反 fixture + `ci.yml` 调用 + `guard-reachability.md` 登记；**实跑命令 + 退出码 MUST 记入验收报告**
- [ ] **V10（护栏三判据 + CI 可达）**：`verify_ch_verif_no_forbidden_dep.sh` 的 C1（库源码正向白名单 · **标准库头豁免**）/ C2（生产面反向禁令）/ C3（纯库 `.d` 闭包 · 按 `CMakeFiles/<target>.dir/` 路径段精确匹配）齐 + `--self-test` 投毒必红/还原复绿 + git mode `100755` + `ci.yml` 主判据与 `--self-test` 两调用（**C3 步骤 MUST 先 build 纯库目标并断言 `.d` 存在非空**）+ `guard-reachability.md` 同步 + **目标名不得含子串 `ch_dev`**（避免被既有 ch-dev 护栏误扫）
- [ ] **V11（既有护栏不回归）**：**13 个**护栏全绿 —— `verify_agents_size` · `verify_docs_links` · `verify_header_self_contained` · `verify_public_api_visibility` · `verify_guard_reachability` · `verify_interconnect_fabric_boundary` · `verify_example_only_headers` · `verify_test_counts` · `verify_dual_backend_parity` · `verify_rst_n_wiring` · `verify_input_port_required_registry` · **`verify_example_test_wiring`** · **`verify_example_assertion_quality`**（+ `verify_runtime_budget_registry` 若登记表要求）⇒ **每条 MUST 记录「命令 + 退出码」**；另加 2-TU ODR 链接目标 + 根 `AGENTS.md` 实测 ≤ 73,728 B（只原地改数字 · 变更记录落 `.rddf/checks/`）
- [ ] **V12（双后端真实执行）**：根 `tests/` 新测试经 `add_dual_backend_test`；`examples/**/tests/` 场景测试经同款 `set_tests_properties`（`LABELS base;verilator_e2e` + `RESOURCE_LOCK verilator_backend` + PATH env + `TIMEOUT`）⇒ **机判非 WARN-skip**：用例在 verilator 真跑通后打印统一 marker **`DUAL_BACKEND: verilator=RAN`**，CI 证据步骤 **grep 该 marker 且断言无 WARN-skip 文案**；**verilator 可用 job = 双后端 CI job（`ctest -L verilator_e2e`）**；五个计数锚点同步（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` / `EXAMPLES_TEST_SOURCES`）
- [ ] **V13（场景机制 + 判别力自证清单）**：① **Scenario DSL 行为**：步骤类型（读 / 写 / 期望断言 / 注入错误规则 / 配置 ready 脚本）顺序执行 · 失败即停且异常消息含**步骤号 + 端口名 + 描述** · `Scenario::run()` 完成 ⇒ 正常返回、超时 ⇒ 异常；**并发/多主用例 MUST 直接用 Scheduler + 句柄 API，不受顺序 DSL 限制** ② **判别力自证清单**（表头固定：判据 | 投毒方式 | 期望失败信号（退出码/文本） | 载体（guard `--self-test` 或 `.rddf/checks/ch-verif-verification-evidence.md` 行）| 实测结果）覆盖 V5 / V6 / V8 / V12 的全部「必红」项
- [ ] **V-A-Amends（治理面同步）**：**两份清单** —— ① **dated 段**（仅 `docs/adr/ADR-098-*.md` §2.6 D6 与 `docs/adr/ADR-101-*.md` §2.5 D5，锚点为新增 dated 段文本）② **文件 × 改动点**枚举（`include/AGENTS.md` 分类表行 + `STRUCTURE` 目录树行 · `docs/architecture/generic-interconnect-architecture.md` §10 表行 · `scripts/verify_interconnect_fabric_boundary.sh` 的 `FABRIC_DENY` 元组 · `.rddf/checks/example-only-headers.tsv` 行 · `.rddf/checks/guard-reachability.md` 行 · `.github/workflows/ci.yml` 调用行 · 根 `AGENTS.md` 五个锚点数字）⇒ 验收句 = 「`git diff --stat` 的文件集 == 本表并集，且**两个 ADR 文件的 hunk 仅覆盖 dated 段**」

### 边界与失败模式（挂进 V3/V4/V7 的用例清单）

| # | 场景 | 期望 |
|---|---|---|
| B-1 | 读在途 → 复位 → 读新地址 | 句柄转 `aborted` + 阻塞包装抛 reset-abort + 期望队列清空 + 释放后新事务正常；Responder 保留字节存储 |
| B-2 | 同一 Driver 先 `len=0` 再 `len=3`（四拍写 + 读） | 逐拍 `last` 仅第 4 拍为 1 · 总拍 `len+1` · 中间拍 `resp/corrupt` 原样保留 |
| B-3 | `wstrb=0` / 窄传（`wstrb` 与 `addr` 低位不一致）/ `size_log2 > log2(DW/8)` | `wstrb=0` ⇒ 无字节变更但回 `Okay`；窄传按**调用方已移位**的 lane 落字节（库不自动移位）；超 `size` ⇒ Driver 透传 / Responder 默认 `SlaveErr` |
| B-4 | 非对齐地址（`0x8000_0002`）写读 | Driver **不校验对齐**、一律透传；Responder 按公式落字节、不判合法性 ⇒ 写后读回一致（合法性判定由场景规则注入） |
| B-5 | `len=255`（256 拍）与 `max_cycles` 边界 | 构造与收尾正确；默认超时上界 ≥ `len+1` 且可调大；`max_cycles==0` 且 `done()` 已真 ⇒ 正常返回，否则超时 |
| B-6 | 极值地址（`AW=64` · `0xFFFF_FFF8`）+ 多拍 INCR | 地址算术按 `AW` 解释 · 无符号自然回绕；稀疏存储越界写自动扩展 |
| B-7 | W 数据拍先于 AW 到达（多拍）+ 经 `MemMappedCore`（`wr_beat_ready` 延迟） | 不 deadlock；两 `valid` 各自握手 · 同拍皆 `ready` 各算一次 · 不重发 |
| B-8 | 两个 Driver 同 `id` 并发 + 同一 Driver 读写同 `id` 并行 | 记分板按（**BFM 实例 × 方向**）各一 FIFO ⇒ 不串配 |
| B-9 | 同一端口叶被第二个 BFM 绑定 | 构造即抛 `std::logic_error` |
| B-10 | `ready` 每 2 拍拉 1 次（拍间 `valid=0` 间隙） | 间隙 **不触发超时**（超时按 `max_cycles` 计）· 响应保持直到握手 |

## 用户可见变更

- **新增公开 API**（`include/ch-verif/**` · namespace `ch::ch_verif` · ADR-104）：`MemMappedDriver` / `MemMappedResponder` / `MemMappedScheduler` / `MemMappedBfm` / `Scenario` / `ScenarioStep` 等测试侧 canonical MemMapped 激励设施（**非 synthesizable** · 不产生硬件节点 · 不进 RTL 产物面）。
- **新增测试侧护栏**：`verify_ch_verif_no_forbidden_dep.sh` · `verify_ch_verif_oracle_whitelist.sh` 等；`example-only-headers.tsv` 登记 `include/ch-verif/ch_verif.h`（`EXPECTED 70 → 71`）。
- **既有护栏口径收紧**：`include/AGENTS.md` 库族分类表标注 `ch-*` 具名例外（验证库）· `FABRIC_DENY` 增 `ch-verif/`。
- **不改既有硬件行为**：不改任何硬件 IP / canonical 端口束 / `MemMappedCore`。
