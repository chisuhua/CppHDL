# ADR-104 —— canonical MemMapped 测试流量库（`include/ch-verif/`）：三件套形态与边界

- **Status**: **Accepted**（2026-12-30 用户签批 · oracle 2 轮（末轮余 3 条契约行级错误，已逐行闭合）· critic 第 1 轮 `APPROVE_WITH_CONDITIONS`（**0 BLOCKER** · 3 SHOULD_FIX + 2 NITS 已收编）· 审稿记录见审稿指针）
- **Date**: 2026-12-30
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-092（canonical 三族 profile；**首期能力：单 outstanding 按方向、按序、无乱序重排**）· ADR-093 / ADR-094（协议适配器契约）· ADR-101（装配层与库族分类表）· ADR-098（`ch-cache` / `ch-cpu` 边界与 D6 保护面）· ADR-099（`ch-dev` 设备语义）· ADR-074 / ADR-076（`.verif` 验证源单一真相源）· `.rddf/improvements/soc-rtl-product-and-tb-2026-11.md:84`（「无 AXI 从机 BFM」已登记为独立立项）
- **Amends**:

  | # | 被修订对象 | 变更内容 | 性质 |
  |---|---|---|---|
  | ① | `include/AGENTS.md`「库族分类表」 | **新增具名例外行**：「验证库（测试侧）· `include/ch-verif/**` · `ch::ch_verif` · 非 synthesizable · 不产生硬件节点 · ⚠️ 具名例外（ADR-104）」；`ch-*` 前缀的**默认语义不变**（仍 = 可复用组件库），后续非组件库不得仅凭 `ch-` 前缀自行归类 | **含实质变更**（分类表新增一档 + 默认语义加约束句） |
  | ② | `docs/adr/ADR-098-*.md` §2.6 D6 保护面「允许清单」 | 增列 `include/ch-verif/**`（测试侧验证库） | **含实质变更**（standing scope 开口；沿用 ADR-099 Amends ⑦ 的同一治理判例 —— 否则实施方会把 D6 读成 standing scope 而判越界） |
  | ③ | `docs/adr/ADR-101-*.md` §2.5 D5 库族分类表 | 增 dated 段：`ch-verif` 是**唯一具名**验证库例外；`ch-*` 默认语义与「机器判据只判命名不判语义」的原结论**不变** | **含实质变更**（新增例外登记，不改写原规则句） |
  | ④ | `scripts/verify_interconnect_fabric_boundary.sh` 的 `FABRIC_DENY` 枚举（`:77-85`） | 新增 `("ch-verif", …)` 禁依赖项 ⇒ 装配层引用测试侧库即红（收紧面 = C2 源码 + 非豁免 `.d` 闭包） | **含实质变更**（护栏面收紧） |
  | ⑤ | `docs/architecture/generic-interconnect-architecture.md` §10 库族分类表（`:134-146`，自标权威 = ADR-101 §2.5） | 同步 ③ 的具名例外行与例外注（该表是 ADR-101 D5 的**同文副本**，不改则口径漂移） | **含实质变更**（副本同步） |

  > **副本处置留档**（刻意不同步者须留痕，不靠沉默）：`include/interconnect/fabric/AGENTS.md:7`（「装配层**不带 `ch-` 前缀**（ADR-101 D5 · `ch-*` 前缀留给可复用组件库/领域 IP）」）经核 **无需修订** —— 该句陈述的是**装配层自身**的命名取向，不因本次新增「`ch-verif` 具名验证库例外」而失真 ⇒ 不在 Amends ⑤ 覆盖范围内。

- **关联 change**: `openspec/changes/archive/2026-12-30-ch-verif-traffic-library-2026-12/`（已归档 2026-12-30）
- **AC 映射**: V1→AC-1 · V2→AC-2 · V3→AC-3 · V4→AC-4 · V5→AC-5 · V6→AC-6 · V7→AC-7 · V8→AC-8 · V9→AC-9 · V10→AC-10 · V11→AC-11 · V12→AC-12（change proposal 另有 V13→AC-13 · V-A-Amends→AC-14）
- **审稿指针**: `.rddf/reviews/ADR-104-ch-verif-traffic-library.md`（含 oracle 2 轮 + critic 1 轮的逐条 finding 处置记录与闭合证据）
- **契约详文**（**决策之外的详规全部在此**，ADR 只留决策）：`docs/architecture/ch-verif-traffic-library-contract.md`
- **来源请求单**（builder 起草 · 2026-12-30 · **材料，非决策记录**）：`.rddf/reviews/ch-verif-traffic-library-design-2026-12.md`
- **用户裁决记录（2026-12-30）**：① 形态 = 三件套（主端驱动器 + 从端应答模型 + 场景机制）② 落点 = `include/ch-verif/` 新库 ③ 首版**不做随机化** ④ **首版只做 canonical 层**（原裁决「只做 canonical 层」· dated 修订 2026-12-31：**边界流族面**由 ADR-105 扩展；§6②§6③ 仍不关闭） ⑤ D1 的 `ch-*` 前缀冲突采用「**具名例外行**」而非全局扩义

---

## 1. 背景与问题

### 1.1 触发

用户 2026-12-30 提议：「建一个流量发生器，可以对所有 MemMapped 接口的 ch-* IP/逻辑模块进行读写，用于构建更接近业务场景的测试」，并问有无更好的做法。

### 1.2 事实基线（逐条带出处；★ = 本轮据实修正）

