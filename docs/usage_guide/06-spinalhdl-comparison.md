# CppHDL 与 SpinalHDL Stream/Flow 使用对比

## 概述

CppHDL 和 SpinalHDL 都是用于硬件设计的高级抽象，但它们在设计哲学、实现方式和使用场景上存在一些差异。本文将对两者在Stream/Flow方面的实现和使用进行详细比较。

## 1. 基本概念对比

### SpinalHDL Stream

- **定义**：Stream 是一个用于承载有效负载的简单握手协议，基于 valid/ready 握手机制
- **实现**：内置类型，通过 `Stream(DataType)` 创建
- **示例**：
```scala
val io = new Bundle {
  val streamIn = slave Stream(UInt(8 bits))
  val streamOut = master Stream(UInt(8 bits))
}
```

### SpinalHDL Flow

- **定义**：Flow 类似于 Stream，但没有 ready 信号，不支持反压
- **实现**：内置类型，通过 `Flow(DataType)` 创建
- **示例**：
```scala
val io = new Bundle {
  val flowIn = slave Flow(UInt(8 bits))
  val flowOut = master Flow(UInt(8 bits))
}
```

### CppHDL Stream/Flow (新添加)

- **定义**：CppHDL 提供了与 SpinalHDL 类似的 Stream 和 Flow 类型
- **实现**：通过 `Stream<T>` 和 `Flow<T>` 模板类定义
- **示例**：
```cpp
#include "chlib/stream.h"

// Stream (带反压)
Stream<ch_uint<8>> stream_io("my_stream");
stream_io.as_master();  // 作为主设备

// Flow (无反压)
Flow<ch_uint<8>> flow_io("my_flow");
flow_io.as_slave();     // 作为从设备
```

## 2. 信号组成对比

### SpinalHDL Stream

- **信号组成**：
  - `payload: T`：传输的数据
  - `valid: Bool`：数据有效信号（由 master 驱动）
  - `ready: Bool`：接收就绪信号（由 slave 驱动）
- **方向控制**：通过 `master`/`slave` 关键字指定方向
- **传输条件**：valid 和 ready 同时为高时完成传输

### SpinalHDL Flow

- **信号组成**：
  - `payload: T`：传输的数据
  - `valid: Bool`：数据有效信号（由 master 驱动）
- **无反压**：没有 ready 信号，不能反压
- **传输**：valid 为高时传输数据

### CppHDL Stream/Flow

- **Stream**：包含 payload、valid、ready 三个信号（与 SpinalHDL Stream 类似）
- **Flow**：包含 payload、valid 两个信号（与 SpinalHDL Flow 类似）
- **方向控制**：通过 `as_master()` 和 `as_slave()` 方法控制信号方向
- **命名**：支持 `set_name_prefix()` 批量命名

## 3. 方向控制机制

### SpinalHDL Stream/Flow

```scala
val io = new Bundle {
  val streamIn = slave Stream(UInt(8 bits))   // 等价于 CppHDL 的 as_slave()
  val streamOut = master Stream(UInt(8 bits)) // 等价于 CppHDL 的 as_master()
}
```

### CppHDL Stream/Flow

```cpp
void as_master() override {
    this->make_output(payload, valid);  // Master 输出数据和有效信号
    this->make_input(ready);            // Master 接收就绪信号 (仅 Stream)
}

void as_slave() override {
    this->make_input(payload, valid);   // Slave 接收数据和有效信号
    this->make_output(ready);           // Slave 输出就绪信号 (仅 Stream)
}
```

## 4. 使用场景对比

### SpinalHDL Stream/Flow

- **适用场景**：数据流处理、流水线设计
- **工具丰富**：大量内置工具（FIFO、仲裁器、连接器、分叉器等）
- **流水线优化**：内置流水线阶段支持
- **跨时钟域**：StreamCCByToggle、StreamFifoCC 等跨时钟域工具

### CppHDL Stream/Flow

