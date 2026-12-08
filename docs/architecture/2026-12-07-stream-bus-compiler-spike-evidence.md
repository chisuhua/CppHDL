# Spike 证据：stream 组合式总线的两个使能项（2026-12-07）

- **性质**: 证据材料（**非决策文档**）——支撑 **ADR-087** 的两条前提
- **作者**: architect 角色（build agent）执行 spike
- **状态**: 两个 spike 均 **PASS**；仅在 `/tmp/opencode/` 运行，**未改动仓库**（`git status` 干净）
- **复现前提**: `build/libcpphdl.a` 已构建；解释器后端（非 Verilator）

编译/链接命令（两个 spike 共用）：

```bash
# 编译器因机而异（此处用 g++-14；MUST 与 build/libcpphdl.a 的构建工具链 ABI 一致）
g++-14 -std=c++23 -O1 \
  -I include -I include/core -I include/ast -I include/abstract -I include/utils -I external/inipp \
  <spike>.cpp build/libcpphdl.a -L/usr/lib/llvm-18/lib -lLLVM-18 -lpthread -ldl -o <spike>
```

---

## Spike A —— 打包 `{last, data}` 的多拍载荷能否走既有 stream 组合子

**假设**：把 burst 的多拍信息打包进位宽型 payload（`ch_uint<9>`：bit8 = `last`，bits[7:0] = `data`），
即可让 `stream_mux` / `stream_demux` 原样承载多拍语义，无需改任何 chlib 组合子。

**构造**：`ch_stream<ch_uint<9>>` → `stream_demux<9,2>(in, sel)` → `stream_mux<2,9>(…, sel)` → 消费端。

**结果（10/10 PASS · 逐条列出）**：

| # | 判据 | 观测 |
|---|---|---|
| 1 | beat0（`last=0`, data=0xA5）`in_ready` | 1 |
| 2 | beat0 `out_valid` | 1 |
| 3 | beat0 `out_payload` | `0xA5` |
| 4 | 反压（`out_ready=0`）`out_valid` 不依赖 ready | 1 |
| 5 | 反压下 `in_ready` | 0 |
| 6 | 反压下 payload 稳定 | `0xA5` |
| 7 | beat1（`last=1`, data=0x3C）`in_ready` | 1 |
| 8 | beat1 `out_valid` | 1 |
| 9 | beat1 `out_payload` ⇒ **bit8 保住** | `0x13C` |
| 10 | `in_valid=0` ⇒ `out_valid` | 0 |

**结论**：
- 打包形态确实能让 `{last}` 穿过 mux/demux 的 `0_d` 默认值与 `mux` 快路径（`T::ch_width` 命中）；
- **`ready` 所有权语义未被破坏**（反压由组合子驱动，与 ADR-054/056 一致）；
- ⇒ ⇒ **不需要**改 `demux` 的 `0_d`、**不需要** bundle payload、**不需要**新增 fragment 组合子。

**未覆盖**：`stream_fifo`（本 spike 只走 mux/demux 环路）、Verilator 后端、burst route-lock 策略（属应用层，Spike A 不涉及）。

---

## Spike B —— 端口结构体（struct of `ch_in`/`ch_out`）能否成为真实 Verilog 顶层端口

**假设**：把**真端口**（不是 bundle 信号）装进可复用结构体，构造时给名字前缀，
放进 `__io(...)`，即可做到"每协议只写一次端口面"，且端口照常进 Verilog 顶层。

**构造**：

```cpp
template <unsigned AW, unsigned DW> struct LiteMasterPorts {
    ch_in<ch_uint<AW>> awaddr;  ch_in<ch_bool> awvalid;  ch_out<ch_bool> awready;
    ch_in<ch_uint<DW>> wdata;   ch_in<ch_bool> wvalid;   ch_out<ch_bool> wready;
    ch_out<ch_uint<DW>> rdata;
    explicit LiteMasterPorts(const std::string &p)
      : awaddr{p+"awaddr"}, awvalid{p+"awvalid"}, awready{p+"awready"},
        wdata{p+"wdata"},   wvalid{p+"wvalid"},   wready{p+"wready"},
        rdata{p+"rdata"} {}
};
using LiteM = LiteMasterPorts<32,32>;

class Dut : public ch::Component {
  public:
    __io(LiteM m0{"m0_"}; LiteM m1{"m1_"};)
    ...
};
```

**结果**：
- 仿真 PASS（`m0` / `m1` 端口**互不串扰**，`rdata` 透传正确）；
- `ch::toVerilog()` 产出的顶层端口表**正确且唯一**：

