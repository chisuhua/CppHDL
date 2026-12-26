---
name: stream-component-library-2026-12
priority: P1
source: 用户 2026-12-25 裁决（目标 A+B 都要 · 分两条独立 change；仓外「用 C++ 组装自己的设计」⇒ oracle 判定的
  Component 形态 stream 库空档成立）+ oracle 架构审查 ses_d59ec8ed2ffe44CRni7qF6cV1Q（判定 REJECT「三合一 + 整体搬迁」原案 ·
  采纳「薄适配器 / 零算法 / 不制造第三份行为真相 / `chlib` 不退成私有实现细节」）
  + 资产矩阵 .rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md §A5-4（A 不依赖 B）
phase: phase-6
category: core-impl
type: feature
状态: "✅ **已完成并归档**（2026-12-26 归档） · 原记录：approved（brainstorm 5 段已获用户 2026-12-25 确认 · **metis gap 分析第 1 轮已逐条处置**（见「## metis 结论」）· **已批准**（2026-12-25 planner 批准 · **ADR-100 Accepted**（2026-12-25 用户签批） · 待 builder P0））"
状态依据: 用户 2026-12-25 确认 brainstorm 呈现的 5 段（架构依据 / 范围 / 关键场景 / 技术约束 / 验收标准）；
  metis 第 1 轮（2026-12-25）14 条 finding 已逐条处置并回写本稿（🔴 8 / 🟠 5 / 🟡 1）；待 planner 批准。
created_at: 2026-12-25
evidence: unmeasured
依赖: ADR-092, ADR-091, ADR-099, ADR-075, ADR-072, ADR-054
roadmap_ref:
  project_id: 层次化父侧落点收口 + mem 端口实参跨层支持 + RV32I ISA 缺口 + PortPolicy 三档分化
  phase: phase-6
---

# Improvement: `include/ch-stream` Component 形态 stream 组件库（pilot：Mux）

**主题**: stream-bus 产品线并行轨（ADR-088 · FullAdapter · stream SoC · golden 差分）

- **关联 ADR**: `docs/adr/ADR-100-ch-stream-component-library.md`（**Proposed** · 2026-12-25 双审闭合 · **待用户签批转
  Accepted**）· ADR-092 D1（L0 不改语义）· ADR-091（含 D3.7 普通 select 行为不变）· ADR-099 D4/D7（库边界范式）·
  ADR-075 E1（端口具名）· ADR-072 D1（产品端口面）· ADR-054（ready 链形态 E）
- **关联 change**: `openspec/changes/stream-component-library-2026-12/`（待 builder P0 由本 improvement 生成）
- **上游依赖**: 无 —— **A 不依赖 B**（资产矩阵 §A5-4）⇒ 可与 `axi4-legacy-retirement-2026-12` 并行
- **审稿指针**: `.rddf/reviews/ADR-100-ch-stream-component-library.md`
- **资产矩阵**: `.rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md`（24 头逐项裁决 · 依赖闭包 · 分批顺序）


## metis 结论

