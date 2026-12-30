# Design —— canonical MemMapped 测试流量库（`include/ch-verif/`）

- **change**: `ch-verif-traffic-library-2026-12`（builder P0 已生成 `proposal.md` + `specs/ch-verif/spec.md` 的 ADDED delta）
- **决策权威**: `docs/adr/ADR-104-ch-verif-traffic-library.md`（**Accepted** · 2026-12-30 用户签批）
- **契约详文**: `docs/architecture/ch-verif-traffic-library-contract.md`（一拍微步 / 角色绑定 / Driver·Responder 语义 / 期望观测双白名单 / 护栏三判据 / 位宽 / 复位契约）
- **improvement**: `.rddf/improvements/ch-verif-traffic-library-2026-12.md`（approved · metis 第 1 轮 22 条已处置 · AC = V1–V13 + V-A-Amends 共 14 条）
- **本文定位**: **实现层设计**。决策在 ADR、验收入口在 improvement、步骤在 `.rddf/plans/ch-verif-traffic-library-2026-12.md` ⇒ 本文只承载「ADR 与契约详文未定、但实施必须落地」的细节。

---

## 1. 目标与非目标

**目标**：一套**协议无关**、**事务级**的 canonical MemMapped 测试侧设施，使任意 MemMapped ch-* IP 都能被「读写」且**读回正确性有人判**、**错误路径族可测**。

**非目标**（ADR-104 §6）：不改任何硬件 IP 行为 · 不改 canonical 端口束 · 不改 `MemMappedCore` · 不做协议层驱动器 · 不做随机化 · 不做覆盖率闭环机制选型 · 不动存量测试。

---

## 2. 库面设计

### 2.1 文件与公开面

| 文件 | 内容 | 公开类型 |
|---|---|---|
| `include/ch-verif/ch_verif_mem_mapped.h` | 角色 + 调度器 + 结果/异常类型 | `MemMappedDriver` · `MemMappedResponder` · `MemMappedScheduler` · `MemMappedResp` · `MemMappedReadResult` · `MemMappedWrBeatSpec` · `MemMappedError`（基类）· `protocol_error` · `timeout_error` · `binding_error` |
| `include/ch-verif/ch_verif_scenario.h` | 场景机制 | `Scenario` · `ScenarioStep` · `Scoreboard` |
| `include/ch-verif/ch_verif.h` | **聚合头**（include 上述两个） | — |
| `include/ch-verif/AGENTS.md` | 库级约定（依赖白名单 / 不产生硬件节点 / 命名 / 登记面） | — |

> **登记面结论**（improvement V9/A2）：`ch_verif.h` 是唯一「库侧零消费者」的头 ⇒ 登记进 `.rddf/checks/example-only-headers.tsv` **1 条** ⇒ `verify_example_only_headers.sh` 的 `EXPECTED` **70 → 71**；两个子头被聚合头 include ⇒ **MUST NOT** 登记（否则 R5「可移出登记表」必红）。

### 2.2 角色绑定（V1）

```cpp
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
class MemMappedDriver {
public:
    explicit MemMappedDriver(ch::Simulator& sim,
                             ch::interconnect::canonical::MemMappedMasterPorts<AW,IDW,DW,SW>& face);
    // 驱动 20 个 ch_in / 消费 13 个 ch_out（契约详文 §2.1 的逐叶表）
};

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
class MemMappedResponder {
public:
    explicit MemMappedResponder(ch::Simulator& sim,
                                ch::interconnect::canonical::MemMappedSlavePorts<AW,IDW,DW,SW>& face);
    // 驱动 13 个 ch_in / 消费 20 个 ch_out
};
```

- **误绑编译期失败**：两个构造函数的形参类型**不同**（`MasterPorts&` vs `SlavePorts&`）⇒ 传错对象类型 ⇒ 编译失败（compile-fail TU 验证）。
- **绑定期校验**（V2）：构造时对**本角色要驱动的每个 `ch_in` 叶**校验 `num_srcs()==0` 且 node id 在 `sim.data_map()` 中 ⇒ 失败抛 `ch::ch_verif::binding_error`（继承 `std::logic_error`）。**不用 `assert`**（CI `-DNDEBUG` ⇒ 恒绿）。
- **唯一绑定**（V2/B-9）：BFM 构造时把已绑定的叶登记进 `Simulator` 侧的绑定表（进程内静态表，键 = node id）⇒ 第二个 BFM 绑同一叶 ⇒ 抛 `binding_error`。
- **空闲值初始化**（V2）：构造末尾把本角色驱动的**全部** `ch_in` 叶写成契约详文 §2.3 的**逐叶表定常量**（5 个 `*_ready=1` · 所有 `valid=0` · `wr_beat_last=1` · payload 用合法默认值）⇒ V2 的判据 = 初始化后逐叶读值 == 表定常量。