| # | 事实 | 证据 |
|---|---|---|
| ① | canonical 两套端口束**按「对端视角」命名** ⇒ `MemMappedMasterPorts` 装在**从端器件**上、`MemMappedSlavePorts` 装在**主端器件**上 | `include/interconnect/canonical/mem_mapped.h:170-173,228-229` · `include/ch-dev/ch_mem_mapped_ram_slave.h:7-8` · `include/ch-cache/ch_stream_d_cache.h:9-10` · `include/ch-cpu/core/mem_bridge.h:7` |
| ② | 字段编码：`kRespWidth=3` · resp 码 `Okay=0`/`ExOkay=1`/`SlaveErr=2`/`DecErr=3`/`Retry=4`/`Denied=5` · opcode 放行 `Get`/`PutFull`/`PutPartial` · `kBurstWrap` 编译期拒收 · **`len` = 拍数 − 1** · `kMaxBeats=256` | `include/interconnect/canonical/fields.h:20-57` |
| ③ | ★ canonical 的在途语义是「**读/写各自独立仲裁与在途，单 outstanding 按方向计、按序**；首期无乱序重排」——**不是**「合计单 outstanding」 | `docs/adr/ADR-092-*.md:66,122` · `include/interconnect/canonical/fields.h:86-91`（`OUTSTANDING <= 1`） |
| ④ | 「**读/写合计至多一笔在途**」是 `ch-dev` **器件级**更强约束（RAM 与 RegBlock 合计） | `openspec/specs/ch-memmapped-device/spec.md:66,99-102` |
| ⑤ | `wr_beat` **无 `id` 字段**（仅 `data`/`wstrb`/`last`）；`rd_beat` 多拍**共享同一 `id`** ⇒ `id` 不能作唯一配对键 | `include/interconnect/canonical/mem_mapped.h:43-51,66-73` |
| ⑥ | `MemMappedCore` 的 `wr_beat_ready` 由**路由建立**门控（`wr_addr` 握手置 `act` 之前压 0）⇒ 「等 `wr_beat_ready` 才拉 `wr_addr`」必死锁 | `include/interconnect/core/mem_mapped_core.h:438-450,498-500` · `include/ch-dev/ch_mem_mapped_ram_slave.h:219-220,254-256` |
| ⑦ | `ChStreamDCache` **自发下游事务 `id` 恒 0** ⇒ 靠 `id` 区分事务在 cache 路径退化 | `include/ch-cache/ch_stream_d_cache.h:391-392` · `include/ch-cache/AGENTS.md:79` |
| ⑧ | cache `up` 合法集**只含 `len == 0`**；窗口内非法 ⇒ 读 = `len+1` 拍 `SlaveErr`（末拍 `last=1`、id 回显）⇒ **正常多拍 `Okay` 在 RAM/RegBlock/cache/bridge 上均不可得** | `include/ch-cache/AGENTS.md:57-58` · `include/ch-dev/ch_mem_mapped_ram_slave.h:204,214` · `include/ch-dev/ch_mem_mapped_reg_block.h:223,233` |
| ⑨ | `ch-dev` 4B 字节道（强制 `DW==32 && SW==4`）+ 固定 1 拍读 + 无 RMW + 非法请求回 **`SlaveErr`** ⇒ 属**器件私有**语义，非 canonical 语义 | `openspec/specs/ch-memmapped-device/spec.md:61-70` · `include/ch-dev/ch_mem_mapped_ram_slave.h:58-59` |
| ⑩ | 错误码**分层**：Core 对未映射/不支持 opcode 回 `DecErr`；RAM 对窗口外/未对齐/非法 `size\|len\|burst\|opcode` 回 `SlaveErr`；RegBlock 的 **RO 写回 `Okay` 且不改值** | `include/interconnect/core/mem_mapped_core.h:239-246,476-481` · `openspec/specs/ch-memmapped-device/spec.md:80-81,107-108` |
| ⑪ | 已有 canonical 主端驱动原型（局部、仅单拍、**不容忍反压**：`bus_read_ok` 直接 `REQUIRE(ready==1)`、**只期望 `Okay`**） | `tests/test_ch_dev.cpp:79-223`（`:167-185` 读 · `:189-211` 写） |
| ⑫ | 已有 AXI4-Lite 主端夹具 ★ **只等 `bvalid`/`rvalid`（响应延迟），不等 `awready`/`wready`/`arready` ⇒ 不容忍请求通道反压** | `tests/axi_lite_slave_fixture.h:37-46,64-77,87-100` |
| ⑬ | 已有 ad-hoc 从端模型（AXI4-Lite 专属、不可复用）；其**逐拍微步范式**（驱动输入 → `eval_combinational` → 采样**沿前** valid/ready/payload → `tick()` → 用沿前快照更新模型）是仓内已验证写法 | `examples/ch-riscv-mini-soc/tb_ch_riscv_mini_soc.cpp:131-190,211-264` |
| ⑭ | `.verif` 是**逐信号/逐拍**脚本（原语封闭集）；**无事务级 API、无随机化、无参考模型**；其 IR **无运行期变量 / 无读值返回槽 / 无地址索引存储** ⇒ 无法表达通用从端应答与动态记分板 | `include/rtl_emit/verif.h:1-6,47-62,69-85` |
| ⑮ | 需求**已被登记**：「阻塞只剩『无 AXI 从机 BFM』」⇒ 独立立项 | `.rddf/improvements/soc-rtl-product-and-tb-2026-11.md:84` |
| ⑯ | 期望值纪律：**手推期望，禁抄仿真输出**；全仓**无**独立 shadow 参考模型 | `tests/test_ch_dev.cpp:16` |
| ⑰ | 仓内**无**通用功能覆盖率基础设施；只有「登记面 / corpus 覆盖」型护栏 idiom | `scripts/verify_examples_rtl_sim_coverage.sh` |
| ⑱ | `example-only-headers` 是**三态 + 双向**判定：违规 = 库侧零消费者 **且非孤儿 且非歧义**；**被库内聚合头 include 的子头不算违规 ⇒ 登记即触发 R5 必红**；登记须 **2 列 tab 分隔**；数量锚点 = 脚本内 `EXPECTED=70`（`scripts/verify_example_only_headers.sh:42`，登记表现 70 条） | `scripts/verify_example_only_headers.sh:126-135,150-153,176-190` |
| ⑲ | 依赖边界护栏既有形态：源码正向 / 源码反向 / 编译器 `.d` 闭包 三判据 + `--self-test` 投毒自证；**其 C1 扫描面含 `tests/test_ch_dev*.cpp`、C3 按文件名子串扫 `.d`** ⇒ 照抄会误伤 `ch-verif` 的测试目标（且目标名不得含子串 `ch_dev`） | `scripts/verify_ch_dev_no_forbidden_dep.sh:20-28,83-96,107-115,147-160` |
| ⑳ | `ch-*` = 可复用组件库的**权威出处是 ADR-101 D5**；同文副本散落 `include/AGENTS.md`、`docs/architecture/generic-interconnect-architecture.md:134-146`、`include/interconnect/fabric/AGENTS.md:7`；ADR-098 D6 允许清单**不含** `include/ch-verif/**` | `docs/adr/ADR-101-*.md:153-170,197` · `docs/adr/ADR-098-*.md:119` |
| ㉑ | 根 `AGENTS.md` 当前 **72,929 B**，FAIL 线 = `72*1024` = **73,728 B** ⇒ **余量 799 B** ⇒ 新增「⚠️ 历史注释段 / 护栏索引行」会**自爆** | `wc -c AGENTS.md` · `scripts/verify_agents_size.sh:33,44` |
| ㉒ | 双后端测试**必须**用 `add_dual_backend_test` 注册（它才设 `LABELS "base;verilator_e2e"` + `RESOURCE_LOCK` + PATH env + `TIMEOUT 180`）；`add_catch_test` + 宏 ⇒ 不进双后端 CI job | `tests/CMakeLists.txt:24-55` · `tests/dual_backend_fixture.h:161-200`（verilator 缺失时仅 `WARN` + `return`，CTest 仍 exit 0） |
| ㉓ | `verify_header_odr.sh` 只链接两个 include **`ch.hpp`** 的 fixture TU ⇒ **覆盖不到新库头** | `scripts/verify_header_odr.sh:4,8-10,43-45` |
| ㉔ | 桥的 `norm(resp, corrupt)`：`Okay && corrupt ⇒ SlaveErr`，其余原样 ⇒ 提供**高判别力**的 `corrupt` 0/1 成对判据锚点 | `include/ch-cpu/core/mem_bridge.h:298-307` · `include/ch-cpu/AGENTS.md:70` |
| ㉕ | cache 仅在 `resp==Okay && !corrupt` 时合并写命中行；遇 `resp!=Okay \|\| corrupt` **失效该行并重发同址读** ⇒ 第二组成对判据锚点 | `include/ch-cache/AGENTS.md:70-71,77` |

