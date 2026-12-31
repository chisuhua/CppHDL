# 设计：ch-dev / ch-cache 器件级完整业务场景（X1）

> **决策面**：ADR-104（Accepted · ch-verif 三件套）· ADR-105 §6②（**独立 change** · 与流族解耦）
> **来源清单**：`.rddf/reviews/ch-verif-stream-family-gap-and-adr-outline-2026-12.md` §4（X1 候选 + §4.3 前置清单）
> **本文件 = 实现层契约细化**（不新增 ADR 级决策）⇒ 载体规则：业务场景与器件真值表落**测试侧**，**库内零业务语义**。

## 1. 落点与形态

| 面 | 载体 | 说明 |
|---|---|---|
| ch-dev 判据 | `examples/ch-dev/tests/test_ch_verif_dev_scenario.cpp` | 2 个 `DUAL_BACKEND_TEST_PAIR`（`RamT` / `RegT`）⇒ 4 个 Catch2 用例（每后端 2 个） |
| ch-dev 真值表 | `examples/ch-dev/tests/ch_verif_dev_device_truth_table.h` | `Row` 表 7 行（RAM）+ 9 行（RegBlock）⇒ **激励与期望同源** |
| ch-cache 判据 | `examples/ch-cache/tests/test_ch_verif_cache_scenario.cpp` | 1 个 `DUAL_BACKEND_TEST_PAIR`（`CacheDut`）⇒ 2 个 Catch2 用例（每后端 1 个） |
| CMake | `examples/{ch-dev,ch-cache}/CMakeLists.txt` + `examples/CMakeLists.txt` | `add_executable` 与源**同行**（护栏 MAP 解析）+ 四件套 |

**命名纪律**：`test_ch_verif_*` ⇒ 落在期望白名单护栏的扫描面 ②（`examples/**/tests/test_ch_verif_*.cpp`）⇒ **不**需要额外的逃逸登记；真值表头**不叫** `test_*`（非用例源）。

## 2. 夹具与面外输入

| 器件 | DUT | 面 | 面外输入（必须显式驱动） |
|---|---|---|---|
| RAM | `ChMemMappedRamSlave<32,4,32,4,1024,0x8000'0000,0x1000>` | 顶层 `up`（canonical 从端侧） | `rst_n` · `direct_we` · `direct_addr` · `direct_data`（**恒 0** ⇒ direct 写不发生） |
| RegBlock | `ChMemMappedRegBlock<32,4,32,4, DevRegSpec>` | 顶层 `up` | `rst_n` |
| cache | `ChStreamDCache<CacheWin,32,4,32,4>`（窗口 `{0x8000'0000, 0x1000}`） | 顶层 `up`（Driver）+ `down`（Responder）**同实例在线** | `rst_n` |

⚠️ **`id` MUST < 2^kIDW**（`kIDW = 4` ⇒ ≤ 15）⇒ 真值表用 `static_assert(ids_fit(rows, kIDW))` **编译期**钉死（否则运行期截断 ⇒ `id-echo` 断言红且难定位）。

## 3. 期望纪律（三条硬约束）

1. **同源**：ch-dev = 一张表同时生成激励与期望；cache = 预装载图案是唯一激励源，期望 = 图案的**机械派生值**（`constexpr word_at(图案, off)`）**且**与手写字面量互为 `static_assert`（⇒ 改图案忘改期望 = **编译期**红）。
2. **手推**：期望全部是字面量常量 ⇒ **禁**抄仿真输出（两后端一致 **≠** 正确）。
3. **小端语义**：byte i = `bits[8i+7 : 8i]` ⇒「byte1 = 0xAA」对应整字 **0x0000AA00**（**不是** 0x00AA0000 —— 实测踩过）。

## 4. 场景时序（两后端同一 C++ 场景）

### 4.1 RAM（`RamT`）

| 步 | 事务 | 手推期望 |
|---|---|---|
| 1 | 整字写 `0x11223344`（`wstrb=0xF` · `PutFull`） | `Okay`；`wr_obs` 脉冲 #1（addr=`kRamWordAddr` · data=`0x11223344`） |
| 2 | 读回 | `0x11223344` |
| 3 | 字节道部分写（`wstrb=0b0010` · `data=0x0000AA00` · **`PutPartial`**） | `Okay`；`wr_obs` 脉冲 #2（data=`0x0000AA00`） |
| 4 | 读回 | `0x1122AA44`（byte1 被 0xAA 覆盖 · 其余字节保持） |
| 5 | 窗口外读 | `SlaveErr` · 1 拍 · data 恒 0 |
| 6 | 窄读（`size=1`） | `SlaveErr` · 1 拍 · data 恒 0 |
| 7 | **窗口外写** | `SlaveErr`（保持型 · id 回显）· **`wr_obs` 脉冲数不变**（非法写不产生） |

### 4.2 RegBlock（`RegT` · `RegSpec` = RW / **RO** / 写副作用）

| 步 | 事务 | 手推期望 |
|---|---|---|
| 1 | RW 写 `0xA5A5A5A5` → 读回 | `0xA5A5A5A5` |
| 2 | **RO** 写 `0xFFFFFFFF` → 读回 | 响应 `Okay`（**值不改**）· 读回 == **复位值** `0x12345678` |
| 3 | 副作用写 ×2 | `wr_se_count` == **2** · `wr_se_addr` == `kRegBase+0x08` |
| 4 | 副作用写（`wstrb=0` · `PutPartial`） | **不触发** ⇒ 计数仍 == 2 |
| 5 | 未映射偏移读 / 窗口外读 | `SlaveErr` · 1 拍 · data 恒 0 |

