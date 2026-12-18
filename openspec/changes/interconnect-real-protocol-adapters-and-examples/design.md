# Design — interconnect-real-protocol-adapters-and-examples

决策权威 = `docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md`（Accepted · 含 §6 G1–G4）+
`docs/adr/ADR-095-examples-interconnect-protocol-demos.md`（Accepted）。本文件只记录实现落点、手推模型、
映射表、状态机与验证链，不重新裁定 ADR 已定事项。

## 1. 落点总览（批 1–4）

| 批 | 文件 | 说明 |
|---|---|---|
| 1 | `include/interconnect/l2_err_gate.h` | L2 运行期错误拦截门（master 侧 / slave 侧；`SlaveErr` 应答 + 三条防死锁不变量；含状态、实参 `rst_n`） |
| 1 | `include/interconnect/proto/axi4_full/*.h` | AXI4 Full 标准 AMBA Ports（awlen/arlen=8、awprot/arprot=3、无 wid）+ Adapter（W skid / 运行期 WRAP/窄传拦截） |
| 1 | `include/interconnect/proto/axi4_lite/*.h` | AXI4-Lite Ports + Adapter（单拍退化、size 转接、prot 丢弃、窄传 SlaveErr） |
| 1 | `include/interconnect/proto/apb/*.h` | APB Ports + Adapter（共享总线串行化 + `SETUP→ACCESS` 两相 FSM + 响应保持） |
| 1 | `include/interconnect/proto/pilot_mem/pilot_mem_adapter.h` | `WSkid(MP &p, ch_bool rst_n)` 必填 + flush |
| 1 | `scripts/lib/interconnect_protocol_isolation.py` | `PROTO_ALLOWED` 契约派生 + 多形态投毒 + R4 旧 AXI4 引擎/方言禁令 |
| 1 | `scripts/lib/interconnect_field_contracts.py` | R3 收紧（`tests/test_interconnect_*.cpp` 真实 `TEST_CASE`）+ R4 旧方言 scan + R5 PacketChannel opcode 命名空间表 |
| 2 | `include/interconnect/proto/{wishbone_classic,wishbone_pipelined,ahb_lite,avalon_mm,tilelink_ul,tilelink_uh}/*.h` | 6 协议 Ports + Adapter |
| 2 | `.rddf/checks/interconnect-canonical-fields.md` | 末尾追加「PacketChannel opcode 命名空间（按协议/通道）」独立小节（G1） |
| 3 | `examples/interconnect/**`（12 协议）+ `scripts/verify_examples_interconnect_emit.sh` | 示例集 + emit-only smoke + 登记守恒 |
| 4a | `include/interconnect/proto/tilelink_c/*.h` + 示例 | TL-C 通道视图（PacketChannel） |
| 4b | `include/interconnect/proto/chi/*.h` + 示例 | CHI 通道视图（PacketChannel） |
| 4c | 主题文档 / spec delta / ADR 映射 / CHANGELOG / AGENTS | 文档与状态回填 |

## 2. 公共形态（MemMapped L2 适配器）

- `XxxPorts` 位于宿主 `__io`（递归叶子全 `ch_in/ch_out`），`rst_n` 留 wrapper 根级。
- `XxxAdapter<AW, IDW, DW, SW>` 四象限静态映射：`master_in / master_out / slave_in / slave_out`；
  含状态件（skid / FSM / 响应保持）为嵌套 struct，构造收 **实参 `ch_bool rst_n`**（必填、无默认值）。
- 端口对象引用 `p.xxx.impl()` 后构造 `ch_uint<N>` / `ch_bool` 表达式（与既有 pilot 同型）。
- AXI4 响应 2-bit ↔ canonical 3-bit：`0=Okay,1=ExOkay,2=SlaveErr,3=DecErr` 数值直通；
  canonical `4=Retry`/`5=Denied` 在 AXI4 线侧映射为 `SlaveErr(2)`（字段表登记）。
- 无 `corrupt` 概念的协议：canonical `corrupt` 侧 tie 0（slave 侧）/ 忽略（master 侧）。

### 2.1 L2 运行期错误门（`l2_err_gate.h`）

`MemMappedMasterErrGate<AW, IDW, DW, SW>` 与 `MemMappedSlaveErrGate<...>`：

