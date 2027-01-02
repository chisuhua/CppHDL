#!/usr/bin/env bash
# scripts/verify_example_assertion_quality.sh
#
# 护栏：**examples 内的测试 MUST 真的断言**（不得只有 `SUCCEED`）。
#
# ⚠️ **本护栏的域：Catch2 断言质量**（2026-11-12 登记）——
#    ⇒ **`.sv` 的独立 Verilog TB 不在本护栏域**（`examples-rtl-sim-coverage` **E3**）
#    ⇒ ⇒ RTL 侧的「断言质量」由 `scripts/verify_examples_rtl_sim.sh`（E5）承担
#    ⇒ ⇒ 它的口径是**运行时证据**（TB 末尾打印 `RESULT: checks=<N> fails=0`）
#       ⇒ ⇒ **不是**静态分析（⚠️ 仓内先例：自研 C 子集分析器的 BLOCKER 全部出在它身上
#          ⇒ ⇒ RTL 侧**不重造**同一失败模式）。
#
# ⚠️ 与 `scripts/verify_example_test_wiring.sh` 的分工（2026-10-24 拆分）：
#    后者管「**归属守恒**」（测试源有没有被执行到），本脚本管「**断言质量**」
#    （被执行的测试有没有真的断言语义输出）。
#    拆分原因：C1（`riscv-mini-test-triage-2026-10`）在连续三轮对抗审稿
#    （第 4/5/6 轮）里，**全部** BLOCKER 都出在本护栏的静态分析机制上 ——
#    而那些机制**不可能被完全闭合**（任何自研的 C 子集词法分析都有新的绕过形态）。
#    ⇒ 归属守恒（简单、可审、portable）与断言质量（复杂、需长期演进）分开演进。
#
# ⚠️ 本脚本的静态分析**不可能完全闭合** —— 下述「能力边界」是**如实声明**，
#    不是「已覆盖」的承诺。任何扩展 MUST 先补 fixture（见 change
#    `example-assertion-quality-2026-10` 的 tasks）。
#
# ⚠️ **实现与规格共用一份分析器**（2026-10-26，change 的 T1.2）：
#    分析器（`analyze_source`）与 **fail-closed 判定**（`aq_analyze_status` /
#    `aq_violation_reason`）已抽到共享 lib：**scripts/lib/assertion_quality.sh**
#    ⇒ 本护栏与 fixture 自检（`scripts/verify_assertion_quality_fixtures.sh`）
#    不可能分叉。两份实现会漂移 —— 那正是 C1 连续三轮对抗审稿的 BLOCKER 来源。
#    ⇒ **改分析机制 MUST 同时改 lib + 期望表 + fixture**（三处一起）。
#
# Exit codes: 0 = 全部通过, 1 = 至少一处违规。
#
# Usage: bash scripts/verify_example_assertion_quality.sh
#
# ⚠️ 可移植性：只用 POSIX sh + awk（**不使用** GNU 扩展）。
#    ⚠️ **BSD/BWK awk（macOS 默认）未实测** —— 本机只有 mawk。
#    ⇒ 括号表达式内 MUST 用 `[[:space:]]`（POSIX 明确定义），
#      **不可**用 `[ \t]`（POSIX 未定义 ⇒ 各实现可能不同）。

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[0;33m'
NC='\033[0m'

violations=0
note()  { printf "  %s\n" "$1"; }
violation() { printf "${RED}VIOLATION${NC} %s\n" "$1" >&2; violations=$((violations+1)); }

# ═══════════════════════════════════════════════════════════════════════════
# C4 的锚点：examples 测试源文件的**可执行断言数下限**。
# 格式：<源文件>|<该文件保护的语义>|<可执行断言数下限>
#
# ⚠️ **C4 的能力边界（如实声明，勿夸张）**（第四轮对抗审稿 BLOCKER-1）：
#    它防的是**断言被移除**：删掉、被 `//` 注释掉、被 `/* */` 包住、
#    被 `#if 0` 条件编译掉 —— 这些都会让「可执行断言数」下降。
#    ⚠️ 它**不防**「**等量替换**」：把 `REQUIRE(pc == 0x80000004)` 换成
#    `REQUIRE(1 == 1)` 断言数**不变**，任何基于计数的守恒都发现不了
#    （这与 `CTEST_TOTAL` 对「等量替换一个测试」同样无能为力是同型局限）。
#    ⇒ 「等量替换」只能靠 **code review**；本锚点不假装能覆盖它。
#
# ⚠️ 为什么仍需要它：在 C4 之前，本护栏只有**粗粒度**计数（target 数 / 源文件数
#    / 退出码 / error 条数）⇒ 一个文件被删到只剩 1 条断言都不报警（实测：
#    `test_pipeline_exec` 52 → 1，`ctest -N` 仍 199、所有护栏 PASS）。C4 把
#    「每个文件至少有多少条断言」记下来，让**减**变成必须显式改锚点的行为
#    （机制与 `CTEST_TOTAL` 同型）。
#    只在**下调 / 删除条目**时需要解释（那是放宽）；上调无需理由。
# 归位条件：无（这是长期护栏）。新增测试源 MUST 在此登记一行。
# ═══════════════════════════════════════════════════════════════════════════
CH4_ANCHOR_README='C4 锚点：examples 测试源的可执行断言数下限。格式 <源文件>|<语义>|<下限>。下调/删除 MUST 在 commit message 里解释（放宽即需理由）。'
CH4_ANCHOR="examples/axi4/tests/test_axi_lite_test_master.cpp|AxiLiteTestMaster 的 rst_n 驱动 + 事务握手判别性用例|10
examples/axi4/tests/test_verif_axi4_lite.cpp|AxiLiteTop 经 .verif 语义驱动的 DUT 用例（7 个 DUT 用例）|41
examples/riscv-mini/tests/test_axil_mmio_master.cpp|核侧 AXI4-Lite 主设备：单拍完成脉冲 / AW-W 相位分离 / VALID 期间锁存稳定 / 读数据保持 / 复位|56
examples/riscv-mini/tests/test_rv32i_core_mmio.cpp|核级（IP 级）MMIO 通道：读值经非 MMIO 后继仍正确（0x5A）/ 事件计数（store=1 · 写回=3）/ 从设备不应答则程序永不完成（反证）/ DECERR 不挂死 / 非 MMIO 零 axil 请求 / AXI-Lite 握手协议 + 慢从设备档（VALID 窗口跨多拍）|44
examples/riscv-mini/tests/test_rv32i_stall_integrity.cpp|核级反压期操作数完整性：A1 后继别名型 / A2 决策回退型（判别操作数在 **rs2** ⇒ B 口）/ A3 控制面（分支方向 MUST NOT 被翻转）|21
examples/riscv-mini/tests/test_rv32i_official_suite.cpp|官方 riscv-tests `rv32ui-p-*` 的 `tohost` 判定（40 个 · 宏生成）+ 负向对照（FAIL 值 MUST 被如实读到）|2
examples/riscv-mini/tests/test_cache_smoke.cpp|ICache 冷 miss 透出 + DCache 未驱动端口的当前事实|3
examples/riscv-mini/tests/test_csr_unit.cpp|CSR 寄存器复位/读写/MRET/异常/WFI/中断|42
examples/riscv-mini/tests/test_ifstage_device.cpp|ch_device<IfStage> 的 PC 复位/推进/stall 冻结|2
examples/riscv-mini/tests/test_interrupt_flow.cpp|CLINT 定时器/CSR 中断条件/陷阱入口/MRET|28
examples/riscv-mini/tests/test_pipeline_debug.cpp|5 个 stage + hazard + pipeline 的逐组件行为断言|14
examples/riscv-mini/tests/test_pipeline_exec.cpp|流水线执行（指令级）|52
examples/riscv-mini/tests/test_pipeline_minimal.cpp|Rv32iPipeline 构造 + 复位期周期计数冻结|1
examples/riscv-mini/tests/test_pipeline_wrapper.cpp|Rv32iPipeline + ITCM 装配的取指/周期行为|5
examples/riscv-mini/tests/test_riscv_tests.cpp|riscv-tests 自包含用例 + 仓外二进制条件 SKIP（⚠️ 用 TEST_CASE_FOR_each 宏**生成**的 41 个用例的断言在宏体里 ⇒ 按「宏体整行不计」的保守规则不计入，故下限 = 8 个字面用例的 14）|14
examples/riscv-mini/tests/test_riscv_tests_pipeline.cpp|riscv-tests 经流水线跑（全部依赖仓外二进制）|47
examples/riscv-mini/tests/test_riscv_tests_soc.cpp|MMIO 地址解码（ITCM/DTCM/CLINT/UART/GPIO + 7 段 MMIO 全表的派生性与窗口边界 + local_addr 的 7 路 mux）|84
examples/riscv-mini/tests/test_rv32i_pipeline.cpp|流水寄存器 latch/stall/flush + hazard 前推（含 EX>MEM 双源优先级）+ 分支检测|23
examples/riscv-mini/tests/test_rv32i_soc_dual_parity.cpp|SoC 级双路 parity（200 拍 × 27 观测值逐拍全等）+ 3 个 store 的 ISA 语义 golden + 分支/停顿计数 + 指令与 pc 对齐 + 编码器 × 手算常量交叉校验|24
examples/riscv-mini/tests/test_rv32i_hier_rtl.cpp|RV32I 层次化产物交付物（粒度/确定性/单连接不变式/顶层端口表/lint 门）+ 扁平≡层次化逐拍等价（198 拍 × 9 观测）+ 手推写回序列与 sw 地址 + 判别性自证（篡改一条 assign 必红）+ 19 根 axil_* 端口逐拍等价（MMIO 通道）与该面的变异自证|78
examples/riscv-mini/tests/test_soc_hello_world.cpp|SoC 顶层 hello-world|8
examples/riscv-full-soc/tests/test_dma_boot.cpp|SoC 级 DMA boot 端到端：MMIO 配置 → I-TCM 装载 → 跳转执行（store_count 手推值 5 · 写回下界 · 单调 · 尾段稳定）|11
examples/riscv-full/tests/test_full_mmio.cpp|full 核 MMIO 通道：核主口写/读回路 · 旁路使 D-TCM 不被污染 · store 事件与 AR 地址手推值|14
examples/riscv-full/tests/test_full_line_fetch_divergence.cpp|**两线取指行为分叉的可观测性**（improvement `rv32i-full-fetch-bus-2026-11` 的 AC-S4c1b-10 · ADR-078 R3「不声称两线取指时序等价」）：同一固件（NOP 镜像）⇒ D1 存在「mini 已取到而 full 仍在 miss」的拍 · D2 full 的首个 valid 严格晚于 mini（停顿拍数不同）· D3 mini 零停顿而 full **每个 line 边界必有 miss**（周期性间隙 ≥ 2）· D4 两侧取到的指令流相同（分叉在时序不在语义）|12
examples/riscv-full/tests/test_rv32i_full_core.cpp|full 线核顶层端到端取指（固件装 NOP ⇒ I-L1 + 共口 mux + AXI 从口 → I-TCM 取到 NOP ⇒ 退休指令；装载期计数器不污染 / 取指与 ID 级 PC 落在装载区 / 无非法指令）|6
examples/riscv-mini/tests/test_wrapper_ifstage.cpp|IfStage 的 PC 复位/IF-ID 锁存/stall 冻结|4
examples/riscv-mini/tests/test_wrapper_pipeline.cpp|Rv32iPipeline 直接包裹的周期行为|3
examples/riscv-mini/tests/test_wrapper_simple.cpp|HazardUnit 的 stall / EX 前推选择|4
examples/riscv-mini/tests/test_rv32i_trap_entry.cpp|核级 trap 入口（非法/ECALL/EBREAK/SRET/WFI/MRET + flush 优先 + 单写口仲裁）|23
examples/riscv-mini/tests/test_rv32i_csr_instructions.cpp|CSR 指令 6 种 funct3 语义 + 相邻有序 + funct3=0 译码面|15
examples/riscv-full-soc/tests/test_rv32i_full_soc.cpp|full 产品线 **SoC 级顶层**（C3 批起接入真核）：根端口面 == 框架 2 + 根自有 7 = 9 · `line_id` == 2 · 端到端固件（lui/addi/sw/jal + NOP 填充）⇒ `store_count` == 1 且 `writeback_count` == 2（装载期两者仍为 0）· 根端口具名 == C++ 成员名|8
examples/riscv-full-soc/tests/test_full_soc_l2.cpp|**full SoC L2（DRAM 段）判据**（既有 legacy 用例 · 本批**仅补登记**以解主基线既有红项）：DRAM 段 store→load 读回 + 未映射段无响应 + DECERR 形态|46
examples/riscv-full-soc/tests/test_full_interconnect.cpp|**full 互连的窗口路由与未映射语义**（change `rv32i-full-interconnect-2026-12` · a2 批）：kItcm → s0 · kDtcm → s1（窗口下标 == 从口下标）· MMIO 段未映射 ⇒ DECERR（rresp/bresp = 2'b11）+ ID 回显 · b 批预留窗口 ⇒ 路由到 s2 且**无响应**（不是 DECERR）· D 侧 store → load 同一地址 ⇒ 读回刚写的值（探测 TCM 从口的 AR/W 并发窗口）· **U8** 主存段（0xF001_0000）⇒ 路由到 s3 且**无响应**（不是 DECERR · change `rv32i-full-l2-dram-2026-12` b1 批的中间态）|43
examples/riscv-full-soc/tests/test_full_soc_dual_parity.cpp|**full SoC 根端口面的产物级路由判据**（change rv32i-full-interconnect-parity-2026-12 · p2 批 · hand-crafted 双后端）：两后端逐拍 store_count / writeback_count / line_id 全等 · 命中侧哨兵闭环（读回 == 0xDEADB5A5 ⇒ bne 不跳 ⇒ 写回 9；读回错 ⇒ 8）· 未映射侧 DECERR 活性（跨过 DECERR 读后仍有第二条 store ⇒ store 2；挂死/trap ⇒ 1）· line_id == 2|11
examples/stream-full-soc/tests/test_stream_ic_reset.cpp|StreamFullIc 在途复位 + B 代际（复位释放后首拍不得泄漏旧事务 B · route 残留 ⇒ 新事务被误清 ⇒ 红）+ 复位后新事务放行|7
examples/stream-riscv-mini/tests/test_stream_riscv_mini.cpp|A9 mini stream 变体：N1 drop-in 端口集相等 + N2/N3 末次有效写回差分与手推 + N4 D 段外 4-beat DECERR（rid 回显/末拍 rlast）|10
examples/stream-full-soc/tests/test_stream_full_diff.cpp|golden differential J1-J4：P0/P2 两线终值逐值等 + line_id 2↔3 差异钉死 + I6 总线监视（s1 腿地址/数据落点）+ P3 stream-only DECERR 活性|14
examples/stream-full-soc/tests/test_stream_full_decerr.cpp|A3 DECERR 穿透交付 wrapper：D1 四种未映射形态 4-beat/逐拍/末拍/rid · D2 保持型 B + bid 回显 · D3 双路径 bready 门控（M2 锚正面对）· D4 ERR 平面并行互不挡 + V7 并发确定性/MMIO 经引擎表 + D1b I5 前两对的映射半边（段末字 ⇒ 路由 + OKAY 直通）|40
examples/stream-full-soc/tests/test_stream_full_trap.cpp|A3 trap 三元组：未映射取指 ⇒ reason=2 + mcause=2 + mepc=稳态陷阱环地址 + 陷阱后 m1 腿 AR 计数续增（活性）+ 运行期 stderr 无 [FATAL]|9
examples/stream-full-core/tests/test_stream_full_core.cpp|StreamFullCoreTop/StreamFullCoreIc 唯一判据源（A1–A4）：S1 根端口面 67（23 in/44 out）+ 无禁用根口 + 复位单次取反同窗 · T1 路由/两次 store 落点/读回/obs 直通/axil 恒不活跃 · T2 DMA 多 beat 写 I-TCM 落盘执行 + dma_b_id 回显 + B 反压保持 · T3 wrapper 映射读写非零 ID 回显 + arlen 直通 · T4 wrapper 在途复位/B 代际 · T5 未映射 DECERR（4-beat/单拍/保持型 B/MMIO 直驱）· T6 取指未映射 trap 三元组 + 活性 + 无 [FATAL] · T7 prog_* 字索引回绕/优先于 AXI 写/不写 D-TCM · T8 itcm_init/dtcm_init（短/默认/末字/超长截断）· T9 静态输入 tie 机械核对|126
examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp|ch-riscv SoC 共享 core 装配三窗口路由 + AXI4-Lite/APB 薄 wrapper 单次读/单次写/字节与半字写读回/邻字节保持 + AXI4-Lite 薄 wrapper tag 回绕连发三读两写（应答 id 恒 0 无串扰）（双后端）|79
examples/ch-riscv-soc-common/tests/test_ch_verif_soc_scenario.cpp|ch-verif 端到端业务场景（ADR-104 V7）：s1 MMIO 写/读 → 触发 s0 RAM 写 → 读回比对 + 窗口外 SlaveErr，激励与期望同一张真值表（双后端）|9
examples/ch-dev/tests/test_ch_verif_dev_scenario.cpp|ch-dev 器件级业务场景（**X1 独立 change** `ch-verif-dev-cache-scenarios-2026-12` · 契约依据 ADR-104 V7 + 缺口清单 §4 · **与 ADR-105 解耦**）：RAM 整字写→读回 + **字节道部分写**→读回（邻字节保持）+ 窗口外读/窄读/**窗口外写**三条错误路径 + **写提交观测脉冲仅合法写产生**；寄存器块 RW 写→读回 + **RO 写不改值**→读回（复位值）+ 写副作用**两次累计** + `wstrb=0` **不触发** + 未映射偏移/窗口外两条错误路径（激励与期望同一张器件真值表 · 手推 · 双后端）|17
examples/ch-dev/tests/test_periph_assembly_axi.cpp|V9 装配级链路 AXI 腿（ADR-106 dated addendum 2027-01-01 · V9 两腿载体分离）：`Axi4LiteAdapter` ingress 链路（IDW=1）—— GPIO/UART 路由与错误分层（OKAY 往返 · RO 写 OKAY · 窗口内未命中 SLVERR(2) · fabric 窗口外/`kErr` DECERR(3) 设备请求计数 0 · L2 窄 awsize SLVERR）· 共享 `rst_n` 中途恢复 · toVerilog + verilator lint（双后端）|51
examples/ch-dev/tests/test_ch_verif_gpio_scenario.cpp|V10 ch-verif 场景 · ChGpio：DATA_OUT/DIRECTION 往返 + DATA_IN 读 + INTERRUPT→irq + 未映射偏移 SlaveErr（双后端）|32
examples/ch-dev/tests/test_ch_verif_uart_scenario.cpp|V10 ch-verif 场景 · ChUart：TX_DATA 往返 + TX 起始位→空闲高 + STATUS.TX_EMPTY 1→0→1 + 未映射偏移 SlaveErr（双后端）|22
examples/ch-dev/tests/test_ch_verif_timer_scenario.cpp|V10 ch-verif 场景 · ChTimer：LOAD/CTRL 往返 + enable→irq==1 + 停用 + STATUS W1C→irq==0 + 未映射偏移 SlaveErr（双后端）|26
examples/ch-dev/tests/test_ch_verif_pwm_scenario.cpp|V10 ch-verif 场景 · ChPwm：PERIOD 32 位全宽往返 + INTERRUPT 1→irq / 0→irq + 未映射偏移 SlaveErr（双后端）|19
examples/ch-dev/tests/test_ch_verif_i2c_scenario.cpp|V10 ch-verif 场景 · ChI2c（路线 A）：TX_DATA 往返 + CTRL 0x07→0x01 + 串行事件抑制 + 未映射偏移 SlaveErr（双后端）|27
examples/ch-dev/tests/test_ch_verif_spi_scenario.cpp|V10 ch-verif 场景 · ChSpi：BAUD/TX_DATA 往返 + CTRL=0x3 传输 cs 低→idle 高 + START 读回 0 + 未映射偏移 SlaveErr（双后端）|26
examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp|V10 ch-verif 场景 · ChDma：搬运闭环 MBL=4 LENGTH=20（R4 W4 R1 W1 → STATUS=0xA）+ down 源读错（读停/零写 → 0xC）+ stop 排干（rd_req_valid 保持→释放→0xC）（双后端）|46
examples/ch-cache/tests/test_ch_verif_cache_scenario.cpp|ch-cache 器件级业务场景（**X1 独立 change** `ch-verif-dev-cache-scenarios-2026-12` · 契约依据 ADR-104 V7 + 缺口清单 §4 · **与 ADR-105 解耦**）：冷 miss **4 笔下游单拍读** → 温命中 **0 笔下游读** → 写穿（**下游 1 笔写** + 命中整字合并）→ **字节道部分写**（合并选道）→ 窗口外 **1:1 旁路**（1 笔下游读）；期望 = 预装载图案（手推字面量 + 与图案机械派生值互为 static_assert 交叉校验 · 双后端）|40"

# ═══════════════════════════════════════════════════════════════════════════
# 源文件静态分析（`analyze_source`）与 **fail-closed 判定**已抽到共享 lib：
#     scripts/lib/assertion_quality.sh
# ⚠️ 抽 lib 的原因（2026-10-26，change `example-assertion-quality-2026-10` 的 T1.2）：
#    护栏与 **fixture 自检（= 规格）** MUST 用**同一份**分析器与同一套 fail-closed
#    判定 ⇒ 否则「实现」与「规格」会漂移（C1 连续三轮对抗审稿的 BLOCKER 全部出在
#    「两处对同一机制的两种理解」上）。分析器的**能力边界**声明也随实现一起搬进 lib，
#    避免「实现」与「边界声明」分处两地。
# ═══════════════════════════════════════════════════════════════════════════
# ⚠️ 路径 MUST 基于 **$REPO_ROOT**（不是 `dirname "$0"`）——
#    `cd scripts && bash verify_example_assertion_quality.sh` 这种调用形态下
#    `dirname "$0"` = `.` ⇒ `./lib/...` 不存在 ⇒ source 失败
#    （虽然失败是 fail-closed 响报而非假绿，但那是「意外的响」不是「设计的对」）。
. "$REPO_ROOT/scripts/lib/assertion_quality.sh"

# 活代码里的可执行断言总数
real_assert_count() {
    # ⚠️ `|| true`：分析器失败时 awk 无输出 ⇒ `n` 为空 ⇒ 由调用点的
    #    fail-closed 检查报违规（而不是让 `set -e` 在赋值处直接中止）。
    analyze_source "$1" 2>/dev/null | awk '/^A /{print $2; exit}' || true
}
# ---------------------------------------------------------------------------
# 源文件集合（与 verify_example_test_wiring.sh 的口径一致：4 种后缀 ×
# 全部 Catch2 用例宏 ∪ examples/**/tests/ 下的任意文件）
# ---------------------------------------------------------------------------
SRC_LIST="$(mktemp)"
trap 'rm -f "$SRC_LIST"' EXIT INT TERM
{
    grep -rlE '^[[:space:]]*(TEST_CASE|TEST_CASE_METHOD|TEMPLATE_TEST_CASE|TEMPLATE_PRODUCT_TEST_CASE|SCENARIO)[[:space:]]*\(' \
        examples --include='*.cpp' --include='*.cc' --include='*.cxx' --include='*.C' 2>/dev/null || true
    grep -rl 'CATCH_' examples --include='*.cpp' --include='*.cc' --include='*.cxx' --include='*.C' 2>/dev/null || true
    find examples -path '*/tests/*' -type f \( -name '*.cpp' -o -name '*.cc' -o -name '*.cxx' -o -name '*.C' \) 2>/dev/null
} | sed 's|^\./||' | sort -u > "$SRC_LIST"

echo "=== verify_example_assertion_quality: examples 测试断言质量护栏 ==="
note "examples 测试源文件总数：$(wc -l < "$SRC_LIST" | tr -d ' ') 个"
# ⚠️ 源文件集合为空 ⇒ 两个 while 循环都不执行 ⇒ violations=0 ⇒ 假绿。
#    （例如 `examples/` 被改名/移动 ⇒ 枚举不到任何源文件。）
if [ ! -s "$SRC_LIST" ]; then
    violation "未枚举到任何 examples 测试源文件（examples/ 目录结构异常？）—— 空集合 MUST 视为违规"
fi

# ---------------------------------------------------------------------------
# C4 可执行断言数下限（防「断言被删除/注释掉/条件编译掉」；**不防**等量替换）+ C4b 逐用例下限
# ---------------------------------------------------------------------------
echo ""
echo '--- C4: 每个测试源的可执行断言数 MUST ≥ 锚点下限（防「删除/注释掉/#if 0 掉断言」；**不防**「等量替换」，见脚本头注释）---'
printf '%s\n' "$CH4_ANCHOR_README"
while IFS= read -r src; do
    [ -z "$src" ] && continue
    min="$(printf '%s\n' "$CH4_ANCHOR" | awk -F'|' -v f="$src" '$1==f {print $3; exit}')"
    if [ -z "$min" ]; then
        violation "$src 不在 CH4_ANCHOR 中 —— 新增测试源 MUST 登记一行（含真断言数下限）"
        continue
    fi
    as_out_full="$(analyze_source "$src" 2>/dev/null || true)"
    if ! printf '%s\n' "$as_out_full" | grep -q '^E '; then
        violation "$src 的断言分析**未完整执行**（缺少结束标记）—— 分析器中途失败 MUST 视为违规"
        continue
    fi
    n="$(real_assert_count "$src")"
    # ⚠️ MUST **fail-closed**：分析器失败时 `real_assert_count` 会返回**空串**，
    #    而 `[ "" -lt "$min" ]` 会打印 "integer expression expected" 并取**假**分支
    #    ⇒ 走进 else 打印 OK ⇒ violations 仍 0 ⇒ **PASS**（假绿！）。
    #    ⇒ 非数字计数 MUST 报违规（工具坏了 ≠ 没问题）。
    case "$n" in
        ''|*[!0-9]*)
            violation "$src 的可执行断言数统计**失败**（得到 '$n'）—— 分析器出错 MUST 视为违规，不得静默放行"
            continue
            ;;
    esac
    if [ "$n" -lt "$min" ]; then
        violation "$src 的可执行断言数（$n）< 锚点下限（$min）—— 断言被删除 / 注释掉 / 条件编译掉了？（下调下限是**放宽**，MUST 在 commit message 里解释）"
    else
        note "OK  $src → $n ≥ $min"
    fi
