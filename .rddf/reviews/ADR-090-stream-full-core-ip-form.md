# ADR-090 审稿记录 —— stream-bus 产品线 IP 级第二形态（`StreamFullCoreTop`）

> 载体 = architect 产出形态契约「ADR 完成的标志」第 5 条（过程日志集中于此，ADR 正文只留指针）。
> 记录日期：2026-12-15 · 角色：architect（build agent 主会话）· 对象：
> `docs/adr/ADR-090-stream-full-core-ip-form.md`（Accepted）+ `docs/architecture/stream-bus-product-line-design.md` §9。

## 1. 审查轮次总表

| 轮 | 审查者 | 结论 | 关键输出 | 处置 |
|---|---|---|---|---|
| oracle-1 | oracle（审查域 = 默认其他审查） | **APPROVE** · 0 BLOCKER | 10 SHOULD_FIX + 3 NIT（端口结构 30 字段 / `FullSlavePorts` 不含 `rst_n`；MMIO 程序访问经 axil 不进引擎、axil 8 输入 tie 0 否则冻结；无 DMA 时 dma 11 输入 tie 0；补 DMA 写/B-ID/根直通/写出落点判据；`--firmware-init` 定案；编译守卫产品化落点；跨 ADR 接缝；差分口径；V7 护栏清单；选项理由；T0 纪律等） | 全部落入 ADR D2/D3/D5/V1–V7 与设计 §9 |
| critic-1 | critic（profile: arch） | **REJECT** · mergeable: no · 1 BLOCKER + 6 SHOULD_FIX + 2 NIT | B1：V1「axil 有 TB 从设备驱动下的行为证据」与 V3「axil 8 输入 tie 0 且程序不含 MMIO 访问」互斥；SF：V5 四模式平凡满足/与设计 §6 冲突、SV TB `prog_*` 字索引、golden manifest 未登记、`rtl-hierarchical-output` 8-module 作用域未澄清、编译守卫需产品表驱动、V3 陷阱期望未钉死；NIT：审稿指针未建、token 全称、反例 `sizeof(Dut)`、§1 dated 限定 | B1 选 (a) 路线闭合；6 SF + NIT 全部修订（见 §2） |
| critic-2 | critic（profile: arch · **继承第 1 轮** · 窄复审仅验 BLOCKER 闭合 + 新 diff） | **APPROVE_WITH_CONDITIONS** · mergeable: yes · 0 BLOCKER · 3 SHOULD_FIX + 2 NIT | 确认 B1 闭合（V1/V3 互斥表述已删，替代配置需显式声明）；新 diff 无新 BLOCKER；SF：设计 §9 残留「四模式产物」、回滚清单漏 manifest/registry/锚点、manifest 登记段位置须落独立小节；NIT：Status 计数订正并转正、补审稿报告 | 3 SF + 2 NIT 全部处置（见 §3）；ADR 转 **Accepted** |

## 2. critic-1 B1 闭合证据（critic-2 复核通过）

- 原 BLOCKER：ADR-090 V1 要求 axil「TB 从设备驱动下的行为证据」，V3 要求「axil 8 输入 tie 0 且程序不含 MMIO 访问」⇒ 互斥。
- 修法（选 (a) 默认配置，**不挂** MMIO 从设备）：
  - V1：axil 按 D2 默认配置判 —— 8 根输入 MUST 显式 tie 0（不得未驱动）、11 根输出在无 MMIO 访问时 MUST 恒不活跃；结构检查 + 发射器 undriven 检查判定；**不要求** TB 从设备驱动下的行为证据；行为证据仅留 obs/dbg 与 dma。
  - V3：静态输入边界写为「本形态参考 TB 默认配置 = 无 MMIO 从设备」；若某判据另挂 AXI-Lite 从设备，须显式声明由从设备驱动 8 输入（不得 tie 0）且固件访问 MMIO；本形态默认参考 TB 不启用该配置。
  - D2：`data_ready`（mini 线命名）改为 `AxilMmioMaster` 等 `axil_awready/wready/arready` 从设备应答，恒 0 ⇒ 流水线永久冻结（不是 DECERR）；设计 §9 同步。
- 复核命令：`grep -n "axil" docs/adr/ADR-090-stream-full-core-ip-form.md`（V1 与 V3 已二选一、无并存互斥表述）。

## 3. critic-2 残留 SHOULD_FIX / NIT 处置（已就地修完，无后续复审需求）