### 1.3 问题（3 条）

| 门 | 问题 | 不裁的后果 |
|---|---|---|
| **G-1** | 「对所有 MemMapped ch-* IP 读写」需要**几个角色**、以及**一次拍由谁推进**？ | 事实 ① ⇒ 一个器件只占一个角色 ⇒ 单一「发生器」概念无法闭合读写两向；事实 ⑫⑬ ⇒ 现有写法无统一时钟所有权 ⇒ Driver 与 Responder 各走各的 `tick()` 会一拍推进多次、握手采样跨沿错位 |
| **G-2** | 该设施**落在哪、算什么**、**能依赖谁**？ | 事实 ⑳ ⇒ 与 ADR-101 D5 口径冲突、且 ADR-098 D6 未开口 ⇒ 未裁就落盘 = 越界；事实 ⑨⑩ ⇒ 若把 `ch-dev` 私有语义硬塞进通用 Responder ⇒ 同时造出「同一语义两载体」与「库内含业务语义」两个矛盾 |
| **G-3** | **期望从哪来、观测从哪看**？ | 事实 ⑯ + 事实 ⑤⑥⑦ ⇒ 若允许读回 BFM 自己驱动的 `ch_in` 叶 ⇒ **DUT 完全没收到激励也恒绿**；若用 `id` 作唯一配对键 ⇒ 写数据拍（无 `id`）与 cache（`id` 恒 0）两处退化 |

---

## 2. 决策

### 2.1 **D1** —— 落点与库族语义：新建 `include/ch-verif/`，`ch-*` 默认语义**不变**，以**具名例外行**登记（用户裁决 ⑤）

- 新建 `include/ch-verif/` · namespace `ch::ch_verif`；**仅**含头文件（测试侧 C++ 设施，**不**产生硬件节点）。
- **该库不是 synthesizable IP**：不进 RTL 产物面、不进层次化发射、不出现在任何 `__io`。
- `include/AGENTS.md` 库族分类表**新增一行具名例外**（「验证库（测试侧）」），并把默认语义句补成：「`ch-*` 前缀**默认** = 可复用组件库；`ch-verif` 是 ADR-104 登记的**唯一具名验证库例外**；后续非组件库不得仅凭 `ch-` 前缀自行归类」。
- `ch-*` 前缀的**原规则句与其结论不变**（ADR-101 D5 只增 dated 段）⇒ ADR-101 立该规则的原意（防 `ch-fabric`/`ch-noc` 混指）**不被弱化**。
- `scripts/verify_interconnect_fabric_boundary.sh` 的 `FABRIC_DENY` 新增 `ch-verif/` 条目（定性：禁依赖项，**不是** `ch-` 前缀机判）。

### 2.2 **D2** —— 形态与角色绑定：首版 canonical 两角色；**流族角色由 ADR-105 扩展（面 traits）**

| 角色 | 绑定端口束 | 扮演的总线角色 | 服务的被测件 |
|---|---|---|---|
| `MemMappedDriver` | `canonical::MemMappedMasterPorts` | **主端**（发请求 / 收应答） | 从端器件：`ch-dev` RAM / RegBlock、`ch-cache::up`、`ChSocDirectPath::up` |
| `MemMappedResponder` | `canonical::MemMappedSlavePorts` | **从端**（收请求 / 发应答） | 主端器件：`ch-cpu` bridge `fabric`、`ch-cache::down`、`ChRiscvSocCore::s2`、`ChRiscvSocIpBlock::i_fabric/d_fabric` |
| `StreamProducer`（ADR-105 扩展） | **纯端口叶映射 traits** `{payload, valid, ready}`（DUT **输入**侧） | 单通道 `valid/ready` 源的**驱动端**（驱动 payload/valid · 采样 ready） | 协议 / 边界流面：`ch-cpu` bridge CPU 侧 · 核 I/D 腿 · fetch / data 外部访存腿 · `ch-stream` mux 的 `in{i}_*` |
| `StreamConsumer`（ADR-105 扩展） | **纯端口叶映射 traits** `{payload, valid, ready}`（DUT **输出**侧） | 单通道 `valid/ready` 的**接收端**（采样 payload/valid · 驱动 ready） | 同上：`r_out` / `i_a` · `d_a` / `d_dw` · `a_out` · `dw_out` · `r_in` · mux `out_*` |

