# ch-verif 测试流量库 —— 契约详文（canonical MemMapped）

> **性质**：本文是 **ADR-104** 的契约展开（决策在 ADR，实现步骤与验收在 change 的 `design.md` / `tasks.md`）。
> **读者**：实施该库的 builder / 评审该库的 critic。
> **落点**：`docs/architecture/`（`arch_paths` 命中 ⇒ 属架构主题文档面）。

- **上游决策**：`docs/adr/ADR-104-ch-verif-traffic-library.md`
- **来源材料**（推导与逐项选项）：`.rddf/reviews/ch-verif-traffic-library-design-2026-12.md`
- **术语约定**（**全仓通用，勿再混称**）：
  - **canonical 端口束**：`MemMappedMasterPorts`（**主端视角** ⇒ 装在**从端器件**上）/ `MemMappedSlavePorts`（**从端视角** ⇒ 装在**主端器件**上）—— `include/interconnect/canonical/mem_mapped.h:170-173,228-229`
  - **Simulator 双后端** = `InterpreterBackend` + `VerilatorBackend`
  - **`.verif` 两执行后端** = IR 解释器 + Verilog 渲染器（**与上者不是同一概念**）

---

## 1. 一拍微步契约（单调度器）

仓内已验证的逐拍微步范式来源：`examples/ch-riscv-mini-soc/tb_ch_riscv_mini_soc.cpp:211-264`。

```
每一拍（由**唯一调度器**推进）：
  ① 各 BFM::drive_phase() 写本拍要驱动的 ch_in 叶     → sim.set_input_value(...)
     （Responder 写响应类 ch_in；Driver 写请求类 ch_in）
  ② 调度器：sim.eval_combinational()                → 组合值就绪
  ③ 调度器：采样**沿前**快照                         → 各通道 valid/ready/payload/id/last/resp/corrupt
     （此刻判定本沿谁完成握手）
  ④ 调度器：sim.tick()                              → 仅此一处推进时钟
  ⑤ 各 BFM::update_phase(snapshot) 用**沿前快照**更新内部状态（队列 / 计数器 / 期望表）并准备下一拍输出
```

⚠️ **① 与 ⑤ 是两个不同的方法**（`drive_phase()` / `update_phase(snapshot)`）—— 任何一方**都不**推进时钟。

**硬约束**：

| # | 约束 | 理由 |
|---|---|---|
| H1 | **任何 BFM 方法都不得调用 `sim.tick()`**（`drive_phase()` / `update_phase()` 均不得） | 否则一拍被推进多次、握手采样跨沿错位 |
| H2 | **两阶段分离**：① 与 ⑤ 由 BFM 的两个不同方法承担；②③④ 由调度器独占 | 保证「沿前采样」语义唯一 |
| H3 | 采样必须在 `eval_combinational()` **之后**、`tick()` **之前** | `tick()` 会推进寄存器 ⇒ 沿后读到的端口值是**下一拍**的值（`tests/axi_lite_slave_fixture.h:12-19`） |
| H4 | 阻塞式 `read()` / `write()` **只是**「请求调度器推进直到句柄完成」的便利包装 | 并发场景必须走句柄 API |
| H5 | 同一时间**只允许一个调度器**在推进 | 多调度器 = 多时钟源 |

**调度器的最小形态**（实施期可演进，但语义不得变）：

```
class MemMappedScheduler {              // 持 sim + 若干 BFM
  void step_once();                      // 推进**一拍**（① 驱动 → ② eval → ③ 沿前采样 → ④ tick → ⑤ 更新）
  void run_until(std::function<bool()> done, unsigned max_cycles);
                                         // 循环 step_once() 直到 done() 为真
                                         //   · done() 先为真 ⇒ **正常返回**（不抛）
                                         //   · 到 max_cycles 仍未完成 ⇒ **抛超时异常**
  void run(unsigned max_cycles);         // = run_until(全部已提交句柄均完成, max_cycles)
};
```

**退出语义（ MUST 明确，否则阻塞 API 无非抛错完成路径）**：
- `run_until` 的「完成」是**正常返回**；「到界未完成」才是**异常**。
- 阻塞式 `read()` / `write()` MUST 走 `run_until(handle.done, max_cycles)` ⇒ 正常完成时返回结果，**不**因「循环一次」而误抛超时。
- `Scenario::run()` MUST 同样区分「场景步骤全部完成 ⇒ 正常返回」与「超时 ⇒ 异常」。

---

## 2. 角色、绑定与面外输入

### 2.1 两个角色

⚠️ **端口束按「对端视角」命名 ⇒ 角色名与端口束名正好对调**（`include/interconnect/canonical/mem_mapped.h:170-173,228-229`）：
`MemMappedMasterPorts` 是**主端视角**的端口束 ⇒ 装在**从端器件**上 ⇒ **Driver** 绑它；
`MemMappedSlavePorts` 是**从端视角**的端口束 ⇒ 装在**主端器件**上 ⇒ **Responder** 绑它。

