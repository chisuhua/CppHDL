---
name: ch-cache-stream-native-2026-12
priority: P1
source: ADR-098（Accepted · 2026-12-21）D1/D5/V1/V3；用户 2026-12-21 批准 ADR-098 并指示 planner
  据 ADR 立项 （拆分为 ch-cache / bridge / mini-soc / full-soc / 多协议 wrapper）
phase: phase-6
category: cache
type: feature
状态: "✅ **已完成并归档**（2026-12-22 归档） · 原记录：approved（planner 2026-12-21 批准 · metis 第 1 轮已处置 · 待 builder P0）"
状态依据: planner 2026-12-21 起草并批准（ADR-098 Accepted 后立项；metis 第 1 轮批量（2026-12-21，5 份合并轮）已逐条处置，见
  `## metis 结论`）
created_at: 2026-12-21
evidence: unmeasured
依赖: ADR-098, ADR-092, ADR-093, ADR-094, ADR-096
roadmap_ref:
  project_id: 层次化父侧落点收口 + mem 端口实参跨层支持 + RV32I ISA 缺口 + PortPolicy 三档分化
  phase: phase-6
---

# Improvement: `include/ch-cache` 独立 stream-native cache 库（canonical MemMapped 双边）

**主题**: stream-native cache 与 ch-riscv SoC 组合（ADR-098）

- **关联 ADR**: `docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md`（**Accepted** · 2026-12-21）·
  ADR-092 D2a（MemMapped）· ADR-093 D1/D2（适配器契约/字段表）· ADR-094 §6.4（错误应答）·
  ADR-096 D1/D2（零 include/cpu / CPU profile，作为调用方语义参照）
- **关联 change**: `openspec/changes/ch-cache-stream-native-2026-12/`（待 builder P0 由本 improvement 生成）
- **上游依赖**: 无（可与 `ch-cpu-mem-bridge-2026-12` 并行；是 `ch-riscv-full-soc-2026-12` 的硬前提）
- **审稿指针**: `.rddf/reviews/ADR-098-ch-cache-and-ch-riscv-soc.md`

## metis 结论

- **第 1 轮（2026-12-21 · 批量 5 份合并轮）已逐条处置**：
  1. **设计前置（已写入本稿）**：文件名/公共头定稿 `include/ch-cache/ch_cache_config.h`（配置/几何/窗口/断言
     与窗口子集 constexpr 助手）、`include/ch-cache/ch_stream_i_cache.h`（`ChStreamICache`）、
     `include/ch-cache/ch_stream_d_cache.h`（`ChStreamDCache`）、`include/ch-cache/AGENTS.md`；
     单窗口删除「非重叠」措辞（仅 `window_is_valid` / `window_fits` / `size >= LINE_SIZE`）；
     `STRB_W` 由模板 `DW` 派生（`SW == DW/8` 断言，token `ch_cache_strb_width_violation`）；
     替换：优先 invalid（way0 优先）、两路 valid 取 1-bit 指针（复位初值 0、每次 fill 提交后翻转）；
     下游 `rd_req.id`/`wr_addr.id` 固定为 0（不依赖下游回显 id；上游 id 锁存回填）；
     窗口外旁路 = 每笔请求/响应 1:1 原样透传（保留 `addr` 含低两位 / `size` / `opcode` / `id` / `burst` / `len` /
     `wstrb`；下游错误原样返回、不缓存、不校验）；错误判定统一 `(resp != Okay) || corrupt`，cache 原样保留
     `resp`/`corrupt`（`norm`/`bad` 是 bridge 的 CPU-profile 映射，不在 cache 重复实现）；
     cache⊂fabric 窗口断言助手落 `ch_cache_config.h`（消费方 = full SoC 装配，compile-error 负例由装配方提供）。
  2. **`valid` fanin 判据**：沿用 ADR-096 gap-closure R-A4 既有规则（遇 `type_reg`/`type_mem` 停、`type_input`
     穿透 driver）+ 反压用例，节点清单见 change design。
  3. **登记/护栏**：`verify_example_only_headers.sh` 基线已有存量违规（本 change 不修存量）；新增 `include/ch-cache/**`
     头不得新增违规（公共头由组件头/内部头互相消费，或登记 `.rddf/checks/example-only-headers.tsv` + 同步
     `EXPECTED` 锚点）；新护栏 `scripts/verify_ch_cache_no_cpu_dep.sh` 登记 `ci.yml`（主 + `--self-test`）+
     `guard-reachability.md` + 根 `AGENTS.md` 索引；`interconnect_field_contracts.py` R3 扫描面扩展
     `tests/test_ch_cache*.cpp` + `--self-test`；`core:ch_cache` 走既有 `core:*` 类别（不建 `proto/ch_cache/`）。
  4. **保护面措辞澄清**：保护面 = 源码/既有文档路径；`tests/CMakeLists.txt`、`.rddf/checks/*`、`include/AGENTS.md`、
     根 `AGENTS.md` 锚点属登记/文档面，允许改动。
  5. **可判性修正**：删去「如需要 / 预算 token」措辞；编译负例 TU 需明确 ctest 目标注册与 `CTEST_TOTAL` 增量；
     构建并发度取 `scripts/build-budget.sh` token + `nice -n 10`。
  6. **V 映射**：本稿 = ADR-098 **V1 + V3** + V7（cache 相关部分）；**V8** 由 architect 跨角色收口。