- **首版 MemMapped 三件套**：① `MemMappedDriver` ② `MemMappedResponder` ③ **场景机制**（步骤序列 + 期望声明 + 记分板）；**流族单通道角色（`StreamProducer` / `StreamConsumer`）与流族记分板（`StreamScoreboard`）由 ADR-105 扩展**。**机制与语料分离**：库只提供机制；**业务场景内容**落 `examples/**/tests/`。⚠️ 区分两件事：**器件/流面覆盖清单台账** = 纯登记（ADR-105 §2.6 D6 / V9 的 `.rddf/checks/ch-verif-coverage.tsv`，**可进 `.rddf/checks/`**）；**功能覆盖率闭环机制选型** = 仍属 §6① 的**未决后续项**（**不关闭**）—— 覆盖清单台账 ≠ 功能覆盖率闭环。
- **同实例并发是必需能力**：被测件同时是主端与从端时（如 `ChStreamDCache` 的 `up` + `down`）⇒ **同一 DUT 实例上 Driver 与 Responder 必须同时在线** ⇒ V7 含该项。
- **多主争用是必需能力**：`MemMappedCore` per-slave `rr_pick` 仲裁（`include/interconnect/core/mem_mapped_core.h:28,337-347`）⇒ **≥2 个 Driver 实例须能在同一拍序列同时活动**。
- **绑定三条硬规则**：① 绑定时校验被驱动 `ch_in` 叶 `num_srcs()==0` **且**其 node id 在 `sim.data_map()` 中；失败抛 `std::logic_error`/`binding_error`（**不用 `assert`** —— CI 有 `-DNDEBUG`）——**流族角色沿用同一条**（**仅校验 BFM 自己要驱动的 `ch_in` 叶**：`StreamProducer` 校 `payload`/`valid`；`StreamConsumer` 只校 `ready`）② BFM 构造时把**它自己要驱动的那些 `ch_in` 叶**初始化为确定空闲值（Driver 侧含 `rd_beat_ready=1` / `wr_resp_ready=1`；Responder 侧含 `rd_req_ready=1` / `wr_addr_ready=1` / `wr_beat_ready=1` 与响应叶 `valid=0`；反压可配脚本）——**流族角色的空闲初始化具体化**：`StreamProducer` 驱动 `payload=0, valid=0`；`StreamConsumer` 驱动的 `ready` **默认 1**（`StallScript` 按拍覆盖）③ **`rst_n` 与面外输入（如 RAM 的 `direct_we/direct_addr/direct_data`）由场景 harness 显式驱动**（流族角色沿用；无 `rst_n` 的夹具不调 `set_reset_source`）；BFM **只允许绑未连接边界口**（已装配 SoC 内网口因 `num_srcs()>0` 一律拒绑；且 Verilator 后端对内部驱动口不建 `port_access_` ⇒ TB 写静默失效）。
- **库不得产生硬件节点**：静态负向 = `include/ch-verif/**` 剥注释后无 `__io(` / `ch_reg<` / `ch_mem<` / `ch_module<` / `public ch::Component`。（**流族角色同样适用**）
- **位宽静态边界**：`static_assert(DW == 8*SW && SW <= 8 && AW <= 64 && IDW <= 64)`（值通道走 `set_input_value(port, uint64_t)`；Verilator 端口访问表硬上限 64 bit ⇒ 超宽须编译期拒收，不得静默截断）。（**流族角色同样适用**：`payload` 位宽 ≤ 64、`valid`/`ready` 位宽 == 1 ⇒ 超宽编译期拒收。）

### 2.3 **D3** —— 依赖边界与「库内无业务语义」

- `include/ch-verif/**` **只可**依赖：`interconnect/canonical/**` · `interconnect/window_desc.h` · `core/**` · `utils/**` · `ch-verif/**` · `simulator.h`。
- **MUST NOT**：`cpu/**` · `ch-cpu/**` · `ch-cache/**` · `ch-dev/**` · `axi4/**` · `interconnect/core/**`（首版 BFM 不需要 Core 实现；Core 路径的实例化放测试 `.cpp`）· `interconnect/proto/**` · `interconnect/fabric/**` · `noc/**` · `interconnect.h`。
- **`Responder` 不内置 `ch-dev` 合法性真值表**：它只提供 **TB 参数化字节存储 + canonical 协议机制**；「哪些请求非法、回 `SlaveErr` 还是 `DecErr`」由**场景注入的错误规则表 / 回调**决定 ⇒ 库内**无 `ch-dev` 业务语义常量**（与 V6 一致）。
- 常驻护栏 `scripts/verify_ch_verif_no_forbidden_dep.sh`，**三判据按本库形态重写**（不照抄 ch-dev 的扫描面）：
  - **C1 库源码正向白名单**：只扫 `include/ch-verif/**`（**测试 `.cpp` 不纳入**），剥注释后每条**项目内** `#include` 必须命中白名单前缀或精确文件；禁 `..` 穿越。**系统 / 标准库头 `#include <...>` 一律豁免**（`<vector>` / `<stdexcept>` / `<cstdint>` … —— D2 的 `throw std::logic_error` 与 D5 的逐拍 `std::vector` 收集必须用到它们）。
  - **C2 生产面反向禁令**：`include/**`（除 `include/ch-verif/` 自身）与 `src/**` 剥注释后**不得** include `ch-verif/`；正例自证 = `examples/` / `tests/` 同时 include `ch-verif` 与 DUT 头**不误报**。
  - **C3 纯库 `.d` 闭包**：针对**专设纯库编译目标**（源码仅 include `ch-verif/**` 公共头）的 `.d`，按**精确 target 名**匹配，禁 `include/{cpu,ch-cpu,ch-cache,ch-dev,axi4,noc}/` · `include/interconnect/{proto,fabric,core}/` · `include/interconnect.h`；CI 该 step 必须在 build 该 target **之后**且断言 `.d` 存在非空（比 ch-dev 的「`.d` 缺失不判」更严，防 CI 未构建导致 C3 空转）。
- `--self-test` 须含：C1 白名单外目录投毒必红 · C2 生产库反向 include 投毒必红 · C3 `.d` 闭包含禁项投毒必红 · 正例（`examples/` 同 include 两者）不误报。

### 2.4 **D4** —— 期望来源与观测点的**双白名单**（判据口径，不靠措辞）

1. **期望来源白名单**：① 人手推的字面量 ② 测试**预装载**进 `Responder` 存储的字面量图案（TB 拥有的外部存储激励源）③ 协议不变量（`id` 回显 · `last` 位置与总拍数 · `valid` 反压保持 · 无重复 / 无丢失 / 计数相等）。
   **禁止**：从仿真输出采样生成或回填期望（禁 training）；禁止在库内复刻 DUT 微架构内部状态机当期望。
2. **观测点白名单**：断言所用的被测读数值与状态**只能取自 DUT 驱动 / 拥有的端口**（DUT 的 `ch_out` 或顶层输出）。
   **严禁**把 BFM **自己驱动的 `ch_in` 叶**经 `get_port_value` 读回的值当作 DUT 行为证据（`set_input_value` 与 `get_port_value` 共用同一 `data_map_` ⇒ 读自己写的槽位 ⇒ DUT 完全没收到激励也恒绿）。
