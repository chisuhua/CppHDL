# stream-interface-hw-and-soc-2026-12 · 验收报告

> 判据来源 = `openspec/changes/stream-interface-hw-and-soc-2026-12/proposal.md` `## Acceptance Criteria`
> （A1–A11 · 用户未另给口头判据）。verifier = 角色内建（本仓路径未启用 `rdd-verifier` skill 的
> P3 gate：worktree `iteration.json` 无该 change 的 tasks_done==total 记账态 ⇒ 走本地验收 1–5 步）。
> 已用轮次：**1**（本报告）。
> 输入件：golden manifest / 变异登记表 / 设计 §2.5·§6·§8 / ADR-088（Accepted）/ oracle 咨询答复（2026-12-10）。

## 1. 逐条判定

| AC | 判定 | 证据（工具/命令） |
|---|---|---|
| A1 manifest 生效 | **FAIL（窄）** | 列齐 ✓；三面 diff 空 ✓（`git diff 60e00a6e..HEAD -- 三面` 无输出）；mem_map 数值行零变动 ✓（仅 +4 注释行）。**缺陷 G4**：§1/§3 哈希**换位**——基线 mem_map=`d1e02078…`（被误登到 program.h 槽），program.h=`452cb24e…`（基线=HEAD 一致，被误登到 mem_map 槽与 P0 固件哈希列）。`sha256sum` + `git show 60e00a6e:<f>` 实测 |
| A2 差分逐程序 | **FAIL** | J1/J2/J3/J4 绿（ctest #35 Passed · 183s · b4 起持续复跑 ✓）。**G2**：P1 DRAM 程序 stream 侧未跑 ⇒ §3 P1 行占位；**G3**：M5「末 store W 拍删 ⇒ 红」（A2 原文点名）未执行（`wdata→0` 破坏形态可证「store 计数盲区 + 落点判据红」，投毒草案已备）；**G8**：A4 文本「ar_len 反例观测点 = slave 侧 R 拍数」——M1 红点在**字段面**（F1/F2），mapped s 侧 4-beat 直通无观测 |
| A3 DECERR + trap 三元组 | **FAIL** | 总线面 D1–D4 + v7A/v7B 绿（ctest #36 Passed · 25 断言）。**G1（最大缺口）**：trap 三元组**完全未做**——`grep -r "mtvec\|illegal_reason\|mepc" examples/stream-full-soc/tests/` 空 ⇒ `csrw mtvec,0xF000_0000` → 跳未映射 → `dbg_illegal_reason==2`/mepc/mcause → m1 腿 AR 续增 + 无 CHFATAL 全链无判据 |
| A4 装配形态 | **PARTIAL→FAIL** | `__io` 结构体腿 ✓（T0 + 层次化 17 module 实证）；契约表 ✓；三腿编译 ✓；M1/M4 变异 ✓（登记表）；bready 双路径 ✓（D3）。缺口 = G8（上）+ M6 未执行（与 A5 同项） |
| A5 rst_n 面 | **FAIL（窄）** | 在途复位 + I3 代际 ✓（test_stream_ic_reset 7 断言）；registry R2 窄幅扩 ✓；已知边界登记 ✓。**G3'**：M6 投毒自证（删登记行 ⇒ R2+R3 必红）未执行（登记表自注「b5 收口批执行」） |
| A6 产物面 | **PASS** | tsv 两行（target+hier · interp_checks=8 自发行 · hier `-` · generated=no 带理由）✓；期望表新节 ✓；双产物 lint rc=0 + SV 各 `checks=8 fails=0` ✓；端口表 9 手推 ✓；line_id==3 ✓；hier 17 module 非退化（⑧' 生效）✓；`verify_examples_rtl_sim` **流线全绿**（2026-12-10 运行日志）|
| A7 MMIO 迁移面 | **FAIL（窄）** | 未实现段 DECERR ✓（v7B UART 段）；并发确定性 ✓（v7A 同拍双 valid）。**G5**：DMA boot 轮询下界手推未做 ⇒ §3 DMA 行占位（stream top ctor 面 drop-in 兼容已确认可行）|
| A8 N==S 编译门 | **PASS** | `kM/kS` 派生 ✓；反例 ×2 + 专属 token ✓（M7/M7b --self-test 检出）；ci.yml 两 leg ✓；`verify_guard_reachability` PASS ✓ |
| A9 mini 变体 | **按批判：b6 部分 PASS + 缓办合规** | N1–N4 绿（ctest #37 Passed）；`rv32i_core_top.h` diff=0 ✓；examples/riscv-mini 仅 `.rddf-line.yaml` +1 ✓；守恒实证 = legacy mini TB 直跑 `RESULT: checks=24 fails=0` ✓；表 {kDtcm} N=S=1 static_assert ✓。**b6.5 缓办**已在 tasks.md 登记（变体 TB 四模式/SV TB/tsv 两行 A9④ 产物面）——非静默省略 ✓ |
| A10 文档同步 ×9 | **PASS** | §8 清单①–⑨逐条实证：①s6/lite ✓ ②mem_map dated ✓ ③AGENTS 三则 ✓ ④handoff 勘误 ✓ ⑤tsv 行+`verify_example_only_headers` PASS ✓ ⑥lite 措辞 ✓ ⑦i_*=29 ✓ ⑧根 51/53 ✓ ⑨kM/kS+api-surface 登记 ✓。归线 `verify_roadmap_fragments` PASS ✓；`verify_port_naming`/`verify_hierarchical_port_naming` PASS ✓；根 AGENTS 体积门 PASS ✓ |
| A11 回滚机械判据 | **NOT RUN** | 结构性前提已验（legacy 零依赖 stream 资产：流线外 diff 空；specs delta 纯 ADDED）；**删除-重跑机械判据未执行**（需 scratch 操作 ⇒ 归 P3 归档门或 b6.5）|

全量回归：`ctest -j4 -L base` 269 项结果见文末回填行。

## 2. 失败项与路由（全部 `implementation_gap` → 回 build）

按修复代价排序：

1. **G1**（A3）：trap 三元组判据（C++ 侧全套 + SV 侧只判总线面并写明）。
2. **G4**（A1）：manifest 哈希换位修正（三处 · 只读可验）。
3. **G2+G5**（A2/A7）：§3 观测矩阵 P1/P2/P3/DMA 行填充执行记录——P1 补 J5（`full_soc_dram_store_program.h`
   8 字 · 手推 store=1 · wb=5 成功路 / 4 失败路 · 预算 ≥500 拍）；DMA 行若不做 boot 差分，须落**显式缓办登记**。
4. **G3**（A2/A5）：变异批——M5（wdata 破坏 ⇒ J1/J2/J3 红 + store 计数不动 = 盲区自证）、
   M3（期望改负 ⇒ 红 · manifest 负对照 I7 登记）、M6（registry 行删 ⇒ 守卫红）；执行后回填变异登记表。
5. **G8**（A4）：mapped AR `arlen=3` ⇒ **s 侧 rvalid 4 拍**直通观测（J3 扩展或新用例）。
6. **A11**：机械回滚留 P3 归档门执行（登记，不静默）。

oracle 咨询结论（2026-12-10 · 额度恢复后首轮）已并入上列：差分 golden = 当前实现行为快照
（characterization），J2 的 wb==11 属「绝对+相对」双层 ✓ 但机制层（无永久 outstanding）以 M5
变异 + J3 落点证据承担；演化路径纪律（单线修复 ⇒ 差分转红 + 拆绝对断言 + 显式 Δ 登记，禁为保绿钉 11）
应补写进 manifest 更新纪律段。