## 架构依据

- **ADR-098 D1**：新顶层目录 `include/ch-cache/**`、namespace `ch::ch_cache`、`include/ch-cache/AGENTS.md`；
  独立实现，不 include、不复制旧 `include/cpu/cache/**`（旧目录冻结）。
- **依赖方向**：只可依赖 `include/interconnect/canonical/**`、`include/interconnect/window_desc.h`、
  `include/core/**`、`include/chlib/**`、`include/bundle/**`、`include/utils/**`；**MUST NOT** include
  `cpu/**`、`ch-cpu/**`、`interconnect/proto/**`、`include/interconnect.h` 聚合头。反向同守：`include/ch-cpu/**`
  MUST NOT include `ch-cache/**`（反向扫描只扫 `include/ch-cpu/**`，不误伤 SoC/示例）。
- **端口视角与类型（钉死）**：直接复用 canonical MemMapped 平铺端口结构体 + `MemMapped*Signals`（**不是**
  `ch_stream<T>` bundle；不新造平行类型）；端口结构体在宿主 `__io`（ADR-093 D1 / ADR-042 D5），`rst_n` 根级：
  - **上游口**（接上游 master / bridge，cache 作从端）：`canonical::MemMappedMasterPorts<AW,IDW,DW,SW>`；
  - **下游口**（接 fabric `MemMappedCore` 从信号 / L2 下游，cache 作主端）：`canonical::MemMappedSlavePorts<AW,IDW,DW,SW>`。
- **首期交付形态 / 文件（钉死）**：`include/ch-cache/ch_cache_config.h`（配置/几何/窗口/断言 + cache⊂fabric 窗口
  constexpr 助手）、`include/ch-cache/ch_stream_i_cache.h`（`ChStreamICache`，I 腿只读）、
  `include/ch-cache/ch_stream_d_cache.h`（`ChStreamDCache`，D 腿读写）、`include/ch-cache/AGENTS.md`。
  I-cache 上游若收到写请求（正常不会）按显式失败应答（收 `wr_addr` + 排空 `wr_beat` 至 `last`，回保持型
  `wr_resp` `SlaveErr`，id 回显；**不向下游发写**）；全部 `ch_out` 无条件驱动（tie 值登记字段契约表）。