3. **分方向归属**：Driver → 从端 DUT 路径上**没有 Responder** ⇒ 其读回期望由场景层手推期望 / 测试期望模型给出；`Responder` 存储服务于「主端 DUT → Responder」路径（预装载真值供 DUT 取，或记录 DUT 已提交的总线写作为测试侧外部存储状态，并在 **DUT 输出端**比对）。

### 2.5 **D5** —— 时序契约：单调度器 + 非阻塞内核 + 分方向 FIFO 记分板

- **一拍微步契约**（照仓内已验证写法，事实 ⑬）：① 所有 BFM 把本拍要驱动的 `ch_in` 叶写入 `sim` → ② **调度器统一**调一次 `sim.eval_combinational()` → ③ 采样**沿前**各通道 `valid && ready` 握手与 payload 快照 → ④ **只有调度器**调一次 `sim.tick()` → ⑤ 各 BFM 用**沿前快照**更新内部状态并准备下一拍输出。
  ⇒ **任何 BFM 的 `step()` 都不得自行 `tick()`**。
- **接口分层**：内核是**非阻塞** `step()` + **事务句柄**（`submit_read` / `submit_write` 返回可查询状态的 handle，多句柄可并存）；阻塞式 `read()` / `write()` 只是「循环调度器直到该 handle 完成」的便利包装。
  ⇒ 由此支持：同 DUT 的 Driver + Responder 并发 · ≥2 Driver 争用 · 单 Driver 读 / 写两方向独立在途。
- **并发 / 顺序契约**：默认「**每方向单 outstanding、按方向按序**」（事实 ③）；读与写**可并行**（不假设读写之间的完成先后）；对接 `ch-dev` 时由**场景显式开启** `total_single_outstanding` 模式（事实 ④）—— **不写死在 Driver 里**。
- **记分板配对**：**读方向 FIFO** 与**写方向 FIFO** 两条独立队列**按 canonical 顺序**匹配；**逐笔断言** `rd_beat.id == 期望 id` 与 `wr_resp.id == 期望 id`（**不把 `id` 当 map 键** —— 事实 ⑤⑦）；`wr_beat` 按其所属写上下文 + 已握手拍计数配对（无 `id`）。**同方向乱序判失败**；放开的只有读 vs 写之间。
- **写通道独立状态机**：`wr_addr_valid` 与 `wr_beat_valid` **各自独立保持到各自 `ready` 握手后撤销**（同一拍可同时拉高，互不等待）⇒ 安全穿过 Core（事实 ⑥：路由建立前 `wr_beat_ready=0`）与 RAM；亦可在直连从端主动构造「W 数据先呈递」测对端容错，**且不会死锁**。
- **`last` 与逐拍状态**：读侧按握手收集逐拍 `(data, resp, corrupt, id, last)` 向量（设最大拍数与超时上界防不拉 `last` 死等），断言 **`last` 恰在第 `len` 拍且总拍数 == `len+1`**；写侧 `wr_beat.last` 仅在第 `len` 拍为 1、末拍握手后立即撤 `wr_beat_valid`。
  ⇒ **逐拍 `resp`/`corrupt` 序列必须保留**（读侧 `resp`/`corrupt` 是每拍字段；写响应才是一笔一个）⇒ 防止中间拍 `SlaveErr`/`corrupt=1` 被末拍 `Okay` 掩盖。
- **超时上界**：所有等待 `ready`/`valid` 的循环带显式 `max_cycles`；超时抛**带端口前缀与事务描述**的异常（局部字符串变量**勿命名 `msg`**）。
- **复位契约**：`rst_n == 0` 期间 Driver **不新发请求**、在途 handle 标记中止并清空对应期望队列；Responder 清空半笔 `wr_addr`/`wr_beat` 配对缓冲、待发响应与 `valid`，**保留 Responder 字节存储内容**（对齐 `openspec/specs/ch-memmapped-device/spec.md:66`）。

### 2.6 **非目标与既有 ADR 的分工**（不占独立 D 编号）

- **`.verif` 不动**（ADR-074 / ADR-076 已签批）：其原语封闭集与「值在生成期求值成字面量」**不构成**否决事务原语的理由（固定字面量的 `MM_WRITE(addr,data)` 完全可像 `REPEAT` 一样在**扫描期**展开成既有 `SET/WAIT/TICK/EXPECT` 字面量序列）。**真实理由**是：`.verif` 的 IR **无运行期变量 / 无读值返回槽 / 无地址索引存储状态**（事实 ⑭）⇒ 无法表达「按 DUT 运行期地址从存储模型取数应答」的通用 Responder 与动态记分板；再加事务原语就须在 **`.verif` 两执行后端（IR 解释器 + Verilog 渲染器）** 各实现一遍状态机并逐原语证明同结论。
  ⇒ 分工：`.verif` = 顶层 / 产物面脚本（`.verif` 两执行后端）；`ch-verif` = 模块级 / 事务级 C++ API（**Simulator 双后端 = interpreter / verilator**）。⚠️ **两个「双后端」概念不得混称**。
- **不动存量测试**：本批**不删除、不改名** `tests/test_ch_dev.cpp` / `test_ch_cache.cpp` 中被 `.rddf/checks/interconnect-adapter-field-contracts.md` 引用的捕获 `TEST_CASE`（否则触发 `scripts/lib/interconnect_field_contracts.py` R3 白名单问题与 parity 锚点缩面）。
- **协议层驱动器、随机化、覆盖率闭环机制**：见 §6 后续项。（**ADR-105 显式不关闭** §6② 协议层驱动器与 §6③ 随机化 ⇒ 二者仍为后续项；见 ADR-105 §2.2 与 §5 V12。）

---

## 3. 选项对比表