**逐叶归属**（字段名与 `ch_in`/`ch_out` 归属照 `mem_mapped.h:174-206` / `:230-262` 逐字展开；**不得**用会吞进 `ready` 的通配写法）：

| 角色 | 构造函数收参 | **驱动**（`ch_in` ⇒ `set_input_value`） | **消费**（`ch_out` ⇒ `get_port_value`） |
|---|---|---|---|
| `MemMappedDriver` | `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>&` | **20 个**：`rd_req_{addr,opcode,size,len,burst,id}`(6) + `rd_req_valid` + `rd_beat_ready` + `wr_addr_{addr,opcode,size,len,burst,id}`(6) + `wr_addr_valid` + `wr_beat_{data,wstrb,last,valid}`(4) + `wr_resp_ready` | **13 个**：`rd_req_ready` + `rd_beat_{data,resp,corrupt,id,last,valid}`(6) + `wr_addr_ready` + `wr_beat_ready` + `wr_resp_{resp,corrupt,id,valid}`(4) |
| `MemMappedResponder` | `canonical::MemMappedSlavePorts<AW,IDW,DW,SW>&` | **13 个**：`rd_req_ready` + `rd_beat_{data,resp,corrupt,id,last,valid}`(6) + `wr_addr_ready` + `wr_beat_ready` + `wr_resp_{resp,corrupt,id,valid}`(4) | **20 个**：`rd_req_{addr,opcode,size,len,burst,id}`(6) + `rd_req_valid` + `rd_beat_ready` + `wr_addr_{addr,opcode,size,len,burst,id}`(6) + `wr_addr_valid` + `wr_beat_{data,wstrb,last,valid}`(4) + `wr_resp_ready` |

⚠️ **三个 `*_ready` 在两套端口束上的方向相反**：
`MasterPorts` 上 `rd_beat_ready` / `wr_resp_ready` 是 `ch_in`（**Driver 驱动**），`rd_req_ready` / `wr_addr_ready` / `wr_beat_ready` 是 `ch_out`（**DUT 驱动**）；
`SlavePorts` 上 `rd_req_ready` / `wr_addr_ready` / `wr_beat_ready` 是 `ch_in`（**Responder 驱动**），`rd_beat_ready` / `wr_resp_ready` 是 `ch_out`（**DUT 驱动**）。
⇒ **Responder 若漏驱那三个 `ready` ⇒ DUT 主端的请求通道永远拿不到 `ready` ⇒ 死锁。**

### 2.2 绑定校验（D2 硬规则 ①）

绑定（构造）时 MUST 校验**本角色要驱动的那些 `ch_in` 叶**：

1. `num_srcs() == 0` —— 该叶**没有内部 driver**（被 `<<=` 过的口是内部线 ⇒ TB 写进去静默失效；Verilator 后端对内部驱动口**不建** `port_access_` ⇒ 同样静默失效）。
2. 该叶的 node id 在 `sim.data_map()` 中存在（否则 `set_input_value` 只 `CHERROR` 后 **void 返回** ⇒ 现象是「激励没生效」而非报错）。

**失败方式**：`throw std::logic_error(...)` —— **不得用 `assert`**（CI 存在 `-DNDEBUG` 配置 ⇒ `assert` 被编译掉 ⇒ 判据恒绿）。

**作用域**：只校验**本角色要驱动的叶**（Driver 侧 20 个 `ch_in` / Responder 侧 13 个 `ch_in`）；**不得**对整个 Ports 结构体一刀切 —— DUT 正常内部驱动的 `ch_out`（`num_srcs()>0`）会被全部误拒。

### 2.3 空闲值初始化（D2 硬规则 ②）

BFM 构造时 MUST 把**它自己要驱动的那些 `ch_in` 叶**初始化为**确定**值（`set_input_value` 只收 `const ch_in<T>&` ⇒ **不得**对本角色的 `ch_out` 叶调用它）。

**Driver（绑 `MasterPorts`）—— 驱动它的 20 个 `ch_in`：**

| 叶 | 默认 | 备注 |
|---|---|---|
| `rd_req_{addr,opcode,size,len,burst,id}` | `0` / `kOpGet` / `log2(DW/8)` / `0` / `kBurstIncr` / `0` | 合法默认值，避免「未驱动读出随机值」 |
| `rd_req_valid` | 0 | 无请求在途 |
| `rd_beat_ready` | **1** | 默认不反压（反压由显式脚本开启） |
| `wr_addr_{addr,opcode,size,len,burst,id}` | `0` / `kOpPutFull` / `log2(DW/8)` / `0` / `kBurstIncr` / `0` | 同上 |
| `wr_addr_valid` | 0 | 无请求在途 |
| `wr_beat_{data,wstrb,last,valid}` | `0` / `0` / `1` / `0` | `last` 默认 1（单拍） |
| `wr_resp_ready` | **1** | 默认不反压 |

**Responder（绑 `SlavePorts`）—— 驱动它的 13 个 `ch_in`：**