| 条目 | 处置 |
|---|---|
| SF-1 设计 §9「四模式产物」残留 | 已改「三模式产物」（与 ADR D5/V5 一致） |
| SF-2 回滚清单漏本轮落点 | 回滚路径补：`stream-golden-manifest.md` 的 IP 级第二形态小节、`input-port-required-registry` wrapper 行、`CTEST_TOTAL`/`EXAMPLES_TEST_SOURCES` 锚点回退 |
| SF-3 manifest 登记段位置 | D5 明确落**独立小节（如 §7 · 不得插入 §2/§3 差分判定输入）**；设计 §9 同步 |
| NIT-1 Status 计数订正 + 转正 | Status 改 Accepted；第一轮 SHOULD_FIX 计数订正为 6；第 2 轮窄复审记录已写入 |
| NIT-2 审稿指针文件不存在 | 本文件（`.rddf/reviews/ADR-090-stream-full-core-ip-form.md`）已落盘并由 ADR 元数据指针引用 |

## 4. oracle-1 的 10 项 SHOULD_FIX 落点摘要

1. 端口结构：D3 写死 `__io = rst_n + FullMasterPorts ×2 (m0/m1) + FullSlavePorts ×2 (itcm/dtcm)`（各 30 字段）+ 顶层连接表（m0 tie `awid/wid/arid=0`、`bready=1`、`bid/bresp/bvalid/rid` 不接；m1 `wid=0`）。
2. `FullSlavePorts` 不含 `rst_n`：`itcm_/dtcm_` 29 根 AXI → `TcmAxiSlave`；`rst_n` 是 `TcmAxiSlave` 独立端口，由顶层与 `ic.rst_n` 同表达式驱动。
3. MMIO 边界：程序级 MMIO 经核 pre-cache → `axil_*` 根口（不进引擎）⇒ TB tie 0 且程序 MUST NOT 访问 MMIO，否则静默冻结；引擎未映射语义仅针对经 m0/m1 到达的地址；无 DMA 时 dma 11 输入 tie 0。
4. V3 新增：DMA 写路径 + `dma_b_id == dma_aw_id`；wrapper 映射写/读非零 ID 回显；写出落点证据（设计 I6，禁紧邻 store 后 load 读回）；V6 变异补「删 dma 根接线 / TCM bid/rid 误 tie 0 / 删末次 store W 拍」。
5. `--firmware-init` 定案 → critic-1 SF 后定为**三模式**（无 firmware-init）；SV TB `prog_*` 按字索引；C++ 侧覆盖构造初值路径；`prog_addr` 高位截断为已知边界。
6. 编译守卫：**扩展** `scripts/verify_stream_ic_compile_guards.sh` 为产品表驱动双产品，token `stream-full-core-ic-guard-n-lt-s` / `stream-full-core-ic-guard-n-gt-s` + 逐产品 P1/P2 自测；hook CI/guard-reachability 既有入口（不新建）。
7. 跨 ADR 接缝：`Rv32iFullCoreTop` 仍零 TCM（ADR-077 S4c-3a 不动）；本形态为附加 IP 级装配单元，不改判旧核、非 SoC 根（不走 `kind=soc`/D4′）。
8. 差分口径：ADR-088 D5 legacy golden 差分不适用（无独立可跑孪生）；手推 + 变异自证承接。
9. V7 护栏清单补全（`--line riscv-full`/`riscv-mini`、coverage、rst_n wiring、registry、port naming、hier port naming、no_duplicate_rv32i_headers、example_test_wiring）。
10. 选项表理由重写（B 的 117 口无本地从口 / 去掉 dma 是端口取舍不改 ADR-084 核内事实 / M=3 属范围裁定 / d_*i_* 并存属另一形态范围）。
11. 设计 §9 措辞：不含 `AxiDma`/`AxiDmaLiteRegs`/L2/DRAM/MMIO 外设（数据面写通道仍由 dma_* 根口暴露）；`dtcm_init` 是 D-TCM 唯一预装载路径；T0 两条纪律；跨窗 burst 首地址译码已知边界。

## 5. 收口状态

- ADR 完成标志 5 条：① 四要素齐（元数据/选项表 ≥3 行/独立后果章/Verification）；② oracle + critic 双审完成且 critic 第 1 轮 BLOCKER 经第 2 轮窄复审确认闭合；③ Status 已转 **Accepted**；④ 关联 change 以 `backlog: stream-full-core-ip-form-2026-12` 占位（待 planner 立项后回填指针与 AC 映射）；⑤ 审稿报告已落 `.rddf/reviews/ADR-090-stream-full-core-ip-form.md`。
- 遗留：无未闭 BLOCKER。后续 `backlog` 占位与 AC 映射由 planner 立项 / architect 回填（跨角色收口）。