| # | 决策点 | 选项 | 结论 | 理由 |
|---|---|---|---|---|
| 1 | D1 落点 | **A1a** `include/ch-verif/` 新库 | ✅ **采纳** | 用户裁决 ②；examples 与 tests 都能消费 |
| 2 | D1 落点 | A1b 另起前缀（`vlib-` 等） | ❌ 否决 | 与用户裁决 ② 不一致；无额外收益 |
| 3 | D1 落点 | A1c 落 `tests/support/` | ❌ 否决 | 用户裁决 ②；且 `examples/**/tests` 已在 include `tests/`（`examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp:16`）⇒ 「层次倒挂」理由不成立，但用户已裁决 |
| 4 | D1 前缀冲突 | **A1a-具名例外行**（默认语义不变 + 一行例外） | ✅ **采纳** | 用户裁决 ⑤；保留 ADR-101 D5 原规则句与原结论（防 `ch-fabric`/`ch-noc` 混指），修订面最小 |
| 5 | D1 前缀冲突 | A1a-全局扩义（改写 `ch-*` = 硬件 IP + 测试侧库） | ❌ 否决 | 需一次性回写 ADR-101 D5 + 三处同文副本；弱化原不变量；用户裁决 ⑤ 否决 |
| 6 | D2 形态 | **B1** 库 = 机制（三件套的机制部分），业务场景内容落 `examples/**/tests/` | ✅ **采纳** | 机制可复用、语料可演进；库不承载业务语义 |
| 7 | D2 形态 | B2 业务场景内容也进库 | ❌ 否决 | 业务语义进公开 API 面 ⇒ 库随产品演进而腐化 |
| 8 | D3 依赖 | **C1** 零硬件库依赖（canonical + core + simulator + utils + window_desc） | ✅ **采纳** | 与 `ch-dev` 零依赖护栏同型；保持 `ch-*` 族互不污染 |
| 9 | D3 依赖 | C2 代码依赖 `ch-dev` 复用 4B 银行 | ❌ 否决 | `ch-dev` 存储是 HDL `ch_mem` **硬件节点**（`ch_mem_mapped_ram_slave.h:107-110`）而非纯 C++ 函数 ⇒ 「链接复用」不成立，强行实例化反而注入硬件节点、撞「不进 RTL 产物面」 |
| 10 | D3 语义归属 | **C1-语义** `Responder` 只做字节存储 + 协议机制；错误由**场景注入** | ✅ **采纳** | 库内无 `ch-dev` 业务语义常量 ⇒ D3 与 V6 自洽；`ch-dev` 合法性真值表留在测试侧手推期望 |
| 11 | D3 语义归属 | C2-语义 把 `ch-dev` 4B / `SlaveErr` 真值表硬编码进通用 `Responder` | ❌ 否决 | 同时造出「同一语义两载体」与「库内含业务语义」两个矛盾（V6 不可满足） |
| 12 | D4 期望/观测 | **E1** 双白名单（期望来源 + 观测点） | ✅ **采纳** | 堵住「读回 BFM 自己写的槽位 ⇒ 恒绿」；同时**不**误杀「测试预装载字面量图案供 DUT 读取」这类**最强**的读数据判据 |
| 13 | D4 期望/观测 | E2 shadow 作唯一期望来源 | ❌ 否决 | 破事实 ⑯ 的手推纪律；落「同构缺陷一起错」 |
| 14 | D4 期望/观测 | E3 全面禁 shadow | ❌ 否决 | 误杀合规且判别力最强的「预装载图案 → DUT 输出端比对」判据 |
| 15 | D5 时序 | **T1** 单调度器 + 非阻塞内核 + 分方向 FIFO | ✅ **采纳** | 唯一能同时支持同实例并发 / 多主争用 / 双方向独立的形态；且与仓内已验证的逐拍微步范式一致（事实 ⑬） |
| 16 | D5 时序 | T2 阻塞式事务 API + 全局串行发起 | ❌ 否决 | 无法表达并发（多主争用 / 同实例 Driver+Responder）；且与事实 ③「按方向按序」冲突（全局串行会让读方向空转、让方向间并行消失） |
| 17 | D5 记分板 | **S1** 读/写两条 FIFO + 逐笔 `id` 回显断言（`id` 不作 map 键） | ✅ **采纳** | 事实 ⑤⑦：`wr_beat` 无 `id`、多拍 `rd_beat` 共享 `id`、cache 下游 `id` 恒 0 ⇒ `id` 作键必错配 |
| 18 | D5 记分板 | S2 以 `id` 为唯一配对键 | ❌ 否决 | 同上；且会放过同方向乱序缺陷 |
| 19 | `.verif` 分工 | **V1** `.verif` 不动（本 ADR 非目标） | ✅ **采纳** | 事实 ⑭ 的真实理由（IR 无运行期状态）+ 两执行后端一致性成本；`.verif` 两执行后端 ≠ Simulator 双后端，术语须分开 |
| 20 | `.verif` 分工 | V2 扩 `.verif` 加 `MM_WRITE`/`MM_READ` 原语 | ❌ 否决 | 扫描期展开可行，但运行期存储 / 变量 / 动态记分板仍不可表达；且要双执行后端各实现一遍状态机 |

---

## 4. 后果 / 代价

### 4.1 正面

- 「对所有 MemMapped ch-* IP 读写」从**不可能**变为**可实现**：两角色 × 统一 canonical 面 ⇒ 一次实现、全部复用（事实 ① 逐组件核对：`ch-dev`×2 / `ch-cache`×2 / bridge / SoC core / ip_block / direct path 全部落在这两角色上）。
- 读回正确性**有人判**且判据**非自指**：期望来源与观测点双白名单（D4）+ 逐拍 `resp`/`corrupt` 序列（D5）⇒ 中间拍错误不被末拍掩盖。
- 错误路径从「不可测」变为「一等功能」，且**分层正确**：Core `DecErr` / RAM `SlaveErr` / RegBlock RO `Okay` 各按其真实层级断言（事实 ⑩）⇒ 期望值不会写错层。
- 正常多拍 `Okay` 数据通路有明确载体（Driver ↔ Responder 回路 / 支持多拍的测试从口），而 RAM/cache 上的 `len=1` 转为**错误多拍 framing 判据**（事实 ⑧）⇒ 两类多拍各归其位。
- 现有 ad-hoc 原型有了收敛落点；后续新增 ch-* IP 不必再手写一遍逐拍 `valid/ready`。
- 与既有登记项（事实 ⑮）对齐，不产生第二套优先级。

### 4.2 负面

