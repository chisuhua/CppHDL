# interconnect-real-protocol-adapters-and-examples

<!-- touched-components: -->

**ac_sharing**: full
**source_improvement**: interconnect-real-protocol-adapters-and-examples
**siblings**: []

## Why

- P0 已交付通用互连三层架构与三族 pilot，但仅 `axi4_stream` 是真实协议；`examples/` 对 `include/interconnect` 零引用，使用者无入口示例。
- 用户裁决（2026-12-18）要求用 `examples/interconnect` 覆盖完整协议示例，并在新通用层重新实现 AXI4 Full/Lite
  （ADR-094 部分取代 ADR-092 D1 的非承诺句）；APB 目前不在 ADR-093 封闭矩阵，需要纳入。
- 需要统一各协议首期能力 cap、TL/CHI 接口层字段映射、复位/字段表纪律与示例登记守恒，避免实施期静默错映射或 CI 红。

- **ADR-094（Accepted）决定**（细节以 ADR 为准）：
  1. **AXI4 Full/Lite 新层独立重实现**（`include/interconnect/proto/axi4_full/**`、`proto/axi4_lite/**`）：
     标准 AMBA 端口面（`awlen/arlen` 8 位、无 `wid`、含 3-bit `awprot/arprot`）；禁止照抄旧 4-bit len / `wid` /
     硬编码 `size=3` 方言；与既有 `include/axi4/**` 并行不包装（旧面冻结，protected diff 为空）。
  2. **全协议矩阵 + APB**：交付 AXI4 Full / AXI4-Lite / AXI4-Stream（既有保持）/ APB（新入封闭清单）/
     Wishbone classic / Wishbone pipelined / AHB-Lite / Avalon-MM / TileLink TL-UL / TL-UH / TL-C / CHI 的真实 L2 适配器；
     APB 归 MemMapped 单拍（L2 读写汇合串行化 + `SETUP→ACCESS` 两相 FSM + 响应保持）。
  3. **统一首期 cap（继承 ADR-092 D2）+ 逐协议排除**：单 outstanding/按序/无 WRAP/无隐式跨族连接/单时钟/顶层平铺；
     单拍协议请求 burst 编译期拒收；单拍 slave 收到 `len!=0` 显式报错；运行期 `WRAP(2)`/非法 burst ⇒ 显式 `SlaveErr`；
     TL-C / CHI 仅协议层通道/包接口适配（不含一致性引擎/snoop/链路层 credit/retry/CRC）。
  4. **TL/CHI 映射契约（ADR-094 D2b）**：TL `opcode` 显式映射表；`a_mask` 分方向；TL-UH `a_size↔size+len` 换算与越界拒收；
     CHI `last` 生成/剥离；PacketChannel `opcode` 命名空间；flit 顶层 ≤64 位。
  5. **复位/字段表纪律**：含状态 L2 以实参接收 `rst_n` 并 flush 清空（`PilotMemAdapter::WSkid` 签名收紧为
     `WSkid(MP &p, ch_bool rst_n)`，**必填、无默认值**，fail-closed）；字段契约表每条 tie 绑定 `tests/test_interconnect_*.cpp`
     真实 Catch2 捕获测试 + 错 tie 变异必红；护栏 `PROTO_ALLOWED` 契约派生 + 多形态投毒。
  6. **TL-C/CHI 拓扑边界**：首期 = 协议层通道视图 + 点对点独立通道链路（不放开 `core/**`、不做多节点 M×S、示例不自写路由/仲裁）。
- **ADR-095（Accepted）决定**：
  1. `examples/interconnect/<proto>/`：`<proto>_example_top.h`（无 `main`）+ `tb_<proto>_example.cpp`（含 `main`；
     手推期望断言、`RESULT: checks=N fails=0`、标准 `--emit-rtl --out <dir>` 复用 `rtl_emit/cli.h`）；
  2. 每个 tb 进 `CH_TRACKED_EXAMPLE_TARGETS` + 逐行登记 `.rddf/checks/examples-rtl-sim-exclusions.tsv`
     （不登记 targets tsv / 不接 `.verif`/`.sv` 两形态等式）；
  3. 唯一 emit-only smoke 载体 `scripts/verify_examples_interconnect_emit.sh`（含 `--self-test` 投毒），
     挂 `ci.yml` + `guard-reachability.md` 双向登记；
  4. `examples/.non-product-lines` 登记、根 `AGENTS.md` 四锚点 + `examples 的 main() 程序` 计数同步且
     `verify_agents_size.sh`（≤72 KiB）通过；`examples/CMakeLists.txt` / 落选表头部计数注释同步；
  5. 禁止 `TEST_CASE` 与 `examples/interconnect/tests/`；示例不造第二套权威。

