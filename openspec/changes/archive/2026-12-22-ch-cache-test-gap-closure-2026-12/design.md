# Design —— `ch-cache-test-gap-closure-2026-12`

> **权威层级**：ADR-098（Accepted · 2026-12-21）D1/D5/V1/V3 为**决策权威**；
> `.rddf/improvements/ch-cache-test-gap-closure-2026-12.md` 的「设计前置 / 精确用例清单 / metis 结论」为
> **实施前置**（已钉死，builder 不重开）；行为契约 = `openspec/specs/ch-cache-stream-semantics/spec.md`；
> 存储模型 / 位段公式 / 策略表 = `openspec/changes/archive/2026-12-22-ch-cache-stream-native-2026-12/design.md`
> §3–§9。
>
> 本 change 为**纯补测**：生产代码 `include/ch-cache/**` 预期零 diff；若测试暴露既有契约缺口，按改进稿
> 设计前置 §6 门槛做最小修复并在本文件 §7 记录。**无 spec delta**（`.openspec.yaml` `skip_specs: true`）。

## 1. 改动面（白名单）

| 文件 | 职责 |
|---|---|
| `tests/test_ch_cache.cpp` | P1 1–6 + P2 7–9/11：7 个 plain 用例转 `DUAL_BACKEND_TEST_PAIR` + 6 个新 dual pair + 既有 dual 用例扩展 |
| `tests/compile_fail/ch_cache_window_invalid_violation.cpp` | 新 TU：`window_is_valid` 失败 + 隔离断言 |
| `tests/compile_fail/ch_cache_window_fits_violation.cpp` | 新 TU：`window_fits` 失败 + 隔离断言 |
| `tests/compile_fail/ch_cache_window_violation.cpp` | 补隔离断言（另两条件为真） |
| `tests/CMakeLists.txt` | ch_cache compile-fail foreach 列表 +2 TU（不增其他 target） |
| `AGENTS.md`（根） | 计数锚点：`CTEST_TOTAL` 368→370 · `DUAL_BACKEND_PARITY_PAIRS` 382→395 · `non-perf` 373→375 |
| `.rddf/checks/product-lines.md` | 产品线登记面派生物（`gen_product_lines.py`）：同步 `AGENTS.md` 锚点（`CTEST_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS`） |
| `openspec/changes/ch-cache-test-gap-closure-2026-12/**` | 本 change 文档（proposal / design / tasks / `.openspec.yaml`） |
| `include/ch-cache/**` | **预期零 diff**（仅缺陷时按 §7 最小修复） |

**保护面零 diff**：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`include/chlib/**`、
`include/core/**`、`src/**`、既有 examples、ADR-092..097 正文；字段契约表预期零改动；不新增 guard 脚本。

## 2. 测试形态纪律

- **双后端**：7 个既有 plain 用例转 `DUAL_BACKEND_TEST_PAIR`（**描述串保持不变**）；新增 6 个 dual pair；
  既有 5 个 dual pair 保持原样；保留 plain：`out-of-window read bypasses 1:1 without allocation` 与
  `valid does not combinationally depend on ready`。
- `DUAL_BACKEND_TEST_PAIR` lambda 内**禁止 Catch2 `SECTION`**；带逗号的聚合初始化数组移到**文件作用域**；
  循环多场景之间 `cache_reset()` / `cache_idle()` 重置。
- 期望值全部**显式字面手推**（禁止用实现算法生成 oracle）；helper 只做驱动/断言。
- 每个 TEST_CASE 驱动 `rst_n`（复用 `cache_idle` + `cache_reset`）；`rst_n=0` 断言在 `tick()` 之后；
  测试注释不写带 `rst_n` 的组件类名。
- 不新增 `SKIP` / 空测试 / 注释掉的测试 / 临时调试输出。

## 3. 精确用例清单（P1/P2 → TEST_CASE）

| P1/P2 | 用例名 | 形态 | 新增/扩展 |
|---|---|---|---|
| P1-1 | `ch-cache: downstream backpressure holds requests and follows ready` | **dual 新增** | 新 pair |
| P1-2 | `ch-cache: single outstanding rejects new requests and read has priority` | **dual 新增** | 新 pair |
| P1-3 | `ch-cache d-cache: fill commits atomically (partial failure leaves the victim invalid)` | dual（转换） | 扩展错误变体 |
| P1-4 | `ch-cache: illegal in-window request fails explicitly (len!=0 / size mismatch / unsupported opcode)` | dual（转换） | 扩展非法写字段 / 非法读 opcode |
| P1-5 | `ch-cache i-cache: write request is rejected with SlaveErr and no downstream write` | dual（转换） | 扩展多拍/窗口外/延迟 beat |
| P1-6a | `ch-cache d-cache: reset clears replacement pointer` | **dual 新增**（`DCacheBig`） | 新 pair |
| P1-6b | `ch-cache: rst_n=0 clears valid bits and holds r_valid/wr_resp_valid low` | dual（转换） | 扩展响应寄存器待消费复位 |
| P2-7 | 7 个原 plain 用例（见 §2 转换清单） | dual 转换 | +7 pair |
| P2-8 | `ch-cache: response backpressure holds fill, write-through and bypass payloads` | **dual 新增** | 新 pair |
| P2-9 | `ch-cache d-cache: PutFull hit merge and wstrb boundaries` | **dual 新增** | 新 pair |
| P2-10 | 2 个新 compile-fail TU | 编译期单路径 | +2 ctest target |
| P2-11 | `ch-cache d-cache: in-window low address bits select word by addr[3:2]` | **dual 新增** | 新 pair |
| 保留 | `out-of-window read bypasses 1:1 without allocation` / `valid does not combinationally depend on ready` | plain | 不转换 |

