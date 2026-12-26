# fabric-assembly-layer Design

> 权威：ADR-101（D1/D3/D4/D5/D6/D7 · V1–V10）· 本 change `proposal.md` A1–A11 ·
> `.rddf/improvements/fabric-assembly-layer.md`。本文档是 V6 证据固定落点（`## V6 证据表`）与必枚举钉死项的唯一载体。

## 1. per-profile 抽象（可判形态）

装配骨架 `include/interconnect/fabric/fabric_assembly.h` 按 **profile 槽位**参数化：

- 槽位三件：`Ports`（端口结构体，提供 `__io` 面）/ `Adapter`（L2 适配器 trait 点，`master_in` / `master_out` /
  `slave_in` / `slave_out` 及其 `WSkid` / `bad_*`）/ `Map`（窗口表）。
- 骨架头对 **MemMapped 专属端口字段名 0 直接引用**（不出现 `m0_awaddr` / `s0_rdata` 这类字段名）。
- **首批实施仅 MemMapped**（`PacketChannel` 接入点只记录，不建占位文件 / 空 Trait / 空模板参数，ADR-093 D4）。

`PacketChannel` 接入点（仅记载，不实现）：下一批次提供 `PacketChannel` profile 的 `Ports` / `Adapter` / `Map`
三槽位实例化，复用同一装配骨架；批次前置 = 本批 MemMapped 的 V6 绿（ADR-101 V10）。

## 2. 公开组件与端口面

```cpp
template <unsigned M, unsigned S, unsigned AW, unsigned IDW, unsigned DW, unsigned SW,
          typename Map, typename Adapter>
class MemMappedFabric : public ch::Component;

template <unsigned M, unsigned S, unsigned AW, unsigned IDW, unsigned DW, unsigned SW, typename Adapter>
struct FabricMemMappedPorts;   // 端口结构体：m{i}_* / s{i}_* 扁平具名
```

- `static_assert(M >= 1 && S >= 1)`。
- `__io(ch_in<ch_bool> rst_n{"rst_n"}; FabricMemMappedPorts<...> ports;)`。
- 两几何实参（钉死）：
  - Lite 2×2 = `MemMappedFabric<2,2,32,1,32,4,FabricLite2x2Map,Axi4LiteAdapter<32,32,4>>`
  - Full 4×4 = `MemMappedFabric<4,4,32,4,32,4,FabricFull4x4Map,Axi4FullAdapter<32,4,32,4>>`

### 2.1 端口名对照表

- master 侧：`m{i}_<字段>`（`i ∈ [0, M)`），字段集 = `Adapter::MP`（Lite：`awaddr/awsize/awprot/awvalid/awready/wdata/
  wstrb/wvalid/wready/bresp/bvalid/bready/araddr/arsize/arprot/arvalid/arready/rdata/rresp/rvalid/rready`；
  Full 另含 `awid/awlen/awburst/wlast/bid/arid/arlen/arburst/rid/rlast` 等，无 `wid`）。
- slave 侧：`s{j}_<字段>`（`j ∈ [0, S)`），字段集 = `Adapter::SP`。
- 根级：`rst_n`（1 位，低有效）。
- 端口名前缀由 `FabricMemMappedPorts` 构造时生成（`"m" + i + "_"` / `"s" + j + "_"`）；无 `unnamed_*` 端口。

### 2.2 窗口表（钉死）

```cpp
struct FabricLite2x2Map {
    static constexpr WindowDesc windows[2] = {
        {0x0000'0000ull, 0x8000'0000ull},
        {0x8000'0000ull, 0x8000'0000ull},
    };
};
struct FabricFull4x4Map {
    static constexpr WindowDesc windows[4] = {
        {0x0000'0000ull, 0x4000'0000ull},
        {0x4000'0000ull, 0x4000'0000ull},
        {0x8000'0000ull, 0x4000'0000ull},
        {0xC000'0000ull, 0x4000'0000ull},
    };
};
```