## 3. 边界与错误路径复核（verifier 顺序 1–4）

- 静态/编译：0 error 全链 ✓；compile_fail 反例必红 ✓。
- 空值/极端：D1 四形态 + 段末/段外边界 ✓；非零哨兵（0 与 DECERR rdata 不可分）纪律 ✓。
- 资源释放/挂死类：ERR 平面双路径（act+ERR）无锁死 ✓（M2 投毒实证 2026-12-10：bready tie 0 ⇒
  C4/C5 确定性红 → 还原 checks=8 fails=0 ✓）。
- 环境注：本 worktree `-DBUILD_VERILATOR=OFF`（bison 环境缺件）⇒ `verify_examples_rtl_sim`
  非流线两行（tb_axi_soc_example/tb_riscv_soc）红为**环境性**（主仓同守卫全绿实证）。

## 4. 遗留清扫结果

- tasks.md：b6.5 缓办已显式登记 ✓；**manifest §3 四处占位 = 本报告的 G2/G5**（清扫未完成项）。
- 变异登记表：M2 ✓（本报告补实证）、M5(SV 面) ✓ 已实证待回填表、M3/M5(语料面)/M6 未执行 → §2-4。
- 无临时调试代码入仓（scratch 全在 /tmp/opencode）✓；无新增 TODO/skip 测试 ✓。
- 历史遗留（非本批义务，记录不修）：`test_full_soc_l2.cpp` 缺 C4 锚点行（主基线既有红项）。

## 5. 结论

**mergeable: NO（轮 1）**——6 项 implementation_gap 路由回 builder；A2/A3/A7 的点名判据未闭合前
不得进入 P2.5/P3。A6/A8/A10 及 b6 批（N1–N4+守恒）判定通过。

<!-- ctest-final: 269/269 全绿（2026-12-10 · b4+b5+b6 提交态）-->
---

## 6. 回炉闭合记录（builder 批 · 2026-12-10 · 验收轮 1 → 轮 2 的输入）

> 本节由 **builder** 角色在轮 1 之后写入（角色切换经用户口令）⇒ 内容 = **事实 + 证据指针**，
> **判定**仍属 verifier（轮 2）。逐条变异实证见 `.rddf/reviews/stream-interface-hw-and-soc-2026-12-mutations.md`。

| gap | 闭合动作 | 证据 |
|---|---|---|
| **G1**（A3 trap 三元组） | 新增 `examples/stream-full-soc/tests/test_stream_full_trap.cpp`（T1 · 13 断言）：未映射取指 ⇒ `reason=2` + `mcause=2` + 稳态 `mepc=0xF000_0000` + m1 腿 AR 跨陷阱窗口增长 + 运行期 stderr 无 `[FATAL]`（POSIX 抓取） | ctest `test_stream_full_trap` 绿；变异 **M8**（错 CSR 0x305→0x306 ⇒ reason 0 ⇒ 红）|
| **G2**（A2 P1 未跑） | 差分新增 **J5**（P1 DRAM 程序 · 两线 store=1 / wb=5 · 预算 800 拍）+ 期望值改用语料常量（单一真相） | ctest `test_stream_full_diff` 绿（30 断言 / 5 用例）；**M5** 投毒 ⇒ wb 4 = 语料自带失败值（交叉自洽）|
| **G3**（A2/A5 变异未执行） | 执行并回填 **M2 / M3a / M3b / M5 / M6**（全部红⇒还原⇒绿闭环）+ **M8** | 变异登记表（逐条实测栏）|
| **G3′**（A5 投毒形态） | 原文「删登记行 ⇒ R2+R1 必红」**在本仓不可满足**（R2 反向扫描根只含 `include/` ⇒ examples 侧组件不在扫描面）⇒ 采用**等效有判别力形态**：改名判别性用例 ⇒ **R3 红**（M6 ✓）；原形态如实登记为**无效变异 M6b** | manifest §6② + 变异登记表 M6/M6b |
| **G4**（A1 哈希换位） | manifest §1/§3 三处哈希按 `sha256sum` + `git show 60e00a6e:<f>` 实测对调（mem_map 基线 `d1e02078…` / program.h `452cb24e…`）+ 订正入 §5 日志 | manifest §1 + §3 + §5 |
| **G5**（A7 轮询下界） | 新增 **v7C**：引擎路由 MMIO 每次轮询 ≥ **2 拍**（AR 接受 + R 拍 ⇒ 手推下界）· 3 次轮询 ≥ 6 拍；**DMA boot 程序级差分 = 显式缓办**（b6.5，理由：stream top ctor 面 drop-in 兼容已确认可行） | `test_stream_full_decerr`（7 用例 / 65 断言）+ tasks.md b6.5 待办② |
| **G8**（A4 ar_len 观测点） | 新增 **D5**：mapped AR `arlen=3` ⇒ s1 侧 `arlen==3`（**M1 红点**）+ slave 侧回 **4 拍** rvalid（仅末拍 rlast）⇒ 观测点落在 **slave 侧** | `test_stream_full_decerr`；⚠️ 末拍须**沿前**采样（引擎在沿上清 `act` ⇒ 事后读为 0）|
| **A11** | 回滚机械判据 = **显式缓办**（b6.5 / P3 归档门）⇒ 非静默省略 | tasks.md b6.5 待办③ |
| **额外**（oracle 咨询结论） | manifest 新增 §6：差分 golden = **characterization**（非产品规范）+ **演化纪律**（契约先行 ⇒ 单线修复必使旧差分转红 ⇒ 禁为保绿钉死期望）+ **已知边界**（AR 计数口径 / R2 扫描根） | manifest §6 |
| **额外**（主基线既有红项） | `verify_example_assertion_quality` 的 `test_full_soc_l2.cpp` 未登记（**主基线既有红** ⇒ 卡 CI 绿）⇒ 补登记一行（下限 = 实测 46）⇒ 守卫转绿 | 守卫 PASS（本批唯一的范围外改动 · 已在 commit message 说明）|
| **额外**（守卫扫描 ①） | `verify_product_lines` 红（生成物陈旧：`product-lines.md` 仍写 riscv-mini=2/full=9 且缺 `examples/stream-riscv-mini` 成员行）⇒ 按守卫提示重跑 `gen_product_lines.py` | 守卫 PASS · diff = 成员行 + 两处计数（riscv-mini 2→3 · riscv-full 9→12）|
| **额外**（守卫扫描 ②） | `verify_rst_n_wiring` 红：新 trap 测试**文本提及** `StreamFullIc`（rsit_n 登记组件）⇒ 其「每用例 MUST 驱动 rst_n」判据误报（该组件在 SoC 内由父级驱动，测试不可也 MUST NOT drive）⇒ 观测点改为**核顶 I 侧 `i_arvalid`**（AR 上升沿 · 等价的取指活性证据，且不经 wrapper 内部端口） | 守卫 PASS · trap 测试 12 断言仍绿（C4 下限 9 ✓）|

**回归**：`ctest -L base` = **269/269 全绿**（b4+b5+b6 提交态）；本回炉批（新增 `test_stream_full_trap`
target ⇒ 270 项）的全量回归结果见 §7 回填行。

<!-- ctest-final2: 269/270 绿 · 唯一失败 = **test_stream_full_diff TIMEOUT 600 s**
     （J5 使单跑 183 s → 478 s ⇒ 并行下超时 · **非功能失败**）⇒ 已按实测余量放宽至 **1800 s**（本批）·
     放宽后单跑复验绿（见轮 2） -->
---