`Dual` 总数：5（既有）+ 7（转换）+ 6（新增）= **18**；`DUAL_BACKEND_PARITY_PAIRS` 382 → **395**。

## 4. 手推期望表（逐用例）

### P1-1 下游反压（dual 新增）

| 场景 | 驱动 | 手推断言 |
|---|---|---|
| fill 请求反压 | miss 接受后 `down.rd_req_ready=0` 保持 ≥2 拍 | `down.rd_req_valid==1`；`addr` = 行基址 + k*4、`opcode=Get`、`size=2`、`len=0`、`burst=INCR`、`id=0` 逐拍不变；`up.rd_req_ready==0`；`down.rd_req_ready=1` ⇒ 恰一次握手，下一拍 `down.rd_req_valid==0` 且 `fill_beat` 前进（下一地址 +4） |
| 写穿 `wr_addr` 反压 | 窗口内 legal 写 + `down.wr_addr_ready=0` | `up.wr_addr_ready==1`（**不被** `down.wr_addr_ready` 门控 · 先锁存）；`down.wr_addr_valid==1` 且 `addr`/`opcode`/`size=2`/`len=0`/`burst=INCR`/`id=0` 保持；`down.wr_addr_ready=1` ⇒ 握手 → 进入 beat 相 |
| 写穿 `wr_beat` 反压 | `down.wr_beat_ready=0` | `down.wr_beat_valid==1` 且 `data`/`wstrb`/`last=1` 保持；解除后恰一次握手 |
| 旁路读反压 | 窗口外读 + `down.rd_req_ready=0` | `up.rd_req_ready==0`；`down.rd_req_valid==1`；请求字段（含 `addr[1:0]` / `id` / `size` / `opcode` / `len` / `burst`）逐字保留；解除后同拍双握手 |
| 旁路写反压 | 窗口外写 + `down.wr_addr_ready=0` / `down.wr_beat_ready=0` | `up.wr_addr_ready==0`（写地址 ready 跟随下游）；`down.wr_addr_valid==1` 字段透传；beat 相 `up.wr_beat_ready` 跟随 `down.wr_beat_ready`；全程零下游额外事务 |

### P1-2 单 outstanding / 读优先（dual 新增）

| 在途状态 | 断言 |
|---|---|
| fill 在途（`st=kFillRd`） | `up.rd_req_ready==0`、`up.wr_addr_ready==0`、`down.wr_addr_valid==0` |
| fill 响应待消费（`rsp_valid=1`） | 同上（`rsp_busy` ⇒ `can_accept=0`） |
| write-through 在途（addr / beat / 等 resp 三相） | 同上 |
| `wrsp_valid` 待上游 | 同上 |
| 旁路读在途（`kBypass`） | 同上 |
| 旁路写在途（`kBypassWr`） | 同上 |
| 非法读（`kErrRd`） / 非法写排空（`kErrWr`） | 同上 |
| 同拍窗口内 legal 读 + 写 | `up.rd_req_valid=1` ∧ `up.wr_addr_valid=1` ⇒ `up.rd_req_ready==1`、`up.wr_addr_ready==0`、`down.wr_addr_valid==0`（读接受，零下游写） |

窗口外读被 `down.rd_req_ready=0` 阻塞时的同拍写行为 **不锁定**（未入 spec）——不断言。

### P1-3 读 fill 错误变体（扩展 fill 原子性 dual）

- 错误形态：`corrupt=1 && resp=Okay`；`resp!=Okay && corrupt=1`（至少一组双错）；
  状态码 `ExOkay` / `Retry` / `Denied`。
- 位置：fill 第 0 拍 / 中间拍 / 末拍。
- 手推断言：失败拍之后**无下一笔** `down.rd_req_valid`（中止后续 beat）；victim 保持 invalid
  （同址重读触发**完整 4 拍** fill，不得温命中旧值）；上游 `rd_beat_resp` / `corrupt` / `id` 原样、
  `last=1`；上游消费后重读为冷 fill；**不断言** `data=0`（spec 未规定）。

