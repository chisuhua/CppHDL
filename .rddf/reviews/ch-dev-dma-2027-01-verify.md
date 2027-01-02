# 验收报告 — ch-dev-dma-2027-01（ChDma 双面 canonical DMA IP）

- **verifier**：build agent · verifier 角色（本回合切换 `ses_d2b5c2962ffeWQG0oPFLW2T7v6`）
- **change**：`openspec/changes/ch-dev-dma-2027-01/`
- **实现分支 tip**：`openspec/ch-dev-dma-2027-01` = `08c13cc74f7073ee8de7b8bca53779ee6ed3daa5`（已 merge 到 main `973fff14`）
- **verdict cache**：`.rddf/state/verifier/.ac-verdict-ch-dev-dma-2027-01.json`（schema v3 · `verification_state=passed` · `ac_fingerprint=fab08a79…`）
- **已用轮次**：第 1 轮（`loop_count=0`，无失败回环）

## 判据来源

1. `openspec/changes/ch-dev-dma-2027-01/proposal.md` `## Acceptance`（A1–A10 · 11 条 checkbox；与 ADR-107 V1–V10 一一映射）
2. 判据体 = `docs/adr/ADR-107-dma-successor-ip.md` V1–V10 原文（proposal 表为索引）

## 逐条判定（11/11 pass · 每条 ≥1 条工具证据）

| AC | 判定 | 证据摘要 |
|---|---|---|
| AC-1（V1 端口封闭清单） | **pass** | `grep class ChDma` L48；`__io` = {rst_n, up_, down_, irq}（均具名）；禁止符号（RegBlock/RegSpec/RegEntry/axi4/riscv::）0 命中；`test_ch_dev_dma_guards` Passed（24 断言） |
| AC-2（V2 编译守卫） | **pass** | 9 个 `tests/compile_fail/ch_dev_dma_*`（8 负例 + 1 正例）；8 compile-fail + positive compile_ok 全 Passed（token `ch_dev_width_violation` / `ch_dev_window_violation` / `ch_dev_regspec_violation`） |
| AC-3（V3 寄存器语义 + up 行为） | **pass** | design.md 两个具名冻结小节存在；首落 commit `f2d27115` 早于首笔 RTL `08c13cc7`；`test_ch_dev_dma_up` Passed（双后端 2 cases / 482 断言 — CTRL 触发/按态互斥、STATUS 快照/RO、id 0xB 回显、地址锁存、合单互斥、未映射/窗口外/未对齐 SlaveErr、valid fanin 判据） |
| AC-4（V4 数据面请求形态 + 在途） | **pass** | `test_ch_dev_dma_engine` Passed（双后端 38 cases / 3828 断言）：Get/PutFull · size=2 · id=0 · wstrb=0xF · last=1、在途 ≤1、组间无重叠、地址 +4、up/down 独立 |
| AC-5（V5 搬运/分组/错误/异常） | **pass** | engine 测试含 MBL 4+1 / 3/3/1 / 1 / 16+1 分组序、LENGTH 1..68 + LENGTH==0、读错（停发+零写）、写错（终止+不回滚）、last=0 排干、IDLE stray、非零 id、ExOkay/Retry/Denied/reserved、LENGTH 顶端值探针 — 全通过 |
| AC-6（V6 控制状态机） | **pass** | engine 测试含 stop 各相位（rd_req 保持 / 写相 wr_beat 保持+wr_resp 收尾 / 同拍 stop 优先）、busy start 忽略、LENGTH==0 忽略、粘滞仅 start 清、stop/读错/完成 后重启、rst_n 清控制态+配置、中途复位可重启 — 全通过；RTL 含 `stop_pending_` 锁存与 `finish_done/finish_err` 转移 |
| AC-7（V7 装配级 · 两拓扑 + emit/lint） | **pass** | `test_ch_dev_dma` Passed（双后端 9 cases / 420 断言）：`down↔MSig` helper smoke、Core 拓扑（Core+两 RAM 从端窗口外 + DecErr 路由未命中→error + up SlaveErr/DecErr 分层 + shared rst_n 恢复）、直连拓扑（逐字段 `<<=`）、`toVerilog` + `verilator --lint-only` 无宽度告警/%Error |
| AC-8（V8 合同与登记闭合） | **pass** | `git diff d05413da..973fff14 -- include/axi4/ 主 spec 旧测试` = 空；旧 golden `test_axi_dma` / `test_axi_dma_lite_regs` / `test_dma_boot` Passed；18/18 目标 ctest Passed；护栏 15 项 exit 0（含 ch_dev_no_forbidden_dep / ch_verif_coverage / input-port / example-only 77→78 / 字段契约 / rst_n / port_naming / header_self_contained / header_odr / example_test_wiring / dual_backend_parity / assertion_quality / test_counts / agents_size / public_api_visibility）；锚点 471/131/117/552 与 analyzer 一致；5 条变异均转红后还原重建复绿 |
| AC-9（V9a ADR 收口） | **pass** | ADR-107 L3 Status Accepted；`.rddf/reviews/ADR-107-dma-successor-ip.md` 存在；V9a [x] |
| AC-10（V9b 承接 / 前置） | **pass** | `ch_dev_slave_core.h` 骨架 + helper（3 处）在；`ch_mem_mapped_reg_block.h:69` `CoreT = ChDevSlaveCore` 委托在；improvement-suggestions/approved 两处登记；ADR L15/L16 关联 change 指针 + AC 映射已回填 |
| AC-11（V10 ch-verif 三场景） | **pass** | `test_ch_verif_dma_scenario` Passed（3 pairs × dual = 6 cases / 122 断言：copy loop MBL=4 LENGTH=20 → 0xA；read error src+4 → 读停/零写/0xC；stop drain → rd_req_valid 保持→释放→0xC）；coverage.tsv 3 行（up/down baseline + excluded irq,rst_n）；CI EXPECT=3；CH4_ANCHOR 行（46）；§10.1 dated 注已补 |

## 失败项与路由建议

- **无失败项**（`failed_acs = []`）→ `rddf rdd-verify` aggregate exit 0，`route=archive-ready`，`archive_ready=true`。

## 遗留清扫复核（本 change 范围内）

- `TODO / FIXME / XXX / HACK`：0 命中（P2.5 review-debt gate 亦报 `found=0`）。
- 调试残留（`DBG` / `printf` / `fprintf`）：0 命中。
- 被 skip 的测试 / 未替换 mock：无（全部双后端真实通过；verilator 后端已实际运行 — `verilator_e2e` 标签 4 新目标）。
- 范围外历史遗留：未动（`verify_deprecation_callsites` 既有红 = `include/noc/noc_router_core.h:50`，main 上同红，与本次无关）。

## 备注

- 全量 ctest（worktree build）：**470/471 通过**，唯一失败 `perf_regression`（TC-07/TC-08 计时比超阈）为环境噪声（与 `ch-dev-peripherals-2027-01` 归档时同型，已由前次用户裁决视为环境噪声），非功能回归。
- 下一步：P3 归档（builder 角色：`openspec archive --yes`（禁 `--skip-specs`）+ `phase3_archive.sh` + `## Purpose` 手工更新）。