## 8. 覆盖审计（2026-12-10 · 用户要求「检查 stream 版测试用例是否覆盖全面」）

**判据存量**：9 个 ctest target（差分 J1–J5 · DECERR/边界 D1–D5 · trap T1 · MMIO v7A–C · 复位 R1/R2 ·
适配器 F1–F5 · mini N1–N4）+ 产物面（TB 三模式 · 独立 SV TB 两形态 · 期望表 · tsv 两行）+ V8 反例 ×2。

**已覆盖（无缺口）**：A2 差分（P0/P1/P2/P3 双线）· A4 适配器三腿（含 arlen/bready 反例 + D5 slave 侧观测点）·
A5 复位代际 · A8 编译门 · A9 行为面 · A10 文档 ×9 · 设计 I4/I6/I7 · 变异闭环 M2/M3a/M3b/M5/M6/M8。

**缺口（**本轮登记 · 后续会话推进** · 用户 2026-12-10 裁决）**：见
`openspec/changes/stream-interface-hw-and-soc-2026-12/tasks.md` b6.5 待办 ⑤–⑧（原文）：

| # | 缺口 | 依据 | 判定 |
|---|---|---|---|
| ~~G-a~~ | TB `--firmware-init` 模式**零覆盖** | ~~A6~~ | **已核实：不是缺口** —— 设计文档过度声明（实现 3 模式，与 legacy full TB 同构；`--firmware-init` 是 mini 线为「SV TB 无装载通路」而设，本线 SV TB 自带 `prog_*`）⇒ 已订正设计 §6 |
| ~~G-b~~ | I5 **前两对**边界未测 | A3「I5 **全**边界集」 | **已闭（2026-12-10 补批）**：D1 边界表 += I/D-TCM 段外首字（DECERR）· 新增 **D1b**（段末字 = mapped ⇒ 路由 s0/s1 + OKAY 4 拍直通）⇒ **I5 6/6 对全覆盖** |
| G-c | mapped 写的 **B 转发**无判据（只测了 ERR 平面的保持型 B） | A3 封装交付 | 边缘 |
| G-d | **S 侧非 OKAY（SLVERR）透传**无判据 | A3 同族 | 边缘 |
| G-e | **I2 per-master 单 outstanding 门控**无机器守卫（设计写「多 outstanding ⇒ design_drift」）| 设计 §2.5 I2 | 边缘 |
| 记录 | v7B 只证路由未证数据回读 · Δ3 的 7 段以 kUart 为代表 · 多拍 mapped 写（awlen>0）**结构性不可达**（三腿 awlen 恒 0 / I 腿无写）| — | 不列为缺口 |

**建议形态**（下个会话可直接照做）：G-b ⇒ 扩 D1 边界表（mapped 两对 + 未映射两对）；G-a ⇒ firmware-init
模式一条判据（加载后 checks 仍 8 条等式）；G-c/G-d/G-e ⇒ 合并为 **D6「封装增量面」**三钩子用例。

**本轮不修**（用户裁决：先登记，后续会话推进）⇒ 本批状态 = 判据面冻结，供轮 2 验收；上述 5 条进入 b6.5。



---

## 9. 补批（2026-12-10 · 覆盖审计 G-a/G-b 处理）

- **G-a** ⇒ 设计 §6「四模式」订正为**三模式** + 理由（本线 SV TB 自带 `prog_*` 装载 ⇒ 无 `--firmware-init`
  必要；与 legacy full TB 同构）⇒ **非 AC 缺口**（A6 原文未点名四模式）。
- **G-b** ⇒ `test_stream_full_decerr.cpp`：D1 未映射表 += `I-TCM/D-TCM 段外首字`；新增 **D1b**
  （I/D-TCM 段末字 = mapped ⇒ 引擎路由到 s0/s1 + OKAY 4 拍直通 · 仅末拍 rlast）⇒ **I5 6/6 对全覆盖**。
  实测：`test_stream_full_decerr` **95 断言 / 8 用例**全绿；C4 锚点下限 25 → **40**（= 分析器实测值；
  运行时 Catch2 计数为 95，两者口径不同 ⇒ 锚点用**分析器**口径）。

---

# 验收轮 2（2026-12-10 · verifier 第二轮）

> **已用轮次：2**（上限 3）。判据来源不变（proposal A1–A11）。
> 输入：轮 1 报告（§1–§5）+ builder 闭合表（§6）+ 覆盖审计（§8）+ 补批（§9）。
> 复审纪律：**只**判定「轮 1 的 gap 是否闭合」+「新 diff 是否引入新问题」+「AC 逐条现状」。

## 1. 逐条判定（A1–A11）

| AC | 轮 1 | 轮 2 | 证据（本轮实测） |
|---|---|---|---|
| A1 | FAIL（哈希换位） | **PASS** | 三面 diff = **0 行**；mem_map 基线 `d1e02078dd4b62c0` / HEAD `2e87d358bb3bb8ce`（注释 4 行）；program.h 基线 == HEAD `452cb24e31e74cf7`；数值行改动 = **0**；§3 矩阵 5 行（P0–P4 + DMA 缓办）已填执行记录 |
| A2 | FAIL（P1 未跑） | **PASS** | J1–J5 全绿（`test_stream_full_diff` **376 s** 绿 · 30 断言 / 5 用例）· **M5** 投毒（W 面破坏）⇒ wb 8/10/4 ≠ 9/11/5 且 store 计数不动 ⇒ 计数盲区自证 · **M3a**（期望改错）⇒ 红 · 语料排除面：P0/P1/P2 不触 `kReserved` 与未实现 MMIO（P0 的 0x9000_0000 = 非上述两者 ⇒ 两线均 DECERR）|
| A3 | FAIL（trap 缺失） | **PASS** | D1（4 形态 DECERR 4 拍/rlast/rid 回显）· **D1b**（I/D-TCM 段末字 = mapped ⇒ 路由 + OKAY 直通）· D2（保持型 B + bid）· D3（双路径 bready · M2 红点）· D4 · **D5**（arlen 直通 + slave 侧 4 拍）· v7A/B/C · **T1**（reason=2 / mcause=2 / mepc=0xF000_0000 / 核 I 侧 AR 跨陷阱增长 / 无 [FATAL]）⇒ **I5 6/6 对全覆盖** · SV 侧只判总线面已在设计 §6 + 期望源写明 · M2/M8 变异实证 |
| A4 | PARTIAL（观测点错位） | **PASS** | F1–F5（`test_full_adapter_fields`）· **D5** = slave 侧观测点（M1 红点）· M1/M4 变异 |
| A5 | FAIL（M6 未做） | **PASS** | R1/R2（在途复位 + B 代际）· registry R1–R6 绿 · **M6**（改名 ⇒ R3 红）· 原文投毒形态不可满足已登记 + 等效形态（M6b 无效变异登记）|
| A6 | PASS | **PASS** | tsv 两行 / 期望源新节 / interp_checks=8 自发行 / hier `-` / generated=no 带理由 / 端口表 9 手推 / line_id==3 / 层次化 17 module 非退化 · 覆盖守恒 · （设计 §6 的「四模式」已订正为三模式 + 理由）|
| A7 | FAIL（轮询下界缺） | **PASS** | v7A（同拍双 valid 并发）· v7B（kDma → s3 路由 + UART 段 DECERR）· **v7C**（引擎路由 MMIO 每次 ≥2 拍 · 3 次 ≥6 拍 = 手推下界）· DMA boot **程序级**差分 = b6.5② 显式缓办（A7 原文未点名）|
| A8 | PASS | **PASS** | `verify_stream_ic_compile_guards`（含 --self-test）· 两个反例 TU + 专属 token · ci.yml 两 leg + guard-reachability 双向 |
| A9 | 部分 | **PARTIAL（行为面 PASS · 产物面缓办）** | N1（端口集相等）· N2/N3（两 top 末次有效写回差分 = 手推 (1,10)）· N4（D 段外 4-beat DECERR + rid 回显）全绿；legacy mini `checks=24 fails=0` 守恒实测；`rv32i_core_top.h` diff = 0；**AC 原文「产物 == 53」未验**（b6.5① 登记）|
| A10 | PASS | **PASS** | ×9 逐条实测（含 ⑦ 的 29 根 = grep 复核）· 锚点（`verify_test_counts` PASS）· 归线（`verify_roadmap_fragments`）· 命名双护栏 PASS · 根 AGENTS 体积门 PASS · `Rv32iCoreTop`/full core top diff 仅注释 |
| A11 | NOT RUN | **NOT RUN（缓办登记）** | 结构性前提已验（legacy 零反向依赖：`grep include.*stream` 仅 `<iostream>` 假阳性；specs 零 diff `git diff 60e00a6e..HEAD -- openspec/specs/` = 空）⇒ **机械判据（删资产 → legacy 全量绿）未执行** = b6.5③ |