- **第 1 轮（2026-12-25 · 14 条 finding）已逐条处置**（🔴 8 / 🟠 5 / 🟡 1）：

  1. 🔴 **`select` 端口全篇缺席**（自相矛盾：`chlib::stream_mux` 的第二入参就是
     `ch_uint<compute_idx_width(N_INPUTS)> select`，`include/chlib/stream.h:1093-1096`；`examples/stream/stream_mux_top.h:55`
     有 `ch_in<ch_uint<2>> select{"select"}`）⇒ ⇒ 已写入 `## What Changes` 的端口面定义、`## 范围` 的技术约束
     （成员清单补 `select`）· §A3 期望集 · §A4 越界期望（`select ∉ [0,N)` ⇒ `out_valid == 0` **且** 全部
     `in[i]_ready == 0` · 依据 `include/chlib/stream.h:1112-1120` + `:1149-1154` 实测语义）。
  2. 🔴 **测试文件撞名**：`tests/test_ch_stream.cpp` **已存在**（311 行 · `tests/CMakeLists.txt:1022`
     `add_catch_test(test_ch_stream test_ch_stream.cpp)`）⇒ ⇒ 新测试改名 **`tests/test_ch_stream_mux.cpp`**（target
     `test_ch_stream_mux`）+ §A9 前置「`ctest -N | grep test_ch_stream_mux` 唯一」。
  3. 🔴 **「端口结构体支持路数参数化」是先例误读** —— 先例 `axi4::FullMasterPorts`
     （`include/axi4/stream_interconnect.h:30-73`）与 `canonical::MemMappedMasterPorts`
     （`include/interconnect/canonical/mem_mapped.h:172-226`）**只参数化位宽**，成员是**固定字段集合**（30 / 32 根直接
     `ch_in`/`ch_out`），**无数组、无路数参数**；路数扩展走「每路一个具名实例 + 唯一前缀」。仓内 `__io` 内
     `std::array<ch_in/ch_out, N>` 成员 = **零先例**（实测：`include/axi4/axi_lite_crossbar.h:418` 的 `std::array` 是
     `describe()` 内的**局部变量**，非 `__io` 成员）⇒ ⇒ **端口面方案降级为「待探针验证的候选形态」**：候选形态 A
     （结构体 + `std::array<StreamPorts<T>, N>`，构造期按 `"in" + i + "_"` 注入前缀）/ 回退形态 B（`N ∈ {2,4,8}`
     固定小集 + `if constexpr` 显式成员）；**change 的第 1 个 task = 可失败探针**（`tests/fixtures/ch_stream_ports/`）
     证明形态 A 的 N 根端口逐根以 `in{i}_*` 出现且**无** `unnamed_*`，探针不成 ⇒ 回退 B 并把结论写回本稿 + design。
     同时**如实注明**：`scripts/lib/port_naming.py:206-209,259-270` 的正则只抓**直接** `ch_in/ch_out ident` 成员
     ⇒ **模板化结构体 / 数组成员不在 `verify_port_naming.sh` 覆盖集内** ⇒ 本库的具名端口判据 = §A3 的**产物端口表**，
     不是该静态护栏。
  4. 🔴 **`N >= 2` 的承重件错位**：`chlib::stream_mux` **本身无**该断言（只有 `stream_mux_with_select` 有，
     `include/chlib/stream.h:1275`）⇒ ⇒ 改由**新 wrapper 自带**类作用域
     `static_assert(N >= 2, "ch_stream_component_n_violation: N MUST be >= 2")`；§A6 断言该 **token**，
     且**不以** `chlib::stream_mux` 直接实例化 N=1 作为负例依据。
  5. 🔴 **example-only 头登记缺失**：新库头若库侧消费者 == 0 ⇒ 撞 `scripts/verify_example_only_headers.sh`
     ⇒ ⇒ 已补：新增条目进 `.rddf/checks/example-only-headers.tsv`（**每个新头一条**）+ 脚本锚点
     `EXPECTED=69 → 70`（按新头数递增）+ §A1 加具名命令。
  6. 🔴 **仓外安装面 AC 缺失**（`CMakeLists.txt:282` 的 `install(DIRECTORY include/ DESTINATION include/cpp-hdl)` 会自动
     带走新头，但**无人验证仓外能编**；且 `install(EXPORT …)` / `cpphdlConfig.cmake` **不存在** ⇒ 仓外路径只有
     `-I<prefix>/include/cpp-hdl` + 手工链 `libcpphdl.so`）⇒ ⇒ 已补 **§A11**（安装后仅用安装树 include 编一个
     consumer TU）+ 仓外入口（聚合头 `include/ch-stream.h`）+ 用户视角文档落点。
  7. 🔴 **依赖白名单字面必红 + 反向集合漏项**：允许集**显式补**基础设施头 `ch.hpp` / `component.h`
     （先例 `include/ch-dev/ch_mem_mapped_ram_slave.h:23-24` 同样 include 这两个）；**MUST NOT 反向集合**改为
     「允许集之补集」全量列出：含 **`chlib/**`（L0 不得反向依赖新库 · ADR-092 D1）** + `core/**` + `bundle/**` +
     `interconnect/**` + `axi4/**` + `cpu/**` + `ch-cpu/**` + `ch-cache/**` + `ch-dev/**`。
  8. 🟠 **端口访问路径二口径并存**（`技术约束` 列平铺名 vs `What Changes` 说结构体嵌套）⇒ ⇒ 钉死**单一口径**：
     **端口名 = 前缀 + 成员名**（如 `in0_payload`）；**C++ 访问路径 = `io().<inst>.<member>`**（struct 形态，
     `cpp_member` 口径见 `docs/developer_guide/patterns/PORT-NAMING-GUIDE.md` §2；先例
     `include/ch-dev/ch_mem_mapped_ram_slave.h:88,129`）。
  9. 🟠 **编译负例缺「失败原因」判据** ⇒ ⇒ §A6 逐条点名：负例 1（`N=1`）断言 token
     `ch_stream_component_n_violation`；负例 2（`T=int`）断言失败来自 `ch_width_v` / `stream_payload_traits`
     实例化 + 正例对照 TU 绿；**`T=bundle` 与 `T=ch_uint<128>` 明确列为不支持**（前者撞仓内「顶层不用 bundle struct」
     规则，后者撞 Verilator 端口 ≤64 位上限）⇒ ⇒ 负例文件落**既有** `tests/compile_fail/`（**已存在 53 个文件**，
     不新建目录）。
  10. 🟠 **构造 / 生命周期约束缺失** ⇒ ⇒ 已补：`ChStreamMux(ch::Component *parent = nullptr,
      const std::string &name = "ch_stream_mux")`；独立测试 MUST 用 `ch::ch_device<ChStreamMux<…>>`，
      `ch_module<…>` 只能出现在某个 `Component::describe()` 内（根 `AGENTS.md` COMPONENT LIFECYCLE ——
      **在 `TEST_CASE` 里直接 `ch_module` 会 SIGSEGV**）；`__io` 内结构体成员 MUST 具备默认构造能力
      （NSDMI 形态）否则 `new (io_storage_) io_type;` 编译不过。
  11. 🟠 **`rst_n` 隐性约束缺失** ⇒ ⇒ 已补 **MUST NOT** 增加 `rst_n`（`chlib::stream_mux` 是纯组合 · 无 `ch_reg`）
      ⇒ ⇒ `scripts/verify_rst_n_wiring.sh` 的 `COMPONENTS_W_RST_N` 与
      `.rddf/checks/input-port-required-registry.md` **均不改**。
  12. 🟠 **幻影脚本引用**：`scripts/build-budget.sh` **不存在**（仓内 `scripts/` 下只有
      `verify_runtime_budget_registry.sh`）⇒ ⇒ 改为**绝对路径** `$HOME/.config/opencode/scripts/build-budget.sh`
      （根 `AGENTS.md` build-budget 投影块明文要求绝对路径）+ 真实成本声明（`add_dual_backend_test` 先例
      `tests/CMakeLists.txt:24` · `TIMEOUT 600` · 每 `(N,T)` 一次 Verilator 编译 · 缓存
      `~/.cache/cpphdl/verilator/<key>/` · 首跑冷构建）。
  13. 🟠 **AC 不可复算**（声明「每条 MUST 有工具证据」但 10 条零命令）⇒ ⇒ 每条 AC 后补 **Evidence:** 命令行；
      §A7/§A8 的 `git diff` 补 **base ref**；§A9 给出**具体增量**（`CTEST_TOTAL` lib **+1** · ⇒ ⚠️ **后续由 ADR-100 的 oracle/critic 复审修正为 `CTEST_TOTAL` **+5**（编译负例 = 3 个独立 CTest）· `DUAL_BACKEND_PARITY_PAIRS` **+4**（`N=2/3/4/8`）** —— 本条的历史口径以订正后为准**。
      `VERILATOR_E2E_TOTAL` lib **+1** · `DUAL_BACKEND_PARITY_TOTAL` **+1** ·
      `DUAL_BACKEND_PARITY_PAIRS` **+3**（N=2 / 4 / 8 各 1 对））+ 复核命令。
  14. 🟡 **命名条文自相矛盾**（原文「不得叫 `ch-stream` 之外的近似名」把目录名与类型名揉在一起）⇒ ⇒ 改写为可
      grep 判据：目录 `include/ch-stream/`；命名空间 `ch::ch_stream_component`；**公开类型名 MUST NOT 以
      `ch_stream` 开头**（用 `ChStreamMux` / `ChStreamMuxPorts`）—— 目录名 `ch-stream` 与既有**类型**名
      `ch_stream<T>` 的区分是刻意的（目录 vs 类型），在 `include/ch-stream/AGENTS.md` 边界表写成一行可 grep 的规则。

