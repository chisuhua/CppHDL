# Stream 组件与复杂设计组合指南

**文档编号**: USAGE-07
**版本**: v1.0
**最后更新**: 2026-12-17
**目标读者**: 使用 CppHDL 设计硬件的工程师
**前置知识**: [Component 设计指南](02-component-design.md)、[Bundle 使用模式](03-bundle-patterns.md)、[Simulator API 使用指南](01-simulator-api.md)

> **权威顺序**：本文是用法导航。API 细节以 `include/chlib/stream*.h` 与
> `docs/adr/ADR-091-stream-interface-gap-remediation.md` 为准；ready 归属契约见
> capability `chlib-stream-ready-ownership`；仲裁契约见 `chlib-stream-arbitration`。

---

## 本章目标

学完本章，你将能够：

1. 正确声明、连接、仿真 `ch_stream<T>`（valid/ready 握手）
2. 从组件目录中挑对组合子，并知道每个组合子的 ready 方向与时序
3. 用 stream 组合子搭出更复杂的设计：链式流水线、分叉/汇合、仲裁/路由、位宽转换、事务控制
4. 避开 `ready` 归属、Bundle payload、顶层端口等高频静默失效点
5. 找到对应的可运行示例与测试

---

## 1. 基本模型：`ch_stream<T>`

`ch_stream<T>`（别名 `Stream<T>`）是带反压的数据流接口：

```cpp
template <typename T> struct ch_stream : public bundle_base<ch_stream<T>> {
    T payload;     // 数据（任意位向量或受支持的 Bundle）
    ch_bool valid; // 数据有效（发送方）
    ch_bool ready; // 接收就绪（接收方）
};
```

- **传输条件**：`valid & ready` 同拍成立 = 一次握手（fire）
- **语义纪律**：`valid` / `payload` **MUST NOT** 组合依赖 `ready`
  （组合子已经按此实现；自己写的组件也必须遵守）
- **方向**：
  - `as_master()`：驱动 `payload` / `valid`，接收 `ready`
  - `as_slave()`：接收 `payload` / `valid`，驱动 `ready`
- **成员方法**（定义在 `bundle/stream_bundle_member_inlines.h`）：
  - `fire()` = `valid & ready`
  - `isStall()` = `valid & !ready`
  - `isFree()` = `!valid | ready`（SpinalHDL `isFree` 语义）
  - `queue<DEPTH>()` = `stream_fifo<T, DEPTH>(*this)`（不自动接管上游/消费端 ready）
  - `m2sPipe()` / `stage()` / `s2mPipe()` / `halfPipe()`

### 1.1 引入方式与命名空间

```cpp
#include "chlib.h"               // 聚合入口：stream/pipeline/arbiter/width/transaction 全含
using namespace ch;
using namespace ch::core;
using namespace ::chlib;         // ⚠️ 顶层 ::chlib；不要写 chlib（ch::chlib 会遮蔽）
```

- 只包含 `chlib/stream.h` 时，`ch_stream::queue()` / `m2sPipe()` 等成员**只有声明**；
  需要 `#include "chlib.h"`（它在 `stream_pipeline.h` 之后包含 member inlines）。
- 所有 `stream_*` 自由函数**不接收 `clk` / `rst`** —— 时钟/复位来自 `context`。

### 1.2 最小示例：组件内接一组流

```cpp
class Stage : public ch::Component {
public:
    __io(
        ch_in<ch_uint<8>>  in_payload{"in_payload"};
        ch_in<ch_bool>     in_valid{"in_valid"};
        ch_out<ch_bool>    in_ready{"in_ready"};
        ch_out<ch_uint<8>> out_payload{"out_payload"};
        ch_out<ch_bool>    out_valid{"out_valid"};
        ch_in<ch_bool>     out_ready{"out_ready"};)

    Stage(ch::Component *p = nullptr, const std::string &n = "stage")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_stream<ch_uint<8>> in;
        in.as_master();                     // ★ 组合子要驱动 in.ready ⇒ 必须先建字段节点
        in.payload = ch_uint<8>(io().in_payload.impl());
        in.valid   = ch_bool(io().in_valid.impl());

        auto m2s = chlib::stream_m2s_pipe<ch_uint<8>>(in);

        io().in_ready   <<= m2s.input.ready;
        io().out_payload <<= m2s.output.payload;
        io().out_valid   <<= m2s.output.valid;

        m2s.output.ready <<= io().out_ready; // 消费端覆盖默认「恒就绪」
    }
};
```

> **顶层端口规则**：`ch_stream` / Bundle **不能直接当顶层 IO**（bundle 成员不会成为
> 生成 Verilog 的顶层端口）。顶层组件用 `__io` 声明独立端口（payload/valid/ready），
> 在 `describe()` 内拼成流。详见 [02-component-design.md §3.6 / §4.1](02-component-design.md)。

仿真侧（`Simulator`）对 `ch_in` / `ch_out` 端口的读写规则见
[01-simulator-api.md](01-simulator-api.md)。注意 `set_input_value` 没有 `ch_bool`
重载；用 `ch_uint<1>` 成员承载布尔激励（见 `samples/stream_component_example.cpp`）。

---