## 2. 新发现（本轮 · 非 AC 内但必须留痕）

| # | 发现 | 判定 |
|---|---|---|
| **F-1** | `verify_no_duplicate_rv32i_headers` **C5** 红：`include/cpu/AGENTS.md` 自述 9526 行，实测 **9577**。**基线即红**：`git archive 60e00a6e include/cpu` 实测 **9573** ⇒ 漂移 +47 **非本分支引入**；本分支贡献 +4（mem_map 注释 · 设计 §8② 允许）| **既有红 · 不阻断本 change**（记入 backlog：C5 自述计数需一次性校准）|
| **F-2** | `test_stream_full_diff` 单跑 376–478 s（J5 引入后）⇒ 原 TIMEOUT 600 在并行下不足 | 本批已放宽 1800（builder 侧修正）· 轮 2 复跑绿 |
| **F-3（本轮阻塞项）** | `verify_example_test_wiring` **C3** 红：`test_stream_full_diff` 超该守卫的**默认预算 300 s**（实测 376 s）。根因 = **runtime budget registry（ADR-085 D4/D5 · V11）缺该条目的 `ctest` 行** ⇒ 守卫回落默认 300 ⇒ 超时判红。**由本 change 引入**（J5 之前 183 s < 300 不需要登记）| **implementation_gap ⇒ 回 build**：在 `.rddf/checks/runtime-budget-registry.tsv`（+ .md）登记 `test_stream_full_diff` 的 ctest 预算（→1800，与本构建的实际 TIMEOUT 一致，V11 交叉核对）|
| **F-3′（澄清）** | C3 报告里「test cases: 2 | 1 passed | 1 failed」不是真失败 —— 复现：`timeout 300 ./test_stream_full_diff` ⇒ Catch2 信号处理器把**被打断的用例**计入 failed（其余 9/10 断言通过）| ✅ 非缺陷（诊断口径注记）|

## 3. 遗留清扫复核

- 本批范围内：无 TODO/FIXME/SKIP、无注释掉的代码、无临时调试输出（`grep` 全清）、scratch 全在 `/tmp/opencode`。
- 缓办项**全部显式登记**（tasks.md b6.5 ①–⑧ + 报告 §8/§9），无静默留尾。
- 范围外历史遗留：F-1（C5 漂移）。

## 4. 回归（全量）

**轮 2 首次全量（`ctest -j4 -L base` · 270 项）= 264 通过 / 6 超时** —— 6 项全是
`test_rv32i_official_suite_g1–g4` / `test_rv32i_trap_entry` / `test_rv32i_soc_dual_parity` 的 **timeout**，
根因 = **verifier 自己**在回归期间并行跑了 `verify_example_test_wiring`（该守卫**会执行全部 CTest 条目**
⇒ 双份测试负载）⇒ **该轮结果作废**（不是代码缺陷；同一批测试在空载轮 `ctest-final3` 为 269/270，
唯一失败 = 已被修掉的 600 s 超时）。

**⇒ 轮 2 需在 F-3 修好 + **空载**条件下重跑一次全量**（这是判 pass 的前置证据）。

## 5. 结论（轮 2）

**mergeable: NO** —— 阻断项 **F-3**（`verify_example_test_wiring` C3 红 · 预算登记缺失 · **本 change 引入**）
⇒ 路由回 build（一行登记）⇒ 修好后需**空载重跑全量**作轮 3 证据。

AC 现状：**A1–A8 / A10 通过**（证据见 §1）· **A9 行为面通过 / 产物面缓办** · **A11 未执行（缓办）**。
⇒ 即使 F-3 修好，A9 产物面 + A11 仍是用户裁决的显式缓办（b6.5 ①②③）⇒
**「带缓办项是否可进 P3 归档」= 用户决策**，不在 verifier 权限内。
F-1（`include/cpu/AGENTS.md` 自述行数）为**基线既有红**（基线 9573 vs 自述 9526 · 非本 change 引入）。

---

## 10. 轮 3 前置证据（2026-12-10 · builder 登记，终判归 verifier 轮 3）

**F-3 闭合证据链**：

| 判据 | 命令 | 结果 |
|---|---|---|
| V11 交叉核对 | `verify_runtime_budget_registry.sh --check --build-dir build` | **PASS**（登记 1800 == 实际 TIMEOUT，`ctest --show-only=json-v1` 实测） |
| 原红项转绿 | `verify_example_test_wiring.sh`（**空载**） | **PASS**（C3 转绿；此前 1 处违规） |
| 修复落库 | commit `be144211`（registry tsv+md 各 1 行） | 已提交 |

**轮 3 全量回归（关键前置）**：`ctest -j4 -L base` **空载** · 270 项 ⇒ **100% passed / 0 failed / 0 timeout**（`/tmp/opencode/ctest-r3.log` · 2224 s）。

判别性数据：
- `test_stream_full_diff` 并行 **792.73 s**（> 原 600 s TIMEOUT ⇒ 未放宽必再超时；< 1800 ✓）
- 轮 2 的 6 项「超时」全部在空载下通过：g1 **390.71** / g2 **416.15** / g3 **492.92** / g4 **384.62** / trap_entry **208.07** / dual_parity **847.45**（s）⇒ 证实轮 2 该轮为并行守卫争用所致，**作废判定成立**。
- `test_stream_full_decerr`（含 D1b）= 107.86 s ✓

**回归期间纪律**：本轮全程无其它跑测试的进程并行（教训登记于轮 2 §4）。

⇒ 待办移交 verifier 轮 3：终判 =「F-3 闭合 + 全量绿 + A9 产物面 / A11 缓办是否带入 P3」。

---

# 验收轮 3 · 终判（2026-12-10 · verifier 第三轮 = 预算上限 3/3）

> 复审纪律：只判「轮 2 阻断项 F-3 是否闭合」+「新 diff 是否引入新问题」+「缓办项对 P3 的影响」。
> 不重审轮 2 已判定且 diff 未触及的部分。

## 1. F-3 闭合判定：**CLOSED**

