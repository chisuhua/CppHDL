# Design —— `ch-cache-stream-native-2026-12`

> **权威层级**：ADR-098（Accepted · 2026-12-21）D1 + D5 + V1/V3 为**决策权威**；
> `.rddf/improvements/ch-cache-stream-native-2026-12.md` 的「架构依据 / metis 结论」为**实施前置**（已钉死，builder 不重开）。
> 本文件把已钉死的决策展开成**可实现的形态**（端口面 / 存储模型 / 状态机 / 原子性手推表），不改任何决策。

## 1. 交付物与依赖方向

| 文件 | 职责 |
|---|---|
| `include/ch-cache/ch_cache_config.h` | 配置 / 几何 / 位段公式 / 窗口断言 / cache⊂fabric 窗口 constexpr 助手 / 编译期守卫 token |
| `include/ch-cache/ch_stream_i_cache.h` | `ChStreamICache`（I 腿只读） |
| `include/ch-cache/ch_stream_d_cache.h` | `ChStreamDCache`（D 腿读写） |
| `include/ch-cache/AGENTS.md` | 局部权威：边界 / 端口方向表 / 策略表 / 位段公式 / 支持集 / 复位排空表 |

- namespace `ch::ch_cache`（ADR-098 D1）。
- **依赖方向（只允许）**：`include/interconnect/canonical/**` · `include/interconnect/window_desc.h` ·
  `include/core/**` · `include/chlib/**` · `include/bundle/**` · `include/utils/**`。
- **禁止**：`cpu/**` · `ch-cpu/**` · `interconnect/proto/**` · `include/interconnect.h` 聚合头。
- **反向同守**：`include/ch-cpu/**` MUST NOT include `ch-cache/**`（反向扫描只扫 `include/ch-cpu/**`）。
- 旧 `include/cpu/cache/**` **冻结不动**（不 include、不复制）。

## 2. 端口面（canonical MemMapped **双边**）

| 侧 | 端口结构体 | 方向 |
|---|---|---|
| 上游（接 master / bridge；cache 作**从端**） | `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>` | 宿主 `__io` 内 |
| 下游（接 fabric `MemMappedCore` / L2；cache 作**主端**） | `canonical::MemMappedSlavePorts<AW,IDW,DW,SW>` | 宿主 `__io` 内 |
| 复位 | `ch_in<ch_bool> rst_n` | **根级**（不入 Ports 结构体 ⇒ ADR-093 `interconnect-rst-n-in-ports` 口径） |

⇒ **不是** `ch_stream<T>` bundle（不新造平行类型）；端口结构体在宿主 `__io`（ADR-093 D1 / ADR-042 D5）。

## 3. 配置 / 几何 / 位段公式（钉死）

| 量 | 值 / 公式 |
|---|---|
| 宽度 | **`DW == 32 && SW == 4`**（token `ch_cache_width_violation`）⇒ `STRB_W = DW / 8`（**派生量**，非模板参数） |
| 容量 | `CAPACITY` = 4096 B（默认） |
| 相联度 | `ASSOC` = 2（默认） |
| 行长 | `LINE_SIZE` = 16 B（默认） |
| 组数 | `NUM_SETS = CAPACITY / (ASSOC * LINE_SIZE)` = 128 |
| 每行字数 | `WORDS_PER_LINE = LINE_SIZE / (DW/8)` = 4 ⇒ `BEATS_PER_LINE = 4` |
| 行位宽 | `LINE_BITS = LINE_SIZE * 8` = 128 |
| 位段 | `OFF_BITS = log2(LINE_SIZE)` = 4 · `IDX_BITS = log2(NUM_SETS)` = 7 · `TAG_BITS = AW - OFF_BITS - IDX_BITS` |
| 地址切分 | `offset = addr[OFF_BITS-1:0]` · `index = addr[OFF_BITS+IDX_BITS-1:OFF_BITS]` · `tag = addr[AW-1:OFF_BITS+IDX_BITS]` |
| 字选 | `addr[OFF_BITS-1:2]`（行内第几个字） |
| 字节道 | `addr[1:0]`（行内字节偏移） |

### 编译期守卫（固定诊断 token）