### 2.3 事务 API（V3 + 契约细化项 C-1）

契约详文 §3.1 的签名是**骨架**；实施 MUST 扩到下列参数面（否则无法构造非法编码用例 ⇒ V7 不可实现）：

```cpp
// 读
MemMappedReadResult read(uint64_t addr, uint64_t opcode, uint64_t size_log2,
                         uint64_t burst, uint64_t id, uint64_t len = 0);
// 写（单拍）
MemMappedResp write(uint64_t addr, uint64_t data, uint8_t wstrb,
                    uint64_t opcode, uint64_t size_log2, uint64_t burst,
                    uint64_t id, uint64_t len = 0);
// 写（多拍：逐拍 data/wstrb/last）
MemMappedResp write_beats(uint64_t addr, const std::vector<MemMappedWrBeatSpec>& beats,
                          uint64_t opcode, uint64_t size_log2, uint64_t burst,
                          uint64_t id, uint64_t len);
// 低层原始入口：不经任何“合法化”包装，直接写字段（用于构造保留 opcode / kBurstWrap / 超 size）
MemMappedResp write_raw(const MemMappedWrAddrRaw& addr, const MemMappedWrBeatRaw& beat);
```

- `size_log2` **一律透传**（不裁剪）⇒ 超 `log2(DW/8)` 由对端回错。
- `burst` / `opcode` **原样发送** ⇒ 保留编码与 `kBurstWrap` 可构造。
- 写侧 `last` 由 `len` 推导（`beats[k].last == (k == len)`），`write_beats` 允许显式覆盖以便测「提前拉 `last`」。
- **同方向二次 submit 排队**：首笔未完成时再次 `submit_*` ⇒ **排队至前一笔完成**（不抛错）；读写**可并行**（两方向各自一条在途）。
- **`total_single_outstanding`**：场景显式开启（`Driver::set_total_single_outstanding(true)`）⇒ 读写合计只允许一笔在途（对齐 `ch-dev` 契约）；**默认 `false`**，不写死在 Driver。

### 2.4 时序与调度（V3 + 契约细化项 C-3/C-4）

```cpp
class MemMappedScheduler {
public:
    explicit MemMappedScheduler(ch::Simulator& sim);
    void register_bfm(MemMappedDriver*);          // 多态基类指针
    void register_bfm(MemMappedResponder*);
    void step_once();                              // ① 驱动 → ② eval → ③ 沿前采样 → ④ tick → ⑤ 更新
    void run_until(std::function<bool()> done, unsigned max_cycles);
    void run(unsigned max_cycles);                 // = run_until(全部句柄完成, max_cycles)
};
```

- **BFM 方法 MUST NOT 调 `sim.tick()`**（只有 `step_once()` 调）。
- `run_until`：`done()` 先为真 ⇒ **正常返回**；到 `max_cycles` 未完成 ⇒ 抛 `ch::ch_verif::timeout_error`（消息含端口前缀 + 事务描述）。`max_cycles == 0` 且 `done()` 已真 ⇒ 正常返回。
- **复位通知**（C-3）：`rst_n` 由**场景 harness** 驱动；调度器每拍在 ③ 沿前采样时读 `rst_n`（由 harness 传给调度器：`scheduler.set_reset_source(&rst_n_port)`），检测到**低电平**⇒ 调用每个 BFM 的 `notify_reset()`。
  - Driver：所有在途句柄 → `aborted`；期望队列清空；阻塞包装抛 `ch::ch_verif::reset_abort_error`。
  - Responder：清在途缓冲 / 待发响应 / `valid`；**保留字节存储内容**。
  - 复位释放后新事务正常。

### 2.5 异常类型（V3 + 契约细化项 C-5）

```cpp
struct MemMappedError : std::runtime_error { using std::runtime_error::runtime_error; };
struct protocol_error : MemMappedError {};   // last 位置 / id 回显 / 总拍数 / resp 不符
struct timeout_error  : MemMappedError {};   // 超 max_cycles
struct reset_abort_error : MemMappedError {};// 复位中止在途事务
struct binding_error  : std::logic_error {}; // 绑定校验失败 / 重复绑定
```

