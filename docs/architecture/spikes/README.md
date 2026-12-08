# P0 spike —— live-until-locked（命令平面仲裁前进锁存）

**归属**：ADR-087 D2 的「AW / AR 命令平面」形态 · change A 的 tasks `T1.1` / `T1.2`
**状态**：**PASS**（2026-12-08）· 解释器后端（非 Verilator）
**性质**：**不进构建**（不入 CMake）—— 手工编译验证 D2 形态可用

## 这个 spike 证明什么

D2 规定命令平面（AW / AR）的选择信号 MUST 用 **live-until-locked**：

```
select = locked ? grant_lat : live_grant
```

- `live_grant` = `round_robin_selector(request, last_grant).grant`（**组合当拍仲裁**）
- `grant_lat` = 首次 `valid` 抬起那拍锁存的 `live_grant` 寄存器
- `locked` = 在途标志（`valid` 抬起置位，`fire` 后清）

它要同时满足三条约束（trilemma 的解）：

| 约束 | 判据 | 本 spike |
|---|---|---|
| **保 0 拍等价** | 空闲（未 `valid` / 未 `locked`）时用组合 `live_grant` ⇒ 不引入 +1 拍 | **C1** |
| **保 stall 稳定** | `valid && !ready` 窗口用 `grant_lat` ⇒ 另一 master 加入也改不了从口可见 payload | **C2** |
| **变异必红** | 「全程 `live_grant`」（无锁）在 stall 中会随请求集切换 payload | **C3** |

## 复现

前提：`build/libcpphdl.a` 已构建（`cmake --build build -j`）；解释器后端。

```bash
cd <repo-root>
/workspace/main/opt/bin/g++-14 -std=c++23 -O1 \
  -I include -I include/core -I include/ast -I include/abstract -I include/utils -I external/inipp \
  docs/architecture/spikes/live_until_locked_spike.cpp build/libcpphdl.a \
  -L/usr/lib/llvm-18/lib -lLLVM-18 -lpthread -ldl -o /tmp/opencode/lul_spike
/tmp/opencode/lul_spike    # 期望：RESULT: PASS · 退出码 0
```

> ⚠️ 编译器路径 `g++-14` 因机而异；若不可用，用任意支持 C++23 的 `g++` / `clang++`（需与 `build/libcpphdl.a` 的
> 构建工具链 ABI 一致）。
> ⚠️ CppHDL 建图期的 INFO 日志写 `std::cout`，spike 在 `main` 开头把它重定向到一个 sink（判据用 `std::printf`，不受影响）
> ⇒ ⇒ 输出只留判据。若要看建图日志，去掉 `main` 里的 `std::cout.rdbuf(...)` 两行即可。

## 判据（6 条 · 全绿）

| # | 判据 | 期望 |
|---|---|---|
| C1 | 空闲 0 拍：`m0_valid` 抬起后 `tick(1)`，`out_valid==1` | 1（若 +1 拍则 0） |
| C1 | 空闲 0 拍：`out_payload == m0_payload`（`0xA5`） | `0xA5` |
| C2 | stall 稳定：仍 `s_ready=0` 时 `m1` 加入，`out_payload` 仍 `==0xA5` | `0xA5`（用 `grant_lat`） |
| C2 | stall 稳定：`out_valid` 仍 `==1` | 1 |
| C3 | 变异首拍：`RawLiveGrantDut` 首拍 `out_payload==0xA5`（空闲态与合规一致） | `0xA5` |
| C3 | **判别力**：变异（全程 `live_grant`）在 stall 中跳到 `m1`（`0x13`） | `0x13` ⇒ 必红 |

**判别力自证**：合规 DUT（`LiveUntilLockedDut`）在 C2 保持 `0xA5`；变异 DUT（`RawLiveGrantDut`，`select = live_grant`）
在同样激励下跳到 `0x13` ⇒ ⇒ 两个 DUT 输出不同 ⇒ C2/C3 具备判别力（不是「恒绿」判据）。

## 未覆盖（如实登记）

- **Verilator 后端**：本 spike 只跑解释器后端；双后端要等 P2 的产物面前置门。
- **多拍 W / B / R 平面的 route-lock**：本 spike 只验**命令平面**（单拍 AW/AR 的选择稳定性）。
  W/B/R 的「握手锁存路由」是另一套机制（D2 表格），由后续批次覆盖。
- **`stream_fifo`**：一期不使用（D2）。本 spike 不涉及。
