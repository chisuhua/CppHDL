# Design: `TcmAxiSlave` 的写响应保持（D-4′ 的硬前置）

## 1. 缺陷与修法

### 1.1 缺陷（代码事实）

| # | 事实 | 位置 |
|---|---|---|
| ① | `bvalid <<= w_active & w_fire & w_last` ⇒ 组合单拍脉冲 | `include/axi4/tcm_axi_slave.h:178`（改前）|
| ② | 下一拍 `w_active` 已清零 ⇒ `bvalid` 撤销 | 同文件 `:155-156` |
| ③ | `AxiDma.bready = is_wr_resp` ⇒ `w_last` 后一拍才置起 | `include/axi4/peripherals/axi_dma.h:168` |
| ④ | ⇒ ①③ 组合 = 写死锁（DMA 等 `bvalid`，slave 已撤） | 推论 |
| ⑤ | B 通道**从未被观测**：`d_cache_sync.h:129-130` 声明但不读；`tests/test_tcm_axi_slave.cpp:146` 恒 `bready=1` 且无 `bvalid` 断言 | 同左 |

### 1.2 修法（2 处，最小改动面）

```cpp
// ① 保持寄存器：置位 = 末拍 W 被接受；清除 = 已握手；置 1 优先于清 0
ch_reg<ch_bool> b_valid{false, "b_valid"};
ch_bool b_handshake = b_valid & io().bready;
ch_bool b_set       = w_active & w_fire & io().w_last;
b_valid->next = select(b_set, ch_bool(true),
                       select(b_handshake, ch_bool(false), b_valid));

// ② 写方向单 outstanding **跨 B 握手**（否则旧 B 未取走时新 AW 会进来 ⇒ 响应丢失 + bid 中途变化）
io().aw_ready <<= !r_active & !w_active & !b_valid;

io().bvalid <<= b_valid;   // 不再是组合
```

**为什么是「寄存器形态」**：B 在末拍 W 的**下一拍**拉高 ⇒ 与 `AxiDma` 的 `bready=is_wr_resp` 相位天然对齐；
「组合脉冲 + 寄存器兜」会引入重复 B 响应（除非同拍已握手时不再置位 —— 正是 spec 警告的坑）。

## 2. 时序推演（手推，禁抄仿真输出）

设末拍 W 在拍 N 被接受（`w_fire & w_last`），`bready` 自拍 N+1 起为 1（DMA 形态）：

| 拍 | `w_active` | `b_valid` | `bvalid` | `bready` | 握手 | 备注 |
|---|---|---|---|---|---|---|
| N | 1 | 0 | 0 | 0 | — | 末拍 W 被接受 |
| N+1 | 0 | **1** | 1 | 1 | ✅ | 握手；`aw_ready` = `!b_valid` = 0 |
| N+2 | 0 | 0 | 0 | 1 | — | 撤销；`aw_ready` 恢复 1 |

`bready` 保持 0 的情形：N+1..N+K 均 `bvalid=1` 且 `aw_ready=0`；`bready` 拉高那拍握手，下一拍撤销。

## 3. 判据 ↔ 验收映射

| 判据 | 实现 | 验收 |
|---|---|---|
| 保持 | `b_valid` 寄存器 | AC1 |
| 恰好一个 B | `b_valid` 单比特 + 握手清除 | AC2 |
| 单 outstanding 跨 B | `aw_ready` 的 `!b_valid` | AC3 |
| `bid` 稳定 | `w_id_reg` 在 B 保持期内不再被 AW 覆盖（因 AW 被门控） | AC3 |
| DMA 相位 | 见 §2 表 | AC5 |
| 判别力 | 变异 ①/② | AC9 |

## 4. 影响面与已知边界

- **端口面零变化**；**读侧零改动**（`r_pending` 已是保持形态）。
- **mini 线 D 路径**：`!b_valid` 门控使下一笔 AW 的接受窗口**后移 1 拍** ⇒ `store_cycles`（金丝雀）**可能**漂移；
  AC11② 规定：漂移 ⇒ **停批交用户裁**，**MUST NOT** 重基线掩盖。
- ⚠️ **`TcmAxiSlave` 无 `rst_n`** ⇒ 保持态只能由框架 `default_reset` 清除（`w_active`/`r_active` 同样，属既有边界）
  ⇒ 登记为 **C-B3 的前置缺口**（ADR-084 §2.2 要求「与下游 slave 同窗口复位」）。
- ⚠️ **`d_cache_sync.h:314` 的恒 `bready=1` 保留**（合法消费方）；修好后它**依然看不见**该缺陷 ⇒
  判别力由本 change 的用例与护栏承担，**不得**声称「所有消费方都被覆盖」。

## 5. 变异实测（AC9 · 逐条登记）

| # | 变异 | 期望 | 实测 |
|---|---|---|---|
| M-a | `io().bvalid <<= w_active & w_fire & io().w_last;`（恢复组合写法）| AC1/AC2 红 | ✅ 红（2 test case failed · 18/20 断言过）|
| M-b | `io().aw_ready <<= !r_active & !w_active;`（去掉 `!b_valid`）| AC3 红 | ✅ 红（2 test case failed · 20/22 断言过）|
| 还原 | 两份改动复原 ⇒ 重建 | 全绿 | ✅ 44 断言全过 |