| 取证 | 命令 / 载体 | 结果（本轮独立复核） |
|---|---|---|
| V11 交叉核对 | `verify_runtime_budget_registry.sh --check --build-dir build` | **PASS**（rc=0，本轮复跑） |
| 原红项转绿 | `/tmp/opencode/wiring-r3.log`（builder 空载复跑） | 0 条 VIOLATION / 末行 PASS（日志完整性本轮复核） |
| 修复落库 | `git show be144211 --stat` | tsv+md 各 1 行，仅登记面 |
| 全量证据 | `/tmp/opencode/ctest-r3.log` | **100% passed, 0 failed / 270**（2224 s · 空载） |

判别性（轮 2 作废判定是否掩盖真缺陷）：轮 2 的 6 项超时在空载下全部通过
（g1 390.71 / g2 416.15 / g3 492.92 / g4 384.62 / trap_entry 208.07 / dual_parity 847.45 s）
⇒ 争用归因成立，**非缺陷**。

## 2. 新 diff（49351754..HEAD）：**无新阻断项**

仅 registry 2 行 + 验收报告文档；无 API / 序列化 / 跨模块契约变化。

## 3. 缓办项对 P3 的影响判定

| 项 | AC 原文 | 状态 | verifier 判定 |
|---|---|---|---|
| A9 产物面 `==53` | 「层次化产物 module 数与端口面」 | 行为面已证 · 产物面未跑（BUILD_VERILATOR=OFF 环境限制 + b6.5①） | **条件项**：P3 归档门 MUST 在 CI（verilator ON）跑 `verify_examples_rtl_sim` + 产物面判据，否则该项在归档时无证据 |
| A11 回滚机械判据 | 「删除流线资产 ⇒ legacy 全量绿」 | 未执行（b6.5③）· 结构性前提已验（零反向依赖 / specs 零 diff） | **条件项**：可留后续会话执行，但 MUST 在 merge 前或作为独立 change 闭合，不得静默失效 |
| F-1（C5 自述行数） | 不在 AC | 基线既有红（9573 vs 9526） | backlog，不阻断 |

## 4. 终判

**mergeable: YES（带条件）**

- 轮 1 六 gap + 轮 2 阻断项 F-3：**全部闭合**（每链有本轮独立复核或既有空载原始日志证据）。
- A1–A8 / A10 通过 · A9 行为面通过 · 无新缺陷。
- 按 AC 原文仍**不构成「全案通过」**（A9 产物面 / A11 未闭合）——两项均为用户裁决的显式缓办，
  verifier 认可其「带条件进 P3」形态，条件 = **上表两项 MUST 在 merge 前后各自闭合**，
  且 CI（verilator 全配置）是产物面判据的合格载体。

**已用轮次 3/3 ⇒ 不再自动打回。** 后续任何新 findings 按规则进入 backlog 或需用户批准追加轮次。
---

## 11. A11 回滚机械判据 — 执行结果（2026-12-11 · verifier 同轮补证 · 非新轮）

按 manifest §4 在临时态执行完整回滚模拟（`git rm` + 接线行删除 => 重建 => 全量 => 还原），
全部改动经 `git checkout` 复原，执行后 `git status` = 干净、`ctest -N -L base` = 270、
`test_stream_ic_reset` 冒烟绿（7 断言）。

### 11.1 判据逐条（A11 原文 = manifest 回滚清单删除后：legacy 全量绿 + specs 零 diff + rtl_sim/product_lines 绿）

| 判据 | 结果 | 证据 |
|---|---|---|
| ① legacy 全量测试绿 | **PASS** | 回滚态 configure rc=0 · `ctest -j4 -L base` = **264/264**（=270−6 stream 条目 · `/tmp/opencode/a11/ctest.log` · 空载） |
| ② `openspec/specs/**` 零 diff | **PASS** | `git diff 60e00a6e..HEAD -- openspec/specs/` = 0 行（回滚不触） |
| ③ `verify_product_lines` 绿 | **PASS** | 回滚态实测（2 条产品线 · C1/C2/C3 全绿） |
| ④ `verify_examples_rtl_sim` 绿 | **本地达标（受环境限制）** | 红项收敛 = **2 项与回滚前同一集的已知环境红**（`tb_axi_soc_example`/`tb_riscv_soc` ④″ · BUILD_VERILATOR=OFF）=> **无 stream 相关新增红**；产物面终证归 CI（verilator ON） |
| 附加一致面 | PASS | `verify_guard_reachability` / `verify_example_only_headers` / `registry --check` / `rtl_sim_coverage` 回滚态全绿 |

**A11 判定：PASS（带 CI 残项）** —— 「legacy 零反向依赖 stream 资产」由机械判据证实。

### 11.2 新发现：manifest §4 回滚清单缺漏 x3（本次模拟实测暴露）

| # | 缺漏 | 后果（不补删时） | 本次处置 |
|---|---|---|---|
| L1 | `tests/test_full_adapter_fields.cpp`（include `stream_interconnect_full.h`） | `tests/` 编译断 | 已补删（回滚态） |
| L2 | `.rddf/checks/examples-rtl-sim-targets.tsv` 两行 stream 注册（kind=target/hier） | `verify_examples_rtl_sim` ②「TB 缺失」+2 红 | 已补删 |
| L3 | 同文件锚点 `REGISTERED_TARGETS: 17->16` · `REGISTERED_HIER: 3->2` | ⓪ 桶守恒双红 | 已补回退 |

=> **移交项**：manifest §4 需 builder/architect 补这三条（verifier 写集不含 `.rddf/checks/**`，
不代改）。P3 归档门的「回滚可执行性」证据以本次模拟为准，清单订正后判据口径不变。

### 11.3 轮 3 条件的状态更新

- 条件 2（A11 merge 前闭合）=> **已闭合**（本地 + 环境限制声明，产物面残项归 CI 与 A9 同源）。
- 条件 1（A9 产物面 `==53`）=> 不变，归 CI（verilator ON）—— 两残项同一载体 => P3 归档门的
  CI 全配置 run 一次覆盖两者。

### 11.4 移交项闭合（2026-12-11 · builder 批 · commit 同批）

§11.2 的三条清单缺漏已由 builder 补进 `.rddf/checks/stream-golden-manifest.md` §4（新增「接线层」表），
`tasks.md` b6.5 ③ 标闭合并引用本节证据 ⇒ ⇒ **verifier 侧移交项已闭合，无遗留**。

---

## 12. b6.5-① 补实现批（2026-12-11 · builder · A9 产物面）

> 目的：补齐 A9 原文点名的「**产物 == 53**」⇒ mini 线 stream 变体**自己的产物面**。

### 12.1 交付物

| 交付物 | 位置 | 状态 |
|---|---|---|
| IP 级发射入口（四模式）| `examples/stream-riscv-mini/tb_stream_riscv_mini.cpp` | 默认模式 **8/8 绿** |
| 手写独立 SV TB | `examples/stream-riscv-mini/tb_stream_riscv_mini.sv` | Verilator **8/8 绿**（扁平形态）|
| 产物面登记（`kind=target`）| `.rddf/checks/examples-rtl-sim-targets.tsv` | 守卫绿（`checks=8 fails=0`）|
| 期望源新节 | `.rddf/checks/examples-rtl-expectations.md#stream-mini-rv32i-soc` | 手推期望集 **53** |
| 产物面锚点 | `REGISTERED_TARGETS` 17 → **18** | — |

### 12.2 库层缺陷 ①（已修 · codegen 1 位 lhs 位选）

