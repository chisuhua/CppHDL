# Design: `TcmAxiSlave` 的**低有效复位**（D-4′ 的硬前置）

## 1. 现状与缺口（代码事实）

| # | 事实 | 位置（改前） |
|---|---|---|
| ① | `TcmAxiSlave` 无 `rst_n` 端口；9 个状态寄存器只有构造初值 | `include/axi4/tcm_axi_slave.h` 端口面 / `:110-114` `:155-160` |
| ② | 保持态 `b_valid` 只能被框架 `default_reset` 清除 | 同上 `:160` |
| ③ | 互连层（`AxiInterconnect4x4` / `AxiLiteMatrix2x2` / `AxiLiteCrossbar`）**有** `rst_n` 且全部状态带复位 pattern | `include/axi4/AGENTS.md`「互连层」条 7 |
| ④ | ⇒ D-4′ 的 2:1 mux（C-B3）与下游 slave **无法同窗口复位** | ADR-084 §2.2 要求「MUST 同窗口」 |
| ⑤ | 若不同窗口：mux 的 `active`/路由锁存被清，而 slave 的 `b_valid` / `w_active` 残留（或反之） | 与 ADR-084 事实 ⑧⑨ 同一机制 ⇒ **永久写死锁** |
| ⑥ | 通用 `Axi4Slave` 的复位 Requirement **明确限定** `Axi4Slave`，不覆盖包装从口 | 主 spec `axi4-full-slave-burst:32-40`「本 Requirement 管辖 `Axi4Slave`」 |

⇒ 缺口是**契约级**的（不是「顺便加个端口」）：ADR-084 把「先修 slave、后做 mux」写成**硬前置顺序**，
本 change 就是那个前置。

## 2. 修法（最小改动面：1 个端口 + 9 处 `next` 表达式）

```cpp
// 端口
ch_in<ch_bool> rst_n;      // 低有效 · **在时钟沿生效**

// 9 个状态寄存器统一形态：复位**优先**于所有其他条件
r_active  ->next = select(!io().rst_n, ch_bool(false),        /* 原表达式 */);
r_pending ->next = select(!io().rst_n, ch_bool(false),        ...);
r_addr    ->next = select(!io().rst_n, ch_uint<ADDR_WIDTH>(0_d), ...);
r_left    ->next = select(!io().rst_n, ch_uint<4>(0_d),       ...);
r_id_reg  ->next = select(!io().rst_n, ch_uint<ID_WIDTH>(0_d), ...);
w_active  ->next = select(!io().rst_n, ch_bool(false),        ...);
w_addr    ->next = select(!io().rst_n, ch_uint<ADDR_WIDTH>(0_d), ...);
w_id_reg  ->next = select(!io().rst_n, ch_uint<ID_WIDTH>(0_d), ...);
b_valid   ->next = select(!io().rst_n, ch_bool(false),        ...);   // ⚠️ 复位优先于「置 1 优先」
```

两点实现要点：

1. **复位必须是最外层**（`select(!rst_n, <init>, 原表达式)`），不是塞进内层分支 ——
   否则 `b_set` 与复位同拍时「置 1 优先」会压过复位 ⇒ `b_valid` 在复位窗口内仍可能置 1。
2. **组合输出不加复位**：`aw_ready` / `ar_ready` / `w_ready` / `r_valid` / `bvalid` / `tcm_*`
   全部由状态寄存器派生 ⇒ 寄存器复位后它们自动归位，无需另加条件（加条件会引出新的组合路径）。
   - 推论：复位**拉低当拍**（沿前）这些组合输出仍是旧值 ⇒ 见 §5 边界 ①。

## 3. 复位时序推演（手推，禁抄仿真输出）

约定：表中的「拍 k」= 第 k 个时钟沿**之后**的状态。`bready` 在复位前保持 0（B 未取走）。

| 拍 | 事件 | `w_active` | `b_valid` | `bvalid` | `aw_ready` | `w_ready` |
|---|---|---|---|---|---|---|
| N-1 | AW 握手（`aw_fire`） | 1 | 0 | 0 | 0 | 1 |
| N | 末拍 W 握手（`w_fire & w_last`）⇒ `b_set` | 0 | **1** | **1** | 0 | 0 |
| N+1 | `bready`=0 ⇒ `b_handshake`=0 ⇒ 保持 | 0 | 1 | 1 | 0 | 0 |
| N+2 | `rst_n`=0 在该拍**被采样** | 0 | **0** | **0** | **1** | 0 |
| N+3 | `rst_n` 仍为 0 | 0 | 0 | 0 | 1 | 0 |
| N+4 | `rst_n`=1，发新 AW（`aw_valid`=1）⇒ `aw_fire` | **1** | 0 | 0 | 0 | **1** |

手推要点（对应用例断言）：

- 拍 N+2 的 `aw_ready` 恢复 1 —— 这是「单 outstanding 已释放」的**唯一可观测判据**；
- 拍 N+2 的 `bvalid` 归 0 ⇒ 该笔写**没有**产生 B 响应（复位丢弃在途事务，AXI 允许：master 同窗口复位后重发）；
- 拍 N+4 的 `w_ready`=1 证明「复位没有把写通路钉死」（若漏复位 `w_active` 或写侧门控接反，这一拍必红）。

## 4. 判据 ↔ 验收映射