- **禁 `assert` / Catch2**（库不得依赖 tests；`-DNDEBUG` 会编译掉 `assert` ⇒ 判据恒绿）。
- 消息格式统一：`<端口前缀> | <事务描述> | expected=<..> actual=<..>`；构造消息的局部变量**勿命名 `msg`**（`CHERROR` 宏同名变量陷阱，根 `AGENTS.md`）。

### 2.6 Responder 存储与协议机制（V4 + 契约细化项 C-2）

```cpp
// 稀疏字节存储：默认读 0；越界写自动扩展；地址算术按 AW 解释（无符号自然回绕）
void preload(uint64_t addr, const std::vector<uint8_t>& bytes);
uint8_t peek(uint64_t addr) const;
std::vector<uint8_t> peek(uint64_t addr, std::size_t n) const;
// 错误注入：按条件匹配（地址区间 / opcode / len / size / burst / id）返回指定 resp 或 corrupt
void inject_error_rule(ErrorRule rule);
void inject_error(uint64_t addr, uint64_t resp, bool corrupt);
```

- 字节道地址：`beat_addr(k) = (burst == kBurstIncr) ? addr0 + k*(1<<size_log2) : addr0`；`byte_addr(k,i) = (beat_addr(k) & ~(SW-1)) + i`。
- 写提交：仅 `wstrb` 置位 lane 执行 `mem[byte_addr] = data_byte`；**无 RMW**（邻字节保持）；`wstrb == 0` ⇒ 无字节变更但回 `Okay`。
- 读：`len+1` 拍，末拍 `last=1`；写：收至 `last` 后发**单笔**保持型 `wr_resp`；所有响应在 `ready==0` 时**保持 `valid` + payload**。
- **默认可服务判定**：`opcode ∈ {Get}`（读）/`{PutFull, PutPartial}`（写）且 `burst ∈ {Incr, Fixed}` ⇒ `Okay`；其余（未知 opcode / 保留 burst / `size_log2 > log2(DW/8)` / `len > 255`）⇒ `SlaveErr`。**注入规则优先于默认**。
- **不判器件合法性**：窗口 / 对齐 / `size` 合法性由**场景注入**（库内零 `ch-dev` 语义常量 ⇒ V6）。

### 2.7 记分板与期望/观测双白名单（V5/V7/V9）

- 记分板按 **（BFM 实例 × 方向）各一条 FIFO**，按 canonical 顺序匹配；**逐笔断言 `id` 回显但绝不作键**（`wr_beat` 无 `id` · 多拍 `rd_beat` 共享 `id` · cache 下游 `id` 恒 0）。
- **期望来源白名单**：人手推字面量 / 测试预装载进 Responder 字节存储的字面量图案 / 协议不变量。**禁**从仿真输出采样生成或回填。
- **观测点白名单**：只能取 DUT 驱动 / 拥有的端口；**严禁**把 BFM 自己驱动的 `ch_in` 叶经 `get_port_value` 读回的值当 DUT 行为证据。
- **登记载体**（护栏 `scripts/verify_ch_verif_oracle_whitelist.sh` 判据 ①）：每个 `TEST_CASE` 内含
  ```
  // @expect-source: hand-derived | preloaded-pattern | protocol-invariant
  // @observe: <DUT 端口名>
  ```
  各 ≥1 条；判据 ② = 期望赋值右值不得含 `get_port_value(`（剥注释后）。

### 2.8 场景机制（V13）

- 步骤类型：`read` / `write` / `expect` / `inject_error_rule` / `ready_script`；顺序执行；**失败即停**且异常消息含**步骤号 + 端口名 + 描述**；`Scenario::run()` 完成 ⇒ 正常返回、超时 ⇒ 异常。
- **并发 / 多主用例直接用 Scheduler + 句柄 API** ⇒ 不受顺序 DSL 限制。

---

## 3. 护栏与登记面（V5/V6/V9/V10/V11/V-A-Amends）