### 4.3 cache（`CacheDut` · 同实例 Driver+Responder）

| 步 | 事务 | 手推期望 |
|---|---|---|
| 1 | 冷读 `line+8` | **4 笔**下游单拍读（行基址 + 0/4/8/12）· 返回 `0x0C0B0A09` |
| 2 | 温读 `line+8` | **0 笔**下游读 · 同值 |
| 3 | 整字写 `0x12345678`（`wstrb=0xF`） | **下游恰好 1 笔写**（addr ✓ · data ✓ · wstrb ✓ · **下游 id 恒 0**）· 上游 `Okay` |
| 4 | 读回 | `0x12345678`（命中行整字合并）· 下游读仍 4 笔 |
| 5 | 字节道部分写（`wstrb=0b0010` · `data=0x0000AA00` · `PutPartial`） | 下游第 2 笔写（wstrb=`0b0010`）· 读回 `0x1234AA78`（合并选道） |
| 6 | 窗口外读 | **1:1 旁路**（**不是**错误路径）· 下游读 +1 · 返回预装载字 `0x24232221` |

## 5. 观测面（spy）与判别力

| spy | 观测点 | 用途 |
|---|---|---|
| `RamWrObsSpy` | `wr_obs_valid` / `wr_obs_addr` / `wr_obs_data`（DUT 输出侧） | 逐拍采样**单拍脉冲** ⇒ 断言「2 个合法写 ⇒ 2 个脉冲 · 非法写 ⇒ 不增加」 |
| `DownReadSpy` | `down.rd_req_*`（DUT 输出侧） | 下游读笔数与地址序列 |
| `DownWriteSpy` | `down.wr_addr_*` / `down.wr_beat_*`（DUT 输出侧） | 下游写笔数 / addr / data / wstrb / **id 恒 0** |

⚠️ **写提交观测是单拍脉冲** ⇒ **必须**逐拍采样（事后读会错过 ⇒ 恒绿）。

## 6. 护栏与登记面

| 面 | 改动 | 判据 |
|---|---|---|
| 期望白名单护栏 | 新增**判据 ④**：含 Catch2 宏但**不在**扫描面 ①∪② 的 `.cpp`（豁免 `tests/compile_fail/**` · `tests/ch_verif_pure_lib_tu.cpp`）若含 ch-verif 依赖 ⇒ **必红**（**只剥注释、保留字符串** ⇒ 引号 include 路径可见）；豁免文件 **MUST 含 0 个** Catch2 宏；不含 ch-verif 依赖的普通测试 **一律绿** | `--self-test` 6 例 + 主判据 OK |
| 扫描面 | ① **递归**为 `tests/**/test_ch_verif_*.cpp`（纳入 ODR 双 TU 判据）· ② 不变 | 与 ADR-105 D6 一致 |
| CI 证据步 | **逐 target**（`-V` + 手钉下界 + 清单完整性 + 5 个 WARN-skip 文案大小写不敏感） | 新 target 漏登记即红 |
| 登记 | `.non-product-lines` · 五个锚点 + 快照表 · `product-lines.md`（派生物）· `runtime-budget-registry.tsv` · C4 锚点 | 逐条机判 |

## 7. 边界与失败模式（**不在本 change 覆盖** · 由组件级判据承载）

| # | 边界 | 承载方 |
|---|---|---|
| B-1 | `len != 0` 多拍错误 framing（`len+1` 拍 `SlaveErr`） | `tests/test_ch_verif_driver.cpp`（ADR-104 V7⑤） |
| B-2 | 未对齐请求 · `wstrb == 0` 的 RAM 写 · `direct_*` 写口 | `tests/test_ch_dev.cpp` |
| B-3 | 写命中 `corrupt=1` ⇒ 行失效并重发同址读 | `tests/test_ch_cache.cpp` |
| B-4 | 复位在途 · 多 outstanding | `tests/test_ch_verif_scenario.cpp`（ADR-104 V7④） |
| B-5 | cache 边界地址（`0x8000'0FFC` / `0x8000'1000`）· 旁路写 | `tests/test_ch_cache.cpp` |

## 8. 与 ADR-105 的边界（防串味）

- 本 change **不**新增库能力、**不**碰 `include/ch-verif/**` ⇒ ADR-105 的表 B 求和**不含**本批。
- 本 change 的文件（`examples/ch-dev/**` · `examples/ch-cache/**`）与 ADR-105 未来可能的流族用例**文件名不冲突**（流族用例按 metis 结论定在根 `tests/test_ch_verif_stream_*.cpp`）。
- **共享文件**（与流族 change 并行时的互斥清单）：`ci.yml` · 根 `AGENTS.md` · `verify_example_assertion_quality.sh` · `verify_ch_verif_oracle_whitelist.sh` · `examples/.non-product-lines` · `examples/CMakeLists.txt` · `runtime-budget-registry.tsv` · `product-lines.md` ⇒ **后合入者统一刷新**。