| 条件 | token |
|---|---|
| `DW != 32 \|\| SW != 4` | `ch_cache_width_violation` |
| `CAPACITY` 非 2 的幂 | `ch_cache_cap_pow2_violation` |
| `ASSOC` 非 2 的幂 / `< 1` | `ch_cache_assoc_violation` |
| `LINE_SIZE` 非 2 的幂 / `< DW/8` | `ch_cache_line_violation` |
| `SW != DW/8` | `ch_cache_strb_width_violation` |
| 窗口非法（`!window_is_valid` / `!window_fits` / `WINDOW.size < LINE_SIZE`） | `ch_cache_window_violation` |

⇒ 每个 token 配**编译负例 TU** + **正例对照**（ctest 目标显式注册 ⇒ `CTEST_TOTAL` 增量）。

## 4. 存储模型

| 存储 | 类型 | 说明 |
|---|---|---|
| 数据行 | `ch_mem<LINE_BITS, NUM_SETS>` × ASSOC（每 way 一块） | 每组一行（128 bit）；**整行**读写（fill 原子提交 / 写命中合并都靠整行） |
| 标签 | `ch_mem<TAG_BITS, NUM_SETS>` × ASSOC | 每 way 一块 |
| 有效位 | **`ch_reg<ch_uint<NUM_SETS*ASSOC>>`**（256 bit，**可复位**） | ⚠️ **MUST NOT** 把 valid 位存进无复位的 `ch_mem`（ADR-098 D1 复位纪律）⇒ 一次同步清空 |
| 替换指针 | `ch_reg<ch_bool>`（1 bit，**复位初值 0**） | 两路都 valid 时的轮换指针；**每次 fill 提交后翻转** |
| fill 缓冲 | `ch_reg<ch_uint<LINE_BITS>>` | 整行临时缓冲（原子提交源） |
| 命中行索引 | `ch_reg<...>`（fill 期间的 victim 组/way） | fill 提交/失效时使用 |

**命中路径（组合）**：`aread(index)` 取两路 tag / data 行 + 读 valid 位向量 ⇒ 命中判定与数据选择**同拍组合**
（与请求对齐，不产生「错位一拍」的 miss/ready —— 旧 cache 的同型教训）。

## 5. 状态机（单 outstanding：读/写合计至多一笔在途）

| 状态 | 含义 | 退出 |
|---|---|---|
| `kIdle` | 无在途事务 | 接受上游请求 ⇒ 进 `kFillRd` / `kWriteThru` / 旁路直发 |
| `kFillRd` | 读 miss：已发第 `beat` 笔下游读 | 收到该 beat 的 `rd_beat` ⇒ 累计；若 `last` ⇒ 提交整行 ⇒ 回上游 `rd_beat` ⇒ `kIdle` |
| `kWriteThru` | 写：已发 `wr_addr`（+ `wr_beat`） | 收到 `wr_resp` ⇒ 按 `wstrb` 合并命中行（仅 Okay && !corrupt）⇒ 回上游 `wr_resp` ⇒ `kIdle` |
| `kBypass` | 窗口外旁路（1:1 透传） | 收到对应的下游响应 ⇒ 原样回上游 ⇒ `kIdle` |

⇒ **fill 期间不接收新的上游请求**（`ready = 0`）；下游按方向单 outstanding（fill 只用读、写穿只用写）。

## 6. 策略表（逐情形）