| 判据 | 实现载体 | AC |
|---|---|---|
| 端口存在 + 9 个 pattern | `tcm_axi_slave.h` | AC1（护栏 R1/R2） |
| 复位清在途保持态 | `b_valid` 复位分支 | AC2（用例断言 `bvalid`/`aw_ready`） |
| 复位后可用 | 复位释放 + 新 AW | AC2（用例断言 `w_ready`） |
| 实例化点全接线 | `rv32i_core_top.h` + 测试 wrapper | AC3（`verify_rst_n_wiring.sh` + 护栏 R4） |
| 登记面 | registry / public-api-surface | AC4 |
| 判别力 | `--self-test` 四投毒 + 变异 M-c | AC5 / AC9 |
| 文档面 | `include/axi4/AGENTS.md` / `CHANGELOG` / 根 `AGENTS.md` 锚点 | AC7 |

## 5. 影响面与已知边界（**如实登记**）

### 5.1 逐项核实过的「不是问题」

| 疑点 | 核实结论 | 依据 |
|---|---|---|
| 复位打断**读**事务会不会留下 `r_pending` 残留？ | **不会**。`r_pending` 的置位条件是局部量 `tcm_rd_valid = r_active & !r_pending` —— 已隐含 `r_active`。复位清 `r_active` ⇒ `tcm_rd_valid` 恒 0 ⇒ 复位后不可能被置 1 | `tcm_axi_slave.h:114-116` `:127-129` |
| 复位时 TCM 侧会不会被误写？ | **不会**。`tcm_wr_valid = w_active & w_fire & !r_active`，复位清 `w_active` ⇒ 0 | `:185-186` `:191-192` |
| 复位会不会清掉 TCM 存储内容？ | **不会**。`DataTCM` 未接 `rst_n`，本项只复位 AXI 侧状态机。存储不是 AXI 状态 | `:86-97` 端口面 |
| 非复位期行为会不会变？ | **不会**。`rst_n=1` 时 `select(!rst_n, init, X)` 恒等于 `X`（逐拍等价） | `include/core/operators_logic.h:171` 的 `operator!` |

### 5.2 已知边界（**必须交给 C-B3 的装配义务**）

① **复位是沿上生效**：`rst_n` 拉低**当拍**（沿前）的 `aw_ready` / `ar_ready` 仍是旧值（组合由寄存器派生）。
   ⇒ 装配时 MUST 保证 **mux 与 slave 同窗口、窗口 ≥ 1 拍**（ADR-084 §2.2）；不同窗口仍会死锁，
   本 change **不能**替代那条装配义务。
② **复位丢弃在途事务**：AXI 允许（master 同窗口复位即视为事务作废）。但**单独复位 slave 而不复位 master**
   会让 master 等一个永不到来的 B/R —— 这也是①的同一条装配义务。
③ `DataTCM` 无 `rst_n`：TCM 的 `sread` 在途 1 拍结果在复位后无人消费，下次 AR 重新发读 ⇒ 无害；
   但**不得**据此声称「TCM 也被复位了」。
④ **mini 线的 `ext_rst` 是高有效**（`rv32i_core_top.h` 的既有极性与 `AxiLiteMaster.rst` 一致）⇒
   取反一处接线，MUST NOT 在组件内部再造极性约定。
⑤ 本批**不含** mux（C-B3 本体），也**不含** full 线的装配点（full 线在 C-B3 建）。

## 6. 变异实测（AC9 · 逐条登记）

| # | 变异 | 期望 | 实测 |
|---|---|---|---|
| M-c | 抽掉 `b_valid` 的 `select(!io().rst_n, ...)`（恢复改前形态） | 复位用例红 | ✅ 红（2 test case failed · 48/50 断言过）⇒ 还原 + **重建** ⇒ 绿（56 断言 / 6 用例） |
| S1 | 删 `rst_n` 端口（护栏投毒 1） | R1 红 | ✅ 红 |
| S2 | 抽 1 个复位 pattern（护栏投毒 2） | R2 红 | ✅ 红（**修判据前恒绿**，见 §6.1） |
| S3 | 删登记表行（护栏投毒 3） | R3 红 | ✅ 红 |
| S4 | 造未驱动实例化点（护栏投毒 4） | R4 红 | ✅ 红 |

### 6.1 护栏判据自身的缺陷（已修，留档）

首版 R2 用 `grep -c 'select(!io().rst_n,'` 计 pattern **行数**，而头文件注释里就有一行
`// ⚠️ 复位 pattern：select(!io().rst_n, ...)` ⇒ 计数 10（真 pattern 9）⇒ 抽掉任意 1 个后
`10-1=9 ≥ 9` 仍绿 ⇒ **投毒 2 恒绿**（`--self-test` 首轮实测抓到）。
修法：计数前排除注释行（`grep -vE '^[[:space:]]*//'`）。修后 9/9，四投毒全红。
⇒ 登记为「护栏判据必须用 `--self-test` 自证，不能只看基线绿」的实证。

## 7. 交付清单（供 verifier 对照）

| 类别 | 路径 |
|---|---|
| 实现 | `include/axi4/tcm_axi_slave.h` |
| 生产接线 | `examples/riscv-mini/src/rv32i_core_top.h` |
| 测试 | `tests/test_tcm_axi_slave.cpp`（6 用例 / 56 断言） |
| 护栏 | `scripts/verify_tcm_axi_slave_rst_n.sh` |
| spec delta | `openspec/changes/axi-tcm-slave-rst-n-2026-12/specs/axi4-full-slave-burst/spec.md` |
| CI / 登记表 | `.github/workflows/ci.yml` · `.rddf/checks/guard-reachability.md`（`--render`） |
| 登记 | `.rddf/checks/input-port-required-registry.md` · `.rddf/checks/public-api-surface.md` |
| 文档 | `include/axi4/AGENTS.md` · `docs/CHANGELOG.md` · 根 `AGENTS.md`（锚点） |