（与 legacy `AxiLiteDefaultMatrixMap` / `AxiDefaultInterconnectMap` 的窗口逐位一致；`WindowTable<Map,S,AW>`
静态守卫两两不重叠 + 合法 + 落在地址域内。）

## 3. 公共可等价子集（V6①）

**子集定义**（两几何适用；逐拍 + 载荷精确 vs legacy golden）：

- **单请求者**：同一时刻只有一个 master 在途；一次事务完成（收到 B 或 R 末拍）后再发下一笔。
- **无 `prot`**：`awprot`/`arprot` 不进比对（差异行，见 §5）。
- **无 `wid`**：Full 新层无 `wid`（差异行）；legacy 侧 `wid` tie 0 且不进比对。
- **`len ≤ 15`**（Full）：4-bit ↔ 8-bit 映射（新层 8-bit，legacy 4-bit；测试值都在 0..15）。
- **`burst ∈ {INCR, FIXED}`**；`size == log2(DW/8)`（= 2 for DW=32）；无 WRAP。
- **无 W-before-AW**：写事务的 `awvalid` 与 `wvalid` **同拍**拉起（同时保持到各自握手）；不单独先发 W。
- **写事务只比单拍**（`len == 0`）：`W skid`（fabric）与 legacy 的组合转发在**多拍 W 吞吐**上不同（差异行见 §5），
  多拍写走事务级 scoreboard（§6.3）；**读事务所有 `len ∈ [0,15]` 均在子集内**（逐拍一致，已实测）。
- **读/写分开**：单请求者一次一方向事务。
- **观测信号集**（逐拍比对；`m*_wready` 除外 —— 见 §5 差异行）：
  - Lite 2×2：`s{j}_awaddr` / `s{j}_awvalid` / `s{j}_awready` / `s{j}_wdata` / `s{j}_wstrb` / `s{j}_wvalid` /
    `s{j}_wready` / `s{j}_bready` / `s{j}_araddr` / `s{j}_arvalid` / `s{j}_arready` / `s{j}_rready` +
    master 侧 `m{i}_awvalid` / `m{i}_awaddr` / `m{i}_awready` / `m{i}_bvalid` / `m{i}_bresp` /
    `m{i}_arvalid` / `m{i}_araddr` / `m{i}_arready` / `m{i}_rvalid` / `m{i}_rdata` / `m{i}_rresp`。
    （`awsize/arsize` 与 `awprot/arprot` 不进逐拍比对：前者 legacy 侧无、后者为差异行。）
  - Full 4×4：上述对应字段 + `id`（`awid/arid/bid/rid`）+ `awlen/arlen`（截断 4 bit 比对）+
    `awburst/arburst` + `wlast` + `rlast`。（`wid` 不进比对；`awprot/arprot` 不进比对。）
- **采样拍点**：每个 `tick()` 之前（施加本轮输入后 `eval_combinational()` 之后）读端口值；两侧背靠背同拍施加相同激励序列。
- **payload 仅在 `valid=1` 时采样**：无效拍 payload 不进逐拍比对（legacy 在 active 期镜像/转发，fabric 核心对响应/数据面无效拍归零、
  请求地址面保留最近请求 ⇒ 见 §5 差异行）；fabric 自身另配「无效拍 payload 归零」断言（`rd_beat_*` / `wr_resp_*` / `wr_beat_data`）。
- **比对窗口起止事件**：起 = `rst_n` 释放后第一个 `tick()`；止 = 事务完成（写：收到 B 握手；读：收到 R 末拍握手）后
  一拍（含收尾拍）。

## 4. legacy golden 形态（V6①）

- 每个几何一个 `TEST_CASE`（含 `DUAL_BACKEND_TEST_PAIR`）：**同一 `TEST_CASE` 内** legacy
  （`axi4::AxiLiteMatrix2x2<32,32>` / `axi4::AxiInterconnect4x4<32,32,4>`）与 fabric 各建一个
  `ch::ch_device<...>` + `Simulator`，施加**相同**激励序列，逐拍读两侧观测信号集比对。