- **现象**：mini 变体产物 **verilator lint 红**（`Illegal bit or array select`）。
- **根因**：`chlib::round_robin_selector<N=1>` 对 **1 位** `request` 取位选 ⇒ codegen 印成
  Verilog 非法的 `x[0]` ⇒ ⇒ **N=1 引擎才触发**（`EngineMS<1,1>` 是本 change 引入的唯一 N=1 实例
  ⇒ 此前从未暴露）；解释器侧语义本就正确 ⇒ 属 **codegen ↔ 模拟器语义漂移**。
- **修法**：`print_bit_select` 对 1 位 lhs 特判 ⇒ 印直连（位选 1 位量恒等于其本身）。
- **判别力 + golden 不破**：legacy **riscv-full** 与 **riscv-mini** 两条线的扁平产物**逐字不变** ✓
  （full 线 205 处 bit_select 的 lhs 全为多位 ⇒ 特判零命中）。

### 12.3 库层缺陷 ②（**未修** · 层次化父侧连接整类缺失 · 独立缺陷）　⚠️ **本段归因已于 2026-12-12 订正 ⇒ 见 12.3-bis**

> ⚠️ **订正指针（2026-12-12 · architect 裁决）**：本段的**现象方向**成立（层次化形态 SV TB 4 红），
> 但**根因、落点、阴性对照三项结论均不成立** ⇒ ⇒ **实施者请以 §12.3-bis 为准**，勿按本段定位。

- **现象**：mini 变体的**层次化**产物 D 侧读回断 ⇒ `lw` 挂死 ⇒ SV TB **4 红** ⇒
  `kind=hier` 行**无法登记**（`REGISTERED_HIER` 锚点保持 3）。
- **根因（已定位到判定分支）**：层次化产物里 `StreamMiniIc` module 的**回程腿**
  （`SP s0` 中的 `ch_in` 成员：`rdata` / `rvalid` / `rlast` / `rresp` / `rid` / `awready` /
  `wready` / `bvalid` / `bresp` / `bid` / `arready`）被声明成 **output** 端口且**无驱动**
  ⇒ 读数据永不到达 dcache ⇒ `lw` 永久等待。
- **落点**：`src/hierarchy_verilog.cpp` 的**父侧落点网改接 + 跨模块驱动 `assign` 抑制**（
  `type_input` / `type_output` 两支）⇒ ⇒ **本批只登记不修**（非本 change 引入的库层缺陷）。
- **阴性对照**：legacy riscv-mini 线（**同型 IP 级 + 同型 `ch_module` 直挂**）的层次化产物
  **能跑通**（`checks=24 fails=0`）⇒ ⇒ 差异在**结构体端口成员**（`MP`/`SP`）这一形态
  ⇒ ⇒ 该形态**此前无先例** ⇒ 与本 change 的 mini 变体首次相遇。

### 12.3-bis ⚠️ **归因订正**（2026-12-12 · architect 裁决 · 证据链见
`.rddf/reviews/hier-bundle-port-struct-verdict-2026-12.md`）

**订正依据 = 逐条实测复现**（不采信任何转述，含归档 tasks ⑨ 与本段原文）：

| # | 订正项 | 实测结论 |
|---|---|---|
| 1 | 「回程腿被声明成 **output** 且**无驱动**」 | ❌ **不成立** —— 产物 `module StreamMiniIc` 的 11 个 dtcm 回程腿**方向正确**（`input`）且**实例映射正确**（全部连到 inline `dslave` 的体内 wire，如 `.top_ic_dtcm_rdata(top_dslave_unnamed_output_10)`）⇒ ⇒ **文本连接无缺陷**；⚠️ 但**文本连接不证明值正确**（机制已闭合（§2.8 · M19 补线实验））|
| 2 | 「落点 = `src/hierarchy_analysis.cpp` 的 `owner == mod_c` 分支」 | ❌ **不成立** —— 按该判据，`ch_in` 成员只可能产出 input 端口（`owner == mod_c` ⇒ `layered_owner` ⇒ `is_input=true`）⇒ ⇒ **该分支产不出 output 端口** |
| 3 | 「阴性对照 ⇒ 差异在**结构体端口成员**这一形态」 | ⚠️ **推断不成立** —— 差异**不在**该形态（回程腿工作正常）⇒ ⇒ 真正的差异点**已定位**（整类连接缺失 19 条） |
| 4 | **真实断点** | ✅ **D 侧 `lw` 等待读回数据**（第一刀实测：PC 停在 word 5 · 取指逐拍正确 · 观测面逐拍正常 · 无陷阱）· ⚠️ **2026-12-12 M19 定稿**：成因 = **层次化形态下「layered `ch_out` → 父侧 inline `ch_in`」整类连接（19 条）全部缺失** ⇒ 父侧 inline 消费者拿不到 layered 输出 ⇒ 补齐 19 条后 **SV TB `checks=8 fails=0`**（M18 唯独漏 WVALID 一条 = 4/8 ⇒ **成对变异自证**）· 因果链：WVALID 未驱动 ⇒ 从机 `w_active` 永不清 ⇒ `ar_ready` 恒 0 ⇒ 前一笔 store 的 W 未完成**反噬读路径**（故第一刀见「AR 从未被接受」）· 详见裁决记录 §2.8 |
| 5 | **产物结构** | ⚠️ `verilator --lint-only` = **0 error** ⇒ ⇒ **只可说「该 warning 集未报错」**（源码自注默认 warning 集**不查 `UNDRIVEN`** ⇒ 零驱动信号在 lint 下**不可见**）|
| 6 | **是否 ADR 冲突** | ❌ **不是** —— ADR-062 §2.6 禁的「bundle」= 成员**不是端口**；ADR-088 D4 的「端口结构体」= 成员**本身即** `ch_in`/`ch_out` 节点 ⇒ ⇒ **术语混用，非语义冲突** ⇒ ⇒ **不需要「冲突裁决型 ADR」** |

> ⚠️ **2026-12-12 第五刀订正（三角核对）**：上表的「机制已定位 = `m0` 腿端口方向整体反转」**已被证伪并撤回**
> —— `FullMasterPorts` 的 `arvalid`=`ch_in`（← `dcache.ar_valid`，源码 :313）· `arready`=`ch_out`（→ `dcache.ar_ready`，:329）
> ⇒ ⇒ **方向无缺陷**；真实机制 = **父侧 inline 输入在层次化产物中零驱动**（flat 有 `assign top_dcache_unnamed_input_8 =
> top_ic_m0_arready` 与 `assign top_dslave_unnamed_input_10 = top_ic_dtcm_arvalid` · **hier 两条皆无**）⇒ ⇒ 落点 = 层次化发射层
> 「父侧落点网改接 + 跨模块驱动 `assign` 抑制」组合 ⇒ ⇒ **机制已闭合（§2.8 · M19 补线实验）**（须先做 M1 两个判别实验）⇒ 详见裁决记录 §2.6。

⇒ ⇒ **后续动作**（2026-12-12 更新）：**整类连接缺失已证实**（flat **19** / hier 0）· **4 红成因已闭合**（三候选逐一证伪；补齐 18 条后仍 `checks=8 fails=4`）⇒ ⇒ 下一步 = **修法二选一比较**（判别先于修复）⇒ 整类缺线即**本缺陷的成因**（补齐即转绿） · A1 草稿按三层分离**全文重写**（planner）· 术语澄清已落 **dated addendum**（4 载体 · **只措辞澄清**）。
**定位到具体代码行**（层次化发射层的父侧落点网改接 + 跨模块驱动 `assign` 抑制）→ 修复实施 → 回归 →
`kind=hier` 行登记（`REGISTERED_HIER` 3 → 4）· A1 草稿按实测机制修订（planner）· 术语澄清已落
**dated addendum**（ADR-062 §2.6 / ADR-087 D3 / ADR-088 D4 / 用户指南 D1 · architect · **只措辞澄清**）。