| 叶 | 默认 | 备注 |
|---|---|---|
| `rd_req_ready` | **1** | 默认接受请求（反压由显式脚本开启） |
| `rd_beat_{data,resp,corrupt,id,last,valid}` | `0` / `kRespOkay` / `0` / `0` / `1` / `0` | `valid=0` ⇒ 空闲时不发响应 |
| `wr_addr_ready` | **1** | 同上 |
| `wr_beat_ready` | **1** | 同上 |
| `wr_resp_{resp,corrupt,id,valid}` | `kRespOkay` / `0` / `0` / `0` | `valid=0` ⇒ 空闲时不发响应 |

⚠️ **`rd_beat_ready` / `wr_resp_ready` 只在 `MasterPorts` 上是 `ch_in`（Driver 驱动）**；在 `SlavePorts` 上它们是 `ch_out`（DUT 驱动）⇒ 对 Responder 调用 `set_input_value` 于这两个口会**编译失败**。
⚠️ **「未驱动的输入端口读到未定义值」是仓内已登记的缺陷族**（根 `AGENTS.md` CONVENTIONS）⇒ 空闲初始化不是洁癖，是判据前提。

### 2.4 面外输入归属（D2 硬规则 ③）

| 输入 | 归属 | 说明 |
|---|---|---|
| `rst_n` | **场景 harness** | 根级 `ch_in<ch_bool>`，**不在** Ports 内（`include/interconnect/canonical/mem_mapped.h:7`）⇒ BFM 不拥有它 |
| RAM 的 `direct_we` / `direct_addr` / `direct_data` | **场景 harness** | 面外输入；不初始化可能随机触发 direct 写污染存储（现有 `ram_idle` 专门初始化它们：`tests/test_ch_dev.cpp:109-114`） |
| 面外 `ch_out`（如 `wr_obs_*` / `rd_se_*` / `wr_se_*`） | **仅观测** | DUT 自有输出 ⇒ 属「观测点白名单」（§5） |

**只允许绑未连接边界口**：已装配 SoC 内网口（`ChRiscvSocCore::s2`、`ChRiscvSocIpBlock::i_fabric/d_fabric`、`ChSocDirectPath::up` 等）在装配体内已被内部连线驱动（`num_srcs() > 0`）⇒ **一律拒绑**；要测它们只能：① 独立 `ch_device<DUT>` 夹具 ② 测试 harness 中未接线的子组件口 ③ SoC 顶层**外引**口。

---

## 3. Driver 事务语义

### 3.1 接口分层

```
// 非阻塞内核：句柄式
auto h = driver.submit_read(addr, size_log2, id, len);   // 返回句柄
sched.step_once();                                       // 由**调度器**推进一拍（Driver 自己不 tick）
h.done(); h.resp(); h.beats();                           // 查询

// 阻塞式便利包装（语义 = 请求调度器推进直到该句柄完成；完成 ⇒ 正常返回，超时 ⇒ 抛异常）
auto r = driver.read(addr, size_log2, id, len);
```

**阻塞式包装 MUST NOT 自行 `tick()`** —— 它只能要求调度器推进（H4）。

### 3.2 事务语义细则

| 项 | 规则 |
|---|---|
| `resp` / `corrupt` | **返回**给调用方，**不**假设 `Okay`（`ch-dev` 非法请求 ⇒ `SlaveErr`；Core 未映射 ⇒ `DecErr`） |
| 逐拍可见性 | 读侧收集**逐拍** `(data, resp, corrupt, id, last)` 向量 ⇒ 中间拍 `SlaveErr`/`corrupt=1` **不被末拍 `Okay` 掩盖**（`rd_beat.resp`/`corrupt` 是**每拍**字段，写响应才是一笔一个） |
| `last` 与拍数 | 断言 `last` **恰在第 `len` 拍**且总拍数 **== `len+1`**（`len` = 拍数 − 1，`fields.h:51`） |
| 反压 | 等 `ready`；**不丢拍、不重发已握手拍**、`valid` 保持到握手 |
| 写通道 | `wr_addr_valid` 与 `wr_beat_valid` **各自独立保持到各自 `ready` 握手后撤销**（同一拍可同时拉高，互不等待）⇒ 穿过 Core（路由建立前 `wr_beat_ready=0`：`include/interconnect/core/mem_mapped_core.h:438-450`）与 RAM **不死锁**；亦可主动构造「W 数据先呈递」测对端容错 |
| `id` | 逐笔断言 `rd_beat.id == 期望 id`、`wr_resp.id == 期望 id`；**`id` 不作 map 键**（`wr_beat` 无 `id`；多拍 `rd_beat` 共享 `id`；cache 下游 `id` 恒 0） |
| 超时 | 所有等待循环带显式 `max_cycles`；超时抛**带端口前缀 + 事务描述**的异常。⚠️ 局部字符串变量**勿命名 `msg`**（`CHERROR` 宏内同名变量陷阱，根 `AGENTS.md`） |
| 复位 | `rst_n == 0` 期间**不新发请求**；在途句柄标记中止并清空对应期望队列 |