| # | 上游请求 | 判定 | cache 行为 | 上游应答 |
|---|---|---|---|---|
| P1 | 窗口内 `Get` · tag 命中某 way | 命中 | **0 笔**下游读 | `rd_beat`：`data` = 行内字选、`mask` = 全 1、`resp` = Okay、`id` = 锁存的上游 id、`last` = 1 |
| P2 | 窗口内 `Get` · 未命中 | miss | 选 victim（**invalid way 优先 · way0 优先**；两路都 valid ⇒ 1-bit 指针）⇒ **填充开始即把 victim 置为 invalid** ⇒ 发 `BEATS_PER_LINE` 笔单拍读（`len=0` / `burst=INCR` / `size=log2(DW/8)` / `opcode=Get` / 地址 = line base + k*(DW/8)） | 最后一拍提交整行 ⇒ 回 `rd_beat`（`data` = 命中字、`resp` = 最后一拍的下游 resp、`id` = 锁存 id、`last` = 1） |
| P3 | 窗口内 `PutFull` / `PutPartial` | 写 | **write-through**：发 `wr_addr`（`opcode` = PutFull/PutPartial、`len=0`、`burst=INCR`、`id` = **0**）+ `wr_beat`（`data` / `wstrb` = 上游写数据与掩码 / `last` = 1）⇒ **等 `wr_resp`** | `wr_resp`：`resp` / `corrupt` **原样**回上游、`id` = 锁存的上游 id |
| P4 | 写命中 | 写 | 同 P3；**仅当** `resp == Okay && !corrupt` ⇒ 按 `wstrb` 合并更新命中行（未选道保持） | 同 P3 |
| P5 | 写命中遇 `resp != Okay \|\| corrupt` | 写 | **必须失效命中行**（不更新数据）⇒ 错误后重读同址**不得温命中旧值**（⇒ 产生新 fill） | 同 P3（错误原样回上游） |
| P6 | 窗口内写 | 写 miss | 同 P3；**写 miss 不分配**（不填行） | 同 P3 |
| P7 | 窗口外任何请求 | 旁路 | **1:1 原样透传**（保留 `addr` 含低两位 / `size` / `opcode` / `id` / `burst` / `len` / `wstrb`；不改写不校验）⇒ **不缓存**；下游错误原样返回 | 原样回上游 |
| P8 | 窗口内非法请求（`len != 0` / `size != log2(DW/8)` / 非 Get/Put*） | 拒收 | 按 ADR-094 §6.4 **显式失败**：读 = `len+1` 拍 `SlaveErr`（末拍 `last=1`）、写 = 排空 `wr_beat` 至 `last` 后保持型 `wr_resp` `SlaveErr`；`id` 回显 | 失败应答（**不得静默丢弃 / 截断**） |
| P9 | I-cache 收到写请求（正常不会） | 拒收 | **不向下游发写**；收 `wr_addr` + 排空 `wr_beat` 至 `last` ⇒ 保持型 `wr_resp` `SlaveErr`，`id` 回显 | 失败应答 |

## 7. 原子性手推表（fill）

| 拍 | 事件 | 缓冲 | victim 行 | 上游 |
|---|---|---|---|---|
| F0 | miss ⇒ 选 victim（invalid 优先） | 清零 | **置 invalid**（填充开始即失效） | 无 |
| F1..F_{n-1} | 收到 beat k（`last=0`） | 累计 beat k 的数据到对应字位 | 仍 invalid | 无 |
| Fn | 收到最后一拍（`last=1`）且 resp 正常 | 累计最后一拍 | **一次性提交**：写 tag + 写整行 + 置 valid + **替换指针翻转** | 回 `rd_beat`（数据来自缓冲的命中字） |
| Fn' | 收到某拍且 resp **异常**（`!= Okay` 或 corrupt） | **不提交** | **保持 invalid**（不得出现新旧混合的有效行） | 错误映射回上游；**中止后续 beat**（不再发下一笔读） |

⇒ **失败后同址重填**：victim 仍 invalid ⇒ 下次同址读 ⇒ 重新 miss ⇒ 新 fill ✔（AC A4 的「错误后重读不得温命中旧值」由此承重）。

## 8. 错误判定与 id 口径

- **cache 的「错误」= `(resp != Okay) || corrupt`**（`ExOkay` / `Retry` / `Denied` 按非 Okay 处理）。
- cache 对上游/下游**原样保留** `resp` 与 `corrupt` ⇒ `norm` / `bad == (status != Okay)` 是 **bridge 的 CPU-profile 映射**，
  **不在 cache 重复实现**（ADR-098 D1 口径）。
- **下游 id 恒 0**：cache 下行 `rd_req.id` / `wr_addr.id` 固定 0（**不依赖下游回显 id**）。
- **上游 id 锁存回填**：上游请求的 `id` 锁存，在 `rd_beat_id` / `wr_resp_id` 回填（ADR-094 §6.4 ③）。
  ⇒ **不得依赖下游 id 判陈旧**（无 ID 协议恒 0）。
- **stray 响应**：无在途事务时的下游响应按 `ready` **排空丢弃**，不上送、不卡死下游（组件级保证）。

## 9. 复位与流纪律

- `rst_n = 0` ⇒ **根级同步清空**：状态机回 `kIdle`、有效位向量清零、替换指针复位为 0、fill 缓冲清零、
  锁存字段清零 ⇒ **上游 `rd_beat_valid` / `wr_resp_valid` = 0**（无陈旧响应上送）。
