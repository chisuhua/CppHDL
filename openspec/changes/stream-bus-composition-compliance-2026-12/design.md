# Design: stream-bus-composition-compliance-2026-12

> 本 change 实现既有契约（主 spec `:378`/`:214`、ADR-087 不变量 #5 #7），不新增架构。以下记实现口径与判别力。

## 1. ERR/DECERR（per-master · `len` 计数 · 单一实现）

**状态**（per master `i`）：

| 状态 | 写侧 | 读侧 |
|---|---|---|
| busy/valid | `err_w_busy[i]`, `err_w_valid[i]` | `err_r_*[i]` |
| 剩余拍 | `err_w_remaining[i]`（初始化 `awlen+1`） | `err_r_remaining[i]`（初始化 `arlen+1`） |
| ID 回显 | `err_w_id[i]`（= `awid`） | `err_r_id[i]` |

**为什么 per-master（不得抄 golden 全局单例）**：golden `AxiInterconnect4x4` 的 `err_w_can_accept = !err_w_busy & !err_w_valid`
（`:374-375`）门控**所有**未映射 master ⇒ 一个 master 不撤 `bready` 会让其它 master 的未映射访问**永久被拒** ⇒ 对它们等价 `:378` 失守。
新引擎 MUST per-master ⇒ 才有 AC5 隔离性。

**拍数 = `awlen`/`arlen` 计数器**（非 `wlast`）：与 golden 同口径；`LiteAdapter` 把 `len` 恒置 0 ⇒ 写/读天然 1 拍，
⇒ **单一实现**同时服务 Full 与 Lite（不需要两套 DECERR 实现，避免 V8 独立性判据互相牵制）。`wlast` 早到/缺失不改拍数。

**路由锁存（防静默数据损坏）**：AW 在未映射地址握手后记 `err_w` 靶；随后 W beat 全由 ERR 路径收取，
**即便 master 改了 `awaddr`**。否则 W 会被当已映射转发给真实 slave（spec `:126-131` 的 ERR 版）。

**释放/轮转**：ERR 写完成（`bready` 握手）才清 `act`、推进指针；ERR 读在末拍 `rlast` 握手完成才清。与 `:126-131` 锁存路由同纪律。

**`bvalid` 抬起拍**：按寄存器语义 = **末 W beat 握手之后一拍**（手推逐拍表钉死，禁抄仿真）。

## 2. 复位（wrapper 根级 `rst_n` + `build` 默认参数）

- 引擎**不是组件**（ADR-087 D5）⇒ 不存在「引擎暴露 rst_n 端口」。唯一形态 = 宿主 wrapper 的
  `__io(... ch_in<ch_bool> rst_n{"rst_n"}; ...)`（V6：位置/不参与前缀），`EngineMS::build(m, s, desc, ch_bool rst_n = ch_bool(true))`。
- 引擎内部把 `act/route/ptr/err_*` 寄存器的复位并入 `rst_n`（`rst` 作用同窗口）。
- **默认参数 `true`** ⇒ 12 既有 fixture **零改动**（它们不传 rst_n ⇒ 恒释放态）。

## 3. 护栏（P0 形态门已过）

- 实测：`input_port_registry.py R2` 扫 `include/**/*.h`、花括号栈把 `__io(... rst_n{"rst_n"})` 归属到 **wrapper 类** ⇒
  未登记即红（探针 `P0GateProbe` 验证）。⇒ 交付 wrapper 登记 `{Wrapper}.rst_n` + R3 判别性用例（实例化 + 驱动 rst_n）。
- `verify_rst_n_wiring.sh` R2 只认 `ch_module` + `rst_n <<=` ⇒ wrapper 形态若走 `__io` 根级需登记后由 R1/R3（仿真驱动）覆盖。
- ⚠ 若交付 wrapper 落 `examples/`/`tests/`（R2 不扫 `examples/`）⇒ 在本文登记「覆盖缺口」，不假装有护栏。

## 4. 已映射零扰动 + s2 重写（判据诚实口径）

- V16（Full vs 4×4）/ V1a（Lite vs crossbar）**只跑 mapped**：加 ERR 后必须**原样复跑逐拍全绿**（AC10）。
- `tests/fixtures/full_ic_skeleton/s2_route_1x2.cpp`：`:73-76` 在未映射 `0x5000` 打一拍（`awvalid` 保持到 `:89`），
  ERR 落地后该 AW **真握手** ⇒ `act=1` 进入 ERR 写，而 `wvalid` 从未抬起 ⇒ `act` 永不清 ⇒ `:82`（awready 反查）/`:94-97`（B 反查）必红。
  ⇒ MUST 重写：未映射探针先 `awvalid=0`，或改成完整 ERR 事务并重写期望。
- 其余切片安全：L2/L3 只断言「无从口收到」（加 ERR 不变）。

## 5. AC ↔ V 编号映射

| AC | 覆盖旧编号 |
|---|---|
| AC1 ERR 写 | V11 |
| AC2 ERR 读 / AC3 Lite | V3 |
| AC9 复位 | V17 |
| V1b / V1b′ | **移出**（improvement §2.3/§5 backlog · 复用 `Axi4Slave` 再做） |

## 6. 双后端（判别力边界）

ERR/复位属**同源**缺陷 ⇒ 双后端 parity **结构性失明**（根 AGENTS.md ANTI-PATTERNS）。正确性证据 = **手推逐拍表 + golden
单请求者 mapped 对照 + 枚举变异**三件套；AC 里明写「双后端不构成 ERR 正确性证据」。