- 输入：`intercept_rd` / `intercept_wr`（协议层非法条件表达式，由适配器给出：非法 burst / 窄传 /
  非法 HTRANS 等）；canonical 信号组（master 侧 `MSig`、slave 侧 `SSig`）。
- 行为（G4 §6.4 三条不变量）：
  1. 拒收不发总线事务：被拦请求**不向 Core 置 valid**（master 侧）／**不驱动协议请求**（slave 侧）；
  2. 写拒收排空至 `wlast`：master 侧联动 pop `WSkid`（覆写 skid 消费 ready = 1），slave 侧拉高
     `wr_beat_ready`；排空后置保持型 `wr_resp` `SlaveErr`；
  3. `id` 回显请求 `id`（`IDW>0` 禁写死 0）。
- 读拒收：本地 FSM 驱动 `rd_beat_valid=1, data=0, resp=SlaveErr, corrupt=0, id=latched_id,
  last=(rem==0)` 共 `len+1` 拍；`rem` 初值 = 请求 `len`。
- 写拒收：本地 FSM 两相 `drain → resp_pending`；`resp_pending` 驱动 `wr_resp_valid=1, resp=SlaveErr,
  corrupt=0, id=latched_id` 直至 `wr_resp_ready` 握手。
- 复位：`rst_n` 同步清空全部状态（`setn` 语义 `next = rst_n ? init : expr`）。

## 3. 逐协议映射（手推要点）

| 协议 | 关键映射 / 处置 |
|---|---|
| AXI4 Full | `awlen/arlen`=8 位转 canonical `len`；`awsize/arsize`→`size`；`awburst/arburst`→`burst`；`awid/arid`→`id`；`awprot/arprot` 丢弃；master 侧读 opcode tie `Get`、写 opcode tie `PutFull`；`W` 经 `WSkid` | 
| AXI4-Lite | 单拍：`len` tie 0、`burst` tie INCR、`id` tie 0、`last` tie 1；`awsize/arsize` **转接**；`awprot/arprot` 丢弃；`size != log2(DW/8)` ⇒ 两方向 `SlaveErr` |
| APB | 共享总线：slave 侧 L1 读/写独立 → L2 串行化（pending 选择）+ `SETUP→ACCESS` 两相 FSM；`PRDATA/PSLVERR` 寄存保持至 canonical 握手；`pstrb↔wstrb`；`size` tie `log2(DW/8)`；`burst` tie INCR / `id` tie 0；`PSLVERR→SlaveErr` |
| Wishbone classic | 单拍；`cyc/stb/we/adr/dat/wstrb` 风格端口 + `ack/err/rty` → `Okay/SlaveErr/Retry`；`size` tie `log2(DW/8)`；`id` tie 0；`burst` tie INCR |
| Wishbone pipelined | 单拍按序（无多 outstanding）；`stall` 流控；无 `rty`；其余 tie 同 classic |
| AHB-Lite | 两相时序：地址相锁存地址/控制；数据相采样/驱动 `HRDATA/HRESP`；`HREADY` 反压；读写共享总线 ⇒ 串行化 + 响应保持；`HSIZE↔size` 转接，`HTRANS` 仅 NONSEQ、`HBURST` 仅 SINGLE、`HPROT` 丢弃；其余合法化失败 ⇒ `SlaveErr`；`HWRITE` 选 rd/wr |
| Avalon-MM | `address/read/write/writedata/readdata/byteenable/waitrequest/readdatavalid/response`；`waitrequest` 反压；`response` 0→Okay / 非 0→SlaveErr；`size` tie `log2(DW/8)`；`id` tie 0；`burst` tie INCR |
| TL-UL | A/D 单拍；`opcode` 显式映射表（`a_opcode` 3-bit → canonical 4-bit）；`a_mask` 分象限；source ID；`d_denied→Denied`、`d_corrupt→corrupt`；多拍（`a_size > log2(DW/8)`）/非对齐 ⇒ `Denied` |
| TL-UH | 多拍 Get/Put；`a_size↔size+len` 换算（先判 `a_size < size` 子字分支，禁负移位；`len=(1<<(a_size-size))-1`）；越界/非对齐 ⇒ `Denied`；`d_denied/d_corrupt`；`a_mask` 分方向 |
| TL-C | PacketChannel 通道视图 A/B/C/D/E；canonical opcode 命名空间（G1 §6.1 表）；E 通道 opcode tie 0；`dst=对端常量`（`DST_W=4`）；表外 opcode 闭集拒收 |
| CHI | PacketChannel 四通道 REQ/RSP/SNP/DAT；canonical opcode 命名空间（G1 §6.1 表）；`dst=TgtID`（`DST_W=7`）；`last` 生成/剥离；表外 opcode 闭集拒收；flit 顶层 ≤64 位 |

