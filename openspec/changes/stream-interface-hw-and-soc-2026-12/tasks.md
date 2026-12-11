## Tasks

- [x] ### Task 1 (b1): EngineMS::kM/kS + FullAdapter + 单元判据
- [x] ### Task 2 (b2): stream 地址表 + N==S 反例 + compile-guards 脚本 + manifest 初版
- [x] ### Task 3 (b3): StreamFullIc wrapper + rst_n 登记链 + I3 复位代际判据
- [x] ### Task 4 (b4): StreamFullSocTop + TB 四模式 + 独立 SV TB + 差分/DECERR/产物面
      <!-- b4 已完成（commit 7544a5ee）：SoC 顶 + TB 四模式 + SV TB + 差分 J1–J4 + DECERR D1–D4
           + 产物面登记（tsv 两行 / 期望源新节 / 锚点 9→11）· M5(SV 面) 变异实证 -->
      <!-- b5 收口批追加（验收轮 1 回炉）：J5（P1 DRAM 差分）+ D5（mapped arlen 直通 + slave 侧
           R 拍数）+ T1（trap 三元组新文件）+ v7C（MMIO 轮询下界）+ 变异 M2/M3a/M3b/M5/M6/M8 实证 -->
      <!-- 缓办登记：DMA boot **程序级**差分（轮询量下界的程序面）⇒ b6.5（理由：stream top
           ctor 面 drop-in 兼容已确认可行；MMIO 路由与**每次轮询 ≥2 拍**的下界已由 v7B/v7C 实证）-->
- [x] ### Task 5 (b5): 归线 + 锚点表 + 文档同步 ×9 + V7 面
      <!-- b5 已完成（commit 7544a5ee 内的文档同步批）+ 本收口批：×9 逐条实证（A10）·
           归线 members + 锚点（riscv-full 11→12 / EXAMPLES_TEST_SOURCES→12）· V7 面 = v7A（并发）
           + v7B（MMIO 经引擎表）+ v7C（轮询下界）· 文档订正 ①②③④⑦⑧ + ⑤⑥⑨ 复核 -->