```
module top (
    input  [31:0] top_m0_awaddr,  input top_m0_awvalid,  ... 
    output        top_m0_awready, output[31:0] top_m0_rdata,
    input  [31:0] top_m1_awaddr,  input top_m1_awvalid,  ...
);
```

⇒ ⇒ 结构体内的 `ch_in`/`ch_out` **确实**被注册为组件 IO，**与 ADR-042 D5 不冲突**
（D5 约束的是 bundle **信号**不能当顶层端口，不是"结构体里的真端口"）。

**同批实测的三条代价**（全部影响 ADR 的义务条款）：

1. 🔴 **`scripts/verify_port_naming.sh` 对它完全失明**。用同形态做最小复现：

   ```bash
   python3 scripts/lib/port_naming.py --root <含端口结构体的目录> --registry <空表>
   # → OK：端口总数 = 0 · 不合规 = 0 · 登记 = 0 · 逐端口双向一致
   ```

   ⇒ ⇒ 分析器只扫 `__io(...)` 块内的端口声明文本；结构体内的端口声明**不在 `__io` 内**
   ⇒ ⇒ **端口总数被判为 0**，棘轮（1432 条豁免）**既不拦也不验**。
2. **端口名 ≠ C++ 成员名**：真实访问路径是 `io().m0.awaddr`，而端口名是 `m0_awaddr`。
   现有不变式「端口名可解析到 C++ 成员名」（`port-naming-ratchet-2026-11` N2 的 P1 依据）
   **不再逐字成立**，须改写为「端口名 = 实例前缀 + 成员名」。
3. **每实例 MUST 给唯一前缀**，否则顶层端口名冲突（本 spike 的 `m0_` / `m1_` 即为此）。
   另需 **master face / slave face 两份**结构体（方向不同）。

**未覆盖**：Verilator 编译/lint（端口表是承重点，但 lint 仍须实施时补跑）。

### Spike B2 —— 端口结构体形态下的 `manifest.cpp` / `.verif` 解析链（**已实测**）

用 `build_rtl_manifest()` 直接读出结构体形态的条目：

```
dir    name           cpp_member    top_io
input  top_m0_awaddr  m0_awaddr     1
input  top_m0_awvalid m0_awvalid    1
output top_m0_awready m0_awready    1
```

⇒ ⇒ 结论：

1. `cpp_member` = **端口名字串去掉 owner 前缀**（`m0_awaddr`），**不是** C++ 访问路径
   （真实路径是 `io().m0.awaddr`）⇒ ⇒ `manifest.cpp:195-204` 的「节点名减 owner 前缀」口径
   在结构体形态下**不再等于 C++ 成员路径**；
2. `.verif` 的解析链（DSL 标识符 → `cpp_member` → `port_table[].name`）**仍然可用**
   （`cpp_member` 非空、且 (owner, cpp_member) 唯一）⇒ ⇒ 但 DSL 里必须写 `m0_awaddr`
   而非 `m0.awaddr`；
3. ⇒ ⇒ 「端口名可解析到 C++ 成员名」这条既有的 P1 不变式**降级**为
   「端口名 = **实例前缀 + 成员名**」⇒ ⇒ 前缀规则必须显式文档化，否则反查 C++ 成员不可行。

---

## Spike C —— `stream_mux` 在 stall 期间随 `select` 变 payload（route-lock 必需性）

**假设**：`stream_mux` 的 payload 是**组合** `mux(payloads, select)`（`stream.h:879`）⇒ 若 `select` 在
`valid && !ready` 窗口内变化，未完成握手的 payload 会**变值** ⇒ ⇒ burst route-lock 不能靠组合子，必须在 stream 之外。

**构造**：两个 DUT 同一激励 ——
- `RawMuxDut`：`select` 直连端口（**无锁**）；
- `LockedMuxDut`：`sel_lat` 是寄存器，**仅在 `fire`（`valid && ready`）时**取新 `select`。

**结果（7/7 PASS）**：

| 判据 | 观测 |
|---|---|
| raw: `sel=0` ⇒ payload = A | `0x0A5` |
| raw: stall 后 `sel→1` ⇒ payload **变值**（缺陷形态） | `0x13C` |
| raw: stall 期间 `out_valid` 仍 = 1 | 1 |
| locked: `sel=0` ⇒ payload = A | `0x0A5` |
| locked: stall 后 `sel→1` ⇒ payload **稳定**（要求） | `0x0A5` |
| locked: `fire` 后 `sel=1` ⇒ payload = B | `0x13C` |