### 立项前置 G1–G4 —— **已关闭**（2026-12-18 · architect dated addendum，commit `d8c35e4e`）

architect 已在 ADR-094 §6 / D2 表 / D2b 与 ADR-095 V5 落 dated addendum（oracle 首轮 REJECT（AF-01～AF-07）→ 修订 →
增量复核 **APPROVE**；critic 审稿因模型不可用按降级路径以内置自检代替）。本 change 实施以 ADR-094 §6 为权威：

- **G1（§6.1）**：TL 各通道 / CHI Issue E 四通道 opcode 数值表 + canonical 4-bit 按协议/通道命名空间表；
  **表外 opcode = 闭集拒收**（L2 显式拒收，禁止别名到已定义码）；`dst = TgtID`（CHI 四通道），`DST_W` 钉死
  （CHI=7 / TL-C=4）；TL-C E `opcode` tie 0；字段表在 `interconnect-canonical-fields.md` 末尾追加独立小节
  （不改主表 `CANON_COLS`、不另立文件），`interconnect_field_contracts.py` **MUST 增 R5** 校验（含 `--self-test` 投毒）；
  `fields.h` 的 `kOp*` 常量仅用于 MemMapped；G4 错误表仅适用 MemMapped（PacketChannel 不合成协议级错误包）。
- **G2（§6.2 / ADR-095 V5）**：`WSkid(MP &p, ch_bool rst_n)` **必填、无默认值**；旧「可带默认值」措辞作废。
- **G3（§6.3）**：全宽 beat + 任意 `wstrb`（及 TL PutPartial `a_mask`）支持；逐拍窄传 `size != log2(DW/8)` 的
  `SlaveErr` 规则只适用**本期新增且保留 `size` 端口的真实协议 L2**（`axi4_full`/`axi4_lite` 的 `awsize/arsize`、
  `ahb_lite` 的 `HSIZE`）；**既有 `pilot_mem` 显式豁免**（size=1/0 透传用例继续通过）；TL `a_size < size` 视为
  子字访问（`size=log2(DW/8), len=0` + 对齐 `a_mask`，禁负移位）；TL-UL 多拍/非法参数 ⇒ `Denied`（`d_denied=1`）。
- **G4（§6.4）**：Core 只兜底未映射/`OPCODE_MASK`（`DecErr`）；`SlaveErr` 类由 master 侧 L2（外部非法 burst/size）
  与 slave 侧 L2（`len!=0`/单拍超限）承担，不得重复应答；三条不变量（拒收不发总线事务且不向 Core 置正常 valid；
  写拒收排空至 `wlast`（master 侧 pop `WSkid`、slave 侧拉高 `wr_beat_ready`）；canonical id 一律回显请求 id）。
- 另同步修订：D2 表 AXI4-Lite `awsize/arsize` **转接**（非 tie）+ AHB-Lite `HSIZE/HTRANS/HBURST/HPROT` 端口（`HSIZE↔size` 转接）。

## What Changes

**In Scope**:

- **新层适配器（`include/interconnect/proto/<proto>/`，每协议 `<proto>_ports.h` + `<proto>_adapter.h`）**：
  新增 11 个：`axi4_full` · `axi4_lite` · `apb` · `wishbone_classic` · `wishbone_pipelined` · `ahb_lite` ·
  `avalon_mm` · `tilelink_ul` · `tilelink_uh` · `tilelink_c` · `chi`（**既有 `axi4_stream` 保持**，不重复造适配器；
  `pilot_mem` / `pilot_noc` 保持并修正 `WSkid` flush）。