### 3.3 顺序契约

| 维度 | 契约 | 出处 |
|---|---|---|
| 同方向 | **单 outstanding、按方向按序**（不得乱序完成） | `docs/adr/ADR-092-*.md:66,122` |
| 读 vs 写 | **可并行**；不假设两者完成先后 | 同上（读/写各自独立仲裁与在途） |
| `ch-dev` 对接 | 场景显式开启 `total_single_outstanding` 模式（**不写死在 Driver 里**） | `openspec/specs/ch-memmapped-device/spec.md:66,99-102` |

---

## 4. Responder 语义

### 4.1 角色边界（**不含任何 `ch-dev` 语义常量**）

Responder = **TB 参数化字节存储** + **canonical 协议机制**。
「哪些请求非法、回 `SlaveErr` 还是 `DecErr`」**由场景注入**（§4.5）⇒ 库内无业务语义常量（与 ADR-104 V6 一致）。

### 4.2 存储模型

| 项 | 规则 |
|---|---|
| 组织 | `SW == DW/8` 的**小端字节数组**（`SW` 个 byte-lane 组成一个总线字） |
| 写提交 | 仅对 `wstrb` **置位**的 lane 执行 `mem[byte_addr(i)] = data_byte(i)`；未选字节**不动** ⇒ 「`wstrb` 选字节、无 RMW、邻字节天然保持」 |
| 字节道地址 | `beat_addr(k) = (burst == kBurstIncr) ? (addr0 + k * (1u << size_log2)) : addr0`（`FIXED` 不变）<br>`byte_addr(k, i) = (beat_addr(k) & ~(SW - 1)) + i` |
| 为什么用 `(beat_addr & ~(SW-1)) + i` | 与 `ch-dev` 的「bank *i* 存每字第 *i* 字节、`wstrb[i]` 选 bank」语义一致（`include/ch-dev/ch_mem_mapped_ram_slave.h:275-299`）⇒ 天然正确处理**CPU store 侧已按 `addr[1:0]` 移位后的 `mask`** 与**原始字节地址** `A.addr` 经桥**透传**（`include/ch-cpu/core/mem_bridge.h:268,278`）这一组合 ⇒ 若改用 `addr + i` 会写错字节 |

### 4.3 协议机制（默认行为）

| 项 | 规则 |
|---|---|
| 合法请求 | 回 `Okay`；**逐拍** `id` 回显 |
| 读 | `len+1` 拍，末拍 `last=1` |
| 写 | `wr_addr` 与 `wr_beat` **独立接收缓冲**（W 先到先入队，按写上下文配对）；收至 `last` 后才发**单笔**保持型 `wr_resp` |
| 反压保持 | 响应在 `ready == 0` 时**保持 `valid` + payload**（`rd_beat`/`wr_resp` 均如此） |
| 复位 | 清空在途队列、待发响应与 `valid`；**保留 Responder 字节存储内容**（对齐 `openspec/specs/ch-memmapped-device/spec.md:66`） |

### 4.4 多拍的合法载体

正常多拍 `Okay` 数据通路**只存在于**：① Driver ↔ Responder 直连回路 ② 支持多拍的测试从口。

**发 `len=1` 的载体必须逐个核实**（三者行为不同，混写会产出必超时的用例）：

| 被测件 | 载体 | 实际收到的形态 |
|---|---|---|
| RAM（`ch-dev`） | Driver → RAM `up` | **`len+1` 拍 `SlaveErr`**（`data=0`、末拍 `last=1`、`id` 回显）⇒ 可作**错误多拍 framing** 判据 |
| RegBlock（`ch-dev`） | Driver → RegBlock `up` | 同上（`len==0` 是唯一合法值） |
| cache `up` | Driver → cache `up` | **窗口内**非法 ⇒ `len+1` 拍 `SlaveErr`；**窗口外**是 P7 **1:1 原样透传、不校验 `len`** ⇒ 窗口外发 `len=1` **不会**得到 `SlaveErr`（会被透传给下游）⇒ 错误多拍判据**只适用于窗口内** |
| **bridge** | **不能用 Driver**（bridge 的 `fabric` 是**主端面**） | CPU 侧 `a_in` 发非法帧 ⇒ **本地消费**：`a_violate` ⇒ `opcode_err` **单拍脉冲** + **不发任何下游总线请求** + **无 `r_out` 响应** ⇒ 既**不是** `SlaveErr` 拍、也**不会**有响应（按「等响应」写用例必然超时）⇒ 期望 = `opcode_err` 脉冲 + 下游请求计数**不增** |

出处：`include/ch-cache/AGENTS.md:57-58`（窗口内）与 `:73`（P7 窗口外透传不校验 `len`）· `include/ch-dev/ch_mem_mapped_ram_slave.h:204,214` · `include/ch-dev/ch_mem_mapped_reg_block.h:223,233` · `include/ch-cpu/core/mem_bridge.h:188,380-384,421-428,442-446`（`violate` → `err_reg` → `opcode_err`；状态机仅在 `read_legal`/`write_op_legal` 时发下游请求）。