- **首期宽度/几何**：**`static_assert(DW == 32 && SW == 4)`（token `ch_cache_width_violation`）**；
  `STRB_W = DW/8` 为派生量（模板参数为 `AW/IDW/DW/SW`）；默认几何沿用旧 cache（4KB / 2-way / 16B line / 128 sets）；
  模板参数 `CAPACITY/ASSOC/LINE_SIZE` 带固定 token `static_assert`（`ch_cache_cap_pow2_violation`、
  `ch_cache_assoc_violation`、`ch_cache_line_violation`、`ch_cache_strb_width_violation`（`SW == DW/8`）、
  `ch_cache_window_violation`（`window_is_valid`、`window_fits`、`WINDOW.size >= LINE_SIZE`））+ 编译负例 TU +
  正例对照（负例 TU 明确 ctest target 注册与 `CTEST_TOTAL` 增量）；位段公式（`offset=[OFF_BITS-1:0]`、
  `index=[OFF_BITS+IDX_BITS-1:OFF_BITS]`、`tag=[AW-1:OFF_BITS+IDX_BITS]`、字选 `addr[OFF_BITS-1:2]`、
  字节道 `addr[1:0]`）落 `include/ch-cache/AGENTS.md` 与 change design。
- **首期策略**：**write-through + write-no-allocate**；写命中/写透传发下游 `wr_addr`+`wr_beat` 并**等 `wr_resp`**；
  仅 `resp==Okay && !corrupt` 时按 `wstrb` 合并更新命中行，**非 Okay / corrupt ⇒ 必须失效命中行**（写 miss 不分配）；
  读 miss：**整行临时缓冲 + 全 beat 成功原子提交**；**填充开始即把选中 victim 标记为无效**；任一拍错误 ⇒
  中止后续、不提交、victim 保持无效、错误映射回上游、后续同址重填；替换策略 = 优先 invalid way（way0 优先）、
  两路都 valid 时取 1-bit 指针（**复位初值 0；每次 fill 提交后翻转**）；字节道由 `wstrb` 承担。
- **错误判定统一口径**：cache 的「错误」= `(resp != Okay) || corrupt`；cache 对上游/下游原样保留 `resp` 与
  `corrupt`（`norm`/`bad == (status != Okay)` 是 bridge 的 CPU-profile 映射，不在 cache 重复实现）；`ExOkay`/`Retry`/
  `Denied` 原样透传按非 Okay 处理。
- **请求支持集（窗口内）**：`opcode ∈ {Get, PutFull, PutPartial}`、`size == log2(DW/8)`、`len == 0`、
  `burst == INCR`；其余按 ADR-094 §6.4 显式失败（读：`len+1` 拍 `SlaveErr`、末拍 `last=1`、id 回显；
  写：排空 `wr_beat` 至 `last` 后保持型 `wr_resp` `SlaveErr`、id 回显）；不得静默丢弃/截断。
- **单 outstanding**：每实例读/写合计单 outstanding（任一在途时另一方向/新请求 `ready=0`；fill 期间不接收新上游）；
  下游按方向单 outstanding（fill 只用读、写穿只用写）。
- **下游 id（钉死）**：cache 下行 `rd_req.id` / `wr_addr.id` 固定为 `0`（不依赖下游回显 id）；上游请求 `id` 锁存并在
  `rd_beat_id`/`wr_resp_id` 回填（ADR-094 §6.4 ③）；**不得依赖下游 id 判陈旧**（无 ID 协议恒 0）；跨复位在途事务
  排空不属本 SoC 契约（ADR-098 D7 系统级同步复位前提）；组件级保证「无在途时 stray 响应按 `ready` 排空丢弃、
  不上送、不卡死下游」。