- **新增公开面** ⇒ 连带义务：分类表具名例外行（`include/AGENTS.md` 库族分类表 + 其 `STRUCTURE` 目录树，Amends ①）· **同文副本同步**（`docs/architecture/generic-interconnect-architecture.md` §10 库族分类表，Amends ⑤）· ADR-098 D6 与 ADR-101 D5 的 dated 回写 · `FABRIC_DENY` 增项 + 其 `--self-test` 投毒 · 新依赖边界护栏（C1/C2/C3 三判据 + `--self-test`）· `guard-reachability.md` 登记 · `ci.yml` 两个调用 · `example-only-headers.tsv` 按**三态判定结果**登记（仅库侧零消费者且非孤儿非歧义的头；被聚合头引用的子头**不登记**）+ `EXPECTED` 锚点同步 · 新建 2-TU ODR 链接目标（事实 ㉓）· 双后端走 `add_dual_backend_test` + 四个计数锚点同步（事实 ㉒）。
- ⚠️ **根 `AGENTS.md` 只剩 799 B 余量**（事实 ㉑）⇒ 四个计数锚点**只原地替换数字**，**不得**新增 `⚠️` 历史注释段或护栏索引行；新护栏**只**登记进 `guard-reachability.md` 与 `include/ch-verif/AGENTS.md`，**不进**根 `AGENTS.md §护栏索引`。每次同步后 MUST 实测 `wc -c AGENTS.md ≤ 73728` 并跑 `verify_agents_size.sh`。
  ⇒ **变更记录落点**（数字可改但变更史不得靠根 AGENTS 注释行承载）：本批的计数锚点变更记录 MUST 落在 `.rddf/checks/`（`guard-reachability.md` 或 `ch-verif` 库级台账）**留一行**。
- 首版**无随机化** ⇒ 覆盖缺口靠场景语料补齐 ⇒ 语料维护成本前移。
- 双后端 ⇒ CI 墙钟上升（冷 verilator 缓存下单目标实测 21–130 s ⇒ `TIMEOUT` 按仓内惯例标注）。
- 阻塞式便利 API（`read()` / `write()`）只能覆盖单事务串行场景 ⇒ 复杂场景须用句柄 API ⇒ 学习成本（由契约详文与示例承担）。

### 4.3 风险

| 风险 | 触发形态 | 缓解 |
|---|---|---|
| 命名反直觉被误用 | 把 `Driver` 绑到 `SlavePorts` 面 ⇒ 方向全反 | 构造函数**按端口束对象类型收参** ⇒ 误绑**编译期失败**（compile-fail TU 验证）；库头顶部写死对照表 |
| TB 驱动被内部 driver 吞掉 | 被 `<<=` 过的口是内部线 ⇒ 写进去静默失效 | 绑定时校验 `num_srcs()==0` + node id 在 `data_map()` 中 ⇒ `throw std::logic_error` |
| 恒绿（最危险） | 断言读到 BFM 自己驱动的 `ch_in` 叶 ⇒ DUT 没收到激励也绿 | D4 观测点白名单 + V8 的「绑定前后节点集合 / 产物逐字节相同」不变量 + 一次投毒证明必红 |
| 一拍推进多次 | Driver 与 Responder 各自行 `tick()` ⇒ 握手采样跨沿错位 | D5 单调度器契约（BFM 的 `step()` 不得 `tick()`）+ 契约详文的微步伪码 |
| 写通道死锁 | 「等 `wr_beat_ready` 才拉 `wr_addr`」⇒ 路由未建立即死等 | D5 写通道独立状态机（两个 `valid` 各自等各自 `ready`） |
| 同方向乱序被放过 | 记分板按完成顺序配对 | D5 分方向 FIFO 按 canonical 顺序匹配 + 同方向乱序判失败 |
| 期望层错位 | 把 Core `DecErr` 与 RAM `SlaveErr` 混成一族 | 事实 ⑩ 的分层真值表写入场景期望（测试侧手推） |
| 位宽静默截断 | `DW>64` 或 `DW != 8*SW` 的模板被实例化 | D2 的 `static_assert` 边界 + 负例 TU |
| 计数锚点自爆 | 根 `AGENTS.md` 超 73,728 B | §4.2 的预算纪律（只原地改数字）+ 同步后实测 |

---

## 5. Verification（可勾选验收判据）

> 判据为**前瞻方法**（面向后续 implementation 的验收口径），非实测日志。编号 `V#` 待 change 立项后由 planner 回填为 change AC 序号。**契约细则见 `docs/architecture/ch-verif-traffic-library-contract.md`。**

