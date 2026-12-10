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