- **适用场景**：数据流处理、流水线设计（与 SpinalHDL 类似）
- **工具丰富**：大量内置工具（FIFO、仲裁器、连接器、分叉器等）
- **流水线优化**：可配合其他组件实现流水线设计
- **标准化接口**：提供与 SpinalHDL 类似的标准化接口
- **类型安全**：保持 C++ 的类型安全特性

## 5. 实用工具对比

### SpinalHDL Stream 工具

- **StreamFifo**：带反压的 FIFO 缓冲
- **StreamArbiter**：多路 Stream 仲裁
- **StreamJoin**：等待所有输入 Stream 有效后传输
- **StreamFork**：将输入 Stream 克隆到多个输出
- **StreamMux/Demux**：Stream 多路选择器/解复用器
- **StreamWidthAdapter**：位宽适配器
- **StreamTransactionExtender / StreamTransactionCounter**：事务展长 / 计数

### CppHDL Stream 工具（现行 API，2026-12-16 / ADR-091）

> ⚠️ 现行实现为**自由函数**（`include/chlib/stream.h` / `stream_pipeline.h` /
> `stream_arbiter.h` / `stream_width_adapter.h` / `stream_transaction.h`），
> 通过 `#include "chlib.h"`（或对应子头）使用；`ch_stream<T>` 成员别名/方法见下。
> ⚠️ `chlib.h` 同时声明 `ch::chlib`（assert / simulator_trace 等）与顶层 `::chlib`
> ⇒ 使用下面的组件示例时 MUST 写 `using namespace ::chlib;`（否则 `chlib` 二义）。
> 所有组合子均为**形态 E**（默认恒就绪 + 消费端 `<<=` 覆盖），调用方
> `input_stream.as_master()` 建立字段节点（组合子负责驱动上游 `ready`）。

| 能力 | CppHDL 符号 |
|---|---|
| 握手查询 | `ch_stream::fire()` / `isStall()` / `isFree()` · `ch_stream::queue<DEPTH>()` |
| FIFO | `stream_fifo<T, DEPTH>(in, flush=0)` · `stream_queue<T, DEPTH>(...)`（任意 `DEPTH>=1`）· `stream_fifo_connect_ready` / `stream_queue_connect_ready` |
| 流水线 | `stream_m2s_pipe` · `stream_s2m_pipe`（含 1 深度 skid）· `stream_half_pipe` |
| 分叉 / 汇合 | `stream_fork<T,N>(in, synchronous=true)`（`false` = 异步，每输出独立消费）· `stream_join<T,N>` · `stream_join_combine<OutBundle>(tuple)` |
| 路由 | `stream_mux<N,T>(ins, select)` · `stream_demux<T,N>(in, select)` · `stream_mux_with_select` / `stream_demux_with_select`（Stream select 的安全变体） |
| 仲裁 | `stream_arbiter_priority`（高索引优先）· `stream_arbiter_round_robin` · `stream_arbiter_lock` · `stream_arbiter_lower_first` · `stream_arbiter_sequential_order` · 参数化 `stream_arbiter_engine<T,N,POLICY,LOCK>` |
| 位宽转换 | `stream_narrow_to_wide<Wide,Narrow,ORDER,PADDING>` · `stream_wide_to_narrow<...>` · `stream_width_adapter<Out,In,ORDER,PADDING>` |
| payload 变换 | `stream_translate_with` · `stream_map` · `stream_transpose` · `stream_combine_with` · `stream_throw_when` / `take_when` / `halt_when` / `continue_when` |
| 事务控制 | `stream_transaction_extender`（展长 `count+1` 笔）· `stream_transaction_counter`（目标事件计数） |
| Bundle payload | `stream_fifo`/`queue`/pipe/mux/demux/fork/join/join_combine/arbiter 均支持 Bundle（`bundle_base` + `CH_BUNDLE_FIELDS_T`） |

### Flow ↔ Stream 转换（现行 API）