## 2. 接线纪律（最重要的一节）

### 2.1 三种连接手段，别混

| 场景 | 正确写法 | 说明 |
|---|---|---|
| 把端口/信号绑成组合子入参 | `s.payload = node; s.valid = node;` | 组合子内部对 `payload`/`valid` 做**值运算**；`=` 是节点绑定（`chlib` 示例与测试的既有写法） |
| 驱动模块输出端口 | `io().x <<= expr;` | 数据流边 |
| 组合子驱动**上游 ready** | 内部用 `<<=` | 调用方**不要**自己驱动被组合子接管的 ready |
| 两个 stream 直接相连 | `sink <<= source;`（`operator<<=`） | 同时连 `valid/payload` 前向 + `source.ready <<= sink.ready` 反向 |
| 消费端覆盖组合子的输出 ready | `result.output_stream.ready <<= consumer_ready;` | 形态 E：覆盖默认恒就绪 |

**绝对禁止**：对 `ready` 字段用 `operator=`（如 `in.ready = cond;`）。
`operator=` 只重绑定本地副本的节点指针，会把原节点的驱动**孤儿化** ⇒
上游永远收不到反压（**编译通过、运行不报错、结果静默错**）。

### 2.2 `as_master()` 是前置条件

组合子需要驱动入参 `ready` 时（`stream_mux` / `stream_demux` / `stream_fork` /
`stream_join` / `stream_arbiter_*` / pipe 族 / 过滤变换类 / width adapter /
`stream_transaction_extender` / `StreamBuilder`），调用方 **MUST 先**
`input_stream.as_master()`。漏了会在建图期 `CHFATAL_EXCEPTION`（响亮拒绝）或
静默失效。

**例外**：`stream_fifo` / `stream_queue` **不驱动** `input_stream.ready`
（写使能只用 `valid`，FIFO 内部自保护）。FIFO 的上游反压出口是
`result.push_stream.ready`，由调用方（或 `StreamBuilder`）接回上游。

### 2.3 形态 E：默认恒就绪 + 消费端覆盖

所有组合子的**输出侧 `ready`** 都有默认驱动（恒 `true`）：

- **不接消费端 ready** ⇒ 恒就绪（兼容旧语义）
- **接消费端 ready** ⇒ 直接 `output.ready <<= consumer_ready`（单阶段覆盖）
- `stream_fifo` / `stream_queue` 也可用 `stream_fifo_connect_ready(fifo, consumer)`；
  若已自行驱动过再调它，会**抛异常**（多驱动检测）；
- `stream_mux_connect_ready` / `stream_queue_connect_ready` 为兼容/幂等入口。

### 2.4 ready 闭包检查表（搭完设计逐条过）

- [ ] 每个组合子入参流都已 `as_master()`（若该组合子驱动其 ready）
- [ ] 没有任何 `ready` 用 `operator=` 驱动
- [ ] 每个输出流最终有消费者 `ready` 驱动（或显式接受恒就绪）
- [ ] FIFO 上游用的是 `push_stream.ready`（不是自己猜）
- [ ] 串联的 FIFO / pipe：中间级的 `pop_stream.ready` / `output.ready` 接到下一级容量信号
  （`StreamBuilder` 自动处理链内闭包）
- [ ] 没有 `valid` / `payload` 依赖 `ready` 的组合环

---

## 3. 组件速查表

> 所有符号在 `::chlib`；`#include "chlib.h"` 即可。