- **窗口旁路**：静态可缓存窗口（`WindowDesc`；**单窗口**：`window_is_valid` / `window_fits` / `size >= LINE_SIZE`
  编译期 `static_assert`）；窗口外透明旁路 = 每笔请求/响应 **1:1 原样透传**（保留 `addr` 含低两位 / `size` /
  `opcode` / `id` / `burst` / `len` / `wstrb`，不改写不校验）；窗口外 `DecErr` 原样返回不缓存；**cache 窗口 MUST 是
  fabric `WindowTable` 某窗口的子集或相等**（constexpr 断言助手放 `ch_cache_config.h`，消费方 = SoC 装配，
  含可失败负例）；低两位：cache 按 `addr[AW-1:2]` 索引字，旁路保留原始 `addr`/`wstrb`/`size`。
- **复位/流纪律**：根级 `rst_n` 同步清空（valid/tag/在途）；`valid` 不组合依赖 `ready`（给可机判 fanin 判据）；
  禁无 `rst_n`/无 flush 的 `chlib` pipe 承载待作废 token；**不得把 valid 位存进无复位的 `ch_mem`**（用可复位
  `ch_reg` 位向量或等价结构，一次同步清空）；`rst_n=0` 期间上游响应 `valid=0`。
- **首期 line-fill 单拍**：每 line = `BEATS_PER_LINE` 次单拍读（`len=0`/`burst=INCR`/`size=log2(DW/8)`/
  `opcode=Get`/地址=line base+k*(DW/8)）；burst 延后（若引入须按 `canonical::MemMappedBurstSupport` 固定
  token `interconnect-burst-single-beat` fail-closed 装配）。

## 范围