### P1-4 非法写字段与非法读 opcode（扩展 illegal dual）

- 非法写（窗口内）：`size!=2`（如 `size=1`）、`opcode ∈ {kOpGet, kOpHint, kOpReservedFirst}`、
  `burst ∈ {kBurstFixed, kBurstReserved}`；`len=0`（1 拍）与 `len>=1`（多拍）。
  断言：排空至 `wr_beat_last=1` 后才给保持型 `SlaveErr`（`corrupt=0`、`id` 回显）；上游延迟
  `wr_beat_valid=0` 时不提前给 `wr_resp_valid`；零下游写。
- 非法读：`opcode ∈ {kOpPutFull, kOpPutPartial, kOpHint, kOpReservedFirst}`；`len=0` ⇒ 1 拍，
  `len=N` ⇒ `N+1` 拍且**仅末拍** `last=1`；`resp=SlaveErr`、`corrupt=0`、`id` 回显；零下游读/写。

### P1-5 I-cache 写拒收（扩展 I-cache write dual）

- 2 拍 `wr_beat`（`last=0 → 1`）排空：`last=0` 拍 `up.wr_beat_ready==1`、`down.wr_beat_valid==0`、
  `up.wr_resp_valid==0`；`last=1` 拍后 `up.wr_resp_valid==1`。
- `up.wr_resp_ready=0` 时保持 payload（`SlaveErr` / `corrupt=0` / id 回显）。
- 上游长时间 `wr_beat_valid=0` 不提前响应。
- 窗口外写地址同样保持型 `SlaveErr` + id 回显 + 零下游写。
- 写被拒后原缓存行仍温命中、数据不变。

### P1-6 复位细节

**(a) `DCacheBig`（窗口 0x4000）repl_ptr 复位（新 dual pair）**：

| 步 | 动作 | 手推状态 |
|---|---|---|
| 0 | `cache_reset` | valid 全 0 · `repl_ptr=0` |
| 1 | fill P（同组） | 选 invalid way0 ⇒ way0=P · 提交翻转 `repl_ptr=1` |
| 2 | `cache_reset` | valid 清 0 · **`repl_ptr=0`**（若复位不清指针，后续步骤将选错 victim） |
| 3 | fill A | 选 way0 ⇒ way0=A · `repl_ptr=1` |
| 4 | fill B | 选 way1（invalid 优先）⇒ way1=B · `repl_ptr=0` |
| 5 | fill C | 两路 valid ⇒ victim=`repl_ptr(0)`=**way0** ⇒ 驱逐 A · `repl_ptr=1` |
| 6 | 读 B | 温命中（0 笔下游读） |
| 7 | 读 A | 冷 fill（4 笔下游读）——证明 A 被驱逐 |

手推地址（同组 · set stride = 128 sets × 16B = 0x800）：`kA = kWinBase + 0x300`、
`kB = kA + 0x800`、`kC = kA + 0x1000`、`kP = kA + 0x1800`（全部 < 0x4000 窗口内）；
每行 4 字数据用显式字面数组（文件作用域）。

**(b) 响应寄存器待消费复位（扩展 reset dual）**：

- 温命中响应已捕获 + `up.rd_beat_ready=0` ⇒ `up.rd_beat_valid==1`；`rst_n=0` + `tick()` ⇒
  `up.rd_beat_valid==0`（释放 `rst_n=1` 后仍 0）。
- 写穿 Okay 响应已捕获（`wrsp_valid=1`）+ `up.wr_resp_ready=0` ⇒ `rst_n=0` + `tick()` ⇒
  `up.wr_resp_valid==0`（释放后仍 0）。
- 同步复位断言均在 `tick()` 之后；既有 fill/写/旁路中途复位与 valid 位清零断言保持。

### P2-8 正常路径响应反压（新 dual）

| 场景 | 驱动 | 手推断言 |
|---|---|---|
| fill 完成响应 | `up.rd_beat_ready=0` | `up.rd_beat_valid==1`；`data`=hit word、`resp=Okay`、`corrupt=0`、`id`=req_id、`last=1` 逐拍不变；`up.rd_req_ready==0`/`up.wr_addr_ready==0`；无重复 `down.rd_req_valid`；解除后恰一次握手 → `valid==0` |
| 写穿 Okay `wr_resp` | `up.wr_resp_ready=0` | `up.wr_resp_valid==1` 且 `resp`/`corrupt`/`id` 逐拍不变；无新请求接受；解除后恰一次握手 |
| 旁路读响应 | `up.rd_beat_ready=0` | 捕获后 `up.rd_beat_valid==1`、payload 与下游 `rd_beat_*` 逐字段相同、保持；解除后握手 → 0 |
| 旁路写响应 | `up.wr_resp_ready=0` | 下游 `wr_resp_valid=1` 时 `up.wr_resp_valid==1` 且 **`down.wr_resp_ready==0`**；下游 payload 保持；解除 → 双握手 → 0 |