| 类别 | 符号 | 时序 / 关键点 |
|---|---|---|
| FIFO | `stream_fifo<T, DEPTH>(in, flush=0)` · `stream_queue<T, DEPTH>`（别名） | 任意 `DEPTH >= 1`；`push_stream` / `pop_stream` / `occupancy` / `full` / `empty`；pop 为 show-ahead（`q_async` 组合读） |
| FIFO 读使能 | `stream_fifo_connect_ready(fifo, consumer_ready)` · `stream_queue_connect_ready` | 形态 E 覆盖；多驱动抛异常 |
| 流水线 | `stream_m2s_pipe` · `stream_s2m_pipe` · `stream_half_pipe` | m2s：valid/payload 1 拍寄存、ready 组合；s2m：0 拍直通 + 1 深度 skid、ready 寄存 1 拍；half：全寄存、隔拍接收 |
| 分叉 | `stream_fork<T, N>(in, synchronous=true)` | 同步：`in.ready = AND(out[i].ready)`；异步（`false`）：每输出独立消费（`consumed[i]` 位） |
| 汇合 | `stream_join<T, N>(array)` · `stream_join_combine<OutBundle>(tuple)` | 全部输入 valid 才输出；`ready_i = out.ready & AND_{j≠i} valid[j]`；join 的 payload 取第一路，join_combine 打包成 Bundle |
| 路由 | `stream_mux<N, T>(ins, select)` · `stream_demux<T, N>(in, select)` | 组合 0-cycle；demux 越界 ⇒ 全 valid=0 且 `in.ready=0` |
| 安全路由 | `stream_mux_with_select` · `stream_demux_with_select` | `select` 是 Stream token（`joinSel` 全同步握手）；`sel.ready` 方程见 §4.5 |
| 仲裁 | `stream_arbiter_priority`（高索引优先）· `_lower_first` · `_round_robin` · `_lock`（高索引优先 + 事务锁）· `_sequential_order`（严格顺序，固有事务锁） | `selected` 为授予索引；round_robin 仅在 `output.fire` 推进 |
| 参数化仲裁 | `stream_arbiter_engine<T, N, POLICY, LOCK>` | `stream_arbiter_policy::{lower_first, higher_first, round_robin, sequential_order}`；`stream_arbiter_lock_mode::{no_lock, transaction_lock}` |
| 位宽转换 | `stream_narrow_to_wide<Wide, Narrow, ORDER, PADDING>` · `stream_wide_to_narrow<Narrow, Wide, ORDER, PADDING>` · `stream_width_adapter<Out, In, ORDER, PADDING>` | 输出寄存 +1 拍；`ORDER` = `LOWER_FIRST`（默认）或 `HIGHER_FIRST`；默认 `PADDING=false`（非整数倍 `static_assert` 拒收） |
| 过滤/变换 | `stream_throw_when` · `stream_take_when` · `stream_halt_when` · `stream_continue_when` · `stream_translate_with` · `stream_map` · `stream_transpose` · `stream_combine_with` | 组合直通；`stream_combine_with` 输出 `StreamCombinePayload{T1,T2}` |
| 事务控制 | `stream_transaction_extender<T, COUNT_W>(in, count, driver)` · `stream_transaction_counter<COUNT_W>(trigger, target, count)` | `noDelay=false`；extender 展长 `count+1` 笔；counter 目标事件计数 |
| 链式 API | `StreamBuilder<T>(source).queue<D>().map(f).haltWhen(c).build()` · `make_stream_builder` | 自动维护链内 ready 闭包；返回流可被消费端 `<<=` 覆盖 |
| Bundle payload | 上述 FIFO / pipe / mux / demux / fork / join / join_combine / arbiter 均支持 | `bundle_base` 派生 + `CH_BUNDLE_FIELDS_T`；普通 C++ struct 不支持 |

### 3.1 明确不做 / 暂缓

- **CDC**（`StreamFifoCC` / `StreamCCByToggle` / `FlowCCByToggle`）：不做（ADR-008 D2 单时钟域）
- **`fragmentLock`**、**`StreamDispatcherSequencial`**（上游已弃用）：不做
- FIFO 配置项（`withAsyncRead` / `withBypass` / `forFMax` / `useVec` / `initPayload`）、
  低延迟 FIFO、仿真辅助类：暂缓 / 另案
- Flow 工具函数：另案（本指南只讲 Stream；Flow ↔ Stream 转换见
  [06-spinalhdl-comparison.md](06-spinalhdl-comparison.md) §Flow ↔ Stream 转换）

---

## 4. 分组用法

### 4.1 FIFO / queue / flush

```cpp
ch_stream<ch_uint<8>> in;
in.payload = in_payload_node;     // 建图期绑定
in.valid   = in_valid_node;

auto fifo = chlib::stream_fifo<ch_uint<8>, 4>(in);          // 任意 DEPTH >= 1
chlib::stream_fifo_connect_ready(fifo, consumer_ready);     // 默认恒就绪；可覆盖
```

- 上游反压：`in_ready <<= fifo.push_stream.ready`（`!full` 且非 flush）
- 读出：`fifo.pop_stream.valid` / `.payload`（show-ahead：沿前采样当前队首）
- 状态：`occupancy`（位宽 `compute_idx_width(DEPTH) + 1`）、`full`、`empty`
- **flush**：`stream_fifo<T, DEPTH>(in, flush)`，同步清空；`flush=1` 拍**不握手**
  （`push_stream.ready=0` / `pop_stream.valid=0`），沿后 `occupancy=0`
- **两个 FIFO 串联**：

```cpp
auto f1 = chlib::stream_fifo<ch_uint<8>, 4>(in);
auto f2 = chlib::stream_fifo<ch_uint<8>, 4>(f1.pop_stream);
chlib::stream_fifo_connect_ready(f2, consumer_ready);
f1.pop_stream.ready <<= f2.push_stream.ready;   // 中间级回接下一级容量
```

- **完整链**用 `StreamBuilder`（§4.9），它自动做上面的回接。

### 4.2 流水线（m2s / s2m / half）

```cpp
ch_stream<ch_uint<8>> in;
in.as_master();
auto p = chlib::stream_m2s_pipe<ch_uint<8>>(in);
p.output.ready <<= consumer_ready;
```

- `m2s`：`valid`/`payload` 寄存 1 拍；`input.ready = !valid_reg | output.ready`（组合）
- `s2m`：无冲突拍**0 拍直通**；冲突拍由 1 深度 skid 捕获；`input.ready` 寄存且含
  `!skid_valid`
- `half`：全寄存、隔拍接收（带宽减半）
- 链式：`auto p = in.m2sPipe();` / `in.s2mPipe()` / `in.halfPipe()`
- **不要**自己驱动 `p.input.ready`（由 pipe 驱动，`<<=`）

### 4.3 分叉 / 汇合

**同步 fork**：所有输出同拍拿到同一笔数据，`in.ready = AND(out[i].ready)`：