### 4.5 错误注入（场景侧驱动）

```
// 形态一：规则表（按条件匹配）
responder.inject_error_rule({ .lo = 0x8000'0000, .hi = 0x8000'0FFF,
                              .resp = kRespSlaveErr });
// 形态二：一次性注入
responder.inject_error(addr, kRespDecErr, /*corrupt=*/true);
```

规则可按：地址区间 · `opcode` · `len` · `size` · `burst` · `id` 匹配 ⇒ 返回指定 `resp` / `corrupt`。
**`ch-dev` 的合法性真值表**（4B 对齐 / `size==2` / `len==0` / `burst==INCR` / 窗口内）在**测试侧**写成手推真值表，同时喂给「激励」与「期望断言」⇒ **库内不含该表**。

---

## 5. 期望来源与观测点（双白名单）

| 白名单 | 允许 | 禁止 |
|---|---|---|
| **期望来源** | ① 人手推字面量 ② 测试**预装载**进 Responder 存储的字面量图案（TB 拥有的外部存储激励源）③ 协议不变量（`id` 回显 · `last` 位置与总拍数 · `valid` 反压保持 · 无重复/无丢失/计数相等） | ❌ 从仿真输出采样生成或回填期望（禁 training）· ❌ 在库内复刻 DUT 微架构内部状态机当期望 |
| **观测点** | DUT **驱动 / 拥有**的端口（DUT 的 `ch_out` 或顶层输出） | ❌ 把 BFM **自己驱动的 `ch_in` 叶**经 `get_port_value` 读回的值当 DUT 行为证据 |

**为什么观测点白名单是硬约束**：`set_input_value` 与 `get_port_value` 共用同一 `data_map_`（`include/simulator.h:194-199,131-135`）⇒ 读回自己写的槽位 ⇒ **DUT 内部连线全断、完全没收到激励也恒绿**。

**分方向归属**：

| 路径 | 期望从哪来 | 观测点在哪 |
|---|---|---|
| Driver → 从端 DUT（如 RAM / RegBlock / cache `up`） | 场景层手推期望 / 测试期望模型（**Responder 不在环里**） | DUT 的输出端口 |
| 主端 DUT → Responder（如 cache `down` / bridge `fabric`） | 测试**预装载**进 Responder 存储的字面量图案（TB 外部存储激励源） | DUT 的输出端口（如 cache `up.rd_beat_data`、bridge CPU 侧 `r_out`） |

**「预装载图案 → DUT 输出端比对」是最强的读数据判据**（期望是人给定字面量、观测来自 DUT 输出）⇒ D4 **不**禁它；被禁的是「shadow 抄 DUT 实现」与「training」。

---

## 6. 场景机制（库内形态）

```
// 机制骨架（**不含**业务语义常量）
struct ScenarioStep { ... };
class Scenario {                        // 步骤序列 + 期望声明 + 记分板挂载
  void add(ScenarioStep);
  void run(MemMappedScheduler&);
};
```

**机制 vs 语料**：库提供**机制**；**业务场景内容**落 `examples/**/tests/`（如 ch-riscv mini SoC 的 s1 MMIO 窗口场景：写 RegBlock 寄存器 → 读回 → 触发 s0 RAM 写 → 读回比对；外加一条错误路径）。

⚠️ **退化陷阱**：`ChMemMappedRegBlock` 的 `__io` 只有 `rst_n` + `up` + 6 个**输出** `se_*` ⇒ **没有外部输入能异步改寄存器** ⇒ 「自己写 status=1 再轮询读到 1」是**自证恒绿**，「等它自己变 0」则**永远超时** ⇒ 场景 MUST 绑定**真实外部激励源**（如 DUT 自身的副作用计数器、或另一个 DUT 的输出）。

---

## 7. 护栏三判据（`scripts/verify_ch_verif_no_forbidden_dep.sh`）

| 判据 | 扫描面 | 规则 | 判定方向 |
|---|---|---|---|
| **C1 库源码正向白名单** | **只扫 `include/ch-verif/**`**（**测试 `.cpp` 不纳入**） | 剥注释后每条**项目内** `#include "..."` MUST 命中白名单前缀（`interconnect/canonical/` · `core/` · `utils/` · `ch-verif/`）或精确文件（`interconnect/window_desc.h` · `simulator.h`）；禁 `..` 穿越。**系统 / 标准库头 `#include <...>` 一律豁免**（`<vector>` · `<stdexcept>` · `<cstdint>` · `<string>` …）—— D2 的 `throw std::logic_error` 与 D5 的逐拍 `std::vector` 收集**必须**用到它们 | 正向白名单（**不是**黑名单 ⇒ 白名单外的**项目内**目录一律违规；**标准库头不在扫描范围**） |
| **C2 生产面反向禁令** | `include/**`（除 `include/ch-verif/` 自身）+ `src/**` | 剥注释后**不得** include `ch-verif/` | 反向 |
| **C3 纯库 `.d` 闭包** | **专设纯库编译目标**的 `.d`（源码仅 include `ch-verif/**` 公共头）；**按构建目录路径段 `CMakeFiles/<target>.dir/` 精确匹配**（**不是**按 `.d` 文件名子串 ⇒ 避免误扫别的目标） | MUST NOT 含 `include/{cpu,ch-cpu,ch-cache,ch-dev,axi4,noc}/` · `include/interconnect/{proto,fabric,core}/` · `include/interconnect.h` | 黑名单（`.d` 闭包含 `ast/` `jit/` `window_desc.h` **不判红**） |