## 架构依据

1. **`chlib` 已是行为语义的唯一持有者，且刚被收口**：ADR-091（Accepted）刚完成 `chlib` stream 组合子族的接口缺口收口 ⇒ ⇒ **行为语义完备** ⇒ ⇒ 新库**不得**重实现任何 stream 算法。
2. **L0 定义锁死了新库的位置**：ADR-092 D1 明文「**L0 = 既有 `ch_stream<T>` 及组合子（不改语义）**」⇒ ⇒ 任何 Component 形态的 stream 外壳 MUST 是 L0 之上的**视图** ⇒ ⇒ **`chlib` 不得退成私有实现细节**（会损害其通用组合能力 + 把「第二公开层」误做成「第二语义层」）。
3. **⚠️ 前提订正（oracle 抓出）**：「`chlib` 是纯 functional 库」**错** —— `include/chlib/pipeline.h:60,142,297` · `include/chlib/onehot.h:53` · `include/chlib/forwarding.h:74-75` 已是 Component ⇒ ⇒ 新库的正当理由 =「**建立边界一致、协议无关的 stream 视图层产品族**」（与 `ch-cache`/`ch-cpu`/`ch-dev` 同族范式）+ 仓外可消费，**不是**「`chlib` 缺 Component」。
4. **仓外消费形态已确认**（用户 2026-12-25 裁决）：仓外**用 C++ 组装自己的设计** ⇒ ⇒ oracle 判定的真实空档成立：「仓外 C++ 用户能否以**受支持的库头形式**复用具名 `__io` Component」。
5. **oracle 架构审查的三条硬约束**：MUST 是**薄适配器**（零算法）；**不得**用一套新 Component 实现替换或隐藏 `chlib`（会制造**第三份**行为真相）；**不得**让 `chlib` 退成私有实现细节。
6. **新库边界范式已有先例**：`include/ch-dev`（ADR-099 D4/D7）的「允许 include / 禁止 include 边界表 + 专属护栏（含 `--self-test`）」⇒ ⇒ 新库照此办理 ⇒ ⇒ 边界**可机判**。
7. **端口面约束**（ADR-075 E1 + ADR-072 D1）：框架无反射 ⇒ 未具名端口只能得到 `unnamed_input` 占位 ⇒ ⇒ 端口成员 MUST 全部具名；产品端口面 = 根组件自有 `__io` ⇒ ⇒ 结构体成员 MUST 全部注册为 IO。
8. **命名判据**：目录 `include/ch-stream/` · ns `ch::ch_stream_component` · **公开类型名 MUST NOT 以 `ch_stream` 开头**（`ChStreamMux` / `ChStreamMuxPorts`）⇒ ⇒ 目录名 `ch-stream` 与既有**类型**名 `ch_stream<T>` 的区分是**刻意**的（目录 vs 类型）⇒ ⚠️ **不得**叫 `ch-libext`（与 `include/chlib/` 构成第二套通用组合子库）。
9. **⚠️ 机制前置未验证（诚实登记）**：`__io` 内**数组成员的端口注册语义**（成员名注入 / 构造顺序 / 拷贝语义）**仓内零先例**（先例 `axi4::FullMasterPorts` / `canonical::MemMappedMasterPorts` **只参数化位宽**、成员是固定字段集合）⇒ ⇒ **决策 = 「公开几何先锁 + 探针后选表示机制」**，**不是**「用某种机制」。

## 范围

### In Scope