`ch_flow<T>` 只有 `payload` + `valid`，**不承载反压语义**；需要接入 Stream 链路时用显式转换：

```cpp
ch_flow<ch_uint<8>> flow;
flow.payload <<= io().din;
flow.valid   <<= io().din_valid;

// 1) 推荐：显式给出下游 ready（保留反压语义）
ch_stream<ch_uint<8>> st = flow.toStream(io().downstream_ready);

// 2) 便捷重载：ready 恒置 1 —— 仅下游永不反压时可用（会丢弃反压）
ch_stream<ch_uint<8>> st_always = flow.toStream();

// 3) Stream → Flow：只取 payload / valid，ready 被丢弃
ch_flow<ch_uint<8>> fl = ch_flow<ch_uint<8>>::fromStream(st);
```

- `toStream(ready)` / `fromStream(...)` 的 payload、valid 与源对象**共享节点**（零额外逻辑）。
- 无参 `toStream()` 的 `ready` 恒为 1 ⇒ `fire() ≡ valid`；下游若可能停等 MUST 用 `toStream(ready)`。
- Flow 组合子库（FIFO/mux/join 等）与 CDC 仍不提供：本仓 ADR-091 D2 限 Stream，Flow 另案。

### 明确不做 / 暂缓（ADR-091 D2 + 既有 ADR）

- **CDC**（`StreamFifoCC` / `StreamCCByToggle` / `FlowCCByToggle`）：**不做** ——
  ADR-008 D2 单时钟域约束（Async FIFO 保持注释状态，不提供伪 CDC）。
- **fragmentLock**：**不做**（依赖 `Stream[Fragment]`；ADR-087 残留④⑦ 不引入）。
- **StreamDispatcherSequencial**：**不做** —— 上游 SpinalHDL 已标
  `@deprecated Do not use`；替代组合范式见 §8.5。
- **StreamFifoLowLatency**、FIFO 配置项（`withAsyncRead`/`withBypass`/`forFMax`/`useVec`/
  `initPayload`）、仿真辅助类（Monitor/Driver/ReadyRandomizer/Scoreboard）：暂缓/另案。
- **Flow** 工具函数：本 ADR 限 Stream，Flow 另案（Flow ↔ Stream 转换
  `toStream(ready)` / `toStream()` / `fromStream()` 已补，见上一节；Flow 组合子库仍暂缓）。

## 6. 传输语义对比

### SpinalHDL Stream

- **严格语义**：
  - valid 为高后，只有在 ready 为高时才完成传输
  - 传输完成后，valid 只能在下一个周期变为低
  - ready 可以随时改变
  - valid 不能与 ready 之间有组合逻辑环路

### CppHDL Stream/Flow

- **Stream 语义**：valid/ready 握手协议，支持反压
- **Flow 语义**：仅 valid 信号，无反压
- **标准化**：与 SpinalHDL 类似的传输语义

## 7. 跨时钟域处理

### SpinalHDL Stream/Flow

- **StreamCCByToggle**：基于切换的跨时钟域 Stream
- **StreamFifoCC**：双时钟域 FIFO
- **FlowCCByToggle**：基于切换的跨时钟域 Flow（无反压）

### CppHDL Stream/Flow

- 当前版本需要手动实现跨时钟域逻辑
- 可以结合现有的时钟域组件实现

## 8. SpinalHDL Stream/Flow 用法示例与 CppHDL 对应实现

> 以下 CppHDL 示例均为**现行可编译 API**（2026-12-16 / ADR-091）：
> `stream_*` 自由函数不接收 `clk`/`rst`（时钟由 `context` 提供），
> 示例仅展示组件组合本体。

### 8.1 Stream FIFO 使用示例

#### SpinalHDL 实现

```scala
class StreamFifoExample extends Component {
  val io = new Bundle {
    val push = slave Stream(UInt(8 bits))
    val pop = master Stream(UInt(8 bits))
  }

  val fifo = StreamFifo(UInt(8 bits), depth = 16)
  fifo.io.push << io.push
  io.pop << fifo.io.pop
}
```