```cpp
ch_stream<ch_uint<8>> src;
src.as_master();
auto f = chlib::stream_fork<ch_uint<8>, 3>(src, /*synchronous=*/true);
f.output_streams[0].ready <<= r0;
f.output_streams[1].ready <<= r1;
f.output_streams[2].ready <<= r2;
```

**异步 fork**（`synchronous=false`）：各输出独立消费当前这笔数据，每个输出有一个
`consumed[i]` 状态位：

- `output[i].valid = input.valid & !consumed[i]`
- `input.ready = AND_i(consumed[i] | output[i].ready)`
- 所有输出都消费完（或同时就绪）后输入才推进

**同型 join**：`stream_join<T, N>(in_array)`，`out.payload = in[0].payload`。

**异构 join**（推荐）：输出 Bundle 的字段宽度之和 == 输入宽度之和，字段顺序 = 元组顺序
（第 0 路在低位）：

```cpp
struct JoinOut : public ch::core::bundle_base<JoinOut> {
    using Self = JoinOut;
    ch_uint<8> a;
    ch_uint<4> b;
    CH_BUNDLE_FIELDS_T(a, b)
};
auto jc = chlib::stream_join_combine<JoinOut>(std::make_tuple(sx, sy));
jc.output_stream.ready <<= consumer_ready;
```

### 4.4 Mux / Demux（普通 select 与安全 select）

**普通 mux / demux**（select 是普通 `ch_uint`）：

```cpp
std::array<ch_stream<ch_uint<8>>, 4> ins;
for (auto &s : ins) s.as_master();
auto m = chlib::stream_mux<4, ch_uint<8>>(ins, select);
m.output_stream.ready <<= consumer_ready;   // 形态 E：消费端覆盖
io_out_valid <<= m.output_stream.valid;     // 组合 0-cycle
io_out_payload <<= m.output_stream.payload;
```

- `mux`：`out.valid = in[select].valid`，`out.payload = in[select].payload`，
  `in[i].ready = (select==i) & out.ready`
- `demux`：`out[i].valid = in.valid & (select==i)`，`in.ready = out[select].ready`；
  越界 `select` ⇒ 全输出 `valid=0` 且 `in.ready=0`（不静默丢数据）

**安全 select**（`stream_mux_with_select` / `stream_demux_with_select`）：`select` 本身是
一个 Stream token，恰好随一笔数据事务消费一次：

- Mux：`out.valid = sel.valid & in[sel].valid` ·
  `sel.ready = in[sel].valid & out.ready` ·
  `in[i].ready = (i==sel) & sel.valid & out.ready`
- Demux：`out[sel].valid = sel.valid & in.valid` ·
  `in.ready = sel.valid & out[sel].ready` ·
  `sel.ready = sel.valid & in.valid & out[sel].ready`
- 越界 `select`（`>= N`）⇒ 全 `valid=0`、`in.ready=0`、`sel.ready=0`（不消费 token）
- 测试/示例：`samples/stream_safe_select_example.cpp`、
  `examples/stream/tb_stream_safe_select_demo.verif`

### 4.5 仲裁器

```cpp
std::array<ch_stream<ch_uint<8>>, 4> ins;
for (auto &s : ins) s.as_master();
auto arb = chlib::stream_arbiter_round_robin<ch_uint<8>, 4>(ins);
arb.output_stream.ready <<= consumer_ready;
```

| 策略 | 语义 |
|---|---|
| `stream_arbiter_priority` | 高索引优先（固定优先级） |
| `stream_arbiter_lower_first` | 低索引优先 |
| `stream_arbiter_round_robin` | 轮转；`last_grant` **仅在 `output.fire` 推进**（stall 期选中/payload 稳定） |
| `stream_arbiter_lock` | 高索引优先 + transaction lock（选中后锁到 `output.fire`） |
| `stream_arbiter_sequential_order` | 严格顺序：只看当前期望口（从 0 起），当前口无 valid 则头阻塞；仅 `out.fire` 推进；固有 transaction lock |

- 高级组合：`stream_arbiter_engine<T, N, POLICY, LOCK>(ins)`
- **不锁相位**：轮转首拍授予谁不是契约；判据按效果属性（每路在有限拍内被服务）
- `selected` 是组合输出（授予索引）；`in[i].ready` 只给被选中路

### 4.6 位宽转换（width adapter）

```cpp
// 8 位 → 32 位（整数倍，默认 LOWER_FIRST，不 padding）
auto wide = chlib::stream_narrow_to_wide<ch_uint<32>, ch_uint<8>>(narrow_in);

// 3 位 → 8 位（非整数倍 ⇒ 必须显式 padding=true）
auto padded = chlib::stream_narrow_to_wide<
    ch_uint<8>, ch_uint<3>, chlib::stream_width_order::LOWER_FIRST, true>(narrow_in);

// 通用入口按位宽自动选方向
auto out = chlib::stream_width_adapter<ch_uint<32>, ch_uint<8>>(in);
```

- 输出 `valid`/`payload` **总是寄存（+1 拍）**；消费端 `ready` 可 `<<=` 覆盖
- `order=LOWER_FIRST`：第 k 个窄字放 `[k*NB, (k+1)*NB)`；
  `HIGHER_FIRST`：放 `[(RATIO-1-k)*NB, (RATIO-k)*NB)`