- 新建 `include/ch-stream/`（ns `ch::ch_stream_component`）+ `AGENTS.md`（**两张**依赖表 + 命名判据 + 几何表）+ **顶层聚合入口 `include/ch-stream.h`**（⇒ MUST 进公开 API 活账「登记清单」，该账扫**顶层** `include/*.h`）。
- **pilot 仅 1 个组件**：`ChStreamMux<N, T>`（`N` = 路数 · `T` = payload 类型）。
- **公开几何先锁**：路数支持集 = **{2, 3, 4, 8}**（**含非 2 次幂 `N=3`** ⇒ 越界编码**可测**）；`N` 之外 ⇒ **编译期拒收**（守卫 token `ch_stream_component_n_violation`）。
- **公开访问面先锁（平铺具名）**：端口名 = `in{i}_payload` / `in{i}_valid` / `in{i}_ready`（`i ∈ [0,N)`）· `select` · `out_payload` / `out_valid` / `out_ready`；**C++ 访问 = 平铺具名成员**（`io().<inst>.in0_payload` … `io().<inst>.select` · `io().<inst>.out_payload`）⇒ ⇒ **端口名与 C++ 成员名同名同形** ⇒ ⇒ ⛔ **不是** `io().<inst>.in[i].payload`（索引形态需额外映射表 + 与既有平铺先例 `examples/stream/stream_mux_top.h:38-59` 不一致 ⇒ 仓外迁移写法要改）。
- **`select` 必带**（`ch_in<ch_uint<compute_idx_width(N)>>`；`include/lnode/literal_ext.h:19-26`：`N=2→1` · `N=3,4→2` · `N=5..8→3`）⇒ ⇒ **越界语义**（`select ∉ [0,N)` ⇒ `out_valid == 0` **且** 全部 `in[i]_ready == 0`）= **既有 `chlib` 语义**（`include/chlib/stream.h:1112-1120` + `:1149-1154`）⇒ ⇒ 本库**原样转出**，不新增语义。
- **普通 select 的调用方义务（本库是**非** safe-select Mux）**：ADR-091 D3.7 明文普通 `ch_uint` select 的 `stream_mux` 行为**回归不变** ⇒ ⇒ 普通 select 在 stall 期**改变会改路由**（组合语义）⇒ ⇒ **调用方 MUST** 在 `out_valid && !out_ready` 期间保持 `select` 与**被选中上游**的 `valid`/`payload` 稳定 ⇒ ⇒ 本库**不得**擅自加 select 锁存（「修」它属**新增行为** ⇒ 违反零算法 ⇒ safe-select 属**另案**）。
- **`T` 支持包络（本 pilot 的设计范围，非 `chlib` 的能力边界）**：`ch_uint<N>` / `ch_bool`；① `T = bundle` = 「**本 pilot 未设计其端口展开形态**」（bundle 成员不注册为组件 IO ⇒ 顶层端口面静默失效 + 仓内 CONVENTIONS「顶层不用 bundle struct」）② `T` 位宽 **> 64** = 「**顶层 Verilator 端口**的 ≤64 位限制，**不是**内部流的普遍限制」（ADR-092:91-92 明确内部规范流可 >64 位）⇒ ⇒ 两者以**显式 trait + `static_assert` token** 拒收（**不**依赖模板实例化的偶然报错）。
- **无 `rst_n`**（纯组合 · `chlib::stream_mux` 无 `ch_reg`）⇒ ⇒ `scripts/verify_rst_n_wiring.sh` 的 `COMPONENTS_W_RST_N` 与 `.rddf/checks/input-port-required-registry.md` **均不改**。
- **表示机制由探针后选（不改公开契约）**：**形态 A**（能生成**同名平铺成员**的参数化结构）**或** **形态 B**（`N ∈ {2,3,4,8}` 的**模板特化** + 显式平铺成员）⇒ ⇒ 探针失败 ⇒ 回退 B（**B 天生平铺 ⇒ API 不变**）**且公开支持集不变** ⇒ ⇒ ⛔ 缩小 `N` 属**公开 API 变更**，必须回写并复审 ADR。
- **专属护栏** `scripts/verify_ch_stream_no_forbidden_dep.sh`：**denylist**（依赖方向）+ **行为调用白名单**（零算法的主约束）+ 反向同守 + `.d` 闭包 + `--self-test` ⇒ 登记 `ci.yml` + `.rddf/checks/guard-reachability.md` + 根 `AGENTS.md` 护栏索引。
- **公开面登记**：顶层头进「登记清单」+ 新公开类型进「新增公开符号」+ `docs/CHANGELOG.md`；example-only 按「**实际被判违规的新头逐条登记**」（⚠️ 被 aggregator 消费的 leaf **不**登记 ⇒ 否则触发 R5）⇒ ⚠️ **豁免不构成移除/退役许可**（它只是消费者证据记账；Zero-Debt 明文「零仓内消费者的公开符号**不算** dead code」，根 `AGENTS.md:366`）。
- 判据用例 `tests/test_ch_stream_mux.cpp`（双后端 parity + 手推期望）+ `tests/compile_fail/ch_stream_*`（**3 个独立负例 TU**）+ 正例对照 TU。

### Out Scope

- ❌ demux / fork / arbiter / safe-select 的 Component 形态 —— pilot 通过后**另立项**扩展。
- ❌ 修改 `include/chlib/**` 的任何公开符号或行为语义（ADR-092 D1）—— **含不得让 `chlib` 反向 include 本库**。
- ❌ 迁移 `examples/stream/*_top.h` —— 留在 examples 承载**具体几何 + 验证源 + RTL 产品交付**；**库组件与示例是「通用外壳 vs 具体交付」关系，不是替代关系**。
- ❌ 触碰 `include/axi4/**`（那是目标 B 的范围）· ❌ canonical MemMapped 侧（interconnect / ch-cache / ch-cpu / ch-dev 的范围）· ❌ `include/interconnect/**` / `include/cpu/**` / `include/ch-cpu/**` / `include/ch-cache/**` / `include/ch-dev/**`。
- ❌ `T = bundle` / `T` 位宽 > 64（**本 pilot 不支持**；作 Out-of-Scope 声明，**不**暗示 `chlib` 不支持）· ❌ `rst_n` 端口。
- ❌ 缩小公开支持集 / 改公开访问形态（属**公开 API 变更** ⇒ 须回写 ADR-100 并复审）。
- ❌ 新增 capability spec 之外的任何 spec 变更（新增走 change 的 spec delta ADDED）。

### 技术约束（MUST / MUST NOT / SHOULD）

- **MUST**：**薄适配器 · 零算法** ⇒ 行为/握手/时序的唯一持有者 = `chlib`（mux ⇒ `chlib::stream_mux`）⇒ ⇒ 零算法由**三层证据**承担：① **依赖护栏**（**只**证分层与依赖方向）② **调用面白名单**（**机判**：剥注释后对 `chlib` 的行为调用符号**只允许** `stream_mux`；**显式禁止** `stream_fork`/`stream_demux`/`stream_arbiter`/`stream_mux_with_select`/`mux<` 等直接算法符号与就地归约）③ 评审 + 手推 golden + 针对性变异（兜底）。
  ⚠️ **不得**把「依赖集合」说成零算法的结构性证明（现有算法只依赖 `core`/`chlib` ⇒ 复制即可绕过依赖护栏）。
- **MUST**：依赖判据 = **denylist-primary**（闭包**不得含** `axi4/` · `interconnect/`（含 `interconnect.h`）· `cpu/` · `ch-cpu/` · `ch-cache/` · `ch-dev/`）⇒ ⇒ 允许集以 ADR-100 D5 表 1 为准（**不**逐字穷举闭包 —— 基础设施头的传递闭包随仓内演进：`include/ch.hpp:5-20` 拉入 `ast/ast_nodes.h` + 9 个顶层 infra 头）。
  **反向**：**表 2 所列库**均不得 include `ch-stream/`（= 允许集成员 + 其余库；**含 `chlib/**`**、`ast/**`、`lnode/**`）。