**为什么不能照抄 `verify_ch_dev_no_forbidden_dep.sh`**：其 C1 扫描面含 `tests/test_ch_dev*.cpp`（禁 `ch-dev/` 等目录）⇒ 照抄会让 **ch-verif 的功能测试一写就红**（测试必然 include DUT 头）；其 C3 按**文件名子串**扫 `.d` ⇒ 目标名含 `ch_dev` 子串会被误扫 ⇒ **ch-verif 测试目标名一律用 `test_ch_verif_*`，不得含子串 `ch_dev`**。

**`--self-test` 必备正反投毒**：
- **负例（必红）**：C1 引用白名单外的**项目内**目录（如 `interconnect/core/`）· C2 生产库反向 include `ch-verif/` · C3 `.d` 闭包含禁项。
- **正例（不误报）**：库头合法 `#include <vector>` / `<stdexcept>` / `<cstdint>` · `examples/` 或测试 harness 同时 include `ch-verif` 与 `ch-dev`/`ch-cache`。

**CI 可达性四件套**：① git mode `100755` ② `.github/workflows/ci.yml` 挂**主判据 + `--self-test`** 两调用（置于 build 之后；C3 那步**必须先 build** 纯库目标并断言 `.d` 存在非空 ⇒ 比 ch-dev 的「`.d` 缺失不判」更严）③ `.rddf/checks/guard-reachability.md` 同步（双向 1:1 + 可执行位 + gate×环境）④ `--self-test` 不依赖 verilator / git 历史。

---

## 8. 位宽与模板约束

```cpp
static_assert(DW == 8 * SW,          "ch-verif-width-mismatch: DW MUST == 8*SW");
static_assert(SW <= 8,               "ch-verif-sw-too-wide: SW MUST <= 8");
static_assert(AW <= 64 && IDW <= 64, "ch-verif-port-too-wide: 端口宽度 MUST <= 64");
```

**理由**：值通道走 `sim.set_input_value(port, uint64_t)`（`include/simulator.h:416`）⇒ 超 64 位静默截断；Verilator 端口访问表硬上限 64 bit（`src/core/verilator_backend.cpp:887-898`）⇒ 超宽端口 `initialize()` 直接返回 false。⇒ **超宽必须编译期拒收，不得静默**。

**另一条隐含约束**：`MemMappedMasterPorts` / `MemMappedSlavePorts` 模板**没有** `DW == 8*SW` 的 `static_assert`（`include/interconnect/canonical/mem_mapped.h:172`）⇒ 本库**自己**补上。

**验收要求（挂进 ADR 的 V 编号，避免立项时漏掉）**：
- 每类约束**至少 1 个 compile-fail TU**：`DW != 8*SW` · `SW > 8` · `AW > 64` · `IDW > 64`；
- **边界合法正例对照**（`SW == 8` 且 `DW == 64` 且 `AW == 64` 且 `IDW == 64`）**编译通过**；
- ⇒ 载体形态：仓内既有 `tests/compile_fail/**` 负例 TU 目录 + 正例对照 TU（先例 `tests/CMakeLists.txt` 的 compile-fail 目标注册）。

---

## 9. 已知跨库耦合点（实施期须核对）

| 耦合点 | 事实 | 影响 |
|---|---|---|
| `ch-dev` 4B 语义 | 强制 `DW==32 && SW==4` | Responder 的通用字节存储**不**假设 4B ⇒ 但在 `ch-dev` 上测时，测试侧真值表须按 4B 写 |
| bridge 的 `addr[1:0]` 语义 | **桥本身不做左移**：它把原始 `req_addr` 透传到 `wr_addr_addr`（`mem_bridge.h:268`）、把 `wr_mask` 透传到 `wr_beat_wstrb`（`:278`）；**移位发生在上游 CPU store 侧**（`A.addr` + 已移位的 `mask`） | ⇒ 字节道地址 MUST 用 `(beat_addr & ~(SW-1)) + i`（§4.2） |
| cache 下游 `id` 恒 0 | `include/ch-cache/ch_stream_d_cache.h:391-392` | ⇒ `id` 作配对键在 cache 路径退化 ⇒ 记分板 MUST 走方向 FIFO（§3.2） |
| `wr_beat` 无 `id` | `include/interconnect/canonical/mem_mapped.h:66-73` | ⇒ 写数据拍按「所属写上下文 + 已握手拍计数」配对 |