| 面 | 落点 | 判据 |
|---|---|---|
| 依赖边界 | `scripts/verify_ch_verif_no_forbidden_dep.sh` | C1 库源码**正向白名单**（标准库头豁免）· C2 生产面反向禁令（`include/**` 除自身 + `src/**`）· C3 **纯库 `.d` 闭包**（按 `CMakeFiles/<target>.dir/` 路径段精确匹配） |
| 期望白名单 + 业务魔数 | `scripts/verify_ch_verif_oracle_whitelist.sh` | 判据 ① 登记注释集 ② 期望赋值右值禁 `get_port_value(` ③ 业务魔数正则（≥16 位十六进制地址字面量 + 黑名单符号 `ch_dev`/`RamSlave`/`RegBlock`） |
| 装配层禁引 | `scripts/verify_interconnect_fabric_boundary.sh` | `FABRIC_DENY` 增 `("ch-verif", _rx("ch-verif/"))` + `--self-test` 投毒 |
| 公开面登记 | `.rddf/checks/example-only-headers.tsv` + `verify_example_only_headers.sh` | 登记 1 条 + `EXPECTED` 70 → 71 |
| ODR | 新增 2-TU 链接目标 | 补 `verify_header_odr.sh` 只测 `ch.hpp` 面的盲区 |
| 护栏可达性 | `.rddf/checks/guard-reachability.md` + `.github/workflows/ci.yml` | 两个新护栏各挂主判据 + `--self-test` 两调用；C3 步骤**必须先 build 纯库目标**并断言 `.d` 非空 |
| 治理面 | ADR-098 §2.6 D6 · ADR-101 §2.5 D5 · `include/AGENTS.md` 分类表 + `STRUCTURE` · `docs/architecture/generic-interconnect-architecture.md` §10 | dated 段 + 文件×改动点枚举 |
| 锚点 | 根 `AGENTS.md` 五个 CI 锚点 | **只原地改数字**（余量 3,806 B ⇒ 禁止新增注释段）；变更记录落 `.rddf/checks/` |

---

## 4. 实施顺序

| 批 | 内容 | 覆盖 V |
|---|---|---|
| **S1** | 库骨架（3 头 + 聚合头 + 异常类型 + 位宽 `static_assert`）· Driver 单拍读/写 · Scheduler 一拍微步 | V1 · V2 · V3（部分） |
| **S2** | Driver 反压/多拍/逐拍 resp·corrupt/写通道双 valid/低层原始入口 · Responder 存储 + 协议机制 + 错误注入 | V3 · V4 |
| **S3** | 记分板 + 双白名单登记 · 场景机制 · 2 个新护栏 + FABRIC_DENY + 登记面 + ODR 目标 | V5 · V6 · V9 · V10 · V13 |
| **S4** | 三个具名 DUT 的行为用例（RAM / RegBlock / cache 同实例 / bridge）+ 多主争用 + 边界用例 B-1..B-10 | V7 |
| **S5** | examples 端到端场景（ch-riscv mini SoC s1 MMIO 窗口）+ 器件真值表 | V7（业务场景） |
| **S6** | Amends dated 回写 · 五个锚点同步 · 13 个既有护栏实跑 · 双后端真实执行证据（marker `DUAL_BACKEND: verilator=RAN`） | V8 · V11 · V12 · V-A-Amends |

---

## 5. 风险与对策

| 风险 | 对策 |
|---|---|
| 「读回 BFM 自己驱动的口」⇒ 恒绿 | 观测点白名单 + 护栏判据 ② + V8 的「绑定前后 Verilog sha256 相同 + 确有握手计数变化」 |
| 协议违例被 `assert` 吞掉 ⇒ 恒绿 | 异常类型分工（§2.5）· 禁 `assert`/Catch2 · 测试侧用 `REQUIRE_THROWS_AS/WITH` |
| C3 `.d` 闭包在 CI 空转（目标没构建） | CI 该步骤**先 build** 纯库目标并断言 `.d` 存在非空（比 ch-dev 的「缺失不判」更严） |
| 根 `AGENTS.md` 体积 | 只原地改数字 + 变更记录落 `.rddf/checks/` + 每次同步后 `wc -c` 实测 ≤ 73,728 |
| 与另两条 `ch-riscv-*` change 的锚点竞态 | 合并顺序 = 后合入者统一刷新（improvement `上游依赖` 已登记） |
| 双后端「WARN-skip 假绿」 | 用例打印 marker `DUAL_BACKEND: verilator=RAN`；CI 步骤 grep marker 且断言无 WARN-skip 文案 |

---

## 6. 契约细化项落点（metis 第 1 轮 · 本 design 承接）

| # | 细化 | 落点 |
|---|---|---|
| C-1 | 事务 API 完整参数面 + 低层原始入口 | §2.3 |
| C-2 | 稀疏存储语义 + `preload`/`peek` + 地址回绕 | §2.6 |
| C-3 | `rst_n` 通知机制 + 复位沿语义 | §2.4 |
| C-4 | `notify_reset()` / 异常类型 / `max_cycles==0` 边界 | §2.4 · §2.5 |
| C-5 | 协议违例一律抛异常 + 消息前缀 + `msg` 命名禁忌 | §2.5 |