- **MUST**：公开访问面 = **平铺具名**（端口名与 C++ 成员**同名同形**）⇒ ⇒ ⛔ 索引暴露（`io().<inst>.in[i].payload`）。
- **MUST**：几何守卫由**本库**提供（`chlib::stream_mux` 本身**无**该断言；只有 `stream_mux_with_select` 有，`include/chlib/stream.h:1275`）⇒ `N >= 2` **且** `N ∈ {2,3,4,8}`，两条**刻意冗余**（更早/更通用的失败信息 + 防未来放宽时漏改）。
- **MUST**：`select` 必带 + 越界语义 = `chlib` 既有语义（不新增）· **MUST NOT** 擅自加 select 锁存。
- **MUST**：`T` 支持包络以**显式 trait + `static_assert` token** 拒收（不依赖模板实例化的偶然报错）。
- **MUST**：**MUST NOT** 加 `rst_n` ⇒ 护栏组件清单与 `input-port-required-registry.md` **不改**。
- **MUST**：探针先行（change 的第 1 个 task）⇒ 失败 ⇒ 回退 B 且**公开契约不变**。
- **MUST NOT**：修改 `include/chlib/**` 的既有公开符号或行为语义 · **MUST NOT** 用 bundle 作顶层 IO · **MUST NOT** 缩小公开支持集或改访问形态。
- **SHOULD**：判据走双后端 parity（`DUAL_BACKEND_TEST_PAIR`）+ **手推**期望（禁抄仿真输出 —— 同源双后端对同构缺陷结构性失明）。

## Why

- **仓外 C++ 用户要复用 stream 组件，今天只能拷贝源码** ⇒ 同一语义两个物理载体 ⇒ 下游各自漂移；先例：`include/axi4/axi4_lite_example_top.h` 曾因此进公开 API 活账的「已移除/改名」节。
- **ready 方向按组合子而异，抄错就静默死锁**（`mux` 上游侧扇出 vs `demux`/`fork` 消费端 ⇒ 上游 vs `arbiter` 含 `any_valid` 门控 vs `safe_select` 的 `sel_ready` **不含** `sel.valid` 门控）⇒ ⇒ 这类知识 MUST 留在库侧一处（`chlib`），由薄包装原样转出。
- **`select` 是必带端口且有确定越界语义**（`N` 非 2 次幂时存在越界编码，如 `N=3` ⇒ 2 位覆盖 `0..3`）⇒ ⇒ 这 MUST 进手推期望，否则「越界」不可判 ⇒ ⇒ 且普通 select 的 stall 期语义（**组合语义**）必须作为**调用方义务**公开。
- **真实空档的边界**（oracle 判定）：不是「RTL 产品面缺口」（示例已 5/5 进产品面）⇒ 而是「**仓外 C++ 组装**缺一个受支持的库头形式」。
- **先 pilot 一个再铺量**：端口形态与几何参数化方式只有真实消费者用过一轮才敢定 ⇒ 且「**公开几何先锁 + 探针后选机制**」保证探针失败**不牵动公开 API**。

### 关键场景（GIVEN / WHEN / THEN）

- GIVEN 仓外用户在某个 `Component::describe()` 内 `ch::ch_module<ChStreamMux<4, ch_uint<8>>>` WHEN 需要 4 路输入 + 1 路输出
  THEN 能用**平铺具名**端口接入（`io().<inst>.in0_payload` / `.select` / `.out_valid`），**无需复制** `examples/stream/stream_mux_top.h` 源码 ⇒ ⇒ 迁移时**写法不变**。
- GIVEN 同上 WHEN 发射 RTL THEN 顶层端口表 == 具名期望集（`in0_payload` … `in3_ready` + `select` + `out_*`）⇒ **无** `unnamed_input_N`。
- GIVEN 同上 WHEN 跑仿真 THEN ready/valid 语义与 `chlib::stream_mux` **逐拍一致**；**`select ∉ [0,N)` ⇒ `out_valid == 0` 且全部 `in[i]_ready == 0`**（越界用例取 `N=3`）。
- GIVEN 库内任一头 WHEN 扫描 include 闭包 THEN **不含** `axi4/` · `interconnect/` · `cpu/` · `ch-cpu/` · `ch-cache/` · `ch-dev/`；且**无**允许集成员（含 `chlib/**`）反向 include 本库。
- GIVEN 仓外用户 WHEN 只消费安装树（`-I<prefix>/include/cpp-hdl`） THEN 能 `#include "ch-stream.h"` 并在**父 `Component::describe()` 内**用 `ch::ch_module<…>` 接线 + emit/链接/运行成功。
- GIVEN 仓外用户 WHEN 只需功能组合子 THEN 继续用 `chlib`（新库存在**不改变** `chlib` 的公开面与语义）。

## What Changes