- `padding=false`（默认）时非整数倍宽度建图期 `static_assert` 拒收；
  `padding=true` 时高位截断/补 0 按上述规则显式放置
- 调用方 MUST 先 `input.as_master()`

### 4.7 过滤 / 变换

```cpp
ch_stream<ch_uint<8>> in;
in.as_master();
auto filtered = chlib::stream_take_when(in, cond);                       // 条件真才放行
auto dropped  = chlib::stream_throw_when(in, cond);                      // 条件真丢弃（输入被消费）
auto halted   = chlib::stream_halt_when(in, halt);                       // 条件真暂停
auto mapped   = chlib::stream_map<ch_uint<16>>(in, [](auto v){ return v + 1; });
auto widened  = chlib::stream_translate_with<ch_uint<16>>(in, [](auto v){ return zext<16>(v); });
auto combined = chlib::stream_combine_with(a, b);                        // 两路都有效才输出
```

- 这些组件默认输出恒就绪，消费端用 `<<=` 覆盖
- `stream_throw_when` 条件真时**消费输入但不输出**；`stream_take_when` 条件假时**不消费输入**；
  `stream_halt_when` 条件真时暂停；`stream_continue_when` = `halt_when(!cond)`
- `stream_combine_with` 的 payload 是普通 struct `StreamCombinePayload<T1,T2>`（不是 Bundle）

### 4.8 事务控制（ADR-091 D3.8）

**Extender**（把一笔输入展长成 `count + 1` 笔输出）：

```cpp
auto ext = chlib::stream_transaction_extender<ch_uint<8>, 4>(
    in, count,
    [](ch_uint<4> id, ch_uint<8> captured, ch_bool last) -> ch_uint<8> {
        return ch::core::select(last, captured | ch_uint<8>(0x80),
                                captured ^ ch_uint<8>(id));
    });
ext.output_stream.ready <<= consumer_ready;
```

状态机：`Idle`（`working=0`，`input.ready=1`）→ `input.fire` 捕获 `payload`/`count` →
`Working`（`output.valid=1`，`id=0`）→ 仅 `output.fire` 推进 `id` →
`id==count` 且 `output.fire` ⇒ `done=1` 回 `Idle`（允许 1 拍气泡）。

**Counter**（目标事件计数）：

```cpp
auto cnt = chlib::stream_transaction_counter<8>(trigger_fire, target_fire, count);
// .value / .working / .last / .done / .available
```

`trigger_fire` 捕获 `count` 并进入 `working`；`working` 期每次 `target_fire` 递增 `value`；
`last = (value >= captured_count) & working`；`done = last & target_fire`（清计数并退出
`working`）；`available = !working | done`。

### 4.9 StreamBuilder（推荐用于链式组合）

```cpp
ch_stream<ch_uint<8>> src;
src.as_master();                                   // ★ 必须
src.payload = payload_node;
src.valid   = valid_node;

auto built = chlib::StreamBuilder<ch_uint<8>>(src)
    .queue<4>()
    .haltWhen(busy)
    .map([](const ch_uint<8> &v) { return v + ch_uint<8>(1); })
    .build();

built.ready <<= consumer_ready;                    // 链尾消费端反压
```

- `queue<D>()` 自动把 FIFO 容量信号（`push_stream.ready`）接到上一级 ready
- 过滤/变换类自己驱动入参 ready，builder 不会抹掉它们的条件项
- **链首** `source.ready` 必须未被调用方驱动（多驱动/字面量/缺 `as_master` 都会
  `CHFATAL_EXCEPTION`）
- 需要 `flush` 时用显式 `stream_fifo` 组合，`queue<D>()` 不提供 flush 句柄

### 4.10 payload 泛化：位向量与 Bundle

`ch_stream<T>` 的 `T` 不只是 `ch_uint<N>`。支持面有两类：

| payload 类型 | 判定 | 说明 |
|---|---|---|
| 位向量 | `ch_width_v<T>` 可用（`ch_uint<N>` 等） | 零改动直通（storage = 自身） |
| Bundle | `bundle_base<Derived>` 派生 + `CH_BUNDLE_FIELDS_T(...)` | 字段限 `ch_bool` / `ch_uint<N>` / **嵌套 Bundle**；总宽 = `get_bundle_width<T>()` |
| 普通 C++ struct | **不支持**（如 `StreamCombinePayload`） | 不走 `is_bundle_v` 分支；需要时改成 Bundle 或显式 `translate_with` |

#### 定义 Bundle（可嵌套）

```cpp
struct Inner : public ch::core::bundle_base<Inner> {
    using Self = Inner;
    ch_uint<4> lo;
    ch_uint<4> hi;
    CH_BUNDLE_FIELDS_T(lo, hi)
};

struct Packet : public ch::core::bundle_base<Packet> {
    using Self = Packet;
    ch_uint<8> addr;
    Inner      data;          // 嵌套 Bundle 合法
    ch_bool    last;
    CH_BUNDLE_FIELDS_T(addr, data, last)
};
```

#### 在组件里使用