- `valid` **不组合依赖 `ready`**（给可机判的 lnode fanin 判据；沿用 ADR-096 gap-closure R-A4 既有规则：
  遇 `type_reg` / `type_mem` / `type_clock` / `type_reset` / `type_lit` 停、`type_input` 穿透 driver）。
- 反压时 payload **保持**（不接受新请求时上游保持请求不变）。

### `valid` fanin 判据节点清单（对应 `tests/test_ch_cache.cpp`）

| 类别 | 节点（D/I cache 同一端口面） |
|---|---|
| 被测 `valid`（5） | `up.rd_beat_valid` · `up.wr_resp_valid` · `down.rd_req_valid` · `down.wr_addr_valid` · `down.wr_beat_valid` |
| 禁止 fanin 的 `ready` 输入（5） | `up.rd_beat_ready` · `up.wr_resp_ready` · `down.rd_req_ready` · `down.wr_addr_ready` · `down.wr_beat_ready` |

判据断言「非空遍历（判据非空转）＋ 5 个 `valid` 的 fanin 均不命中上述任一 `ready` 节点」；
负例投毒 DUT `BadValidDut`（`valid = a & b_ready`）必红。

## 10. 窗口与 cache⊂fabric 断言

- **单窗口**：静态 `WindowDesc`（`interconnect::WindowDesc`）⇒ 编译期断言
  `window_is_valid(WINDOW)` && `window_fits(WINDOW, AW)` && `WINDOW.size >= LINE_SIZE`（token `ch_cache_window_violation`）。
- **cache 窗口 MUST 是 fabric `WindowTable` 某窗口的子集或相等** ⇒ constexpr 断言助手放 `ch_cache_config.h`
  （消费方 = full SoC 装配；**可失败负例**由装配方提供）。
- 窗口外 = 旁路（1:1 原样透传）；窗口内 `DecErr` 原样返回、**不缓存**。

## 11. 护栏 / 登记对应

| 义务 | 载体 |
|---|---|
| 双向零依赖 + `.d` 闭包 + 正反例投毒 | 新护栏 `scripts/verify_ch_cache_no_cpu_dep.sh`（主 + `--self-test`）⇒ 登记 `ci.yml` + `.rddf/checks/guard-reachability.md` + 根 `AGENTS.md` §护栏索引 |
| 字段逐条登记 | `.rddf/checks/interconnect-adapter-field-contracts.md` 的 `core:ch_cache` 行（tie / 转接 / 生成 / 拒收，每条绑定真实 Catch2 捕获测试名 + 改错必红变异）；`scripts/lib/interconnect_field_contracts.py` R3 扫描面扩展 `tests/test_ch_cache*.cpp` + `--self-test` |
| `rst_n` 必需端口 | `.rddf/checks/input-port-required-registry.md`（`ChStreamICache` / `ChStreamDCache` 的 `rst_n` 行 + 判别性用例指针；**测试注释不得写带 `rst_n` 的组件类名**） |
| 双后端 + 计数锚点 | `add_dual_backend_test` + `AGENTS.md` 锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES`） |
| 公共头可消费性 | `include/AGENTS.md` 目录说明 + `include/ch-cache/AGENTS.md` |
| `stream_ready_ownership` R8b 豁免结论 | 文档化（scope 锁 `include/interconnect/**` ⇒ 同 ADR-096 对 ch-cpu 的结论） |

## 12. 非承诺（显式）

- 写回 / 一致性 / 多 outstanding / 乱序 / WRAP / burst fill（延后；burst 须按
  `canonical::MemMappedBurstSupport` 固定 token `interconnect-burst-single-beat` fail-closed 装配）。
- 预取（cache 内 next-line）/ InstructionBuffer / StoreBuffer。
- 窗口**多**窗口（首期单窗口）/ cache 窗口大于 fabric 窗口（必须是子集）。
- 不改 `include/interconnect/**`、`include/cpu/**`、`include/ch-cpu/**`、`include/axi4/**`、`src/**`、
  既有 examples；不改 ADR-092/093/094/096/097 正文。
- 跨复位在途事务的区分（ADR-098 D7 系统级同步复位前提）。