- **新建 `include/ch-stream/ch_stream_mux.h`**：`ChStreamMuxPorts<N, T>`（**平铺具名**成员 + `select`；MUST 可默认构造（NSDMI）⇒ 否则 `new (io_storage_) io_type;` 编译不过）· `ChStreamMux<N, T>`（`ch::Component` 子类；构造函数 `ChStreamMux(ch::Component *parent = nullptr, const std::string &name = "ch_stream_mux")`；`create_ports()` + `describe()`）；`describe()` 内 MUST 按 `chlib-stream-ready-ownership` / ADR-054 形态 E 建字段节点（先 `as_master()` 再传组合子）· ready 链 MUST 用 `<<=`（MUST NOT `operator=` 重绑定）⇒ 行为与 `examples/stream/stream_mux_top.h` 同源但**零拷贝**；**MUST NOT** 重实现 mux 语义（唯一实现 = `chlib::stream_mux`）；**MUST NOT** 加 `rst_n`。
- **表示机制探针先行（change 第 1 task）**：`tests/fixtures/ch_stream_ports/` + 产物面断言 ⇒ 产出「逐根端口名 + **C++ 访问写法（必须平铺）** + 有无 `unnamed_*`」⇒ 结论**回写** ADR-100 与 change design ⇒ 失败 ⇒ 回退形态 B（**模板特化 + 显式平铺成员** ⇒ API 不变）。
- **新建 `include/ch-stream.h`**（顶层聚合入口）· `include/ch-stream/AGENTS.md`（两张依赖表 + 几何表 + 命名判据 + 「薄适配器、零算法」纪律 + 与 `chlib`/`ch-cache`/`ch-cpu`/`ch-dev`/`interconnect` 的边界分工）。
- **新建 `scripts/verify_ch_stream_no_forbidden_dep.sh`**：denylist + **行为调用白名单**（机判）+ 反向同守 + `.d` 闭包 + `--self-test`（fixture MUST 塞入 `stream_demux` + 手写 ready 归约 ⇒ 必红；仅 `stream_mux` + 端口接线 ⇒ 绿）⇒ 登记 `ci.yml` + `guard-reachability.md` + 根 `AGENTS.md` 护栏索引。
- **新建 `tests/test_ch_stream_mux.cpp`**（双后端 `add_dual_backend_test` + `verilator_e2e` 标签 + `TIMEOUT 600`）：端口面（平铺 + 无 `unnamed_*`）· 与 `chlib::stream_mux` 逐拍等价（手推期望）· **越界**（`N=3`）· `N=2/3/4/8` 各 1 个 `DUAL_BACKEND_TEST_PAIR` · payload 边界 · 连续背压下保持（**前提**：调用方保持稳定）· **判别用例**：stall 期改 `select` ⇒ 输出按组合语义改选（防偷偷加锁存 ⇒ 观察不到改选即判红）。
- **新建 `tests/compile_fail/ch_stream_*`**（**3 个独立负例 TU**：`N=1` / `N=5` / `T=int`，各接 **1 `SRC` + 1 `TOKEN`**）+ 正例对照 TU。
- **改动登记面**：`tests/CMakeLists.txt` · `scripts/verify_ch_stream_no_forbidden_dep.sh`（新）· `ci.yml` · `.rddf/checks/guard-reachability.md` · `.rddf/checks/public-api-surface.md`（「登记清单」+「新增公开符号」）· `.rddf/checks/example-only-headers.tsv`（**实际被判违规的新头**）+ 其脚本锚点 `EXPECTED` · 根 `AGENTS.md`（护栏索引 + 4 个计数锚点）· `include/AGENTS.md` · `docs/usage_guide/`（仓外用法一节）· `docs/CHANGELOG.md` · `openspec/specs/ch-stream-component-contract/spec.md`（新增 capability）。
- **不改**：`include/chlib/**` · `include/axi4/**` · `include/interconnect/**` · `include/cpu/**` · `include/ch-cpu/**` · `include/ch-cache/**` · `include/ch-dev/**` · `examples/stream/**` · `src/**` · 既有 ADR 正文 · `.rddf/checks/input-port-required-registry.md` · `scripts/verify_rst_n_wiring.sh` 的组件清单。

## Acceptance

> 单一权威 = ADR-100（Proposed · 双审闭合）+ 本节 · 每条 MUST 有工具证据（命令 + 输出摘要）· 禁止凭 AC 文本推断实现存在。`base` = 本 change 的基线 commit（占位）。

- [ ] **A1 库 / 边界 / 白名单（可机判）**：`include/ch-stream/` + `include/ch-stream.h` 存在（`ch_stream_mux.h` + `AGENTS.md` 含**两张**依赖表 + 命名判据）；剥注释后 include 闭包**不得含** `axi4/` · `interconnect/`（含 `interconnect.h`）· `cpu/` · `ch-cpu/` · `ch-cache/` · `ch-dev/`；**反向**：**表 2 所列库**均不得 include `ch-stream/`（含 `chlib/**` · `ast/**` · `lnode/**`）；**行为调用白名单**：对 `chlib` 的行为调用符号**只允许** `stream_mux`（**显式禁止** `stream_fork`/`stream_demux`/`stream_arbiter`/`stream_mux_with_select`/`mux<` 等直接算法符号与就地归约）；护栏主检 + `--self-test` 投毒必红 + 还原复绿；登记 `ci.yml` / `guard-reachability.md` / 根 `AGENTS.md` 护栏索引。
      **Evidence:** `bash scripts/verify_ch_stream_no_forbidden_dep.sh` · `bash scripts/verify_ch_stream_no_forbidden_dep.sh --self-test`
- [ ] **A2 组件形态 + 公开几何**：`ChStreamMux<N, T>` 是 `ch::Component` 子类且 `N` / `T` 为模板参数；`__io` 持有端口结构体；构造函数签名 = `ChStreamMux(ch::Component *parent = nullptr, const std::string &name = "ch_stream_mux")`；独立测试用 `ch::ch_device<…>`（**不**在 `TEST_CASE` 里直接 `ch_module`）；**路数支持集 = {2,3,4,8}**（`N=1` / `N=5` ⇒ 编译期拒收，token `ch_stream_component_n_violation`）。
      **Evidence:** `ctest --test-dir build -R test_ch_stream_mux --output-on-failure` · `ctest --test-dir build -R "ch_stream.*compile" --output-on-failure`
- [ ] **A3 端口面（产物面 + 平铺访问形态）**：顶层端口表 == 具名期望集（`in0_payload` … `in{N-1}_ready` + `select` + `out_payload`/`out_valid`/`out_ready`）⇒ **无** `unnamed_input_N` / `unnamed_output_N`；**且** C++ 访问形态 == **平铺**（`io().<inst>.in0_payload` …）⇒ ⇒ **不是** `io().<inst>.in[i].payload`。
      ⚠️ 产物端口名按仓内口径 = `top_<成员名>` ⇒ 期望集按**去前缀的根端口名**判定。⚠️ `verify_port_naming.sh` **不覆盖**本库形态 ⇒ 本条是唯一护栏。
      **Evidence:** `ctest --test-dir build -R test_ch_stream_mux --output-on-failure`
- [ ] **A4 行为等价 + 越界（含 `N=3`）**：与 `chlib::stream_mux` 在同一组**手推**期望下**逐拍**一致（mux ready 方向 = 上游侧扇出 `in[i].ready = (select==i) & out_ready`）；**`select ∉ [0,N)` ⇒ `out_valid == 0` 且全部 `in[i]_ready == 0`**，且越界用例**必须取 `N=3`**；双后端均绿；**禁**抄仿真输出作为期望。
      **Evidence:** `ctest --test-dir build -L verilator_e2e -R ch_stream_mux --output-on-failure`
