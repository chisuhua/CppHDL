# IP 模块文档（设计 + 使用）

> **定位**：按 **IP 模块** 组织的设计与使用文档 —— 面向「想读懂某个 IP 内部怎么工作」
> 和「想把它集成进 SoC / 在软件里驱动它」的读者。
>
> **权威分层**（本目录不复制规范正文，防漂移）：
> - **行为契约** = `openspec/specs/**`（capability spec，含本目录每篇文档的「参考」节）
> - **决策与取舍** = `docs/adr/**`（ADR）
> - **实现细节 / 端口表 / 寄存器表** = `include/<库>/AGENTS.md`（如
>   [`include/ch-dev/AGENTS.md`](../../include/ch-dev/AGENTS.md)）
> - **本目录** = 把上面三处串起来的**讲解与集成指南**（带结构图 / 时序 / 接线骨架 / 软件流程）

---

## 索引

| IP | 所在库 | 文档 | 状态 |
|---|---|---|---|
| `ChDma`（双面 canonical DMA IP · ADR-107） | `include/ch-dev/peripherals/ch_dma.h` | [ch-dev/ch-dma.md](ch-dev/ch-dma.md) | 现行（2027-01 归档） |
| `ChGpio`（GPIO · ADR-106） | `include/ch-dev/peripherals/ch_gpio.h` | [ch-dev/ch-gpio.md](ch-dev/ch-gpio.md) | 现行（2027-01 归档） |
| `ChUart`（UART 8N1 · ADR-106） | `include/ch-dev/peripherals/ch_uart.h` | [ch-dev/ch-uart.md](ch-dev/ch-uart.md) | 现行（2027-01 归档） |
| `ChTimer`（Timer · ADR-106） | `include/ch-dev/peripherals/ch_timer.h` | [ch-dev/ch-timer.md](ch-dev/ch-timer.md) | 现行（2027-01 归档） |
| `ChPwm`（4 通道 PWM · ADR-106） | `include/ch-dev/peripherals/ch_pwm.h` | [ch-dev/ch-pwm.md](ch-dev/ch-pwm.md) | 现行（2027-01 归档） |
| `ChI2c`（I2C · ADR-106 · 路线 A） | `include/ch-dev/peripherals/ch_i2c.h` | [ch-dev/ch-i2c.md](ch-dev/ch-i2c.md) | 现行（2027-01 归档）⚠ 串行引擎未工作 |
| `ChSpi`（SPI Mode 0 · ADR-106） | `include/ch-dev/peripherals/ch_spi.h` | [ch-dev/ch-spi.md](ch-dev/ch-spi.md) | 现行（2027-01 归档） |

> 6 个外设 IP 的**共同协议面**（`ChDevSlaveCore`：请求合法性 / 错误分层 / `wstrb` 字节道 /
> 读快照 / 写提交时点）见 [`include/ch-dev/AGENTS.md`](../../include/ch-dev/AGENTS.md) 的
> 「请求支持集」「寄存器访问属性 / 副作用时点」两节；每篇 IP 文档的 §2 / §3 只列该 IP 的增量。

---

## 编写约定（新增一篇 IP 文档）

- **落点**：`docs/ip/<库>/<组件名小写短横>.md`（例：`docs/ip/ch-dev/ch-dma.md`），并在上表登记一行。
- **固定结构**（与 `ch-dma.md` 对齐）：
  1. **定位与边界** —— 一句话是什么 / 不是什么
  2. **接口面** —— 模板参数与编译期守卫、端口封闭清单
  3. **寄存器表**（MMIO 设备）—— 偏移 / 属性 / 读写语义 / 副作用时点
  4. **内部设计** —— 结构图、FSM / 数据通路、计数与地址公式、错误与复位
  5. **SoC 集成** —— 拓扑与接线骨架（含共享约束）、实例化要点
  6. **软件使用流程** —— 寄存器操作顺序 / 状态判定 / 中断
  7. **限制与已知 delta**
  8. **验证与参考** —— 测试 / 护栏 / spec / ADR / design 链接
- **引用纪律**：链到 ADR / spec / `AGENTS.md` 的权威（不复制其正文）；本目录属 L1 活文档，
  由 `scripts/verify_docs_links.sh` 校验死链、`file:line` 与机器本机绝对路径（禁令口径见
  [DOCUMENT-ARCHITECTURE.md §9.4](../DOCUMENT-ARCHITECTURE.md)）。