#### CppHDL 对应实现

```cpp
#include "chlib.h"
using namespace ch;
using namespace ch::core;
using namespace ::chlib;

template <unsigned DATA_WIDTH>
struct StreamFifoExample {
    StreamFifoResult<ch_uint<DATA_WIDTH>, 16> process(
        ch_stream<ch_uint<DATA_WIDTH>> input_stream) {
        // 任意 DEPTH >= 1（含非 2 次幂；DEPTH=1 容量=1）
        auto fifo = stream_fifo<ch_uint<DATA_WIDTH>, 16>(input_stream);
        // 可选：消费端 ready 覆盖默认恒就绪（形态 E）
        // stream_fifo_connect_ready(fifo, consumer_ready);
        return fifo; // .push_stream / .pop_stream / .occupancy / .full / .empty
    }
};
```

> 需要 flush 时用显式 `stream_fifo<T, DEPTH>(input_stream, flush)`；
> `StreamBuilder::queue<DEPTH>()` 不新增 flush 句柄。

### 8.2 Stream Fork 使用示例

#### SpinalHDL 实现

```scala
class StreamForkExample extends Component {
  val io = new Bundle {
    val input = slave Stream(UInt(8 bits))
    val output1 = master Stream(UInt(8 bits))
    val output2 = master Stream(UInt(8 bits))
  }

  val (out1, out2) = StreamFork2(io.input, synchronous = false)
  io.output1 << out1
  io.output2 << out2
}
```

#### CppHDL 对应实现

```cpp
#include "chlib.h"
using namespace ch;
using namespace ch::core;
using namespace ::chlib;

template <unsigned DATA_WIDTH>
struct StreamForkExample {
    StreamForkResult<ch_uint<DATA_WIDTH>, 2> process(
        ch_stream<ch_uint<DATA_WIDTH>> input_stream) {
        input_stream.as_master(); // 组合子驱动 input.ready
        // synchronous = true：全部输出 ready 才推进（广播）
        // synchronous = false：异步，每输出独立消费（ADR-091 D3.6）
        return stream_fork<ch_uint<DATA_WIDTH>, 2>(input_stream, false);
    }
};
```

### 8.3 Stream Join 使用示例

#### SpinalHDL 实现

```scala
class StreamJoinExample extends Component {
  val io = new Bundle {
    val streamA = slave Stream(UInt(8 bits))
    val streamB = slave Stream(UInt(8 bits))
    val output = master Stream(UInt(16 bits))
  }

  val joinedStream = StreamJoin(io.streamA, io.streamB)
  io.output << joinedStream.translateWith(io.streamA.payload ## io.streamB.payload)
}
```

#### CppHDL 对应实现

```cpp
#include "chlib.h"
using namespace ch;
using namespace ch::core;
using namespace ::chlib;

// 输出 Bundle（bundle_base + CH_BUNDLE_FIELDS_T）：字段顺序 = 输入顺序（低位先）
struct JoinOut : public ch::core::bundle_base<JoinOut> {
    using Self = JoinOut;
    ch_uint<8> a;
    ch_uint<8> b;
    CH_BUNDLE_FIELDS_T(a, b)
};

void join_example(ch_stream<ch_uint<8>> s0, ch_stream<ch_uint<8>> s1) {
    s0.as_master();
    s1.as_master();
    // 异构 / 拼接：输出为 Bundle（ADR-091 D2#19）
    auto joined = stream_join_combine<JoinOut>(std::make_tuple(s0, s1));
    (void)joined;
    // 同型 N 路 join（输出 payload 取第一路）：
    // stream_join<ch_uint<8>, 2>(std::array<ch_stream<ch_uint<8>>, 2>{s0, s1});
}
```

### 8.4 Stream Arbitration 使用示例

#### SpinalHDL 实现