顶层 Bundle 仍不能直接当 IO，按字段拆端口后在 `describe()` 内重组：

```cpp
void describe() override {
    Packet p;
    p.addr     = ch_uint<8>(io().in_addr.impl());
    p.data.lo  = ch_uint<4>(io().in_lo.impl());
    p.data.hi  = ch_uint<4>(io().in_hi.impl());
    p.last     = ch_bool(io().in_last.impl());

    ch_stream<Packet> in;
    in.payload = p;                      // Bundle 作为 payload
    in.valid   = ch_bool(io().in_valid.impl());

    auto fifo = chlib::stream_fifo<Packet, 4>(in);
    chlib::stream_fifo_connect_ready(fifo, ch_bool(io().out_ready.impl()));

    io().out_addr <<= fifo.pop_stream.payload.addr;
    io().out_lo   <<= fifo.pop_stream.payload.data.lo;
    io().out_hi   <<= fifo.pop_stream.payload.data.hi;
    io().out_last <<= fifo.pop_stream.payload.last;
    io().out_valid <<= fifo.pop_stream.valid;
    io().in_ready  <<= fifo.push_stream.ready;
}
```

仿真时字段可直接读：`sim.get_value(fifo.pop_stream.payload.data.lo)`。
有判别性用例见 `tests/chlib/test_stream_gap.cpp`（V3：多字段 / 嵌套 /
`ch_uint` 字段）与 `tests/test_stream_gap_dual.cpp`（双后端）。

#### 实现与约束

- 内部表示：`stream_payload_traits<T>` 对 Bundle 做 **pack/unpack** ——
  `pack = ch::core::serialize(v)`（`ch_uint<W>`）、`unpack = ch::core::deserialize<T>(bits)`；
  选择/mux/存储都在打包后的 `ch_uint<W>` 上进行，输出再回填字段节点
- **禁止** `ch_reg<Bundle>` 直接存储（不生成字段 proxy ⇒ 静默读 0）；也不能直接对
  Bundle 调 `select()` —— 先 `serialize` 成 `ch_uint` 再选择/寄存
- **强制支持面（ADR-091 D3.1 封闭清单）**：`stream_fifo` / `stream_queue` /
  `stream_m2s_pipe` / `stream_s2m_pipe` / `stream_half_pipe` / `stream_mux` /
  `stream_demux` / `stream_fork` / `stream_join` / `stream_join_combine` /
  `stream_arbiter_*`
  - 实现层面 safe-select mux/demux 与 `stream_transaction_extender` 也复用同一
    traits；自定义使用建议补一条行为用例
- **join_combine 的 Bundle 布局**：`OutBundle` 的总宽 MUST == 各输入宽度之和；
  字段按 `CH_BUNDLE_FIELDS_T` 声明顺序对应元组输入顺序（低位 = 第 0 路）：

```cpp
struct JoinOut : public ch::core::bundle_base<JoinOut> {
    using Self = JoinOut;
    ch_uint<8> x;   // 第 0 路（如 ch_uint<8>）
    ch_uint<4> y;   // 第 1 路（如 ch_uint<4>）
    ch_bool    z;   // 第 2 路（如 ch_bool）
    CH_BUNDLE_FIELDS_T(x, y, z)
};
auto jc = chlib::stream_join_combine<JoinOut>(std::make_tuple(sx, sy, sz));
```

- **width adapter 只支持数值位向量**：`ch_uint<N>` 之间转换；Bundle 需先
  `serialize` 或逐字段处理（`stream_translate_with` 可做 payload 级变换）
- 自定义组件要支持通用 payload 时，按同一模式（`if constexpr (is_bundle_v<T>)`
  走 `serialize`/`deserialize`，否则直通）即可

---

## 5. 构建更复杂的设计

### 5.1 范式 A：带缓冲与反压的流水线

```
端口 → FIFO → m2s pipe → map/过滤 → FIFO → 输出
```

- 每一级入参流先 `as_master()`（除 FIFO：FIFO 不驱动入参 ready）
- 中间级 ready 链：`up.pop_stream.ready <<= next.push_stream.ready` 或交给
  `StreamBuilder`
- 链尾：`built.ready <<= consumer_ready`（或恒就绪 = 不接）
- 每级输出 `valid`/`payload` 可直连下一级输入（`=` 绑定或 `<<=`）

### 5.2 范式 B：分叉 → 并行处理 → 汇合

```cpp
ch_stream<ch_uint<8>> src;
src.as_master();
auto f = chlib::stream_fork<ch_uint<8>, 2>(src, /*synchronous=*/true);

auto p0 = chlib::stream_map<ch_uint<8>>(f.output_streams[0], [](auto v){ return v + 1; });
auto p1 = chlib::stream_map<ch_uint<8>>(f.output_streams[1], [](auto v){ return v + 2; });

auto j = chlib::stream_join_combine<JoinOut>(
    std::make_tuple(p0, p1));
j.output_stream.ready <<= consumer_ready;
```

- 同步 fork：两路处理**必须**在同一拍都就绪才推进输入；任一路反压会挡上游
- 需要两路解耦（各自 FIFO 缓冲/不同速率）⇒ `synchronous=false`，或每路各接一个 FIFO
- join 要求两路都有有效数据才输出；`ready_i` 会等另一路 valid（不会误消费先到的一路）

