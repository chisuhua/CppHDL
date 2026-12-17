# generic-interconnect-architecture-2026-12 Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [x]`) syntax for tracking.
>
> 权威引用：决策 = ADR-092 / ADR-093（Accepted · 2026-12-17）；主题文档 =
> `docs/architecture/generic-interconnect-architecture.md`；change-local 增量 =
> `openspec/changes/generic-interconnect-architecture-2026-12/design.md`。
>
> 约定：每个任务末尾先跑对应 ctest/compile-fail 判据，再做一次对应的**映射变异**（改坏 → 必红 →
> 还原 → **全量重建** → 复绿），记录到 `.rddf/reviews/generic-interconnect-architecture-2026-12-verify.md`。
> 手推表（W-before-AW skid 拍表 / DECERR 拍表）在实现与仿真**之前**落该文件，禁抄仿真输出。

**Goal:** 交付 P0（P0a–P0e）：独立并行的通用可插拔互连层——协议无关 L1 Core + 三族规范 profile
（MemMapped / StreamLink / PacketChannel）+ 三个 pilot 适配器（`pilot_mem` 合成 / `axi4_stream` 真实 /
`pilot_noc` 自定义 NoC）+ 两张登记表 + 护栏扩展 + 宽 payload 产物面 + 双后端 parity。

**Architecture:** 三层分层（L0 `ch_stream` → L1 协议无关 Fabric Core → L2 协议适配器）。L1 Core 为
类模板 helper（非 `Component`），解码/仲裁/缓冲在 `include/interconnect/core/**`，协议字段与通道收敛到
`include/interconnect/proto/<proto>/**`；`window_desc.h` 为中立窗口描述符，与 `include/axi4` 侧共享向量
夹具。既有 `stream-bus` / `include/axi4/**` / `include/chlib/**` / `src/**` 零改动。