- **默认参数与端口清单（design 约束，供字段表/示例统一）**：`AW=32, IDW=4, DW=32, SW=DW/8, W_SKID_DEPTH=1`；
  AHB-Lite Ports 含标准 `HADDR/HWRITE/HSIZE/HTRANS/HBURST/HPROT/HWDATA/HRDATA/HREADY/HRESP`（`HTRANS`/`HBURST`
  首期仅单拍 `NONSEQ`/`SINGLE`，其余显式拒收）；Avalon-MM Ports 含 `address/read/write/writedata/readdata/byteenable/
  waitrequest/readdatavalid/response`；CHI/TL-C 示例采用顶层 flit 总宽 ≤64 位配置（宽 flit 拆分归 tests 宽 payload 用例）。
- **登记表**：`.rddf/checks/interconnect-adapter-field-contracts.md`（全协议逐字段处置 + 捕获测试名）、
  `.rddf/checks/interconnect-canonical-fields.md`（PacketChannel opcode 命名空间，按 G1 裁决形态）。
- **测试**：**每新增协议 1 个独立 ctest target `tests/test_interconnect_<proto>.cpp`（`add_catch_test` / `LABELS "base"`，
  默认 `TIMEOUT 120`；若实测超默认预算按 ADR-085 D4 登记）** + 每协议 1 个 `DUAL_BACKEND_TEST_PAIR` 追加进既有
  `tests/test_interconnect_dual.cpp`（不新增 dual target 文件 ⇒ `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL`
  文件数不变、`_PAIRS` +11）；`tests/compile_fail/interconnect_*.cpp` 新负例 TU（固定 `static_assert` 子串 + 正例对照）。
- **示例**：12 协议各 `examples/interconnect/<proto>/{<proto>_example_top.h,tb_<proto>_example.cpp}`（`axi4_stream` 仅补
  示例）；`examples/interconnect/AGENTS.md`、`examples/interconnect/CMakeLists.txt`；每示例复用 `rtl_emit/cli.h`
  （禁止自写参数解析）。
- **护栏/登记**：`scripts/lib/interconnect_protocol_isolation.py`（`PROTO_ALLOWED` 契约派生 + 多形态投毒；
  并加 R4 旧 AXI4 引擎/旧方言禁令扫描：`proto/axi4_{full,lite}/**` 与 `examples/interconnect/**` 不得引用
  `include/axi4/**` / `EngineMS`/`FullAdapter`/`LiteAdapter` 符号）；`scripts/lib/interconnect_field_contracts.py`
  R3 收紧为 `tests/test_interconnect_*.cpp` 真实 `TEST_CASE("…")` 名 + self-test 投毒；`scripts/verify_examples_interconnect_emit.sh`
  （新）；`examples/CMakeLists.txt`（`add_subdirectory` + `CH_TRACKED_EXAMPLE_TARGETS`）；`.rddf/checks/examples-rtl-sim-exclusions.tsv`；
  `examples/.non-product-lines`；`ci.yml` / `guard-reachability.md`；锚点/计数同步；`.rddf/checks/interconnect-mutation-evidence.md`（新，变异证据登记）。
- **文档同步（实施后）**：主题文档 §4 矩阵状态（未实施→已实施）与 §9/§12 交付说明；ADR-094/095「关联 change / AC 映射」回填；
  spec delta 更新 `generic-interconnect-contract`（APB/状态/示例义务）；`docs/CHANGELOG.md`；`include/interconnect/AGENTS.md`
  （补「四象限」= `master_in/master_out/slave_in/slave_out` 与「显式通道模型」定义）；根 `AGENTS.md`。

**Out of Scope**:

