# include/ch-verif — canonical MemMapped 测试侧流量库（ADR-104）

测试侧激励设施（namespace `ch::ch_verif`）：`MemMappedDriver`（绑 `MemMappedMasterPorts` 面 ·
扮演总线主端）· `MemMappedResponder`（绑 `MemMappedSlavePorts` 面 · 扮演总线从端）·
`MemMappedScheduler`（一拍微步唯一推进者）· `Scoreboard` / `Scenario`（场景机制）·
**边界流族**（ADR-105）：`StreamProducer` / `StreamConsumer`（单通道 `{payload, valid, ready}` 叶映射）·
`StreamScoreboard`（携带通道句柄的并列记分板）。

- 设计权威：`docs/adr/ADR-104-ch-verif-traffic-library.md`（Accepted）· **边界流族**：`docs/adr/ADR-105-ch-verif-stream-family-traffic-generator.md`（Accepted · 2026-12-31 用户签批 · **已实施**）
- 契约详文：`docs/architecture/ch-verif-traffic-library-contract.md`（§1–§9 = ADR-104 现状；**§10 = ADR-105 边界流族**）
- 实施设计与契约细化项：`openspec/changes/ch-verif-traffic-library-2026-12/design.md`
- 关联 change：`openspec/changes/ch-verif-traffic-library-2026-12/`
- **非 synthesizable 验证库** · 不产生硬件节点 · 不进 RTL 产物面（`ch-*` 前缀的**唯一具名例外** ·
  ADR-101 §2.5 D5 dated addendum · ADR-104 Amends ①③）

## 文件

| 文件 | 职责 |
|---|---|
| `ch_verif_mem_mapped.h` | 异常类型（`protocol_error` / `timeout_error` / `reset_abort_error` / `binding_error`）· `WidthGuard` 编译期位宽边界 · `MemMappedDriver` / `MemMappedResponder` / `MemMappedScheduler` |
| `ch_verif_scenario.h` | `Scoreboard`（按 BFM 实例 × 方向 FIFO · `id` 仅断言不作键）· `Scenario` / `ScenarioStep`（`Read` / `Write` / `Expect` / `InjectErrorRule` / `ReadyScript`） |
| `ch_verif_stream.h` | 边界流族（ADR-105）：`StreamProducer` / `StreamConsumer`（单通道 `{payload, valid, ready}` 叶映射 traits + 三维度编译期守卫）· `StreamScoreboard`（通道句柄 · L1 反压保持 · 流族六个固定 token）· `StreamQuiescence` / `run_until_quiescent`（quiescence K 可调 + 具名 `timeout_error`） |
| `ch_verif.h` | 聚合头（**example-only 头** · 登记于 `.rddf/checks/example-only-headers.tsv`） |

## 端口束视角对照（角色名与端口束名正好对调）

| 角色 | 绑定的端口束对象 | 驱动 / 消费 |
|---|---|---|
| `MemMappedDriver` | `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>&` | 扮演总线**主端**：驱动 20 个 `ch_in` · 消费 13 个 `ch_out` |
| `MemMappedResponder` | `canonical::MemMappedSlavePorts<AW,IDW,DW,SW>&` | 扮演总线**从端**：驱动 13 个 `ch_in` · 消费 20 个 `ch_out` |

误绑 ⇒ 编译期失败（`tests/compile_fail/ch_verif_bind_wrong_ports.cpp`）。

## 边界（ADR-104 · 护栏 `scripts/verify_ch_verif_no_forbidden_dep.sh`）

- **只允许依赖**：`interconnect/canonical/**` · `interconnect/window_desc.h` · `core/**` ·
  `utils/**` · `ch-verif/**` · `simulator.h`；标准库头 `#include <...>` 豁免。
- **禁止 include**：`cpu/**` · `ch-cpu/**` · `ch-cache/**` · `ch-dev/**` · `axi4/**` ·
  `interconnect/{core,proto,fabric}/**` · `noc/**` · `interconnect.h`。
- **反向同守**：`include/**`（除 `include/ch-verif/`）与 `src/**` MUST NOT include `ch-verif/`。
- **库内无业务语义**：不含器件合法性真值表 / SoC 地址魔数 / `ch-dev` 符号 /
  `__io(` / `ch_reg<` / `ch_mem<` / `ch_module<` / `public ch::Component`
  （护栏 `scripts/verify_ch_verif_oracle_whitelist.sh`）。
- 业务场景与器件真值表落测试侧（`examples/**/tests/`）；**同一张表同时生成激励与期望**。

## 契约要点（未在此复述的细节以契约详文为准）

- **一拍微步**：驱动 → `eval_combinational` → 沿前采样握手/payload → 仅调度器 `tick()` →
  用沿前快照更新状态；BFM 方法 MUST NOT 调用 `sim.tick()`。