### 5.3 范式 C：多路仲裁 → 路由/分发

```cpp
std::array<ch_stream<ch_uint<8>>, 4> ins;
for (auto &s : ins) s.as_master();
auto arb = chlib::stream_arbiter_round_robin<ch_uint<8>, 4>(ins);

// 按通道号路由到不同下游（select 用组合信号；需 select 本身参与握手则用 with_select）
auto dem = chlib::stream_demux<ch_uint<8>, 2>(arb.output_stream, dest_sel);
dem.output_streams[0].ready <<= sink0_ready;
dem.output_streams[1].ready <<= sink1_ready;
```

- 仲裁器输出 `selected` 是组合信号，可参与下游路由/记账
- `stream_demux` 越界 `select` 会把 `in.ready` 拉低（上游停）而不是丢数据
- 需要「每笔输入路由到指定输出，并计数到 N 笔结束」⇒ 组合
  `stream_demux` + `stream_transaction_counter`（`DispatcherSequencial` 的替代范式）

### 5.4 范式 D：位宽转换 + 缓冲

```
窄流 → stream_narrow_to_wide → FIFO → 宽流出口
```

- width adapter 输出寄存 +1 拍；上游 ready 已由 adapter 驱动
- 非整数倍宽度显式 `padding=true`（否则编译期 `static_assert`）
- 解码/压缩等逐拍变换直接放在 `map` / `translate_with` 里

### 5.5 范式 E：顶层组件与跨模块连接

- 顶层用 `__io` 独立端口；模块间可共享 `ch_stream` 成员（先 `as_master()` / `as_slave()`）
- 子模块装配用 `ch::ch_module<Child>{"child"}`（必须在 `Component::describe()` 内）
- 连接：`child.instance().stream_in <<= my_stream;`（自动连 valid/payload 前向 + ready 反向）

```cpp
class Pipe : public ch::Component {
public:
    ch_stream<ch_uint<8>> in;   // 成员接口：子模块不需要 __io
    ch_stream<ch_uint<8>> out;
    Pipe(ch::Component *p = nullptr, const std::string &n = "pipe")
        : ch::Component(p, n) {
        in.as_master();          // 字段节点必须建；组合子要驱动 in.ready
        out.as_master();         // 本组件驱动 out.payload/valid，接收 out.ready
    }
    void create_ports() override {}
    void describe() override {
        auto m = chlib::stream_m2s_pipe<ch_uint<8>>(in);
        out.valid <<= m.output.valid;
        out.payload <<= m.output.payload;
        m.output.ready <<= out.ready;
    }
};
```

- 顶层仍需把成员流的信号提升为 `ch_out` / `ch_in` 端口
- `ch_module` 不能当成员变量声明（会挂到祖父节点 + 多实例重名），必须是 `describe()` 内局部变量

### 5.6 与其他结构组合

- **状态机 / 条件赋值**：`ch_state_machine`、`conditional_assign` 与 stream 正交，
  但硬件值不可进 C++ 控制流（`if (stream.valid)` 在建图期恒假）——
  选择逻辑必须用 `select()` / `&` / `|`
- **寄存器 / 存储器**：stream 组合子内部已有时序状态（pipe/fifo/arbiter/width adapter/
  transaction）；自定义组件可用 `ch_reg` 做逐拍处理，但记住 `ch_reg<Bundle>` 禁止
- **双后端验证**：stream 组合子可在解释器与 Verilator 上跑同一套测试
  （`DUAL_BACKEND_TEST_PAIR`，见 `tests/test_stream_gap_dual.cpp`）

---

## 6. 常见陷阱 / 反模式

| 陷阱 | 后果 | 正确做法 |
|---|---|---|
| `in.ready = expr;`（`operator=`） | 上游反压静默丢失（编译通过） | `ready` 只用 `<<=`，由拥有者驱动 |
| 漏 `as_master()` | `CHFATAL_EXCEPTION` 或静默失效 | 组合子驱动 ready 前先 `as_master()` |
| 把 `ch_stream` 当顶层端口 | 不生成 Verilog 顶层端口，外部 TB 不可驱动 | 拆成 payload/valid/ready 独立 `__io` 端口 |
| 认为 `stream_fifo` 会驱动 `input.ready` | 上游不知道 FIFO 满 | 用 `fifo.push_stream.ready` 接上游 |
| 非整数倍 width adapter 不写 `padding=true` | `static_assert` 编译失败 | 显式 `padding=true` 并确认位放置规则 |
| 期望 arbiter 固定首拍相位 | 测试脆弱 | 按效果属性断言（有限拍内服务），或查 `selected` |
| 自己在 `deadline` 时覆盖 `connect_ready` 之后的 ready | `connect_ready` 抛异常（多驱动） | 只用一种覆盖手段；串联用显式 `<<=` 回接 |
| 用 `if (stream.valid)` 分支 | 建图期恒假，分支不发射 | 用 `select()` / 位运算 |
| 把 `ch_reg<Bundle>` 用于 stream 内部 | 字段 proxy 为空 ⇒ 读 0 | 用 `ch_uint` pack/unpack 或受支持组件 |
| 期望 CDC / 异步 FIFO | 不支持（ADR-008） | 另案/手写同步器并遵守单时钟域 |
| 串联 FIFO 忘记回接 | 上游永远推不动（死路） | `StreamBuilder` 或显式接下一级容量信号 |
| 消费端不接 `ready` 却期望反压 | 默认恒就绪 ⇒ 数据被消费/丢弃 | 显式 `output.ready <<= consumer_ready` |