- 期望值（事务响应 / 载荷 / 末拍）**手推**并写死字面量（禁抄仿真输出）。
- `tests/**` 允许同时 include `axi4/**` 与 `fabric/**`；`verify_interconnect_fabric_boundary.sh` 扫描面只含 `include/**`。

## 5. 差异表（V6③ · ADR-101 §2.4.2 落点）

| 差异面 | legacy | fabric | 验证关系 |
|---|---|---|---|
| `awprot`/`arprot` | `AxiLiteMatrix2x2` 接收并转发 2-bit；`AxiInterconnect4x4` 无此字段 | Lite/Full adapter 丢弃（master 侧丢弃；slave 侧 tie 0） | 事务级 scoreboard（不判逐拍） |
| `wid` | `AxiInterconnect4x4` 含 `wid` | 新 Full 无 `wid` | 事务级 scoreboard / 端口面 `requires` 判据 |
| `len` 宽度 | Full legacy 4-bit | 新 Full 8-bit | 映射表 + 映射后逐拍（值 ≤ 15） |
| W-before-AW / W skid 时序 | legacy `m*_wready` 仅写事务 active 后拉高；W 组合转发（吞吐 1 beat/拍） | 新层 W skid（depth 1）允许 W 先于 AW；`m*_wready` 可提前为 1；多拍 W 每 2 拍 1 beat（寄存 push.ready） | 事务级 scoreboard（多拍写）；**`m*_wready` 不进逐拍比对**（单拍写 AW+W 同拍时 slave 侧逐拍一致） |
| 非法 size/burst | Lite `LiteAdapter` 硬编码 size=3 方言；Full 不查 | 新 Lite `size != log2(DW/8) ⇒ SlaveErr`；新 Full 非法 burst/窄传 ⇒ `SlaveErr` | 事务级判据（错误响应） |
| 仲裁并发 | 全局 `any_act` grant-hold（异 slave 也串行） | per-slave 并发（L1 `MemMappedCore`） | 契约判据（§6.2，不比较 grant 序列） |
| `awsize/arsize`（Lite） | legacy Lite 无此字段 | Lite 新层含 `awsize/arsize`（转接） | 子集激励固定 `= 2`，不进逐拍比对 |
| 无效拍 payload | legacy 在 `wr_active`/`rd_active` 期间镜像或转发载荷（如 `m*_bid`/`s*_awaddr`/`s*_wdata` 非 0） | fabric 核心对 `rd_beat_*`/`wr_resp_*`/`wr_beat_*` 无效拍归零；`wr_addr_*` 保留最近请求值 | 逐拍比对只在 `valid=1` 采样 payload；fabric 侧另配无效拍归零断言 |

## 6. 判据分层（V6 三层）

### 6.1 公共可等价子集（逐拍 + 载荷精确）

- 按 §3 子集、§4 形态，两几何各一 `TEST_CASE`（Lite 2×2 vs `AxiLiteMatrix2x2`；Full 4×4 vs `AxiInterconnect4x4`）。
- 双后端（`DUAL_BACKEND_TEST_PAIR` + `verilator_e2e`）；期望值手推。

### 6.2 多 master 争用契约判据（不比较 grant 序列）

- 同 slave 不并发（两个 master 同时请求同一 slave ⇒ 不得同时出现在该 slave 端口上）。
- 异 slave 可并发（两个 master 分别请求不同 slave ⇒ 必须观察到两 slave 同拍 active）。
- 请求最终被服务；stall 期请求稳定（valid 与 payload 不抖）；无 beat 丢失/串线（beat 计数 + 载荷校验）。
- **合法并发激励下不得判逐拍**（legacy 全局串行 vs fabric per-slave 并发）。

### 6.3 非等价行事务级 scoreboard / 迁移验证

- 每格一个判据：`prot` 丢弃（master 输入 prot=3'b101 ⇒ slave 侧 `awprot/arprot=0`，事务其余一致）；
  `wid` 无（新 Full 端口面不存在 wid 字段，`requires` 判据）；`len` 8-bit 映射（`len=15` 打满 ⇒ 16 拍）；
  `W-before-AW`（W 先于 AW valid ⇒ adapter skid 缓冲，AW 到达后完成事务，数据不丢）；
  非法 `size`（Lite `size != 2` ⇒ 读/写 `SlaveErr`）与非法 `burst`（Full `WRAP(2)` 或 `3` ⇒ `SlaveErr`）；
  **不得**用逐拍差分判，**不得**仅凭登记放行。