- [x] ### Task 6 (b6): StreamRiscvMini（A9 · 后置批）
      <!-- b6 终态（2026-12-11 · 用户裁决分期）：**行为面 + 扁平产物面全闭**
           （N1–N4 判据 · 53 根产物面 · 8/8 SV TB · `verify_examples_rtl_sim` 该行绿）；
           **A9 记 PARTIAL** = 层次化形态被库层缺陷 ⑨ 阻断（已显式登记 + 分期）；
           b6.5 剩余 ②（DMA boot 程序级差分）与 ⑦（封装增量面三钩子）经裁决**一并分期**登记。 -->
      <!-- b6 部分完成（2026-12-10 · commit ddb74f4d）：N1/N2/N3/N4 判据 + CMake + 锚点已绿；
           **缓办登记**：Step 4 变体 TB 四模式 + 独立 SV TB + tsv 两行（A9④ 产物面）
           ⇒ 交付形态 = 既有 ch_device 判据面已覆盖行为等价，产物面为 b4 模式的机械转写，
           留 b6.5 批补（不静默省略）。 -->
      <!-- b6.5 待办汇总（显式 · 不静默）：
           ① ~~mini 变体 TB 四模式 + 独立 SV TB + tsv 两行（A9④ 产物面）~~
              ⇒ **本批已闭（扁平形态）**：`tb_stream_riscv_mini.cpp`（IP 级发射入口 · 四模式：
              默认 / `--emit-rtl` / `--emit-rtl --hierarchical` / `--emit-rtl --firmware-init`）+
              `tb_stream_riscv_mini.sv`（手写独立 TB · 8 条判据）+ tsv **target 行** +
              期望源新节 `#stream-mini-rv32i-soc`（手推期望集 **53** = 框架 2 + 核自有 51）⇒
              `verify_examples_rtl_sim` 该行 **绿**（`checks=8 fails=0`）。
              ⚠️ **层次化形态（`kind=hier`）未登记** —— **库层缺陷**（见 ⑨）
           ② DMA boot 程序级差分（A7 轮询下界的程序面）
              ⇒ **用户裁决 2026-12-11：分期**（理由可判定：A7 原文**未点名**该项 · 其核心判据
              「引擎路由 MMIO 每次轮询 ≥ 2 拍」已由 **v7C** 覆盖并 PASS ⇒ 程序级差分是**增强项**
              ⇒ 另立独立 work item · 不并入本 change）
           ③ ~~A11 回滚机械判据（删 stream 资产 ⇒ legacy 全量绿 + specs 零 diff + 两守卫绿）~~
              ⇒ **已闭（2026-12-11 · 验收轮 3 §11 同轮补证）**：回滚态 `ctest -j4 -L base` = **264/264**
              （= 270−6 stream 条目 · 空载 · configure rc=0）· specs 零 diff · `verify_product_lines` PASS ·
              `verify_examples_rtl_sim` 红项 = 与回滚前同一集的 2 项已知环境红（verilator OFF ⇒ 无 stream
              新增红）· 附加 `guard_reachability`/`example_only_headers`/`registry --check`/`rtl_sim_coverage`
              全绿 ⇒ ⇒ 「legacy 零反向依赖」由机械判据证实 ⇒ **同批补 manifest §4 接线层三条缺漏**
              （L1 `test_full_adapter_fields.cpp` + CMake 行 · L2 `examples-rtl-sim-targets.tsv` 两行注册 ·
              L3 `REGISTERED_TARGETS`/`REGISTERED_HIER` 锚点）—— 原清单按字面执行会留编译断 + 5 处红
           ④ A5 投毒形态的口径订正（「删登记行 ⇒ R2 红」在 examples 侧不可满足 ⇒ 已用等效形态
              M6（改名判别性用例 ⇒ R3 红）；口径注记已写入 manifest §6②）
           ⑤ ~~G-a：TB `--firmware-init` 模式零覆盖~~ ⇒ **已核实为「设计文档过度声明」· 不是缺口**
              （实现只有 3 模式，与 legacy full SoC TB 同构；`--firmware-init` 是 mini 线为「SV TB 无
              装载通路」而设，本线 SV TB 自带 `prog_*` 装载 ⇒ 无必要）⇒ 已订正设计 §6 并附理由
           ⑥ ~~G-b：I5 前两对边界未测~~ ⇒ **本批已闭**：D1 边界表 += I/D-TCM 段外首字（DECERR）·
              新增 **D1b**（段末字 = mapped ⇒ 路由 s0/s1 + OKAY 4 拍直通）⇒ I5 **6/6 对全覆盖**
           ⑦ **G-c/G-d/G-e「封装增量面」**（建议一个 D6 用例三钩子）：mapped 写的 B 转发（s1/s2 回
              bvalid ⇒ master）+ S 侧非 OKAY（SLVERR）透传 + I2 per-master 单 outstanding 门控（同 master
              在途时第二笔 MUST 不转发）
              ⇒ **用户裁决 2026-12-11：分期**（覆盖审计的**建议性**增量面 · 非本 change AC 点名项
              ⇒ 另立独立 work item · 不并入本 change）
           ⑨ **库层缺陷（2026-12-11 · b6.5-① 实测暴露）**：层次化发射对**结构体端口成员的方向**
              判定错 —— `StreamMiniIc` 的回程腿（`SP s0` 里的 `ch_in` 成员：`rdata` / `rvalid` /
              `rlast` / `rresp` / `rid` / `awready` / `wready` / `bvalid` / `bresp` / `bid` / `arready`）
              在层次化产物里被声明成 **output** 端口且**无驱动** ⇒ D 侧读回断 ⇒ `lw` 挂死 ⇒
              SV TB 4 红 ⇒ ⇒ **mini 变体的层次化形态无法登记**（`REGISTERED_HIER` 锚点 3 → 4 待修后）
              ⇒ ⇒ 修法落点 = `src/hierarchy_analysis.cpp` 的 `owner == mod_c` 分支（端口方向判定）
              ⇒ **本批只登记不修**（独立缺陷 · 非本 change 引入）
              ⇒ ⇒ **用户裁决 2026-12-11：分期** —— 本 change 按「**扁平形态闭合 + 层次化显式登记**」
                归档（⇒ A9 记 PARTIAL · 不静默）；层次化形态的修复**另立独立 work item**
                （修法落点 = `src/hierarchy_analysis.cpp` 端口方向判定 · 该文件属**库层核心**
                ⇒ 需独立设计 + 独立审稿 ⇒ 不并入本 change）
           ⑧ 记录（**不**列为缺口）：v7B 只证路由未证数据回读（s3.rdata → m2.rdata）；Δ3 的 7 个未实现
              MMIO 段以 kUart 为代表；多拍 mapped 写（awlen>0）在本线三腿 **结构性不可达**（D 腿 awlen=0、
              I 腿无写、Lite 腿恒 1 拍）
           ⚠️ ⑤–⑦ 由 **2026-12-10 覆盖审计**（用户裁决：先登记 · 后续会话推进）产生 ⇒ 审计表全文见
              `.rddf/reviews/stream-interface-hw-and-soc-2026-12-verify.md` §8 -->