- [ ] **V1（两角色 + 类型绑定 + 位宽边界）**：`include/ch-verif/` 提供 `MemMappedDriver`（只收 `MemMappedMasterPorts<…>&`）与 `MemMappedResponder`（只收 `MemMappedSlavePorts<…>&`）；**compile-fail TU** 证误绑必编译失败 + **正例对照**编译通过；库头顶部含事实 ① 的对照表；**位宽约束的负例 TU 齐备**（`DW != 8*SW` · `SW > 8` · `AW > 64` · `IDW > 64` 各 ≥ 1 个 compile-fail TU + 边界合法正例对照编译通过）⇒ 载体 = `tests/compile_fail/**` 负例 TU + 正例对照 TU。
- [ ] **V2（绑定校验 + 面外输入归属）**：对**已被内部驱动**的口绑定 ⇒ 抛 `std::logic_error`（**非** `assert`）；BFM 构造后本面全部 `ch_in` 叶为确定值；`rst_n` 与 RAM `direct_*` 由场景 harness 驱动并有对应判据。
- [ ] **V3（Driver 事务语义）**：读写 API **返回 `resp`**（不假设 `Okay`）· 容忍反压（等 `ready`，**不丢拍不重发**）· 逐拍 `resp`/`corrupt` 序列可见 · `last` 恰在第 `len` 拍且总拍数 == `len+1` · 逐笔 `id` 回显断言 · 写通道两个 `valid` 独立握手（**W 先呈递**构例不 deadlock）· 所有等待带 `max_cycles` 上界且超时**抛异常**。
- [ ] **V4（Responder 语义）**：TB 参数化字节存储（`SW == DW/8` 小端 · `wstrb` 选字节 · **无 RMW** · `INCR` 步进 / `FIXED` 不变 · 字节道地址 = `(beat_addr & ~(SW-1)) + i`）· 读 `len+1` 拍且末拍 `last=1` · 写收至 `last` 后才发单笔保持型 `wr_resp` · **响应在 `ready==0` 时保持 `valid` + payload** · 复位清在途但**保留存储内容** · **错误由场景注入**（库内无 `ch-dev` 语义常量）。
- [ ] **V5（判别力成对对照）**：以 `corrupt=0` vs `corrupt=1` 的**成对**用例证明判据有判别力 —— 桥侧：`Okay && corrupt ⇒ SlaveErr`（事实 ㉔）；cache 侧：遇 `corrupt` ⇒ 该行失效并重发同址读（事实 ㉕）；两组各含**反向对照**（改错期望必红）。
- [ ] **V6（库内无业务语义）**：`include/ch-verif/**` 剥注释后**无**具体业务寄存器偏移 / SoC 地址魔数 / `ch-dev` 合法性常量；**无** `__io(` / `ch_reg<` / `ch_mem<` / `ch_module<` / `public ch::Component`；**反向判据**：注入一处业务魔数（如 `0x8000_1234` 形式的 SoC 地址常量）后该 grep 判据**必红**。
- [ ] **V7（复用覆盖 + 并发形态）**：同一套 Driver/Responder **复用覆盖 ≥ 3 个具名 DUT**（建议 `ChMemMappedRamSlave` + `ChMemMappedRegBlock` + `ChStreamDCache`【**同一实例** `up` Driver + `down` Responder】或 `ChCpuMemBridge`【`fabric` Responder】），且：① 具名 `TEST_CASE` 名 + **分层错误期望真值表**（Core `DecErr` / RAM `SlaveErr` / RegBlock RO `Okay`）② 每个 DUT 的**错误路径族**至少一条具名用例 ③ **同实例 Driver+Responder 并发**用例 ④ **≥2 Driver 争用**用例（`MemMappedCore` per-slave 仲裁）⑤ 正常多拍 `Okay` 只在 Driver ↔ Responder 回路测；**RAM / RegBlock** 与 **cache `up`（窗口内）**上的 `len=1` 转为**错误多拍 framing** 判据（恰收 `len+1` 拍 `SlaveErr`、末拍 `last=1`、`id` 回显，随后下一笔正常读仍成功）；⚠️ **cache `up` 窗口外**是 1:1 透传、**不校验 `len`** ⇒ 不属该判据；⚠️ **bridge 不在此列**（其 `fabric` 是主端面、不能用 Driver 驱动；CPU 侧非法帧**本地消费** ⇒ 期望 = `opcode_err` 单拍脉冲 + 下游请求计数不增 + 无 `r_out` 响应）。
- [ ] **V8（非 RTL 产物面 + 不恒绿）**：① **正向**：接入 BFM 后确有事务握手发生（Driver/Responder 计数与 DUT 输出均非零变化）② **不变量**：绑定 BFM **前后**的 context 节点集合与扁平 Verilog 产物**逐字节相同**，并配 **1 次故意加 `ch_reg` 的投毒**证明该比对必红 ③ **静态负向**（同 V6）。
- [ ] **V9（期望/观测双白名单可核）**：① 每个场景**显式登记期望来源**（逐场景登记：期望值取自 ①手推字面量 ②预装载进 Responder 字节存储的字面量图案 ③协议不变量 —— 三者之一）② **期望容器的赋值右值不得引用 `get_port_value` 的返回值**（⇒ 无「从仿真输出采样生成/回填期望」的路径；可由 grep 判据核：新库测试源中 `get_port_value` 的结果不得出现在期望容器的赋值右值）③ 每个场景**显式列出**观测端口名，且该端口属 DUT 输出侧。
- [ ] **V10（护栏三判据 + CI 可达）**：`scripts/verify_ch_verif_no_forbidden_dep.sh` 的 C1（库源码正向白名单）/ C2（生产面反向禁令）/ C3（纯库 `.d` 闭包，按精确 target 名）三判据齐 + `--self-test` 投毒必红/还原复绿；git mode `100755`；`.github/workflows/ci.yml` 挂主判据 + `--self-test` 两调用（置于 build 之后）；`.rddf/checks/guard-reachability.md` 同步；**目标名不得含子串 `ch_dev`**（避免被既有 ch-dev 护栏误扫）。
- [ ] **V11（既有护栏不回归）**：`verify_agents_size` · `verify_docs_links` · `verify_header_self_contained` · `verify_public_api_visibility` · `verify_guard_reachability` · `verify_interconnect_fabric_boundary` · **`verify_example_only_headers`** · **`verify_test_counts`** · **`verify_dual_backend_parity`** · **`verify_rst_n_wiring`** · **`verify_input_port_required_registry`** 全绿；另加**新目标**：两个源文件均 include `ch-verif` 头并链接 `cpphdl`（补 `verify_header_odr` 覆盖不到新库的盲区，事实 ㉓）；**根 `AGENTS.md` 实测 ≤ 73,728 B**（只原地改数字）。
- [ ] **V12（双后端真实执行）**：新测试一律经 `add_dual_backend_test` 注册（事实 ㉒）⇒ 证据取自 verilator 可用的 CI job 中 `ctest -L verilator_e2e -R <name>` **实际执行且非 WARN-skip**；`VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` / `CTEST_TOTAL` 锚点同步。

---

## 6. 已知残留 / 后续项

| # | 残留 | 触发条件 / 归属 |
|---|---|---|
| ① | **覆盖率闭环的机制选型**（登记面 `.tsv` + `verify_*_coverage.sh` idiom ⟷ 通用 functional coverage） | 属工具化决策、与库边界无关且可独立修订 ⇒ **不入本 ADR**。S3（场景层）落地前由 planner 独立立项 |
| ② | 协议层驱动器（AXI4-Lite 等） | 用户裁决 ④ 后补；`tests/axi_lite_slave_fixture.h` 是现成参照（其**逐拍微步范式**见事实 ⑬ 的 `tb_ch_riscv_mini_soc.cpp`） |
| ③ | 随机化流量（固定种子） | 用户裁决 ③ 后补 |
| ④ | 存量测试收敛（把 `tests/test_ch_dev.cpp` 的 helper 迁到新 Driver） | **本批不做**；若将来迁移，只允许「`TEST_CASE` 名与逐拍外部可观测断言不变、内部实现委托新 Driver」，并单独做全量重建验证 + 跑 `verify_dual_backend_parity.sh`（迁移会动 parity 锚点） |
| ⑤ | `include/ch-verif/AGENTS.md`（库级约定文档） | 由 builder 在建库时补齐（仓内惯例：每个库目录带一份） |
| ⑥ | `ch-dev` 4B 字节道语义的**测试侧真值表**（与库内字节存储并存） | D3 的直接后果且**有意为之**（库不持有器件语义）⇒ 归属测试侧手推期望，不视为漂移源 |
