# include/ch-cache — stream-native cache（ADR-098 D1/D5）

独立、协议无关、可复用的 stream-native cache 库（namespace `ch::ch_cache`）：
canonical MemMapped 双边端口直接接 `MemMappedCore` / L2 适配器；单拍 fill 对 9 个
MemMapped 协议接口通用；窗口外旁路给 MMIO 留口；write-through + 无 dirty。

- 设计权威：`docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md` D1/D5/V1/V3
- 实施形态：`openspec/changes/ch-cache-stream-native-2026-12/design.md`（端口面 / 状态机 / 策略表 / 原子性手推表）
- 关联 change：`openspec/changes/ch-cache-stream-native-2026-12/`
- 常驻护栏：`scripts/verify_ch_cache_no_cpu_dep.sh`（零禁止依赖，双向 + `.d` 闭包）
- 判据用例：`tests/test_ch_cache.cpp`（手推期望 · 事务计数 · 五条核心判据双后端）

## 边界（ADR-098 D1）

- **只允许依赖**：`include/interconnect/canonical/**` · `include/interconnect/window_desc.h` ·
  `include/core/**` · `include/chlib/**` · `include/bundle/**` · `include/utils/**`。
- **禁止 include**：`cpu/**` · `ch-cpu/**` · `interconnect/proto/**` · `include/interconnect.h` 聚合头。
- **反向同守**：`include/ch-cpu/**` MUST NOT include `ch-cache/**`（反向扫描只扫 `include/ch-cpu/**`；
  SoC / 示例同时 include 两者合法）。
- 旧 `include/cpu/cache/**` 冻结：不 include、不复制（`*_complete.h` / `*_stub.h` 的历史结论不适用）。

## 文件

| 文件 | 职责 |
|---|---|
| `ch_cache_config.h` | 配置 / 几何 / 位段公式 / 窗口断言 / cache⊂fabric 窗口 constexpr 助手 / 编译期守卫 token |
| `ch_stream_d_cache.h` | `ChStreamDCache<WindowT, AW, IDW, DW, SW, Capacity, Assoc, LineSize, ReadOnly=false>`（D 腿读写） |
| `ch_stream_i_cache.h` | `ChStreamICache` = `ChStreamDCache<..., ReadOnly=true>`（I 腿只读特化） |

## 端口方向表（canonical MemMapped 双边 · design §2）

| 侧 | 端口结构体 | 方向 |
|---|---|---|
| 上游（cache 作从端） | `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>`（`up`） | 收请求 / 发响应 |
| 下游（cache 作主端） | `canonical::MemMappedSlavePorts<AW,IDW,DW,SW>`（`down`） | 发请求 / 收响应 |
| 复位 | `ch_in<ch_bool> rst_n`（**根级**，不入 Ports 结构体） | 同步清空（低有效） |

## 位段公式（design §3）

| 量 | 值 / 公式 |
|---|---|
| 宽度 | `DW == 32 && SW == 4`（`STRB_W = DW/8 = 4` 派生量）；`STRB_LOG2 = 2` |
| 几何默认 | `CAPACITY = 4096` · `ASSOC = 2` · `LINE_SIZE = 16` · `NUM_SETS = 128` |
| 每行字数 / 拍数 | `WORDS_PER_LINE = BEATS_PER_LINE = LINE_SIZE / (DW/8) = 4` |
| 行位宽 | `LINE_BITS = LINE_SIZE * 8 = 128` |
| 位段 | `OFF_BITS = log2(LINE_SIZE) = 4` · `IDX_BITS = log2(NUM_SETS) = 7` · `TAG_BITS = AW - OFF_BITS - IDX_BITS` |
| 地址切分 | `offset = addr[OFF_BITS-1:0]` · `index = addr[OFF_BITS+IDX_BITS-1:OFF_BITS]` · `tag = addr[AW-1:OFF_BITS+IDX_BITS]` |
| 字选 / 字节道 | 字选 `addr[OFF_BITS-1:2]`（`WORD_SEL_BITS = OFF_BITS - STRB_LOG2`）· 字节道 `addr[1:0]` |
| 有效位 | `ch_reg<ch_uint<NUM_SETS*ASSOC>>`（**可复位**位向量 · 不得放无复位的 `ch_mem`） |

编译期守卫 token（`static_assert` 固定诊断）：`ch_cache_width_violation` ·
`ch_cache_strb_width_violation` · `ch_cache_cap_pow2_violation` · `ch_cache_assoc_violation` ·
`ch_cache_line_violation` · `ch_cache_window_violation`。

## 支持集（窗口内 · design §6 P8）

`opcode ∈ {Get, PutFull, PutPartial}` · `size == log2(DW/8)` · `len == 0` · `burst == INCR`。
**其余**（窗口内非法）按 ADR-094 §6.4 显式失败：读 = `len+1` 拍 `SlaveErr`（末拍 `last=1`、id 回显）；
写 = 排空 `wr_beat` 至 `last` 后保持型 `wr_resp` `SlaveErr`（id 回显）；**不得静默丢弃 / 截断**。
`ChStreamICache` 收到写请求（正常不会）一律拒收：收 `wr_addr` + 排空 `wr_beat` 至 `last` ⇒
保持型 `wr_resp` `SlaveErr`（id 回显）· **零下游写**（design §6 P9）。

## 策略表（design §6）