done < "$SRC_LIST"

# ---- C4b: 逐用例 MUST 至少 1 条可执行断言（delta 的「**每个**用例」措辞）----
# ⚠️ 为什么需要它（第五轮对抗审稿 BLOCKER-2）：文件级下限会被同文件**其它**用例
#    掩盖 —— 实测往 `test_pipeline_exec.cpp` 追加一个只有 `SUCCEED` 的 TEST_CASE，
#    文件级计数不变 ⇒ 护栏全绿，而 delta 写着「每个用例 MUST 至少断言一个语义输出」。
#    即：delta 里那条 MUST 曾经**零机制**。
# ⚠️ 能力边界：只看得见**字面**的用例宏；宏**生成**的用例（如 `test_riscv_tests.cpp`
#    的 `TEST_CASE_FOR_each`）不可见（其断言在宏体里，已被「宏体整行不计」排除）。
echo ""
echo "--- C4b: 逐用例 MUST ≥ 1 条可执行断言 ---"
while IFS= read -r src; do
    [ -z "$src" ] && continue
    # ⚠️ 只调 `analyze_source` **一次**（原先调 3 次：C4 的 real_assert_count + 这里 2 次）
    as_out="$(analyze_source "$src" 2>/dev/null || true)"
    ncases="$(printf '%s\n' "$as_out" | grep -c '^C ' || true)"
    nskip="$(printf '%s\n' "$as_out" | awk '/^S /{print $2; exit}')"
    zero="$(printf '%s\n' "$as_out" | awk '/^C / && $2 == 0 { $1=""; $2=""; sub(/^ +/, ""); print }')"
    # ⚠️ **fail-closed**（第八轮对抗审稿 BLOCKER-1）：C4b MUST 与 C4 一样，在
    #    **分析器半途失败**时报违规，而不是打出假 OK。
    #    失效形态（实测复现）：① `analyze_source` 返回空 ⇒ `as_out` 为空；
    #      ② awk 在输出 `A`/`S` 之后**出错退出** ⇒ `as_out` 非空但**没有结束标记 `E`**
    #      ⇒ 逐用例扫描根本没跑 ⇒ 原实现会打印「0 个字面用例，每个都 ≥ 1 条断言」
    #      且 `violations` 保持 0 ⇒ **假绿**（16 个文件全绿、exit 0）。
    # ⚠️ fail-closed 判定：**单一实现**（`aq_violation_reason`，与 fixture 自检共用）
    #    —— 空输出 / 缺结束标记 / 逐用例计数与 `E` 不符，三种失效形态都在这里判违规。
    aq_reason="$(aq_violation_reason "$src" "$as_out")"
    if [ -n "$aq_reason" ]; then
        violation "$aq_reason"
        continue
    fi
    if [ -n "$zero" ]; then
        while IFS= read -r z; do
            [ -n "$z" ] && violation "$src 的用例「$z」有 0 条可执行断言（只有 SUCCEED 之类）—— MUST 补断言或删除并登记"
        done <<EOF