- [ ] **A5 普通 select 的稳定性义务 + 判别用例**：公开文档 MUST 写明「调用方 MUST 在 `out_valid && !out_ready` 期间保持 `select` 与**被选中上游**的 `valid`/`payload` 稳定」⇒ ⇒ **判别用例**：stall 期改变 `select` ⇒ 输出**按组合语义改选**（⇒ ⇒ 防实现者偷偷加 select 锁存 ⇒ 该用例若观察不到改选 ⇒ 判红）；另在「**前提成立**」时断言 payload/valid 保持。
      **Evidence:** `ctest --test-dir build -R test_ch_stream_mux --output-on-failure` · `grep -n "保持" docs/usage_guide/*.md`
- [ ] **A6 边界与守卫**：`N=2`（`select` 1 位）/ **`N=3`（2 位 · 越界编码）**/ `N=4`（2 位）/ `N=8`（3 位）各 1 个 `DUAL_BACKEND_TEST_PAIR`；**3 种失败配置 = 3 个独立负例 TU**（`N=1` / `N=5` / `T=int`，各接 **1 `SRC` + 1 `TOKEN`**）；`T=int` ⇒ 失败来自**显式 trait / `static_assert`**（非模板实例化的偶然报错）；配正例对照 TU 绿；**`T = bundle` 与 `T` 位宽 > 64 列为本 pilot 不支持**。
      **Evidence:** `ctest --test-dir build -R "ch_stream.*compile" --output-on-failure` · `ctest --test-dir build -N | grep -c ch_stream`
- [ ] **A7 `chlib` 与既有面零改动**：`git diff <base>..HEAD -- include/chlib` **为空**（⇒ `chlib` 公开符号与行为语义逐字不变）⇒ `git diff <base>..HEAD -- examples/stream` **为空**（⇒ 示例仍是几何 + 验证源 + RTL 产品交付的载体）。
      **Evidence:** `git diff <base>..HEAD -- include/chlib` · `git diff <base>..HEAD -- examples/stream` · `ctest --test-dir build -R "stream" --output-on-failure`
- [ ] **A8 仓外可消费（真实嵌套装配）**：`cmake --install build --prefix <prefix>` 后 ⇒ (a) `<prefix>/include/cpp-hdl/ch-stream.h` **与** `ch-stream/ch_stream_mux.h` 存在；(b) 以**仅** `-I<prefix>/include/cpp-hdl` 编译并**运行**一个 consumer TU（`#include "ch-stream.h"` + 在**父 `Component::describe()` 内**用 `ch::ch_module<ChStreamMux<4, ch_uint<8>>>` 接线 + 一次 RTL emit / 链接 / 运行）成功；(c) 安装树含其闭包头。⇒ ⇒ 仅语法编译**不足以**覆盖嵌套装配诉求。
      **Evidence:** `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` · `cmake --install build --prefix /tmp/opencode/cpphdl-install` · consumer TU 编译+运行
- [ ] **A9 登记面与计数（按注册机制推导）**：顶层头 `include/ch-stream.h` 登记进公开 API 活账「登记清单」（顶层 `include/*.h` 扫描面）+ 新公开类型登记「新增公开符号」+ `docs/CHANGELOG.md` 一条；example-only **按实际被判违规的新头逐条登记**（⚠️ **不**登记被 aggregator 消费的 leaf ⇒ 否则触发 R5）；⚠️ **豁免不构成移除/退役许可**；**计数** = 主测试 **1** + 编译负例 **3** + 正例对照 **1** ⇒ `CTEST_TOTAL` **+5**（⚠ **探针不注册**为 ctest target ⇒ 不计入；若改注册须同步 +1 并给 target 名）· `VERILATOR_E2E_TOTAL` lib **+1** · `DUAL_BACKEND_PARITY_TOTAL` **+1** · `DUAL_BACKEND_PARITY_PAIRS` **+4**（`N=2/3/4/8` 各 1 对）；护栏全绿（`verify_example_only_headers.sh` · `verify_header_self_contained.sh` · `verify_header_odr.sh` · `verify_test_counts.sh` · `verify_hierarchical_p8.sh`（R4② 顶层头登记核对）· `verify_rst_n_wiring.sh`（组件清单**未改**）· `verify_public_api_visibility.sh`）。
      **Evidence:** `grep -c "ch-stream.h" .rddf/checks/public-api-surface.md` · `bash scripts/verify_hierarchical_p8.sh` · `bash scripts/verify_test_counts.sh` · `ctest --test-dir build -N` · `ctest --test-dir build -N -L verilator_e2e`
- [ ] **A10 capability**：新增 `openspec/specs/ch-stream-component-contract/spec.md`，MUST 含：端口契约（**平铺**端口名表 + `select` 宽度公式 + 越界语义 + **普通 select 调用方义务**）· 支持集 `{2,3,4,8}` 与守卫 token · `T` 支持包络与**显式 trait/static_assert** token · `chlib` 是唯一行为持有者 + **调用面白名单** · 零算法三层证据 ⇒ 经 change spec delta ADDED 入库。
      **Evidence:** `git diff --stat <base>..HEAD -- openspec/specs/ch-stream-component-contract`

## Capabilities