- 多 outstanding / 乱序 / WRAP / 跨族桥接 / 突发重建（Wishbone `cti/bte`、AHB `HTRANS`/`HBURST`、TL-XA、TL-UH Hint/Arithmetic/Logical 实现）；
- 一致性引擎 / snoop / 链路层 credit/retry/CRC（TL-C / CHI 仅协议层接口）；
- 多节点 PacketChannel M×S 交换（不放开 `include/interconnect/core/**`）；
- **预期零 `ProtocolTraits`**（若确需定义，必须在 design 中列具体模板消费者与用例）；
- 修改既有 `include/axi4/**`、`include/chlib/**`、`include/core/**`、`include/bundle/**`、`src/**`、`examples/stream-*`；
- `.verif` / 生成 `.sv` / `examples-rtl-sim-targets.tsv` 产品面三模式（仅登记落选表）；
- `pilot_mem` / `pilot_noc` 新增产品协议行。

## Capabilities

- **`generic-interconnect-contract`（MODIFIED）**：经本 change 的 spec delta 增补真实协议适配器契约/APB 行/TL-CHI 协议层映射契约/
- **复用既有 capability**：`chlib-stream-semantics`（L0 不改）· `dual-backend-test-coverage`（协议测试贡献双后端 pair /

## Impact

- **新增**：`include/interconnect/proto/<proto>/**`（11 协议）；`examples/interconnect/**`；`tests/test_interconnect_<proto>.cpp`（11 新 target）
  与 `tests/compile_fail/interconnect_*.cpp` 新负例；`scripts/verify_examples_interconnect_emit.sh`（薄壳，仅循环执行 + exit/manifest
  存在性检查，不自造通用解析器）；`.rddf/checks/interconnect-mutation-evidence.md`。
- **修改**：`.rddf/checks/interconnect-{adapter-field-contracts,canonical-fields}.md`、`scripts/lib/interconnect_protocol_isolation.py`
  （`PROTO_ALLOWED` 派生 + 多形态投毒 + R4 禁令）、`scripts/lib/interconnect_field_contracts.py`（R3 收紧 + 投毒）、
  `include/interconnect/proto/pilot_mem/pilot_mem_adapter.h`（`WSkid` 必填 `rst_n` + flush）及 call sites、
  `tests/test_interconnect_dual.cpp`（+11 dual pairs 与 WSkid 调用点）、`tests/test_interconnect_mem_mapped.cpp`（WSkid 调用点 + 复位用例）、
  `tests/CMakeLists.txt`、`examples/CMakeLists.txt`、`.rddf/checks/examples-rtl-sim-exclusions.tsv`、`examples/.non-product-lines`、
  `.github/workflows/ci.yml`、`.rddf/checks/guard-reachability.md`、根 `AGENTS.md`、`include/interconnect/AGENTS.md`、
  `docs/architecture/generic-interconnect-architecture.md`（状态回填）、`docs/CHANGELOG.md`、ADR-094/095 关联/AC 映射。
- **零改动**：`include/axi4/**`、`include/chlib/**`、`include/core/**`、`include/bundle/**`、`src/**`、`examples/stream-*`、
  `include/interconnect/core/**`、`include/interconnect/canonical/**`（A4 保护路径零 diff）。
- **回滚**：删除新增 proto/示例/测试/新脚本/变异证据文件 + 撤回登记表/锚点/CI 修改；既有面零改动 ⇒ 无行为回滚风险。

## Acceptance

- [ ] **AC-1（ADR-094 V1）协议完整性**：11 个新增适配器（`axi4_full`/`axi4_lite`/`apb`/`wishbone_classic`/
  `wishbone_pipelined`/`ahb_lite`/`avalon_mm`/`tilelink_ul`/`tilelink_uh`/`tilelink_c`/`chi`）各具 `Ports + Adapter` +
  字段契约表条目（捕获测试名指向 `tests/test_interconnect_*.cpp` 真实 `TEST_CASE`；每条 tie 绑定捕获测试 + 错 tie 变异必红并登记
  `interconnect-mutation-evidence.md`）+ 手推期望双后端 parity；`axi4_stream` 既有保持；`pilot_mem`/`pilot_noc` 无回归（含
  `WSkid` 必填 `rst_n` + flush 修正）；APB 行列于主题文档 §4（状态由未实施→已实施）。
