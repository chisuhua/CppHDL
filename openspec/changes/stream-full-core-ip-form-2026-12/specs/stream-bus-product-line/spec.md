## ADDED Requirements

### Requirement: IP 级第二形态 MUST 以端口面 67/69 与 2 窗表交付且静态边界可判

stream-bus 产品线的 **IP 级第二形态**（`StreamFullCoreTop` · ADR-090）MUST 以原样复用的 `Rv32iFullCoreTop`（117 端口零改动）+ 内部 I/D-TCM + 薄 wrapper `StreamFullCoreIc`（`EngineMS<2,2,...>` · 复用 `FullAdapter` · **无新增适配器类型**）装配，根端口面 MUST 为自有 **67**（23 输入 / 44 输出）· 产物 **69**（+ 框架 2）：`ext_rst`(1) + `prog_we/prog_addr/prog_data`(3 · 写内部 I-TCM · `prog_addr` = **字索引**低 `kTcmAddrWidth` 位、高位截断回绕、优先于 AXI 写) + `obs_*`(11) + `dbg_*`(17) + `axil_*`(19 直通根口不进引擎) + `dma_*`(16 直通根口) · 无 `d_*`/`i_*`/`line_id`/`store_count`/`writeback_count` 根口。窗表 MUST 为 2 窗 `{kItcm→s0, kDtcm→s1}`（逐窗 `static_assert ==` 库层地址表 · `N == EngineMS::kS` · `N<S`/`N>S` 编译反例）；经 m0/m1 到达引擎的表外地址 MUST 引擎 ERR 自应答 DECERR，取指未映射 MUST 按 ADR-071 v1.3 陷入。默认参考 TB MUST 将 `axil_*` 8 输入显式 tie 0 且程序 MUST NOT 访问 MMIO；无 DMA 时 `dma_*` 11 输入 MUST 显式 tie 0。构造参数 MUST 支持可选 `itcm_init`/`dtcm_init` 且各自独立生效；`ext_rst` MUST 单次取反同窗驱动 wrapper 与两个 TCM 从口。交付判据 MUST 为手推期望 + 变异自证（见下条 MODIFIED 的 golden 差分不适用条款）并含三模式激励驱动 + 手写独立 SV TB（`--emit-rtl` / `--emit-rtl --hierarchical` · 无 `--firmware-init`）。

#### Scenario: IP 级第二形态端口面与窗表

- **WHEN** 检查 `StreamFullCoreTop` 根端口声明与 `StreamFullCoreMap`
- **THEN** 端口数 MUST 为自有 67（23 输入 / 44 输出）且无 `d_*`/`i_*`/`line_id`/`store_count`/`writeback_count`
- **AND** 窗表 MUST 为 `{kItcm,kDtcm}` 且 N==S 编译期守卫与 `N<S`/`N>S` 编译反例 MUST 红（专属 token）

#### Scenario: 未映射与静态输入边界

- **WHEN** 经 wrapper 腿访问表外地址或取指落未映射
- **THEN** 读写 MUST 按引擎 ERR 形态返回 DECERR（读 `arlen+1` 拍逐拍 DECERR + 末拍 `rlast` + ID 回显；写末 W 后保持型 B）且总线不挂死
- **AND** 取指未映射 MUST 陷入（`dbg_illegal_reason==2` · `mcause==2` · 稳态 `mepc==mtvec`）且陷阱后取指活性仍推进
- **AND** 参考 TB 中 `axil_*` 8 输入与 `dma_*` 11 输入 MUST 显式 tie 0 且程序无 MMIO 访问

#### Scenario: 手推预期与变异自证

- **WHEN** verifier 按 A6 执行变异自证
- **THEN** 错误窗表/删映射 · D 腿 `arlen` 误 tie · `bready` 误 tie · 从腿 `bid` 误 tie 0 · 删 `dma_*` 根接线 · 删 D 腿 store W 拍 · 复位取反/断开 · `prog_addr` word/byte 错位 · `prog_*` mux 断开 · `dtcm_init` 失效 MUST 各自转红并还原复绿

## MODIFIED Requirements

### Requirement: 交付 MUST 通过 golden 差分回归

stream 线程序 MUST 与 legacy manifest golden 在共享语料上按观测矩阵逐程序一致（写路径带落点证据：总线监视或读回哨兵；`kReserved` 与未实现 MMIO 段自语料排除），期望值 MUST 手推。⚠️ **例外（dated 2026-12-15 · ADR-090）**：**IP 级第二形态**（`StreamFullCoreTop` · 2 窗 `{kItcm,kDtcm}`）无独立可跑孪生（legacy 117 口核零 TCM 且无 stream 装配）⇒ ⇒ golden 差分**不适用**于该形态 ⇒ 其交付判据 MUST 改由**手推期望 + 变异自证**承接（手推端口表 69 + 独立 SV TB 判据 + A6 十条变异），且 MUST NOT 据此把该形态从差分矩阵中静默省略；其余形态（SoC 级第一形态 / mini 级第三形态）MUST 继续按差分回归交付。

#### Scenario: verifier 执行差分

- **WHEN** 差分套件在 manifest 基线上运行
- **THEN** 观测矩阵全部成立且「末次 store W 拍删 ⇒ 红」变异有效
- **AND** IP 级第二形态 MUST 以「手推期望 + 变异自证」证据交付且 MUST NOT 被要求提供不存在的孪生差分