---

## 10. 边界流族（ADR-105 决策面 · **已实施 2026-12-31**）

> **状态**：✅ **决策已签批（ADR-105 · Status = **Accepted** · 2026-12-31 用户签批）· 实现已落地**（change
> `openspec/changes/ch-verif-stream-family-2026-12/` · 2026-12-31）。
> 本节 = **ADR-105** 的契约（细则全落此处 ⇒ ADR 只留决策）；若 ADR 被修订，本节须同步。
> 上游决策：`docs/adr/ADR-105-ch-verif-stream-family-traffic-generator.md`；
> 变更载体：`openspec/changes/ch-verif-stream-family-2026-12/`（design.md / tasks.md）；
> 实现：`include/ch-verif/ch_verif_stream.h` · 判据：`tests/test_ch_verif_stream_*.cpp` · 台账：`.rddf/checks/ch-verif-coverage.tsv`。

### 10.1 覆盖面（按**端口组性质**划分 · 用户裁决 ①③）

| 表 | 内容 | 计数口径 |
|---|---|---|
| **表 A** | 既有 canonical MemMapped 面（`ch-dev` RAM / RegBlock · `ch-cache` D/I-cache · `ch-cpu` bridge `fabric` 侧） | **不计入** ADR-105 新增求和 |
| **表 B** | **5 行**：bridge CPU 侧（`a_in` / `dw.dw_in` / `r_out`）· core I/D 腿（`i_a` / `i_r` / `d_a` / `d_dw` / `d_r`）· fetch 单元外部腿（`a_out` / `r_in`）· data 单元外部腿（`a_out` / `dw_out` / `r_in`）· mux（`in{i}_*` × N / `out_*`） | **ADR-105 新增交付求和口径**（5） |
| **表 C** | 显式排除：**3 个排除类**（核内级间 stage token 端口组 · `ch_flow` 族 · 非流标量观测端口组）+ **内部实现类逐一展开**（无外部流面者，如 `ChRegfileT` / `ChPcRegT` / `ChHazardT` / `Rv32iExceptionUnit` / `ChCpuAlu` 等） | 排除类 **3** + 内部实现类 **N**（N = V10 清点差集行数）⇒ ⚠️ **不是 3**（V10 的清点集精确相等要求 per-class 展开） |

⚠️ **「级间 stage」的排除单位 = 端口组性质**：核内传递 stage token 的 `in/out` 流**排除**；
fetch/data 单元上的 **CPU-profile 外部访存腿**属**协议边界流面** ⇒ **纳入**（用户裁决 ③）。

**表 C 的 per-class 行模板**（V9 台账登记用）：`类名 | 端口组名 | 类别（继承 C1/C3 或「内部实现」） | 理由 | 重开谓词 | 基线快照` ⇒
**重开谓词形态** = 「该类该端口组的**叶签名集合**相对基线快照发生变化」⇒ 命中即触发重开评审
（C2 `ch_flow` 族的谓词形态不同：见 §10.4）。

> **dated 注（2027-01-01 · change `ch-dev-peripherals-2027-01` · ADR-106 V10 addendum）**：
> `ch-dev` 6 个外设 IP（`ChGpio`/`ChUart`/`ChTimer`/`ChPwm`/`ChI2c`/`ChSpi`）新增的 `up` 器件面
> 以 **`kind=baseline`** 行登记（`.rddf/checks/ch-verif-coverage.tsv` · `face_family=canonical-memmapped`），
> **不扩** ADR-105 表 A 原始 4 器件（RAM / RegBlock · D/I-cache · bridge `fabric` 侧）、**不改表 B**（5 行）、
> 不计入 ADR-105 新增求和；其余顶层 `__io` 成员（`rst_n` / `irq` / 功能引脚含展开的 `pwm_out_0..3`）为
> `kind=excluded`（`non-flow-scalar`）。场景载体 = `examples/ch-dev/tests/test_ch_verif_<ip>_scenario.cpp`。

> **dated 注（2027-01-02 · change `ch-dev-dma-2027-01` · ADR-107 V10）**：
> `ChDma`（双面 DMA IP · `up` 从端 + `down` 主端）的 `up` / `down` 器件面以 **`kind=baseline`** 行登记
> （`.rddf/checks/ch-verif-coverage.tsv` · `face_family=canonical-memmapped` · 行 `roles` = `MemMappedDriver` / `MemMappedResponder`），
> **不扩** ADR-105 表 A 原始 4 器件、**不改表 B**（5 行）、不计入 ADR-105 新增求和；其余顶层 `__io`
> 成员（`irq,rst_n`）为 `kind=excluded`（`non-flow-scalar`）。场景载体 = `examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp`
> （三场景：搬运闭环 / `down` 源读错 / `stop` 排干）。


### 10.2 形态与依赖纪律