- [ ] **AC-2（ADR-094 V2）能力 fail-closed 与运行期非法应答**：每协议编译负例 TU（不支持配置）+ 固定 `static_assert` 子串 +
  正例对照编译通过；运行期 WRAP/非法 burst ⇒ 读 `len+1` 拍 `SlaveErr` 末拍 `last` + ID 回显、写收完 W 末拍后保持型
  `wr_resp` `SlaveErr` + ID 回显（不发总线事务）；单拍协议 slave 收到 `len != 0` ⇒ 同型 `SlaveErr` 显式报错；
  窄传输 `size != log2(DW/8)` 仅对 `axi4_full`/`axi4_lite`/`ahb_lite` 报 `SlaveErr`（`pilot_mem` 豁免）；
  TL `a_size < size` 子字访问 + TL-UL 非法参数 `Denied`（见 ADR-094 §6.3/§6.4）；L2 落点与三条防死锁不变量（§6.4）。
- [ ] **AC-3（ADR-094 V3）旧面零变化**：基线 `68de7fe8` 下零 diff 命令（含 `include/interconnect/core/**`、`canonical/**`）为空；
  既有回归命令清单通过；carve-out 仅限本 improvement 列出的允许范围。
- [ ] **AC-4（ADR-094 V4）AXI4 Full/Lite 行为 + 复位**：Full 单拍 + INCR/FIXED 多拍 / W-before-AW skid / ID 回显 /
  运行期 WRAP 拒收 / 错误映射 / 变异；Lite 单拍退化与 tie 捕获（`id=0/len=0/burst=INCR`）+
  `awsize/arsize` 转接 + 窄传 `SlaveErr` + `awprot/arprot` 丢弃（§6.3/D2 表）；Ports 断言无 `wid`、
  `awlen/arlen`=8 位、`awprot/arprot`=3 位；`WSkid` 存拍未释放时复位 ⇒ 复位后首笔写无旧 W 拍（去 flush 变异必红）；
  新层适配器/示例不引用旧 `include/axi4/**` 引擎（R4 扫描 + 反向自证）。
- [ ] **AC-5（ADR-094 V5 + §6.1/§6.3）TL/CHI 边界与映射**：仅协议层通道/包接口；L1/Core 无一致性状态机；
  §6.1 opcode 表/闭集拒收/`dst=TgtID`/`DST_W`/TL-C E opcode tie 0 落字段表（含新增独立小节 + `interconnect_field_contracts.py` R5 校验与投毒）；
  `a_mask` 按四象限（`master_in` 校验/丢弃、`slave_out` 生成）/ TL 子字访问与换算（禁负移位、非对齐/超 `kMaxBeats`/TL-UL 多拍 ⇒ `Denied`）/
  CHI `last` 生成剥离 / `d_denied`/`d_corrupt` 映射各有捕获测试；credit/retry/CRC/snoop 显式排除；`ExtraHeader` 透传用例；
  flit 顶层 ≤64 位；PacketChannel 不合成协议级错误包；TL-C/CHI 示例断言「正向阻塞时反向通道独立推进」。
- [ ] **AC-6（ADR-094 V6 + 簿记）结构与护栏**：L1 协议无关性扫描（黑名单随字段表派生；`PROTO_ALLOWED` 契约派生 +
  ／「名单内空占位目录 / 有目录无 adapter / 有 adapter 无表行 / 有表行无目录」多形态投毒）；R4 旧 AXI4 引擎/旧方言禁令扫描
  + 反向自证；字段表 R3 收紧 + R5（§6.1 PacketChannel opcode 命名空间表）校验 + 投毒；`fields.h` kOp* 仅 MemMapped 注记；
  单时钟域/顶层平铺端口结构检查；新脚本/护栏挂 `ci.yml` + `guard-reachability.md`；
  根 `AGENTS.md` 四锚点 + main() 计数 + 护栏索引两处计数同步且 `verify_agents_size.sh`（≤72 KiB）通过；预算相关护栏通过。
- [ ] **AC-7（ADR-094 V7 + 文档/映射）**：实施后状态回填（主题文档 §4 状态/§9 交付、ADR-094/095「关联 change / AC 映射」、
  `docs/CHANGELOG.md`、`include/interconnect/AGENTS.md` 术语「四象限」/「显式通道模型」）；spec delta 更新
  `generic-interconnect-contract`（矩阵 Requirement 含 APB/状态/examples 义务）且 `verify_openspec_delta.sh` 通过；
  ADR-092/093 已有 dated addendum 指针确认在位。