**Tech Stack:** C++23 · CMake · Catch2 v3.7.0 · Verilator（双后端 + 产物面 lint）· bash/python3 护栏。

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/interconnect.h` | 公共聚合头（可达全部新公开头） |
| `include/interconnect/window_desc.h` | 中立窗口描述符 + 不重叠 / `N==S` 守卫 |
| `include/interconnect/canonical/fields.h` | 规范字段编码常量（`opcode`/`resp`/`burst`） |
| `include/interconnect/canonical/mem_mapped.h` | MemMapped 五条规范流 bundle |
| `include/interconnect/canonical/stream_link.h` | StreamLink 规范 beat + 可选 sideband |
| `include/interconnect/canonical/packet_channel.h` | PacketChannel 每通道 payload + `ExtraHeader` |
| `include/interconnect/core/mem_mapped_core.h` | L1 协议无关 MemMapped Core |
| `include/interconnect/core/packet_channel_core.h` | L1 协议无关 PacketChannel Core |
| `include/interconnect/proto/pilot_mem/pilot_mem_ports.h` | 合成协议 `pilot_mem` 端口面（宿主 `__io`） |
| `include/interconnect/proto/pilot_mem/pilot_mem_adapter.h` | `pilot_mem` L2 适配器（W-before-AW skid） |
| `include/interconnect/proto/axi4_stream/axi4_stream_ports.h` | AXI4-Stream 端口面 |
| `include/interconnect/proto/axi4_stream/axi4_stream_adapter.h` | AXI4-Stream → StreamLink 适配器 |
| `include/interconnect/proto/pilot_noc/pilot_noc_ports.h` | 自定义 NoC 协议端口面 |
| `include/interconnect/proto/pilot_noc/pilot_noc_adapter.h` | 自定义 NoC 适配器（`ExtraHeader` 透传） |
| `include/interconnect/AGENTS.md` | 新目录规则/边界指引 |
| `.rddf/checks/interconnect-canonical-fields.md` | 规范字段登记表 |
| `.rddf/checks/interconnect-adapter-field-contracts.md` | 适配器字段处置/tie 登记表 |
| `scripts/verify_interconnect_protocol_isolation.sh` | A1 协议无关性护栏 |
| `scripts/lib/interconnect_protocol_isolation.py` | A1 扫描解析器（词表/自测） |
| `scripts/verify_interconnect_field_contracts.sh` | A6 登记表 schema/交叉引用护栏 |
| `scripts/lib/interconnect_field_contracts.py` | A6 表解析器 |
| `scripts/verify_interconnect_window_guard.sh` | 窗口共享夹具双跑 + 变异自检 |
| `scripts/lib/stream_ready_ownership.py` | 扩扫描面 `include/interconnect/**` + 新发现规则（改） |
| `scripts/verify_axi_window_overlap_guard.sh` | G5 发现根扩至 `include/interconnect/**`（改） |

### Tests

| File | Responsibility |
|---|---|
| `tests/interconnect_fixture.h` | 测试共用 Ports/wrapper 与辅助 |
| `tests/interconnect_window_vectors.h` | 共享窗口向量夹具（双侧双跑） |
| `tests/test_interconnect_mem_mapped.cpp` | `pilot_mem` + MemMapped Core 单后端判据（A1 mock/A2a/A3） |
| `tests/test_interconnect_stream_link.cpp` | StreamLink / AXI4-Stream 判据（A2b） |
| `tests/test_interconnect_packet_channel.cpp` | PacketChannel / `pilot_noc` 判据（A2c） |
| `tests/test_interconnect_dual.cpp` | 三族 pilot 双后端 parity（A2a–A2c） |
| `tests/test_interconnect_wide.cpp` | 宽 payload（<64/=64/>64）与顶层拆分判据（A2d） |
| `tests/compile_fail/interconnect_burst_single_beat.cpp` | 单拍协议请求 burst 负例 |
| `tests/compile_fail/interconnect_wrap_unsupported.cpp` | WRAP 负例 |
| `tests/compile_fail/interconnect_multi_outstanding.cpp` | 多 outstanding 负例 |
| `tests/compile_fail/interconnect_disabled_opcode.cpp` | 编译期禁用 opcode 负例 |
| `tests/compile_fail/interconnect_cross_family.cpp` | 隐式跨族连接负例 |
| `tests/compile_fail/interconnect_window_overlap.cpp` | 窗口重叠负例 |
| `tests/compile_fail/interconnect_n_ne_s.cpp` | `N!=S` 负例 |
| `tests/compile_fail/interconnect_extra_header_too_wide.cpp` | 超宽 `ExtraHeader` 负例 |
| `tests/compile_fail/interconnect_no_tlast_multibeat.cpp` | 无 TLAST 多拍负例 |
| `tests/compile_fail/interconnect_ports_outside_io.cpp` | `XxxPorts` 脱离宿主 `__io` 负例 |
| `tests/compile_fail/connect_rst_n_in_ports.cpp` | `rst_n` 放进 `XxxPorts` 负例 |

---

### Task 1 (P0a): 脚手架 + 中立窗口描述符 + 两张登记表 schema + 护栏骨架

**Files:**
- Create: `include/interconnect.h`
- Create: `include/interconnect/window_desc.h`
- Create: `include/interconnect/canonical/fields.h`
- Create: `include/interconnect/AGENTS.md`
- Create: `.rddf/checks/interconnect-canonical-fields.md`
- Create: `.rddf/checks/interconnect-adapter-field-contracts.md`
- Create: `tests/interconnect_window_vectors.h`
- Create: `tests/test_interconnect_scaffold.cpp`
- Create: `scripts/verify_interconnect_field_contracts.sh`
- Create: `scripts/lib/interconnect_field_contracts.py`
- Modify: `tests/CMakeLists.txt`
- Modify: `.rddf/checks/public-api-surface.md`

- [x] Step 1 (Red): 写 `tests/test_interconnect_scaffold.cpp`——`include/interconnect.h` 可 include；
      窗口合法/相邻/重叠/单窗非法/边界向量手推表（`WindowTable<N,S>`）先写判定断言 → 编译/断言失败；同时
      写两张登记表的最小 schema fixture，`verify_interconnect_field_contracts.sh` 首跑预期红。
- [x] Step 2: 写 `window_desc.h`（`WindowDesc`、`WindowTable`、`static_assert` 不重叠 + `N==S`，固定
      诊断 token `interconnect-window-overlap` / `interconnect-window-n-ne-s`）、`canonical/fields.h`
      （`opcode`/`resp`/`burst` 常量 + 保留位）、`interconnect.h` 聚合头（P0a 先只含已存在的头）；
      两张表按 design §4 schema 建表；写 A6 护栏解析器（schema/交叉引用/捕获测试名存在）。
- [x] Step 3 (Green): 编译 scaffold 测试（空壳无占位 adapter）+ 共享窗口向量在 `window_desc.h` 侧
      通过；A6 护栏自检绿；`tests/CMakeLists.txt` 注册 `test_interconnect_scaffold`（`LABELS "base"`）。
- [x] Step 4: 变异：把 `window_desc.h` 的重叠判据 `>=` 改成 `>` ⇒ 相邻窗口误判/夹具红；把 `N==S`
      断言移除 ⇒ 负例编译过/守卫红；逐条还原并**全量重建**复绿。
- [x] Step 5: 登记 `.rddf/checks/public-api-surface.md` += `include/interconnect.h`；`include/AGENTS.md`
      新增 `interconnect/`；`include/interconnect/AGENTS.md` 写边界；commit（按路径显式 add）。

### Task 2 (P0b-1): 规范 MemMapped bundle + L1 协议无关 MemMapped Core

**Files:**
- Create: `include/interconnect/canonical/mem_mapped.h`
- Create: `include/interconnect/core/mem_mapped_core.h`
- Create: `tests/test_interconnect_core.cpp`
- Modify: `include/interconnect.h`
- Modify: `tests/CMakeLists.txt`

- [x] Step 1 (Red): 写 Core 判据测试（mock 协议仅用规范 profile，不 include 任何 `proto/**`）：
      单拍/INCR 多拍读写手推值；≥2 master 争用同 slave（不交织、stall 期 payload/select 不变、
      per-slave 串行、指针让位 + 有限拍内每 master 至少授权 1 次）；读写同 slave 独立并存；
      写完成 = `wr_resp` 握手 / 读完成 = `rd_beat.last` 握手；无在途响应载荷清 0（串线激励）；
      同窗口复位 → 红。
- [x] Step 2: 写 `canonical/mem_mapped.h` 五个 Bundle（`bundle_base` + `CH_BUNDLE_FIELDS_T`）；写
      `core/mem_mapped_core.h`（`build(m, s, map, rst_n)`；静态译码 + live-until-locked 命令面 +
      per-slave 双向 `act/route/ptr` + W 平面锁 + 读/写完成释放 + 错误应答 + 空闲清 0 + 复位）。
      复用 `window_desc.h` 的 `Map::decode` / `N==S`。
- [x] Step 3 (Green): `tests/test_interconnect_core.cpp` 全绿（interpreter）；`verify_interconnect_protocol_isolation.sh`
      首版（此任务末新建）扫描 `core/**` + `canonical/**` 零协议词命中。
- [x] Step 4: 变异：把读释放条件改为任一 `r_fire` 即清、把 per-slave 门控改为全局 `any_act`、
      把写释放改为 `wr_beat.last` 即清、把空闲响应清 0 去掉 ⇒ 对应判据逐条红；还原 + 全量重建复绿。
- [x] Step 5: `tests/CMakeLists.txt` 注册 target；commit。

### Task 3 (P0b-2): `pilot_mem` 适配器（合成 MemMapped 协议，非 AXI4）+ A2a 全判据

**Files:**
- Create: `include/interconnect/proto/pilot_mem/pilot_mem_ports.h`
- Create: `include/interconnect/proto/pilot_mem/pilot_mem_adapter.h`
- Create: `tests/test_interconnect_mem_mapped.cpp`
- Modify: `include/interconnect.h`
- Modify: `tests/CMakeLists.txt`
- Create: `.rddf/reviews/generic-interconnect-architecture-2026-12-verify.md`
- Modify: `.rddf/checks/interconnect-adapter-field-contracts.md`

- [x] Step 1 (Red): **先**把 W-before-AW 手推表（默认 `W_SKID_DEPTH=1`：深度/满时反压拍/释放拍点）
      写进 `.rddf/reviews/generic-interconnect-architecture-2026-12-verify.md`；写 `pilot_mem` 判据：
      单拍 + INCR 多拍、W 先于 AW（缓冲/反压/按序释放）、非默认窗口映射实例的未映射 DECERR
      （读 `len+1` 拍末拍 `last` + ID 回显；写保持型 `wr_resp`）、运行期不支持 opcode 的 DECERR、
      `size`/窄传输字节道与 `wstrb`、缺失字段 tie（id/corrupt 等）、双后端 parity（`DUAL_BACKEND_TEST_PAIR`
      在 Task 6 统一）→ 红。
- [x] Step 2: 写 `pilot_mem` 的 `Ports`（宿主 `__io` 内，叶子全 `ch_in/ch_out`；`rst_n` 留 wrapper 根级）
      + `Adapter`（通道映射；W skid；缺失字段按字段契约表 tie；运行期 opcode 受支持集合编译期配置）；
      在字段契约表登记每条 tie + 捕获测试名。
- [x] Step 3 (Green): `tests/test_interconnect_mem_mapped.cpp` 全绿；A1 mock 判据通过（Core 不引用
      `pilot_mem` 头）；A3 中单拍请求 burst / 禁用 opcode / 超能力配置负例 TU 落地（compile-fail harness）。
- [x] Step 4: 变异：skid 深度 1→0（删缓冲）/ 缓冲满时仍 `wready=1` / 释放提前 1 拍 / tie 位宽改错 /
      未支持 opcode 静默当 Get ⇒ 对应测试红；还原 + 全量重建复绿，把「手推表预测值 == 仿真观测」登记。
- [x] Step 5: 字段契约表补齐；commit（P0b 批）。

### Task 4 (P0c): StreamLink 规范 beat + 真实 AXI4-Stream 适配器

**Files:**
- Create: `include/interconnect/canonical/stream_link.h`
- Create: `include/interconnect/proto/axi4_stream/axi4_stream_ports.h`
- Create: `include/interconnect/proto/axi4_stream/axi4_stream_adapter.h`
- Create: `tests/test_interconnect_stream_link.cpp`
- Modify: `include/interconnect.h`
- Modify: `tests/CMakeLists.txt`
- Modify: `.rddf/checks/interconnect-adapter-field-contracts.md`

- [x] Step 1 (Red): 写 StreamLink / AXI4-Stream 判据：握手/反压、`TLAST` 末拍、stall 期 payload 不变、
      可选 sideband 缺省、无 TLAST 多拍编译期拒收（负例 TU + 正例对照）→ 红。
- [x] Step 2: 写 `canonical/stream_link.h`（`LinkBeat<DW, Sideband>` + `StaticLinkTraits` 的 TLAST 强制）；
      写 `axi4_stream_{ports,adapter}.h`（`tdata/tvalid/tready/tlast` + 可选 `tkeep/tstrb/tuser` 缺省 tie；
      字段契约表登记缺省 sideband）；不改 `core/**`。
- [x] Step 3 (Green): 判据绿（interpreter）；断言 `include/interconnect/core/**` 自 Task 2 以来 diff 为空。
- [x] Step 4: 变异：TLAST 丢失/提前、反压时 payload 改变、sideband 缺省位宽错 ⇒ 对应测试红；还原 +
      全量重建复绿。
- [x] Step 5: 字段契约表补齐；commit（P0c 批）。

### Task 5 (P0d): PacketChannel 规范 + 自定义 NoC pilot `pilot_noc`（`ExtraHeader` · ≥2 通道 · 反向通道）

**Files:**
- Create: `include/interconnect/canonical/packet_channel.h`
- Create: `include/interconnect/core/packet_channel_core.h`
- Create: `include/interconnect/proto/pilot_noc/pilot_noc_ports.h`
- Create: `include/interconnect/proto/pilot_noc/pilot_noc_adapter.h`
- Create: `tests/test_interconnect_packet_channel.cpp`
- Modify: `include/interconnect.h`
- Modify: `tests/CMakeLists.txt`
- Modify: `.rddf/checks/interconnect-adapter-field-contracts.md`

- [x] Step 1 (Red): 写判据：≥2 通道独立（ch0/ch1）+ 反向通道（`rev`，最少字段通道：仅 `sink`/`dst`/`opcode`/`last`）；
      正向阻塞时反向通道在有限拍内独立推进；单通道长期 stall 不拖死其它通道；`ExtraHeader` 哨兵在反压/多拍下
      逐位不变；**Core 零感知**（Core 源码不引用 `ExtraHeader`/自定义字段；新增 `pilot_noc` 时 `core/**` diff 为空）；
      无消费者空 Trait/空模板参数检查 → 红。
- [x] Step 2: 写 `canonical/packet_channel.h`（每通道 `Payload_c` + 强制 `dst`/`opcode`/`last` +
      `ExtraHeader`）；`core/packet_channel_core.h`（每通道独立仲裁/缓冲，禁止跨通道共享 outstanding 锁；
      Core 只解释 `dst`/`opcode`/`last` 并透传扩展头）；`pilot_noc` Ports/Adapter。
- [x] Step 3 (Green): 判据全绿（interpreter）；`core/**` diff（相对 Task 2 后 Core 版本）为空。
- [x] Step 4: 变异：去掉 `ExtraHeader` 透传/翻转哨兵位、共享跨通道锁、反向通道随正向阻塞 ⇒ 判据红；
      还原 + 全量重建复绿。
- [x] Step 5: 字段契约表补齐；commit（P0d 批）。

### Task 6 (P0e): 双后端 parity + 宽 payload 产物面 + 编译负例全集 + 护栏扩展 + 文档/锚点

**Files:**
- Create: `tests/test_interconnect_dual.cpp`
- Create: `tests/test_interconnect_wide.cpp`
- Create: `tests/compile_fail/interconnect_burst_single_beat.cpp`
- Create: `tests/compile_fail/interconnect_wrap_unsupported.cpp`
- Create: `tests/compile_fail/interconnect_multi_outstanding.cpp`
- Create: `tests/compile_fail/interconnect_disabled_opcode.cpp`
- Create: `tests/compile_fail/interconnect_cross_family.cpp`
- Create: `tests/compile_fail/interconnect_window_overlap.cpp`
- Create: `tests/compile_fail/interconnect_n_ne_s.cpp`
- Create: `tests/compile_fail/interconnect_extra_header_too_wide.cpp`
- Create: `tests/compile_fail/interconnect_no_tlast_multibeat.cpp`
- Create: `tests/compile_fail/interconnect_ports_outside_io.cpp`
- Create: `tests/compile_fail/connect_rst_n_in_ports.cpp`
- Create: `scripts/verify_interconnect_protocol_isolation.sh`
- Create: `scripts/lib/interconnect_protocol_isolation.py`
- Create: `scripts/verify_interconnect_window_guard.sh`
- Modify: `scripts/lib/stream_ready_ownership.py`
- Modify: `scripts/verify_axi_window_overlap_guard.sh`
- Modify: `tests/CMakeLists.txt`
- Modify: `.github/workflows/ci.yml`
- Modify: `.rddf/checks/guard-reachability.md`
- Modify: `.rddf/checks/public-api-surface.md`
- Modify: `docs/architecture/generic-interconnect-architecture.md`
- Modify: `docs/CHANGELOG.md`
- Modify: `docs/adr/ADR-092-generic-interconnect-layering-and-canonical-model.md`
- Modify: `docs/adr/ADR-093-protocol-adapter-contract-and-capability-matrix.md`
- Modify: `AGENTS.md`

- [x] Step 1 (Red): 写 `test_interconnect_dual.cpp`（三族 pilot 双后端 `DUAL_BACKEND_TEST_PAIR`，覆盖
      数据通路/反压/复位/DECERR/`ExtraHeader` 哨兵）；写 `test_interconnect_wide.cpp`（内部 <64/=64/>64 与
      顶层拆分重组 + `--emit-rtl` 产物 lint，`stream_width_adapter` 只用于无内联头纯数据 beat）；写编译负例
      TU 全集（固定 `static_assert` token）+ 正例对照；护栏自测（投毒 → 红）→ 红。
- [x] Step 2: 完成 `verify_interconnect_protocol_isolation`（剥注释/字符串 + 词边界 + 黑名单派生 +
      注释不误报反向自测）；扩 `stream_ready_ownership.py` 扫描面/发现规则/非空 >0/投毒；
      `verify_interconnect_window_guard` 双跑共享夹具 + 单侧变异自检；`verify_axi_window_overlap_guard.sh`
      G5 多根扫描；`ci.yml` + `guard-reachability.md`（用 `--render`）双向登记；脚本 `100755`。
- [x] Step 3 (Green): 新 ctest target 全绿（`LABELS "base"` / `add_dual_backend_test`）；宽 payload 产物面
      lint 通过；负例全部按期望编译失败；护栏 `--self-test` 全绿。
- [x] Step 4: 锚点修正（复算后更新）：`CTEST_TOTAL` lib、`VERILATOR_E2E_TOTAL` lib、
      `DUAL_BACKEND_PARITY_TOTAL` / `_PAIRS`（lib 计入历史 `riscv-mini` 组）、root `AGENTS.md` Test counts
      快照；文档同步（主题文档矩阵状态「pilot（合成协议）/未实施」、`docs/CHANGELOG.md`、ADR 关联
      change/AC 映射、`include/AGENTS.md`、`public-api-surface.md`）；保护路径基线 diff 为空（A4）。
- [x] Step 5: 全量 `cmake --build build -j$(nproc)` + 回归清单（`ctest -L base`、`ctest -L verilator_e2e`、
      `bash scripts/run_all_samples.sh`）+ 改动护栏全绿 + 遗留清扫复核 → commit。