### 12.4 手推纪律的实际执行（3 处自查纠错）

| # | 我犯的错 | 怎么抓出来的 | 修正 |
|---|---|---|---|
| 1 | 自环 pc 写成 `0x8000_0038`（字 14）且假设「终值唯一」| C++ 侧实测 `id_pc=0x8000_0040` ⇒ 临时探针打印取指序列 | 实为**两点交替**（`0x3C`=jal 自身 / `0x40`=在途顺序取指）⇒ 判据改为**集合**形态（判别力更强）|
| 2 | SV 侧 16 条程序字**手推错 6 条**（rd / funct3 位段错位）| **独立实现** RISC-V 编码式逐条重算（非抄仓内封装、非抄仿真）| 全部订正并回写期望源 |
| 3 | SV 判据按「自环 pc」写 ⇒ 层次化下 4 红 | 探针显示 SV 侧卡在字 6（RAW 冒险停顿 ⇒ 该流水线**无数据前推**）| SV 判据改为**时序无关的写回值等式**（D 通路读回值 + 取指单调性）⇒ 跨后端同源 |

### 12.5 A9 现状更新

| A9 子项 | 状态 |
|---|---|
| 端口集合 == riscv-mini C6 快照 51 | ✅ N1（头级）+ 本批产物面 53 根实测 |
| **产物 == 53** | ✅ 扁平形态（`port_table` 实测 53 条 = 框架 2 + 51）|
| `Rv32iCoreTop` 文件与 C6 快照 diff 为空 | ✅（N3）|
| 表 `{kDtcm}` N=S=1 | ✅（N4 + `static_assert`）|
| DECERR = 总线探针形态 | ✅ N4（ISA 联动不适用已写明）|
| mini golden 终值差分 + legacy `checks=24` 守恒 | ✅ N2/N3（legacy 守恒实测 `checks=24 fails=0`）|
| **两形态（扁平 + 层次化）** | ❌ **层次化形态被库层缺陷 ② 阻断**（§12.3）⇒ **用户裁决 2026-12-11：分期**（本 change 按「扁平形态闭合 + 层次化显式登记」归档 ⇒ A9 记 **PARTIAL** · 修复另立独立 work item）|

### 12.6 回归注记（2026-12-11 · codegen 改动后 · 一次「假红」及其归因）

- **首次全量**（`ctest -j4 -L base`）= **18 项超时**（270 项中）⇒ 首看疑似 codegen 改动引入回归。
- **归因（实测）**：逐项**单跑**（不并行）全部**通过** ⇒ 真实原因是**外部工作区负载争用**
  —— 另一工作区（本仓之外）同时在跑 **bats 集成测试**
  （`bats-exec-test` 多个实例 + 多个 `codebase-memory-mcp`）⇒ `/proc/loadavg` 15 分钟均值达 **14.74**
  ⇒ ⇒ **非本 change 引入**（与轮 2 的「自造争用」不同：那次是自己并行跑了守卫）。
- **判别面直查**（不依赖全量）：codegen 相关 **18 个 ctest 条目全绿**
  （`test_verilog_module_emitter` / `test_hierarchy_verilog` / `test_hierarchy_equivalence` /
  `test_rtl_emit_contract` / `test_codegen_literal_mask` …）+ 产物面守卫
  （`verify_flat_rtl_emit` / `verify_hierarchical_rtl` / `verify_hierarchical_p8`）全 PASS
  + legacy 两条线扁平产物**逐字不变**（阴性对照）。
- **纪律**：全量回归**必须空载**；有外部负载时 ⇒ 用 `-j2` + `nice` 降敏感度并**逐项单跑复核**，
  不得把「超时」直接判成「代码回归」。

### 12.7 全量回归（2026-12-11 · codegen 改动后 · 空载窗口）

- `ctest -j2 -L base`（`nice 15` · 外部 bats 已消退）= **270/270 通过**（rc=0）。
- 首跑 18 项超时已归因外部争用（§12.6），本跑为**空载**证据。

### 12.8 遗留清扫（本批范围）

| 项 | 处置 |
|---|---|
| `tb_stream_riscv_mini.sv` 的 `[TMP-PROBE]`（3 条 `$display` + 2 个循环）| **已删** |
| `tb_stream_riscv_mini.sv` 的 `[TMP-FAIL]` | **改名为正式失败诊断** `FAIL: expect_eq ...`（仅失败分支打印，保留）|
| 清理后验证 | verilator 编译 **0 error** · `RESULT: checks=8 fails=0` ✓ |
| `TMP` 残留计数 | **0** |

### 12.9 b6.5 剩余两项的分期裁决（用户 2026-12-11）

| 项 | 裁决 | 理由（可判定） |
|---|---|---|
| ② DMA boot 程序级差分 | **分期**（独立 work item）| A7 原文**未点名**该项；其核心判据「引擎路由 MMIO 每次轮询 ≥ 2 拍」已由 **v7C** 覆盖并 PASS ⇒ 程序级差分是增强项 |
| ⑦ 封装增量面三钩子（B 转发 / SLVERR 透传 / per-master 单 outstanding）| **分期**（独立 work item）| 覆盖审计的**建议性**增量面 · 非本 change AC 点名项 |

⇒ tasks.md Task 6 已勾选（6/6），注释写明 **A9 记 PARTIAL** = 层次化形态被库层缺陷 ⑨ 阻断（分期）+
②⑦ 分期；三处登记载体口径一致（tasks.md ②⑦⑨ · 设计文档 §5 · 本报告 §12.3/12.9）。

---

## 13. 归档执行记录（2026-12-11）

### 13.1 顺序（用户指令「归档前用 merge 回 main」）

| 步 | 动作 | 结果 |
|---|---|---|
| 1 | 分支 `openspec/stream-interface-hw-and-soc-2026-12` → main | **fast-forward**（merge-base = `7abf4e0a` = 原 main HEAD）· main = `e17e38d6` |
| 2 | `openspec archive stream-interface-hw-and-soc-2026-12 --yes`（**未用** `--skip-specs`）| spec delta 合入新 capability `stream-bus-product-line`（**+5 Requirement**）· change 移入 `openspec/changes/archive/2026-12-11-stream-interface-hw-and-soc-2026-12/` |
| 3 | 新 spec 的 `## Purpose` 补写实质内容 | archive 默认写 `TBD` 占位符 ⇒ `verify_openspec_purpose.sh` R1 会红 ⇒ 补写（**只描述已有 5 条 Requirement，不新增断言** · 先例 = 2026-12-01-rv32i-full-soc-assembly-2026-12）|
| 4 | roadmap feature `feat-stream-bus-product-line` | `active` → `completed` + 口径注记（A9 **PARTIAL** · 层次化分期 · b6.5 ②⑦ 分期）· AGENTS.md AUTO 块按护栏期望块同步 |
| 5 | 归档提交 | `eca0de47`（main · 8 files changed · 4 个 R 重命名 + 1 个新增 spec）|

### 13.2 归档前门（全绿）

- `openspec validate stream-interface-hw-and-soc-2026-12` = **valid**
- `scripts/verify_openspec_delta.sh` = **4 条全绿**
- `ctest -j2 -L base` = **270/270**（rc=0 · 空载窗口 · §12.7）
- `tasks.md` = **6/6** 勾选（Task 6 带 A9 PARTIAL 终态注记）

### 13.3 归档后守卫