| # | 上游请求 | 判定 | cache 行为 | 上游应答 |
|---|---|---|---|---|
| P1 | 窗口内 `Get` · tag 命中 | 命中 | **0 笔**下游读 | `rd_beat`：`data`=行内字选 · `mask`=全 1（canonical 无 mask 字段）· `resp=Okay` · `id`＝锁存上游 id · `last=1` |
| P2 | 窗口内 `Get` · 未命中 | miss | 选 victim（invalid 优先 · way0 优先 · 都 valid ⇒ 1-bit 指针）⇒ **F0 即置 invalid** ⇒ `BEATS_PER_LINE` 笔单拍读（`len=0`/`burst=INCR`/`size=log2(DW/8)`/`opcode=Get`/地址=行基址+k*(DW/8)） | 末拍成功 ⇒ 整行原子提交 ⇒ 回 `rd_beat`（`resp`=末拍 resp · `id`＝锁存 id · `last=1`）|
| P3 | 窗口内 `PutFull/PutPartial` | 写 | write-through：`wr_addr`（`len=0`/`burst=INCR`/`id=0`）+ `wr_beat`（单拍 `last=1`）⇒ 等 `wr_resp` | `wr_resp`：`resp`/`corrupt` 原样 · `id`＝锁存上游 id |
| P4 | 写命中 | 写 | 同 P3；**仅当 `resp==Okay && !corrupt`** ⇒ 按 `wstrb` 合并命中行（未选道保持） | 同 P3 |
| P5 | 写命中遇 `resp!=Okay \|\| corrupt` | 写 | **失效命中行**（不更新数据）⇒ 错误后重读同址产生新 fill | 同 P3（错误原样） |
| P6 | 窗口内写 miss | 写 | 同 P3；**写 miss 不分配**（不填行、不挤占同组驻留行） | 同 P3 |
| P7 | 窗口外任何请求 | 旁路 | **1:1 原样透传**（`addr` 含低两位 / `size` / `opcode` / `id` / `burst` / `len` / `wstrb` 不改写不校验）· 不缓存 | 原样回上游（`DecErr` 原样不缓存） |
| P8 | 窗口内非法请求 | 拒收 | 见「支持集」 | 显式失败应答 |
| P9 | I-cache 收到写请求 | 拒收 | 见「支持集」 | 保持型 `wr_resp` `SlaveErr` |

- **错误判定统一口径**：`(resp != Okay) || corrupt`（`ExOkay` / `Retry` / `Denied` 原样按非 Okay 处理）；
  cache 对上游/下游**原样保留** `resp` / `corrupt`（`norm`/`bad` 是 bridge 的 CPU-profile 映射）。
- **下游 id 恒 0**；**上游 id 锁存回填**（`rd_beat_id` / `wr_resp_id`）；不依赖下游 id 判陈旧。
- **fill 原子性**：整行临时缓冲 + 全 beat 成功才提交；任一拍异常 ⇒ 中止后续、不提交、victim 保持 invalid。
- **替换**：优先 invalid way（way0 优先）→ 两路都 valid 取 1-bit 指针（初值 0 · 每次 fill 提交后翻转）。

## 复位 / 排空表（design §8 / §9）

| 情形 | 行为 |
|---|---|
| `rst_n = 0` | 同步清空：状态机回 `kIdle` · 有效位向量清零 · 替换指针 0 · fill 缓冲 / 锁存清零 ⇒ 上游 `rd_beat_valid` / `wr_resp_valid` = 0 |
| 空闲 stray `rd_beat` | `down.rd_beat_ready = 1` 排空 · 不上送 · 不卡死下游 |
| 空闲 stray `wr_resp` | `down.wr_resp_ready = 1` 排空 · 不上送 · 不卡死下游 |
| 反压 | 应答寄存器保持 payload 稳定；`valid` 不组合依赖 `ready`（lnode fanin 判据） |
| 单 outstanding | 读/写合计至多一笔在途；任一在途时另一方向 / 新请求 `ready=0`；fill 期间不接收新上游 |

## 护栏 / 登记对应

| 义务 | 载体 |
|---|---|
| 双向零禁止依赖 + `.d` 闭包 + 正反例投毒 | `scripts/verify_ch_cache_no_cpu_dep.sh`（主 + `--self-test`）⇒ `ci.yml` · `.rddf/checks/guard-reachability.md` · 根 `AGENTS.md §护栏索引` |
| 字段逐条登记 | `.rddf/checks/interconnect-adapter-field-contracts.md` 的 `core:ch_cache` 行；`scripts/lib/interconnect_field_contracts.py` R3 扫描面含 `tests/test_ch_cache*.cpp`（+ `--self-test`） |
| `rst_n` 必需端口 | `.rddf/checks/input-port-required-registry.md`（`ChStreamDCache` / `ChStreamICache` 行 + 用例指针） |
| 公共头可消费性 | `include/AGENTS.md` 目录说明 + 本文件 |
| 测试计数锚点 | 根 `AGENTS.md` 的 `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` |

## `stream_ready_ownership` R8b 豁免结论（ADR-098 D1 · 同 ADR-096 对 ch-cpu 的结论）

`include/ch-cache/**` **不纳入** `scripts/lib/stream_ready_ownership.py` 的 R8b 发现器
（其 scope 锁 `include/interconnect/**`）。ready 所有权由组件级 **`valid` 不组合依赖 `ready`**
判据（`tests/test_ch_cache.cpp` 的 lnode 组合 fanin 判据 + 负例投毒 DUT）+ 反压稳定用例覆盖；
若要扩发现器需另开 change 并补 `--self-test`。