## 7. 复位语义

- `rst_n` 低有效；在途事务**丢弃**（`act`/`locked`/`ptr` 与 L2 门状态清零）。
- 复位期（`rst_n=0`）：
  - slave 侧 `out_valid`（`rd_req_valid` / `wr_addr_valid` / `wr_beat_valid` / `rd_beat_ready`）为 0；
  - master 侧 `rd_beat_valid` / `wr_resp_valid` 为 0；
  - ready 输出为 0（`m{i}_*ready` = 0、`s{j}_*ready` 由下游 hold 0；本组件输出 ready 恒 0）。
- 中途复位（事务中途拉低 `rst_n`）：在途事务丢弃，复位释放后从干净状态接受新事务。

## 8. 边界清单（design 枚举 + 逐项判）

| 边界 | 判据归属 | 说明 |
|---|---|---|
| `M/S >= 1` | 编译期 `static_assert` | 两几何真实实例化（M=2,S=2；M=4,S=4） |
| 窗口重叠/未映射 | 事务级 scoreboard（对表） | `WindowTable` `static_assert` 守卫重叠；未映射地址 ⇒ `DecErr` 自应答（`MemMappedCore`） |
| `len` 截断映射 | Full：`len` 8-bit ↔ legacy 4-bit | `len ≤ 15` 逐拍；`len=15` 打满 16 拍 |
| 未对齐地址 | 差异行若双方不同 | legacy 与 fabric 均不检查对齐（地址原样转发）⇒ 两侧逐拍一致，无差异行 |
| 同 master 并发读写 | 事务级 | 单 master 读+写同时在途：读/写独立响应各自送达 |
| 跨 slave 乱序响应/ID 复用 | 事务级 scoreboard | 两 master 连两个 slave，响应按 ID 回送、无串线 |
| `last` 丢拍 | 事务级 | 读/写末拍缺失（`last=0` 持续）⇒ 该 master 事务保持 in-flight（不串线、不丢失已收 beat） |
| 中途复位 | 复位语义 | 在途事务丢弃 · 复位期 `out_valid`/ready 值 |
| 全通道反压 | 逐拍/事务 | 每通道 `ready=0` 多拍后恢复 ⇒ 数据不丢、valid/payload 稳定 |

## 9. 判别变异清单（落点：本文档 §变异 + `.rddf/reviews/fabric-assembly-layer-verify.md`）

每条记录：改哪一行 / 编译确认仍可编译 / 转红判据项 / 还原 + 全量重建 / 复绿。

| # | 变异 | 期望转红判据 |
|---|---|---|
| M1 | 全局 `any_act` 串行化（异 slave 不并发） | 多 master 契约判据「异 slave 可并发」 |
| M2 | 提前释放锁（破坏 live-until-locked） | stall 期请求稳定 / 多 master 契约判据 |
| M3 | 提前清 active | 事务最终被服务 / 跨 slave 回包 |
| M4 | 提前轮转（ptr 在非完成时推进） | 多 master 契约判据 |
| M5 | 漏末 W 后 B（写完成不产生 B） | 写事务完成判据 |
| M6 | 错误 idle payload（无效拍 data 非 0） | 无效拍 payload 判据 |

## 变异

执行日期 2026-12-26 · worktree `.rddf/wt/fabric-assembly-layer` · 变异面 = `include/interconnect/core/mem_mapped_core.h`
（**临时投毒 → 对应判据转红 → 还原源码 → 重建 → 复绿**；还原后 `diff -q` 与原文件逐字节一致，零残留）。
复现命令：`nice -n 10 cmake --build build --target test_interconnect_fabric -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` +
`./build/tests/test_interconnect_fabric "[contract]"` / `"[boundary]"` / `"[fabric]"`。