**delta**: added ch-stream-component-contract
**语义要求**: ChStreamMux 端口契约 | `ChStreamMux<N,T>` 的端口 MUST 全部具名且**平铺**（`in{i}_payload` / `in{i}_valid` / `in{i}_ready` · `select` · `out_payload` / `out_valid` / `out_ready`），C++ 访问 MUST 为**同名平铺成员**（`io().<inst>.in0_payload`），MUST NOT 暴露索引形态（`io().<inst>.in[i].payload`） | 平铺端口名与访问形态 | WHEN 仓外用户组装 `ChStreamMux<4, ch_uint<8>>` | THEN 端口表与产物顶层端口表逐根同名且无 `unnamed_*` 端口;;select 宽度与越界语义 | `select` MUST 为 `ch_in<ch_uint<compute_idx_width(N)>>`；`select ∉ [0,N)` MUST 导致 `out_valid == 0` 且全部 `in[i]_ready == 0`（既有 `chlib::stream_mux` 语义原样转出，不新增） | select 越界 | WHEN select 取越界编码 | THEN 输出 valid 为 0 且全部输入 ready 为 0;;路数支持集与编译期守卫 | 路数 MUST 属于 `{2,3,4,8}`；其他值 MUST 在**编译期**被拒且诊断含 token `ch_stream_component_n_violation` | 路数守卫 | WHEN 以 `N=1` 或 `N=5` 实例化 | THEN 编译失败且诊断含 `ch_stream_component_n_violation`;;零算法与行为委托 | 行为 / 握手 / 时序的唯一持有者 MUST 是 `chlib::stream_mux`；本库 MUST NOT 直接调用 `stream_fork` / `stream_demux` / `stream_arbiter` / `stream_mux_with_select` / `mux<` 等直接算法符号，也 MUST NOT 擅自加 select 锁存（普通 select 的 stall 期稳定性是**调用方义务**） | 薄适配器与调用面白名单 | WHEN 剥注释后扫描本库对 `chlib` 的行为调用符号 | THEN 仅出现 `stream_mux`;;依赖 denylist 与反向禁止 | 本库 include 闭包 MUST NOT 含 `axi4/` · `interconnect/` · `cpu/` · `ch-cpu/` · `ch-cache/` · `ch-dev/`；且允许集成员 MUST NOT 反向 include 本库（含 `chlib/**`） | 依赖边界 | WHEN 剥注释后扫描 include 闭包 | THEN 命中任一禁止路径即判红


- **新增**：`ch-stream-component-contract` —— `include/ch-stream` 的 Component 形态 stream 视图层契约（薄适配器 · 零算法三层证据 + **行为调用白名单** · **平铺具名**端口与**同名**C++ 访问面 · 路数支持集 `{2,3,4,8}` + 守卫 token · `select` 宽度公式 + 越界语义 + **普通 select 调用方义务** · `T` 支持包络与显式 trait/static_assert · 无 `rst_n` · 依赖 denylist-primary + 反向禁止（含 `chlib/**`））。经 change spec delta（ADDED）新增。
- **复用 / 不改**：`chlib-stream-semantics`（`chlib` 行为语义权威）· `chlib-stream-ready-ownership`（ready 归属契约）· `chlib-stream-arbitration`（仲裁相位口径）· `generic-interconnect-contract`（L1/L2 分层口径 —— 本库**不依赖**其 proto 层）· 既有 `chlib` 公开符号（**不改**语义，ADR-092 D1）。

## Impact

- **改动面**：`include/ch-stream/**` + `include/ch-stream.h`（新）· `tests/test_ch_stream_mux.cpp` + `tests/compile_fail/ch_stream_*`（新 · 落既有目录）· `tests/CMakeLists.txt` · `scripts/verify_ch_stream_no_forbidden_dep.sh`（新）· `ci.yml` · `.rddf/checks/guard-reachability.md` · `.rddf/checks/public-api-surface.md`（「登记清单」+「新增公开符号」）· `.rddf/checks/example-only-headers.tsv` + 其脚本锚点 · 根 `AGENTS.md`（护栏索引 + 4 个计数锚点）· `include/AGENTS.md` · `docs/usage_guide/` · `openspec/specs/ch-stream-component-contract/spec.md`（新）· `docs/CHANGELOG.md`。
- **保护面零改动**：`include/chlib/**` · `include/axi4/**` · `include/interconnect/**` · `include/cpu/**` · `include/ch-cpu/**` · `include/ch-cache/**` · `include/ch-dev/**` · `examples/stream/**` · `src/**` · `tests/test_ch_stream.cpp`（**已存在** · 不动）· 既有 ADR 正文 · `.rddf/checks/input-port-required-registry.md` · `scripts/verify_rst_n_wiring.sh` 的组件清单。
- **风险**：① **路数参数化的端口注册机制无先例** ⇒ 探针先行（形态 A / 回退 B，**契约不变**）；② 薄包装被写成第二份 mux 实现 ⇒ **调用面白名单（机判）** + 手推 golden + 针对性变异三层拦截；③ `__io` 内结构体默认构造不成立 ⇒ MUST NSDMI；④ `verify_port_naming.sh` 对该形态**结构性失明** ⇒ A3 产物端口表是唯一护栏；⑤ `select` 越界编码仅在非 2 次幂存在 ⇒ 越界用例 MUST 取 `N=3`；⑥ 实现者偷偷加 select 锁存 ⇒ A5 判别用例；⑦ **双后端构建成本**：每个 `(N,T)` = 一次独立 Verilator 编译（缓存 `~/.cache/cpphdl/verilator/<key>/`）⇒ target `TIMEOUT 600` + 首跑冷构建 ⇒ 并发度取 `$HOME/.config/opencode/scripts/build-budget.sh` token（**绝对路径**）+ `nice -n 10`；⑧ 仓外路径只有 `-I<prefix>/include/cpp-hdl`（无 `install(EXPORT …)` / `cpphdlConfig.cmake`）⇒ ⇒ 仓外可消费**须实测**（A8）。
- **依赖**：ADR-100（Proposed · 双审闭合 · **本 change 的设计权威**）· ADR-092 D1（L0 不改语义）· ADR-091（`chlib` 语义完备 + D3.7 普通 select 行为不变）· ADR-099 D4/D7（库边界范式）· ADR-075 E1（端口具名）· ADR-072 D1（产品端口面）· ADR-054（ready 链形态 E）。
- **并行性**：与 `axi4-legacy-retirement-2026-12`（目标 B）**无写点交集**（B 只碰 `include/axi4/**` + `include/chlib/byte_lane_mask.h` + `include/chlib.h` + 活账；A 碰 `include/ch-stream/**` + `include/ch-stream.h`）⇒ ⇒ 但 ⚠ **有断言交集**：B 的 AC-3 要求 `include/cpu/**` 零 diff、A 的 A7 要求 `include/chlib/**` 零 diff ⇒ ⇒ **合并顺序**：**A 先合并**，或 B 合并前 A **rebase 并提升 `<base>`** ⇒ ⇒ 不得让 B 的 `include/chlib/*` 提交落入 A 的 `<base>..HEAD` 区间。