- **公开名**：`ch::ch_verif::StreamProducer` · `StreamConsumer` · `StreamScoreboard`；头 `include/ch-verif/ch_verif_stream.h`（**刻意避开 `ch_stream` 子串** ⇒ 词法护栏不自撞）。
- **traits = 纯端口叶映射**：只映射 `{payload, valid, ready}` 三个叶；**不持 `Simulator&`**、**不吃数值 payload**、**不返回硬件节点类型** ⇒ 库内**无 codec**。
- **宿主 pack/unpack 归测试侧**（纯 `uint64_t` 位运算）；**禁**在流 BFM 驱动路径调 `ch_cpu_pack` / `ch_cpu_unpack`（它们是**建 HDL 节点**的硬件算子）；**禁**为此改 `include/ch-cpu/**`。
- **依赖白名单逐字不变**（只收紧 C1 尖括号洞 + C3 禁表）；**禁**依赖 `include/ch-stream/**` 与 `include/bundle/**`。
- **traits 泛化上限** = 覆盖表 A/B 既定流面所需的**最小抽象**；「第三个消费者」的计数单位 = **消费该 traits 的具名器件族**（同一器件的多个通道组算 **1** 个消费者）⇒ 第三个**器件族**出现前不得再泛化。
- **调度载体**：流族角色实现既有 `MemMappedBfm` 相位接口并注册进**同一个** `MemMappedScheduler`（**不新建第二套 `tick()` 循环**）⇒ 与 §1 的 H1–H4 一致。
- **等待与 quiescence（ADR-105 D3 / design §4.4）**：`run_until_quiescent(sched, done, progress, max_cycles, what, k)` + `StreamQuiescence`（K 可调 · 默认 `kStreamQuiescenceDefault = 4`）；窗口内出现新握手 ⇒ 判定延后；`max_cycles` 到界抛具名 `timeout_error`（消息含 `what` 端口/通道名）；复位期 producer 驱 `payload=0 · valid=0`、consumer 驱 `ready=1`。
- **复位口径（ADR-105 D3 修订 · 2026-12-31）**：`notify_reset()` 清 BFM 在途状态 —— `StreamProducer` 清 `queue_`（已 `submit` 未出队的**激励**）与握手游标；`StreamConsumer` 清 `observed_` / `observed_count_` 与握手游标；`StreamScoreboard` 无 reset 钩子 ⇒ **期望不由复位清**。**初始 / 空闲复位**（期望已登记、无在途激励）⇒ 跨复位正常交付 ⇒ `finalize()` 通过；**中段在途复位**（激励被清）⇒ 对应期望残留 ⇒ `finalize()` 照常**抛 `protocol_error`（token `stream-count`）**（无特殊豁免 · 测试须自行断言/捕获，或重建 scoreboard）。

### 10.3 期望纪律（与 §5 双白名单同口径，**不放松**）

- **期望只能由不持 `Simulator&` 的纯 C++ 函数**从脚本状态 / 预装载计划算出 ⇒ 结构上防「训练」。
- **观测必须读 DUT `ch_out`**（经 `sim.get_port_value(ch_out_port)`，相位③采样）⇒ §5 的禁令对象是「读 BFM 自驱 `ch_in` 当期望」，**不是**「读 DUT 输出」。
- **两层不变量**：L1 通道局部（DUT 输出反压保持 / 源端自检保持）· L2 拓扑匹配（1:1 直通走 TB `submit` 队列逐笔比对 · bridge 与 core/fetch/data **分列** · mux 走 producer 的 C++ 模型值）。
- **控制面**：`select` 归测试侧；`StallScript` 只返回 ready 位且**不持 `sim`**、**禁改 `valid`**；`SelectScript` 只返回整数值；stall 期 `select` 计划值 MUST 不变（ADR-100 调用方义务）。

### 10.4 护栏与登记面

- **扫描面**：① `tests/**/test_ch_verif_*.cpp`（**递归**收紧）∪ ② `examples/**/tests/test_ch_verif_*.cpp`；**不**引入新命名族、**不**按文件名全量判红。
- **判据 ④ 逃逸防线**：不在扫描面内但含 Catch2 宏且含 ch-verif 依赖 ⇒ **必红**（**只剥注释、保留字符串** ⇒ 引号 include 的路径可见）；豁免 ≠ 免检。
- **覆盖台账**：`.rddf/checks/ch-verif-coverage.tsv`（表 B 行集**精确集合相等** + 载体禁通配/禁「同上」+ 表 C 触发谓词禁 `—`）+ 新护栏 `scripts/verify_ch_verif_coverage.sh`（静态集合核对；**实跑**放 `ci.yml` 的 build 之后）。
- **C2（`ch_flow` 族）重开谓词的扫描域** = `include/**`（**除 `include/ch-verif/**`**）—— ⚠️ **不是** `include/ch-*/**`：定义与现存实例化点在 `include/bundle/flow_bundle.h` 与 `include/chlib/**` ⇒ 域过窄 ⇒ 「ch-* 空间零使用」这一前提的变化会**静默绕过**重开触发。