| # | 变异点（临时投毒） | 捕获判据 | 实测 |
|---|---|---|---|
| M1 | `req[i]` 追加 `& !act[(i+1)%M]`（全局 `any_act` 串行化） | `multi-master contract` A2「在途事务期间异 slave 仍可并发」 | **RED**（rc=2）→ 还原重建 **GREEN** ✓ |
| M2 | `setn(locked[j], false, present_na, rs)` → `... false ...`（去 live-until-locked） | `multi-master contract` B「stall 期锁保持 m1」 | **RED**（rc=2）→ 还原重建 **GREEN** ✓ |
| M3 | `act[i]` 次态 `norm_done` → `true`（提前清 active） | `reset / mid-transaction reset / backpressure`（反压期响应保持） | **RED**（rc=4）→ 还原重建 **GREEN** ✓ |
| M4 | `ptr[j]` 次态 `nxt` → `i`（轮转错位） | `multi-master contract` B「RR 轮转后授予 m0」 | **RED**（rc=2）→ 还原重建 **GREEN** ✓ |
| M5 | `m[i]->wr_resp_valid = ev` → `false`（漏末 W 后 B） | `fabric lite 2x2: golden vs legacy` 写 B 逐拍断言 | **RED**（rc=1）→ 还原重建 **GREEN** ✓ |
| M6 | `rd_beat_data` 无效拍 `0` → `s_data`（错误 idle payload） | `reset / ...`「无效拍 payload 归零」断言 | **RED**（rc=1）→ 还原重建 **GREEN** ✓ |

## V6 证据表

观测矩阵（ADR-088 D5 格式）：

| 程序 | 固件哈希 | 观测量 | 关系 | 完成条件 | 超时上限 | 配套变异 |
|---|---|---|---|---|---|---|
| `test_interconnect_fabric` Lite 2×2 golden（`AxiLiteMatrix2x2` vs `MemMappedFabric`） | 无（C++ 激励脚本固定） | `s{0,1}_{awaddr,awvalid,wdata,wstrb,wvalid,bready,araddr,arvalid,rready}` + `m0_{awready,bvalid,bresp,arready,rvalid,rdata,rresp}` 逐拍 | 公共可等价子集（§3）采样拍点逐拍 + 载荷精确，手推期望 | 4 笔事务（s0 写读 + s1 写读）B / R 握手完成 | 600 s | M5 / M6 |
| `test_interconnect_fabric` Full 4×4 golden（`AxiInterconnect4x4` vs `MemMappedFabric`） | 无 | §3 Full 对应字段（含 `id`/`len≤15`/`last`）逐拍 | 公共可等价子集逐拍 + 载荷精确，手推期望 | 4 笔事务（s1 单拍写 + s0 4 拍读 + s3 16 拍读 + s0 单拍写） | 600 s | M5 |
| `test_interconnect_fabric` multi-master contract | 无 | `s{0,1}_{arvalid,araddr}` · `m{0,1}_{arready,rvalid,rdata}` · stall 期 payload | 契约判据（§6.2，不比较 grant 序列） | 异 slave 并发 / 在途异 slave 并发 / 同 slave 不并发 + 锁保持 + 两请求都被服务 | 600 s | M1 / M2 / M4 |
| `test_interconnect_fabric` non-equivalent / boundary | 无 | `m0_{rresp,bresp}` · `s0_{awprot,awvalid}` · `s0_wdata/last` 16 拍累加 · idle `rdata` | 事务级 scoreboard / 错误响应 / 复位 / 反压 | 见各 TEST_CASE | 600 s | M3 / M6 |

逐项命令与输出摘要（2026-12-26 实测）：
- `ctest --test-dir build -R test_interconnect_fabric --output-on-failure` → `All tests passed (5876 assertions in 16 test cases)`（interpreter + verilator 双后端）
- `bash scripts/verify_interconnect_fabric_boundary.sh` → `OK`；`--self-test` → `PASS`
- 还原后 `diff -q /tmp/opencode/fab/mem_mapped_core.h.orig include/interconnect/core/mem_mapped_core.h` → 逐字节一致