- **In Scope**：
  - `include/ch-cache/**`（`ChStreamICache` / `ChStreamDCache` + 配置/窗口/内部 helper + `AGENTS.md`）；
  - `tests/test_ch_cache*.cpp`（手推期望 · 事务计数判据 · 双后端 parity）+ `tests/CMakeLists.txt` 登记；
  - 新护栏 `scripts/verify_ch_cache_no_cpu_dep.sh`（双向零依赖 + `.d` 闭包 + `--self-test` 正反例投毒：
    ch-cache include ch-cpu 红 / ch-cpu include ch-cache 红 / SoC 同时 include 两者绿）；挂 `ci.yml` +
    `.rddf/checks/guard-reachability.md` + 根 `AGENTS.md` §护栏索引；
  - 字段契约表 `.rddf/checks/interconnect-adapter-field-contracts.md` 增 `core:ch_cache` 行（tie/转接/生成/拒收），
    每条绑定真实 Catch2 捕获测试名 + 改错必红变异；`scripts/lib/interconnect_field_contracts.py` R3 扫描面
    扩展覆盖 `tests/test_ch_cache*.cpp` + `--self-test`（先例 ADR-096 D2）；
  - 编译负例 TU ×N + 正例对照（token 见架构依据）；`include/AGENTS.md` 目录说明；`include/ch-cache/AGENTS.md`；
  - `.rddf/checks/input-port-required-registry.md`（`ChStreamICache`/`ChStreamDCache` 的 `rst_n` 行 + 用例指针；
    测试注释不写带 `rst_n` 组件类名）；
  - 测试计数锚点更新（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES`）；
  - `stream_ready_ownership` R8b 豁免结论入文档（scope 锁 `include/interconnect/**`，同 ADR-096 对 ch-cpu 的结论）；
  - 若新增地址常量同步 `address-map-sites.tsv`；构建并发度取 `scripts/build-budget.sh` token（不写死 `-jN`）+
    重构建 `nice -n 10`。
- **Out of Scope**：
  - `ChCpuMemBridge`（`ch-cpu-mem-bridge-2026-12`）· SoC 组装/示例/协议 wrapper（mini/full 变更）·
    InstructionBuffer / StoreBuffer（及旧名直通壳）· 预取（cache 内 next-line 预取）· burst fill（延后）·
    写回/一致性/多 outstanding/乱序/WRAP · `include/interconnect/**`、`include/cpu/**`、`include/ch-cpu/**`、
    `include/axi4/**`、`src/**`、`include/{core,chlib,bundle,utils}/**`、既有 examples（保护面零 diff）·
    ADR-092/093/094/096/097 正文修改。

## Why

- ch-cpu 无 cache（ADR-096 D5 L7）；旧 `include/cpu/cache/**` 是 AXI4-Full 专用端口 + 旧 `req/ready/rdata`
  契约且冻结、被 ch-cpu 零依赖护栏禁止引用 ⇒ 无法注册进通用互连。
- ADR-098 D1 要求独立、协议无关、可复用的 stream-native cache 库：canonical MemMapped 双边直接接
  `MemMappedCore`/L2 适配器；单拍 fill 对 9 个 MemMapped 协议接口通用；窗口旁路给 MMIO 留口；
  write-through + 无 dirty 降低首期状态复杂度。
- 先用事务计数 + 手推期望钉住真实缓存行为（防直通壳假绿），再进 SoC 组装。

## What Changes

- 新建 `include/ch-cache/**`：`ChStreamICache`、`ChStreamDCache`（端口 = 上游 `MemMappedMasterPorts` /
  下游 `MemMappedSlavePorts`）、共享配置/窗口/helper、`AGENTS.md`（边界/端口方向表/策略表/位段公式/
  支持集/复位排空表）。
- 新建 `tests/test_ch_cache*.cpp`（双后端 parity）：
  - 事务计数 + 顺序判据：冷 miss = 恰好 `BEATS_PER_LINE` 笔 `rd_req`（`len=0`/`burst=INCR`/`size=log2(DW/8)`/
    地址=line base+k*(DW/8)）；温命中 = 0 笔下游读；write-through 命中后读同址 = 0 笔下游读且读到新值；
    写穿 = 1 笔 `wr_addr` + 1 笔 `wr_beat` + 等 `wr_resp`；写 miss 不分配；窗口外旁路每次 1 笔透传、不分配；
  - 写错误语义：写命中遇 `resp!=Okay`/`corrupt` ⇒ 失效命中行（错误后重读同址不得温命中旧值，产生新 fill）；
  - fill 原子性：整行临时缓冲 + 全成功才提交；旧有效 victim 部分 fill 失败 ⇒ 不得新旧混合有效行、victim 无效；
    任一拍错误中止后续 + 错误映射 + 后续同址重填；
  - `wstrb` 字节道合并/未选道保持；替换驱逐（2-way 冲突，invalid 优先 / 1-bit 轮换）；窗口边界（`size==LINE_SIZE`、
    最后一字、fill 不越窗）；低两位语义；`DecErr` 原样返回不缓存；
  - 窗口内非法请求（`len!=0`/`size!=log2(DW/8)`/非 Get/Put*）按 §6.4 显式失败；I-cache 写请求显式 `SlaveErr`；
  - 复位中途（fill/旁路/写/半笔）清空、`rst_n=0` 上游 valid=0、空闲 stray 响应排空不误上送；
    `valid` 不组合依赖 `ready`（lnode fanin 判据）+ 反压 payload 保持；`ch_mem` 不存 valid 位（一次同步清空证据）；
  - `DW==32&&SW==4` 及几何/窗口 `static_assert` 负例 TU + 正例对照。
- 新建护栏 `scripts/verify_ch_cache_no_cpu_dep.sh`（含 `--self-test`）+ CI/登记；扩展字段契约表/扫描面；
  同步 `include/ch-cache/AGENTS.md`、`include/AGENTS.md`、`input-port-required-registry.md`、计数锚点。
- 不改 `include/ch-cpu/**`、`include/interconnect/**`、`include/cpu/**` 与既有 examples。

## Acceptance

> 单一权威 = ADR-098 D1/D5 + V1/V3 + 本节；每条须有工具证据（命令 + 输出摘要），禁止凭 AC 文本推断。

- [ ] **A1 目录/依赖/护栏**：`include/ch-cache/**` 存在，只依赖 canonical / `window_desc.h` / core / chlib / bundle /
  utils；剥注释后无 `cpu/`、`ch-cpu/`、`interconnect/proto/`、`interconnect.h` include；反向扫描仅
  `include/ch-cpu/**` 无 `ch-cache/` include；新护栏主 + `--self-test` 正反例（含 SoC 同时 include 两者正例）
  绿并登记 `ci.yml` / `guard-reachability.md` / 根 `AGENTS.md` 护栏索引；保护面（ADR-098 D6 清单）零 diff；
  `include/ch-cache/AGENTS.md` 含边界/端口方向表/策略表/位段公式/支持集/复位表。
- [ ] **A2 组件与端口面**：I/D 两组件（`ch_stream_i_cache.h` / `ch_stream_d_cache.h`；公共配置 `ch_cache_config.h`）；
  上游 `MemMappedMasterPorts` / 下游 `MemMappedSlavePorts`、根级 `rst_n`、全部 `ch_out` 无条件驱动；I-cache 写请求
  显式 `SlaveErr`（收 `wr_addr` + 排空 `wr_beat` 至 `last` + id 回显 + 零下游写）；首期 `DW==32&&SW==4` 与
  `ch_cache_width_violation` 负例 TU + 正例对照；几何/窗口 token 负例 TU + 正例对照（ctest target 注册 +
  `CTEST_TOTAL` 增量写清）；下游 `id` 固定 0、上游 id 锁存回填用例；替换 1-bit 指针（初值 0 / 每次 fill 翻转）手推用例。
- [ ] **A3 判别性语义（事务计数 + 顺序）**：冷 miss 恰好 `BEATS_PER_LINE` 笔 `rd_req`（参数全对）；温命中 0 笔下游读；
  write-through 命中后读同址 0 笔下游读 + 新值；写穿 1 笔 `wr_addr` + 1 笔 `wr_beat` + 等 `wr_resp`；写 miss
  不分配；窗口外旁路每笔 1:1 原样透传（字段含 `addr`/`size`/`opcode`/`id`/`burst`/`len`/`wstrb` 不改写）不分配且
  `DecErr` 原样返回不缓存；替换 2-way 驱逐判据。
- [ ] **A4 错误/原子性/边界**：写命中非 Okay/corrupt ⇒ 失效命中行（错误后重读不得温命中旧值，产生新 fill）；
  fill 整行临时缓冲原子提交（旧 victim 部分失败不得新旧混合行、victim 保持无效）；fill 任一拍错误中止后续 +
  不提交 + 错误映射 + 后续重填；部分 `wstrb` 合并/未选道保持；`ExOkay`/`Retry`/`Denied` 原样按非 Okay 处理；
  窗口内非法请求按 §6.4 显式失败；窗口边界（`size==LINE_SIZE`/最后一字/不越窗）；低两位/地址位段拆分（tag/index/offset/
  word）验证；`ch_cache_config.h` 窗口子集 constexpr 助手（装配方用法；含可失败负例）。
- [ ] **A5 复位/流纪律**：`rst_n=0` 期间上游响应 `valid=0`；中途复位（fill/旁路/写/半笔）清空；空闲 stray 响应
  按 ready 排空不误上送；`valid` 不组合依赖 `ready`（lnode fanin 判据：沿用 ADR-096 gap-closure R-A4 规则——遇
  `type_reg`/`type_mem` 停、`type_input` 穿透 driver；节点清单入 change design）+ 反压 payload 稳定；`ch_mem`
  不存 valid 位（一次同步清空证据）。
- [ ] **A6 字段契约表 / 扫描面**：`.rddf/checks/interconnect-adapter-field-contracts.md` 增 `core:ch_cache` 行
  （tie/转接/生成/拒收 + 捕获测试名 + 改错必红变异）；`interconnect_field_contracts.py` R3 扫描面扩展覆盖
  `tests/test_ch_cache*.cpp` + `--self-test`（改动脚本）；`verify_interconnect_field_contracts.sh` 与
  `verify_interconnect_protocol_isolation.sh` 绿（`core:ch_cache` 走既有 `core:*` 类别、不建 `proto/ch_cache/`）。
- [ ] **A7 双后端与锚点**：组件测试双后端 parity（interpreter + verilator，`verilator_e2e` 标签）；`CTEST_TOTAL` /
  `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` 按实增同步；
  `verify_test_counts.sh` 绿。
- [ ] **A8 文档/登记/全绿**：`include/AGENTS.md`、`include/ch-cache/AGENTS.md`、`input-port-required-registry.md`
  （`rst_n` 行 + 用例指针，测试注释不写带 `rst_n` 组件类名）、`stream_ready_ownership` R8b 豁免结论、
  `address-map-sites.tsv`（若增常量）同步；新增 `include/ch-cache/**` 头不新增 `verify_example_only_headers.sh`
  违规（基线存量违规不归本 change；如必要按登记表口径 + 同步 `EXPECTED` 锚点）；`verify_header_self_contained.sh` /
  `verify_rst_n_wiring.sh` / `verify_input_port_required_registry.sh`（主 + `--self-test`）/ `verify_port_naming.sh` /
  `verify_component_naming.sh` / `verify_test_counts.sh` / `verify_docs_links.sh` 全绿；全量构建 0 error
  （并发度取 `scripts/build-budget.sh` token，不写死 `-jN`；重构建 `nice -n 10`）。

## Capabilities

- **新增**：`ch-cache-stream-semantics` —— `include/ch-cache` 独立 stream-native cache 契约
  （canonical MemMapped 双边端口 · write-through/write-no-allocate · 整行原子提交 · 错误失效命中等 ·
  窗口旁路 · 单拍 fill · 字段契约 `core:ch_cache` · 模板/窗口 fail-closed token）。经 change spec delta（ADDED）新增。
- **复用/不改**：`generic-interconnect-contract`（L1/L2 口径）· 既有 `chlib` stream 原语（不改语义）·
  `include/cpu/cache/**`（冻结不动，仅作设计参考）。

## Impact

- **改动面**：`include/ch-cache/**`（新）· `tests/test_ch_cache*.cpp`（新）· `tests/CMakeLists.txt` ·
  `scripts/verify_ch_cache_no_cpu_dep.sh`（新）+ `ci.yml` + `.rddf/checks/guard-reachability.md` + 根 `AGENTS.md` ·
  `.rddf/checks/interconnect-adapter-field-contracts.md` · `scripts/lib/interconnect_field_contracts.py`（+self-test）·
  `.rddf/checks/input-port-required-registry.md` · `include/AGENTS.md` · 计数锚点 · change 文档。
- **保护面零改动**（源码/既有文档路径）：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、
  `include/ch-cpu/**`、`include/{chlib,core,bundle,utils}/**`、`src/**`、既有 examples、ADR-092/093/094/096 正文；
  登记/文档面（`tests/CMakeLists.txt`、`.rddf/checks/*`、`include/AGENTS.md`、根 `AGENTS.md` 锚点）允许改动。
- **风险**：① 直通壳「数据对但没缓存」⇒ A3 事务计数判据兜底；② `valid` 组合依赖 ready 的组合环 ⇒ fanin 判据 +
  反压用例；③ 复位清空用 `ch_mem` 无法同步清 ⇒ A5 证据；④ 字段扫描面扩展误伤/漏扫 ⇒ `--self-test`；
  ⑤ Verilator 双后端构建成本（并发度取 `scripts/build-budget.sh` token）；⑥ 窗口公式/位段实现错 ⇒ 负例 TU + 手推期望。
- **依赖**：ADR-098（Accepted）D1/D5/V1/V3 为设计权威；下游：`ch-riscv-full-soc-2026-12` 依赖本 change。