```scala
class StreamArbiterExample extends Component {
  val io = new Bundle {
    val inputs = Vec(slave Stream(UInt(8 bits)), 4)
    val output = master Stream(UInt(8 bits))
  }

  val arbiter = StreamArbiterFactory.roundRobin.onVec(io.inputs)
  io.output << arbiter
}
```

#### CppHDL 对应实现

```cpp
#include "chlib.h"
using namespace ch;
using namespace ch::core;
using namespace ::chlib;

template <unsigned DATA_WIDTH>
struct StreamArbiterExample {
    StreamArbiterResult<ch_uint<DATA_WIDTH>, 4> process(
        std::array<ch_stream<ch_uint<DATA_WIDTH>>, 4> input_streams) {
        for (auto &s : input_streams) s.as_master(); // 驱动入参 ready 的前置条件
        // 轮转（无锁）
        auto arb = stream_arbiter_round_robin<ch_uint<DATA_WIDTH>, 4>(input_streams);
        // 其它策略：
        //   stream_arbiter_priority<...>(inputs)        // 高索引优先
        //   stream_arbiter_lock<...>(inputs)            // 固定优先级 + 事务锁
        //   stream_arbiter_lower_first<...>(inputs)     // 低索引优先
        //   stream_arbiter_sequential_order<...>(inputs)// 严格顺序（固有事务锁）
        return arb;
    }
};
```

### 8.5 StreamDispatcherSequencial 的替代组合范式

SpinalHDL 的 `StreamDispatcherSequencial` 已被上游标为 `@deprecated Do not use`，
CppHDL **不提供**该组件。等价功能用 `stream_demux`（按 select 路由）+ 计数/事务计数
（`stream_transaction_counter`）组合：

```cpp
#include "chlib.h"
using namespace ch;
using namespace ch::core;
using namespace ::chlib;

// 每笔输入事务路由到 select 指定的输出，用 target_fire 计数到 count+1 笔后完成
template <typename T, unsigned N>
struct DispatcherLike {
    StreamDemuxResult<T, N> demux_result;
    StreamTransactionCounterResult<8> counter_result;
};

template <typename T, unsigned N>
DispatcherLike<T, N> dispatcher_like(
    ch_stream<T> input_stream,
    ch_uint<compute_idx_width(N)> select,
    ch_bool trigger_fire, ch_bool target_fire, ch_uint<8> count) {
    input_stream.as_master();
    DispatcherLike<T, N> r;
    r.demux_result = stream_demux<T, N>(input_stream, select);
    r.counter_result = stream_transaction_counter<8>(trigger_fire, target_fire, count);
    return r;
}
```

## 9. 优势与劣势

### CppHDL Stream/Flow 优势

- 与 SpinalHDL 类似的标准化接口
- 丰富的数据流处理工具
- 保持 C++ 类型安全
- 与现有 CppHDL 生态兼容
- 更高的性能和定制能力

### CppHDL Stream/Flow 劣势

- 跨时钟域工具相对较少
- 某些高级功能需要手动实现

### SpinalHDL Stream/Flow 优势

- 丰富的工具链：FIFO、仲裁器、适配器等
- 严格的传输语义：避免常见错误
- 内置跨时钟域支持
- 流水线优化支持
- 专门的IDE支持

### SpinalHDL Stream/Flow 劣势

- 固定的信号模式（Stream 是 valid/ready，Flow 是 valid）
- Scala 语言学习成本
- 框架限制较多

## 10. 总结

CppHDL 现在提供了与 SpinalHDL 类似的 Stream/Flow 抽象，使用户可以：

- 使用标准化的 Stream 和 Flow 接口
- 利用丰富的数据流处理工具
- 保持 C++ 的类型安全和性能优势
- 与现有的 CppHDL 生态系统无缝集成

这些改进使 CppHDL 用户能够以类似 SpinalHDL 的方式使用 Stream/Flow 抽象，同时保持 CppHDL 原有的灵活性和类型安全性。选择哪种框架取决于具体的设计需求、团队熟悉度和项目复杂度。