- [ ] **AC-8（ADR-095 V1）示例目录/文件齐全**：12 协议（含 `axi4_stream`）各 `<proto>_example_top.h`（无 `main`）+
  `tb_<proto>_example.cpp`（有 `main`）；`examples/interconnect/AGENTS.md` + `CMakeLists.txt`；无 `TEST_CASE`、
  无 `examples/interconnect/tests/`；`grep '^int main'` 只命中 tb。
- [ ] **AC-9（ADR-095 V2/V3）示例可运行与守恒**：`./run_all_ported_tests.sh` 全绿（含新增示例）；每示例 `RESULT: checks=N fails=0`
  （N>0、失败非零）；断言为手推期望且含 ≥1 条协议独有区分断言；不使用旧 `include/axi4/**` 引擎；每个示例在
  `CH_TRACKED_EXAMPLE_TARGETS`（35→47）且逐行登记 `examples-rtl-sim-exclusions.tsv`（12→24，reason/return_condition）⇒
  `verify_examples_rtl_sim_coverage.sh` 绿；`examples/.non-product-lines` 已登记；`verify_example_test_wiring.sh` /
  `verify_example_assertion_quality.sh` / `verify_docs_links.sh` / `verify_runtime_budget_registry.sh` 绿。
- [ ] **AC-10（ADR-095 V4）emit-only smoke**：`scripts/verify_examples_interconnect_emit.sh` 遍历全部示例 `--emit-rtl --out <dir>`
  （exit 0 + manifest/产物存在；复用 `rtl_emit/cli.h`；缺 `--out`/未知参数 exit 2；诊断 exit 1；不污染 CWD）；
  `--self-test` 投毒（悬空输入 / 未具名端口 / `PROTO_ALLOWED` 派生空转 / 假绿）必红 → 还原复绿；挂 `ci.yml` +
  `guard-reachability.md` 双向登记。
- [ ] **AC-11（ADR-095 V5/V6）簿记与边界**：既有 examples/tests 文件不变（carve-out：`tests/test_interconnect_mem_mapped.cpp`、
  `tests/test_interconnect_dual.cpp` 的 WSkid 调用点 + 新增复位用例）；根 AGENTS 快照/锚点、`examples/CMakeLists.txt` /
  落选表头部计数同步；`verify_agents_size.sh` 通过；TL-C/CHI 示例为点对点独立通道链路并标注「仅协议层接口」；无路由/仲裁/一致性引擎。

## 用户可见变更

（本段按 `.rddf/checks/public-api-surface.md` 的载体机制填写 —— 每个归档 change MUST 一行以上，下游可发现性是唯一目的。）

- **新增公开 API（新层独立并行）**：`include/interconnect/proto/<proto>/**` 11 个真实协议 L2 适配器
  （`axi4_full` / `axi4_lite` / `apb` / `wishbone_classic` / `wishbone_pipelined` / `ahb_lite` /
  `avalon_mm` / `tilelink_ul` / `tilelink_uh` / `tilelink_c` / `chi`，各 `Ports + Adapter`）；
  共享 `include/interconnect/l2_err_gate.h` 与 `include/interconnect/proto/tilelink_mm_core.h`。
- **行为变更（签名收紧，下游需复核）**：`PilotMemAdapter::WSkid` 签名改为 `WSkid(MP &p, ch_bool rst_n)`
  —— `rst_n` **必填、无默认值**（复位时 flush 存拍），既有调用点必须显式传 `rst_n`。
- **新增示例**：`examples/interconnect/<proto>/` 12 协议示例集（含既有 `axi4_stream`）与
  `scripts/verify_examples_interconnect_emit.sh` 新护栏。
- **零改动**：`include/chlib/**`、`include/core/**`、`include/bundle/**`、`include/axi4/**`、`src/**`、
  `include/interconnect/{core,canonical}/**`、`examples/stream-*`；无公开符号移除 / 改名。