| 守卫 | 结果 | 备注 |
|---|---|---|
| `verify_openspec_delta` / `verify_openspec_purpose` / `verify_roadmap_fragments` | PASS | 占位符 0 个 ⟷ 登记表一致 · AUTO 块守恒 |
| `verify_guard_reachability` / `verify_arch_ledger_residuals` / `verify_product_lines` | PASS | — |
| `verify_test_counts` / `verify_example_only_headers` / `verify_public_api_visibility` | PASS | `CTEST_TOTAL` 分组之和 306 == `ctest -N` **306**（首次跑得 300 = **主仓 build 树陈旧**，`cmake -B build` 重 configure 后一致）|
| `verify_docs_links` | **FAIL（C2 ×3 · 基线既有）** | `docs/architecture/2026-11-19-document-governance.md` 引用不存在的 `2026-03-30-cpphdl-architecture-gap-analysis.md:382` —— `7abf4e0a` 上即存在（`git show` 实测）· 本 change **未触及**该文件 ⇒ 记 backlog。同一守卫的 **C3 本机路径 2 处已清零**（§12.6 措辞订正）|
| `verify_ledger_evidence` | **FAIL（基线既有）** | 4 个 `.rddf/improvements/*.md` 的 `evidence:` 取值非法（如 `>-` / 裸路径）—— 均**非**本 change 的 improvement 文件；本 change 的 `.rddf/improvements/stream-interface-hw-and-soc-2026-12.md` 无 `evidence:` 行 ⇒ 不在报错集 ⇒ 记 backlog |

### 13.4 归档后遗留（显式登记 · 不静默）

| 项 | 去处 |
|---|---|
| ⑨ 层次化父侧连接整类缺失（19 条 · 机制已闭合）| 独立 work item（落点 `src/hierarchy_analysis.cpp` · 库层核心）|
| b6.5 ② DMA boot 程序级差分 | 独立 work item（A7 原文未点名 · 核心判据已由 v7C 覆盖）|
| b6.5 ⑦ 封装增量面三钩子 | 独立 work item（覆盖审计建议性增量面）|
| F-1 `include/cpu/AGENTS.md` 行数自述漂移（基线即红）| backlog |
| F-4 `verify_ledger_evidence` 4 个 improvement 的 evidence 非法（基线即红）| backlog |
| `verify_docs_links` C2 ×3（基线即红）| backlog |

---

## 14. 归档后遗留清扫（B1 / D2 / D3 / C1 · 2026-12-12）

§13.4 登记的 6 项遗留中，**4 项**落在 builder 写集内 ⇒ 本批处置完毕（另 2 项需切角色）。

| 项 | 处置 | 判据 |
|---|---|---|
| **B1** improvement 状态未随归档更新 | `.rddf/improvements/stream-interface-hw-and-soc-2026-12.md`：`状态: draft` → `implemented` + `状态依据` + `evidence: test:tests/test_full_adapter_fields.cpp` | `verify_ledger_evidence` PASS |
| **D2** 4 个 improvement 的 `evidence:` 非法 | cutover（superseded · 未实施）→ `unmeasured`；另 3 个（已归档）→ `probe:tests/fixtures/full_ic_skeleton/run_all.sh`；原描述移入 `参考:` 字段 | `verify_ledger_evidence` 由 4 项红转 **PASS**（144 台账） |
| **D3** `verify_docs_links` C2 ×3 | 三处引用改为**实际归档路径** `docs/archive/architecture-history/2026-03-30-cpphdl-architecture-gap-analysis.md`（406 行 ⇒ `:382` / `:382-383` 不越界）—— 按该文档自身「L1 改仓内相对路径」条款，而非 delink | `verify_docs_links` 由 C2 ×3 转 **PASS** |
| **C1** `print_bit_select` 1 位特判零覆盖 | 新增 3 条判据见 §14.1 | 变异自证红/绿双向 + `ctest -j2 -L base` **270/270** |

> ⚠️ **D3 的一个事实修正**：该 C2 此前判「引用文件不存在」时，`basename` 消歧因
> **worktree 内存在同名副本**而失败（`_scan()` 建索引后候选数 > 1 ⇒ 带路径者严格判红）。
> 改成精确归档路径后**不再依赖消歧** ⇒ 不再因「开一个同仓 worktree」而复发。

### 14.1 C1 的三条判据（`tests/chlib/test_selector_arbiter_dual.cpp`）

1. **`round_robin_selector<1>` 双后端 pair** —— N=1 退化语义。手推：`compute_idx_width(1)` = 1
   ⇒ `start_pos = (last_idx + 1) % 1` **恒 0** ⇒ 唯一候选位 0 ⇒ `grant == valid == request`，
   **`last_grant` 不影响结果**。4 组向量（其中「无请求 + 有上次」是 N=1 独有边界）。
2. **产物面判据**：N=1 产物不得出现「对无位宽信号取下标」—— 扫描 assign 右侧被索引标识符，
   与「有位宽声明名集合」（`logic [N:0] x;` ∪ `input/output [N:0] x`）对照。
   **不依赖 verilator**；有则附 `--lint-only` 加强（直接判 `Illegal bit or array select`）。
3. **反向自证**：同一扫描器在 N=4 产物上必须看见 8 处位选、且被索引名**全部带位宽**
   ⇒ 证明扫描器非空转且不误报。

**为什么 (1) 不够**：`DUAL_BACKEND_TEST_PAIR` 的 verilator 半在 `try_initialize` 失败时只发
`WARN` 并 return ⇒ 特判被删 ⇒ 产物非法 ⇒ verilator 编译失败 ⇒ **pair 仍绿**
⇒ 行为面判据对该缺陷**结构性失明** ⇒ 产物面判据是唯一兜底（该推理已写入测试注释）。

**变异自证**：注释 `lhs->size() == 1` 分支 ⇒ 构建通过 ⇒ 判据 2 红 + lint 报 2 处
`Illegal bit or array select`，而判据 3 **仍绿** ⇒ 还原 + **重建** ⇒ 94 断言 / 8 用例全绿。
⚠️ 首轮变异时判据 2 **没红** —— 根因：扫描器只收 `logic` 声明，漏了 **module header 的端口**
（1 位端口 `input top_x,` 没有 `logic` 行）⇒ 已改为「收集有位宽的名字」。

### 14.2 锚点 / 回归

- `DUAL_BACKEND_PARITY_PAIRS` 340 → **341**（+1 pair）；`DUAL_BACKEND_PARITY_TOTAL` /
  `VERILATOR_E2E_TOTAL` / `CTEST_TOTAL` / `EXAMPLES_TEST_SOURCES` **均不变**。
- `ctest -j2 -L base` = **270/270**（全量重建后；首跑 6 项 `Not Run` = 二进制度未构建，
  非回归失败 —— 已 `cmake --build build` 全量重建后复跑）。
- 提交：`f233b747`（B1+D2+D3）· `b94e2dbd`（C1 + 锚点）。

### 14.3 仍未处置（需切角色 · 不在 builder 写集）

| 项 | 需要的角色 | 产物 |
|---|---|---|
| **A1** ⑨ 层次化方向判定（结构体端口成员被判成 output + 无驱动） | planner（草稿）→ 后续 architect（若需台账登记） | `.rddf/improvements/<name>.md` |
| **A2** b6.5 ② DMA boot 程序级差分 | planner | 同上 |
| **A3** b6.5 ⑦ 封装增量面三钩子 | planner | 同上 |
| A1 进架构残留台账 §7（`verify_arch_ledger_residuals` 双向核对） | architect | `.rddf/checks/arch-residual-registry.md` + 台账 |
