# ADR-087 spike 语料（可执行 · 不进构建）

**归属**：ADR-087（stream 组合式总线）的**决策证据** + change A 的 `T1.2` / `T3.1`
**性质**：**不进构建**（不入 CMake）；手工编译运行。解释器后端（除非另注）
**状态**：2026-12-08 **全部 PASS**（6 个程序 · 29 条判据）

## 一键复现

```bash
cmake --build build -j$(nproc)          # 前提：build/libcpphdl.a
bash docs/architecture/spikes/run_all.sh
# ⇒ ALL SPIKES PASS ✓（6 个程序）
```

> 编译器默认 `g++-14`；可用 `CXX=/path/to/g++ bash docs/architecture/spikes/run_all.sh` 覆盖。
> MUST 与 `build/libcpphdl.a` 的构建工具链 **ABI 一致**。

## 各个 spike 验什么

| 文件 | 对应 ADR 决策 | 判据数 | 证明 |
|---|---|---|---|
| `live_until_locked_spike.cpp` | **D2** 命令平面 live-until-locked | 6 | 空闲 0 拍等价 + stall 稳定 + 变异（全程 live_grant）必红 |
| `spike_a_packed_payload.cpp` | **D2** 多拍运输 = 打包宽 `ch_uint` | 11 | `{last,data}` 打包进 `ch_uint<9>` 走 demux→mux 原样承载；反压稳定；**bit8(last) 保住** |
| `spike_b_struct_ports.cpp` | **D3** 端口结构体 + 实例前缀 | 4 | struct-of-ports 成顶层端口；**多实例不串扰**（m0/m1 数据与握手各自正确） |
| `spike_b2_manifest.cpp` | **D3.2** manifest 解析链 | 2 | `cpp_member == m0_awaddr`（名字串去 owner 前缀），**不是** C++ 路径 `io().m0.awaddr` |
| `spike_c_route_lock_necessity.cpp` | **D2** burst route-lock 必需性 | 6 | 裸 mux 在 stall 中改 select ⇒ payload 变值（`0xA5→0x13C`）；`sel_lat` 仅 fire 更新 ⇒ 稳定 |
| `spike_d_param_port_set.cpp` | **D3.1** 端口集合随 N 变（订正） | 6 | `vector<unique_ptr<port>>` + 循环命名 ⇒ 端口名 `p_in0/1/2` 随 N；仿真 `out[i]==in[i]` |

**判别力形态**：多数 spike 用「合规 DUT vs 变异 DUT」对照（live_until_locked / spike_c），
或「有/无该构造」对照（spike_d 的 `不含 p_in3`）⇒ 不是「恒绿」判据。

## 与证据文档的关系

`docs/architecture/2026-12-07-stream-bus-compiler-spike-evidence.md` 记录的是**原始 spike**
（Spike A/B/B2/C/D，当时**未入库**）。本目录是**可执行复现**：

- `spike_a` / `spike_b` / `spike_b2` / `spike_c` / `spike_d` = 那 5 个 spike 的**源码落盘版**；
- `live_until_locked_spike` = change A 的 **P0**（D2 形态的机判自检），证据文档里没有对应项。

⚠️ 两者**判据数可能略多于**证据文档（例如 spike_a 加了「反压续拍稳定」、spike_c 加了逐拍稳定性），
因为落盘时补了变异对照 —— **以本目录的可执行结果为准**。

## 未覆盖（如实登记）

- **Verilator 后端**：全部 spike 只跑解释器后端。
- **73 位 payload**（`DATA_WIDTH=64` 的 Full W 通道）：spike_a 用 9 位验证打包机制本身，
  73 位的**产物面前置门**在 change A 的 `T3.2`（另跑 Verilator lint + 层次化）。
- **完整 AXI face**（19 字段 × 2 方向 × M 实例）：spike_d 用 1 字段 × 双向 × N 验证机制，
  完整 face 未实测（ADR §6⑨）。