**结论**：
- **裸** `stream_mux` 在 stall 中改 `select` ⇒ payload 在未完成握手下变值（`0xA5 → 0x13C`）；
- **`sel_lat` 只在 `fire` 时更新** ⇒ payload 在 stall 期间稳定，`fire` 后才切换；
- ⇒ ⇒ **burst route-lock 必须在 stream 之外**（ADR-087 D2 不是选择，是必需）；
- ⇒ ⇒ 该 spike 即 **V10** 的变异基线（变异 = 把 RR 指针推进从 `fire` 改到 `valid`/去掉 `sel_lat` ⇒ 必红）。

---

## Spike D —— 端口集合能否**随模板参数 N 变化**（数量 + 命名）

**假设（被证伪）**：ADR-087 D3.1 原断言「`__io` 的成员个数无法随模板参数变化」。
critic 指出其证据只覆盖 `std::array<LiteM,N>` 一种写法 ⇒ 需实测其它形态。

**构造与结果（4 个变体）**：

| 变体 | 构造 | 结果 |
|---|---|---|
| D1 | `__io(std::array<OnePort<8>, N> p;)`（端口结构体**带默认构造**）| ✅ **编译通过**，但端口名 = `unnamed_input_0/1/2`（**数量随 N 变、名字不能参数化**）|
| D2 | 结构体内 `std::unique_ptr<ch_in<…>>`（单个，构造时命名）| ✅ 编译，`top_pp`（具名成功）|
| **D3** | 结构体内 `std::vector<std::unique_ptr<ch_in<…>>>`，**循环 `make_unique` 命名** | ✅ **编译 + 端口名 `m0/m1/m2`**（数量与名字**都**随 N）|
| **D4** | D3 形态 + 双向 in/out + `describe()` 里 `for` 循环驱动 | ✅ **仿真 PASS**（`out[i] == in[i]`）+ 生成 Verilog `top_min0/top_mout0 … top_min2/top_mout2` |

**结论（订正 ADR-087 D3.1）**：
- 「数量无法随模板参数变化」**是错的** —— `vector<unique_ptr<ch_in/ch_out>>` + 循环命名，**数量与端口名都能参数化**；
- 代价仅是**访问语法**变为索引式（`io().p.in[i]`），不再是具名成员（`io().m0.awaddr`）；
- ⇒ ⇒ **端口面也可以做到"数量随模板参数"**，不必退化为 O(N) 手抄；原 D3.1 的"O(N) 硬编码可接受"与"随 N 变只能走选项 E"两条**均被推翻**。
- ⚠️ **未覆盖**：该形态下 19 字段 × 2 方向 × M 实例的完整 AXI face（机制同型，但组合未实测）；Verilator lint；层次化发射。

---

## 关于 spike 源码与复现可执行性（**如实登记**）

⚠️ **四个 spike 的源码未入库**（`find . -iname "*spike*"` 在仓内只命中本文档）。它们只在 `/tmp/opencode/`
下运行过；`git status` 在本轮全程干净（**仓库零改动**）。因此本文的"复现命令"引用的是 `<spike>.cpp`
—— **当前不可直接执行**，需要按上面各 spike 的构造段落重写源码才能复现。

⇒ ⇒ 若要让复现真正可执行，MUST 把 spike 源落到 `docs/architecture/spikes/`（只读、不进构建）——
本 ADR 的立项 change SHOULD 把这一步纳入首批任务。

> **2026-12-08 更新（结论撤回）**：change A 的 **P0（T1.1/T1.2）+ P2（T3.1）** 已完成源码入库 ——
> **`docs/architecture/spikes/` 现有 6 个可执行 spike**（`run_all.sh` 一键复现，**29 判据全 PASS**）：
> `live_until_locked_spike`（P0，D2 形态机判）· `spike_a_packed_payload` · `spike_b_struct_ports` ·
> `spike_b2_manifest` · `spike_c_route_lock_necessity` · `spike_d_param_port_set`。
> ⇒ ⇒ **本文档上面「四个 spike 源码未入库 ⇒ 复现不可执行」的结论已失效**（保留原文作历史记录）。
> ⚠️ 本文件的**判据表**是当时的手工记录；**可执行口径以 `docs/architecture/spikes/README.md` 为准**。

---

## 对 ADR 的两条直接输入

| spike | 对决策的含义 |
|---|---|
| A | 多拍形态**选打包宽 `ch_uint`**，不改 chlib 组合子；burst route-lock 是外层策略 |
| B / B2 | 端口面**可选端口结构体**（每实例一行）；代价 = 4 个文本护栏必须同步扩展，否则命名不变式退化为盲区 |
| C | **route-lock 必须在 stream 之外**（裸 mux 在 stall 中变 payload，已实测）；`sel_lat` 仅在 `fire` 更新 |