---

## 7. 验证与调试

1. **单元测试**：`Simulator` 驱动输入端口、`tick()` 后读输出
   （`set_input_value` 支持 `ch_in` / `ch_uint`，无 `ch_bool` 重载）
2. **套件位置**：
   - `tests/chlib/test_stream.cpp`、`tests/test_stream_gap_dual.cpp`（含双后端）
   - 各组合子的判别性用例在 `tests/chlib/` 与 `tests/`
3. **回归**：`ctest -L base`；改 stream 实现时还需跑
   `bash scripts/verify_stream_ready_ownership.sh`
4. **产品级示例（带 `.verif` / Verilator 产物）**：`examples/stream/`
   （`stream_mux` / `stream_demux` / `stream_fork` / `stream_arbiter` / `stream_safe_select`）
5. **小示例（可直接编译运行）**：`samples/stream_*.cpp`
   （FIFO 反压、握手、safe-select、事务控制、仲裁策略、join/Bundle、width padding 等）
6. **调试顺序**：先查 ready 闭包（§2.4）→ 查 `as_master()` → 查 `<<=` vs `=` →
   再查时序（pipe/fifo/width adapter 的寄存拍）→ 最后查 payload 类型/宽度

---

## 8. Component 形态：`ChStreamMux<N, T>`（`include/ch-stream` · ADR-100）

仓外 C++ 用户要**用 C++ 组装自己的 HDL 设计**时，用 `include/ch-stream.h`（聚合入口）拿到
**具名 `__io` 的 Component 形态** stream 组件（pilot = `ChStreamMux<N, T>`）。

```cpp
#include "ch-stream.h"   // 聚合入口（顶层公共头）

class MyTop : public ch::Component {
public:
    __io(/* 你的端口 */);
    ch::ch_module<ch::ch_stream_component::ChStreamMux<4, ch::core::ch_uint<8>>> mux{"mux"};
    void describe() override {
        auto &m = mux.io().ports;          // 平铺具名成员（io().ports.<member>）
        m.in0_payload <<= io().in0_payload;
        m.in0_valid   <<= io().in0_valid;
        io().in0_ready <<= m.in0_ready;
        // … in1..in3 同理
        m.select <<= io().select;
        io().out_payload <<= m.out_payload;
        io().out_valid   <<= m.out_valid;
        m.out_ready      <<= io().out_ready;
    }
};
```

- **公开几何**：`N ∈ {2,3,4,8}`（`N=3` 有越界编码）；`T ∈ {ch_uint<W> (W<=64), ch_bool}`；无 `rst_n`。
- **端口面**：`in{i}_payload` / `in{i}_valid` / `in{i}_ready` · `select` · `out_payload` / `out_valid` / `out_ready`
  （端口名与 C++ 成员名**同名同形** · 平铺）。
- **行为**：`chlib::stream_mux` 的薄包装（零算法委托）⇒ `in[i].ready == (select == i) & out_ready` ·
  `out_valid == in[select].valid` · `out_payload == in[select].payload` · 越界 ⇒ `out_valid == 0` 且全部 `in[i]_ready == 0`。
- ⚠️ **普通 select 的调用方义务**（本库是**非** safe-select Mux）：`out_valid && !out_ready` 期间
  **调用方 MUST** 保持 `select` 与**被选中上游**的 `valid` / `payload` 稳定（stall 期改 `select` 会按组合语义改选）。
- 边界：`include/ch-stream/**` 禁依赖 `axi4/` · `interconnect/` · `cpu/` · `ch-cpu/` · `ch-cache/` · `ch-dev/`
  （护栏 `scripts/verify_ch_stream_no_forbidden_dep.sh`）。

---

## 9. 相关文档

- [Component 设计指南](02-component-design.md) —— `__io` / 多层装配 / 跨层连线 / Bundle 成员接口
- [Bundle 使用模式](03-bundle-patterns.md) —— `bundle_base` / `as_master()` / `as_slave()`
- [Testbench 指南](04-testbench-guide.md) —— `.verif` 验证源、双后端
- [与 SpinalHDL 的 Stream/Flow 对比](06-spinalhdl-comparison.md) —— 逐项能力对照
- `docs/adr/ADR-091-stream-interface-gap-remediation.md` —— 接口范围与行为订正
- `docs/adr/ADR-054-*.md` / `ADR-055-*.md` / `ADR-056-*.md` / `ADR-057-*.md` /
  `ADR-064-*.md` / `ADR-065-*.md` —— ready 归属、链内闭包、demux ready、fork 同步语义、
  width adapter、arbiter 缺陷订正
- `include/chlib/AGENTS.md`、`include/chlib/stream*.h` —— 实现与接线纪律