- **绑定校验**：被驱动 `ch_in` 叶 MUST `num_srcs()==0` 且 node id 在 `sim.data_map()` 中，
  同一 `sim` 同一叶唯一绑定 ⇒ 否则抛 `binding_error`（`std::logic_error` 子类）。
- **面外输入**：`rst_n` 与器件专属输入（如 RAM `direct_*`）归场景 harness 驱动，不入库。
- **异常纪律**：协议违例 / 超时 / 复位中止 / 绑定失败一律 `throw` 具名异常（禁 `assert` / Catch2）。
- **期望来源白名单**：`hand-derived` / `preloaded-pattern` / `protocol-invariant`；
  测试每个块内 MUST 含 `// @expect-source:` 与 `// @observe:` 标记；
  期望命名变量的赋值右值 MUST NOT 含 `get_port_value(`（护栏判据 ②）。
- **位宽**：`DW == 8*SW` · `SW <= 8` · `AW <= 64` · `IDW <= 64`（`static_assert` 固定 token）。
- **顺序契约**：每方向单 outstanding、按方向按序、读写可并行；同方向二次 submit 排队；
  `total_single_outstanding` 由场景显式开启（默认 `false`）。

## 护栏 / 测试

| 面 | 载体 |
|---|---|
| 依赖边界（C1/C2/C3 + `--self-test`） | `scripts/verify_ch_verif_no_forbidden_dep.sh` |
| 期望白名单 + 库内魔数（判据 ①②③ + `--self-test`） | `scripts/verify_ch_verif_oracle_whitelist.sh` |
| 装配层禁引 `ch-verif/` | `scripts/verify_interconnect_fabric_boundary.sh`（`FABRIC_DENY`） |
| 判据用例 | `tests/test_ch_verif_driver.cpp` · `tests/test_ch_verif_responder.cpp` · `tests/test_ch_verif_scenario.cpp` · `examples/ch-riscv-soc-common/tests/test_ch_verif_soc_scenario.cpp` |
| 位宽/误绑编译负例 | `tests/compile_fail/ch_verif_*.cpp` + 正例对照 |
| ODR / 护栏自检 | `tests/odr/test_ch_verif_odr_{a,b}.cpp` · `tests/test_ch_verif_guards.cpp` |
| 判别力自证 | `.rddf/checks/ch-verif-verification-evidence.md` |

## 边界流族（ADR-105 · **已签批 · 已实施**）

> 落地形态（ADR-105 §2）：`include/ch-verif/ch_verif_stream.h` ⇒
> `ch::ch_verif::StreamProducer` · `StreamConsumer` · `StreamScoreboard`；契约细则见契约详文 **§10**。
> 判据用例：`tests/test_ch_verif_stream_{loopback,bridge,mux,fetchdata,core}.cpp`（双后端）·
> 覆盖台账 `.rddf/checks/ch-verif-coverage.tsv` + 护栏 `scripts/verify_ch_verif_coverage.sh`。

| 面 | 口径 |
|---|---|
| **覆盖面** | 按**端口组性质**划分：canonical MemMapped（既有）+ **边界流族 5 行**（bridge CPU 侧 · core I/D 腿 · fetch/data 外部访存腿 · mux）；**排除**核内级间 stage token 端口组 · `ch_flow` 族 · 非流标量观测口（各带机判式重开谓词） |
| **traits 契约** | **纯端口叶映射**（`{payload, valid, ready}`）· **不持 `Simulator&`** · **不吃数值 payload** · **不返回硬件节点类型** ⇒ 库内**无 codec**；宿主 pack/unpack 归**测试侧**（纯 `uint64_t` 位运算） |
| **依赖纪律** | 白名单**逐字不变**（只收紧 C1 尖括号洞 + C3 禁表）；**禁**依赖 `include/ch-stream/**` 与 `include/bundle/**`（把硬件节点类型漏进验证库公开面） |
| **扫描面与命名纪律** | ① `tests/**/test_ch_verif_*.cpp`（**递归**）∪ ② `examples/**/tests/test_ch_verif_*.cpp`；**不**引入新命名族、**不**按文件名全量判红（会误红无关存量）；**判据 ④ 逃逸防线**（ch-verif 测试逃出扫描面 ⇒ 必红 · 依赖触发）；**豁免 ≠ 免检**（豁免文件 MUST 含 0 个 Catch2 宏） |
| **期望纪律** | 与既有双白名单**同口径、不放松**：期望**禁**自仿真采样回填（禁读 BFM 自驱 `ch_in` 当期望）；**观测必须读 DUT `ch_out`**；控制面（`select`）归测试侧，`StallScript` **禁改 `valid`** |