## 4. 字段契约表与捕获测试

- `.rddf/checks/interconnect-adapter-field-contracts.md` 按协议逐行登记（转接 / tie / 生成 / 拒收 /
  扩展头），捕获测试名指向 `tests/test_interconnect_<proto>.cpp` 真实 Catch2 `TEST_CASE`。
- `.rddf/checks/interconnect-canonical-fields.md` 末尾追加「PacketChannel opcode 命名空间」小节
  （表头 `profile | channel | canonical_opcode | width | protocol_opcode | 协议语义 | 状态`）；
  `interconnect_field_contracts.py` R5 校验（含 `--self-test` 投毒）。
- 编译负例 TU：`tests/compile_fail/interconnect_<proto>_*.cpp`（固定 `static_assert` 子串）+ 正例对照；
  已存在通用负例（burst-single-beat / wrap / multi-outstanding / disabled-opcode / cross-family /
  window-overlap / n-ne-s / extra-header-too-wide / no-tlast-multibeat / ports-outside-io / rst-n-in-ports）。

## 5. 示例（`examples/interconnect/<proto>/`）

- `<proto>_example_top.h`（无 `main`）：实例化新层适配器 + L1 Core（或通道链路），顶层端口具名平铺。
- `tb_<proto>_example.cpp`（有 `main`）：复用 `rtl_emit/cli.h` 三件套（`strip_mode_flags` +
  `require_out_dir` + `run_emit_cli`）；默认模式手推期望断言 + `RESULT: checks=N fails=0`；失败非零；
  ≥1 条协议独有区分断言；TL-C/CHI 标注「仅协议层接口」。
- 登记：`examples/CMakeLists.txt` 的 `CH_TRACKED_EXAMPLE_TARGETS`（35→47）；
  `.rddf/checks/examples-rtl-sim-exclusions.tsv`（12→24）；`examples/.non-product-lines` 新行；
  `scripts/verify_examples_interconnect_emit.sh`（含 `--self-test` 投毒）+ ci.yml + guard-reachability。

## 6. 变异自证（登记 `.rddf/checks/interconnect-mutation-evidence.md`）

- `WSkid` 去 flush 变异（复位后首笔写仍读出旧 W 拍）⇒ `test_interconnect_mem_mapped.cpp` 复位用例转红。
- 错 tie 变异（如 AXI4-Lite `len` tie 0 改 1）⇒ 对应捕获测试转红。
- 错映射变异（TL opcode / CHI `last` / APB `PSLVERR`）⇒ 对应协议测试转红。
- 每条变异：变异点 / 期望转红用例 / 实际结果 / 还原后重建 + 复绿。

## 7. 锚点（实证 before → after）

- `CH_TRACKED_EXAMPLE_TARGETS` 35 → 47；`examples-rtl-sim-exclusions.tsv` 行 12 → 24；
  `examples 的 main() 程序` 41 → 53。
- `CTEST_TOTAL` lib 316 → **341**（+11 协议测试 + 14 AC-2 编译负例/正例对照 ctest target）；
  `tests/test_*.cpp` 183 → 194；`non-perf` 321 → **346**；
  `VERILATOR_E2E_TOTAL` lib 91 不变；`DUAL_BACKEND_PARITY_TOTAL` lib 79 文件不变；
  `DUAL_BACKEND_PARITY_PAIRS` lib 361 → 372。
- 新护栏 `scripts/verify_examples_interconnect_emit.sh` ⇒ `guard-reachability.md` 双向登记 + 根 AGENTS 护栏索引同步。
- 保护路径零 diff（基线 `68de7fe8`）：`include/chlib include/core include/bundle include/axi4 src
  include/interconnect/core include/interconnect/canonical examples/stream-*`。