### P2-9 PutFull / wstrb 边界（新 dual）

| 场景 | 写 | 手推读回 |
|---|---|---|
| PutFull 命中合并 | `opcode=PutFull` · `wstrb=1111` · `data=0xAABBCCDD` | 原 word1 `0x55667788` ⇒ `0xAABBCCDD`（温命中） |
| `wstrb=0` | 仍发 `wr_addr` + `wr_beat`（下游可见）· Okay | 原字 `0xAABBCCDD` 保持、行仍 valid（温命中） |
| `wstrb=1111` | `data=0xDEADBEEF` | `0xDEADBEEF` |
| 部分 `wstrb=0b0110` | `data=0xAABBCCDD`（old `0x55667788`） | bytes 1/2 = `0xCC`/`0xBB` ⇒ **`0x55BBCC88`**；未选道保持 |
| 同行未写字 | — | 同行其它 3 个字读回不变 |

### P2-10 窗口编译负例

- `ch_cache_window_invalid_violation.cpp`：`WindowDesc{0x1001, 0x1000}`（base 未对齐 ⇒
  `window_is_valid` 失败）；隔离断言 `window_fits(...,32)==true` 且 `size>=16`；
  失败点唯一且诊断含 `ch_cache_window_violation`。
- `ch_cache_window_fits_violation.cpp`：`WindowDesc{0x1'0000'0000ull, 0x1000}`（base 超出 32-bit ⇒
  `window_fits(...,32)` 失败）；隔离断言 `window_is_valid==true` 且 `size>=16`。
- 既有 `ch_cache_window_violation.cpp` 补隔离断言（`window_is_valid==true && window_fits==true`，
  仅 `size>=LINE_SIZE` 失败）。
- ctest target：`test_ch_cache_window_invalid_violation_compile_fail` /
  `test_ch_cache_window_fits_violation_compile_fail`；`^test_ch_cache` 8→10；正例对照仍绿。

### P2-11 窗口内低两位地址（新 dual）

权威口径（ADR-098 D1 · 不新增语义）：cache 按 `addr[AW-1:2]` 索引字（忽略 `addr[1:0]`），
写合并只看 `wstrb` 原始位（**不按 `addr[1:0]` 移位**）

| 场景 | 手推 |
|---|---|
| `addr = kWinBase + 0x15` 读 | `addr[3:2] = 1` ⇒ 读回该行 **word1**（4 字字面数组 `[w0,w1,w2,w3]`） |
| 写 `wstrb=0b0110`、`data=0xAABBCCDD`（old word1 `0x55667788`，地址低两位=1） | 新 word1 = **`0x55BBCC88`**（不按 addr[1:0] 移位） |
| 窗口最后一行最后一字 `kWinBase + kWinSize - 1`（`0x80000FFF`）读 | 行基址 `0x80000FF0`；4 拍 fill 地址 `0xFF0/0xFF4/0xFF8/0xFFC`（在窗口内不越窗）；字选 `addr[3:2]=3` ⇒ word3 |
| 窗口外低两位保留旁路 | 既有旁路断言保持通过（不改） |

## 5. 锚点与登记

| 锚点 | 变化 |
|---|---|
| `DUAL_BACKEND_PARITY_PAIRS` | 382 → **395**（+13 = 7 转换 + 6 新增） |
| `DUAL_BACKEND_PARITY_TOTAL` | 80（不变 · 文件已计数） |
| `VERILATOR_E2E_TOTAL` | 93（不变 · 同 target 已带 `verilator_e2e`） |
| `CTEST_TOTAL` lib | 368 → **370**（+2 compile-fail target） |
| `non-perf`（根 `AGENTS.md` Test counts 快照） | 373 → **375** |
| `^test_ch_cache` ctest 匹配数 | 8 → **10** |
| `tests/test_*.cpp` | 198（不变） |
| `EXAMPLES_TEST_SOURCES` | 不变 |

## 6. 错误分类与停线（设计前置 §6 门槛）

- 测试暴露既有 spec/design 条文明示行为的实现缺陷 ⇒ 允许 `include/ch-cache/**` 最小修复
  （引用具体条文 + 最小 diff + 本文件记录手推期望/修复点 + 独立回归用例）。
- 若发现 **spec/ADR 与实现契约冲突**（需改契约语义）⇒ 按 `design_drift` 停下路由 architect；
  **不得**用 `skip_specs` 掩盖，不得借补测扩语义。

## 7. 实现修复记录

（预期零改动；若 §6 触发，在此逐条记录：条文引用 / 最小 diff / 手推期望 / 回归用例）