$zero
EOF
    else
        note "OK  $src → $ncases 个字面用例，每个都 ≥ 1 条断言"
    fi
    # 被条件编译跳过的区段里有用例宏 ⇒ **点名**（不静默：它没被 C4b 检查到）
    if [ -n "$nskip" ] && [ "$nskip" -gt 0 ]; then
        printf "${YELLOW}NOTICE${NC} %s：有 %s 个用例宏位于被条件编译跳过的区段 ⇒ C4b 未检查它们（见脚本头注释 ②）\n" "$src" "$nskip"
    fi
done < "$SRC_LIST"

# stale：锚点条目对应的文件必须存在
while IFS='|' read -r fsrc fdesc fmin; do
    [ -z "$fsrc" ] && continue
    if [ ! -f "$fsrc" ]; then
        printf "${YELLOW}STALE${NC} CH4_ANCHOR 里的 $fsrc 已不存在 ⇒ MUST 移除该行\n"
        violations=$((violations+1))
    fi
done <<EOF
$CH4_ANCHOR
EOF
# ---------------------------------------------------------------------------
# 汇总
# ---------------------------------------------------------------------------
echo ""
if [ "$violations" -eq 0 ]; then
    echo "${GREEN}✅ verify_example_assertion_quality: PASS${NC}"
    exit 0
fi
echo "${RED}❌ verify_example_assertion_quality: $violations 处违规${NC}" >&2
exit 1
