# ch-stream-component-contract Specification

## Purpose

定义 `include/ch-stream/` 视图层（stream 通用 Component 库 · namespace `ch::ch_stream_component`）的公开契约 —— 把 `chlib::stream_mux` 的行为原样包装为具名端口的 `ch::Component`，供仓外用户用 C++ 组装 HDL 设计。

- **覆盖**：① 端口契约（平铺具名 · `io().ports.<member>`）⇒ ② `select` 宽度与越界语义 ⇒ ③ 路数支持集 `{2,3,4,8}` 与编译期守卫 token ⇒ ④ 零算法与行为委托（唯一行为持有者 `chlib::stream_mux` + 调用面白名单）⇒ ⑤ 依赖边界（正反两张表 + 护栏 `verify_ch_stream_no_forbidden_dep.sh`）。
- **为什么存在**：仓内 stream 组件此前只有函数式 API（`chlib::stream_mux`），没有带 `__io` 具名端口的 Component 形态（ADR-100 D1/D4）；仓外用户要用 `ch_module` 嵌套装配需要稳定端口面。
- **边界**：本 capability **只管** `ChStreamMux<N,T>` 的公开契约与边界；不辖 `chlib` 既有组合子语义，也不辖后续 ch-stream 组件（各自另立 Requirement）。

## Requirements

### Requirement: ChStreamMux 端口契约

`ChStreamMux<N,T>` 的端口 MUST 全部具名且**平铺**（`in{i}_payload` / `in{i}_valid` / `in{i}_ready` · `select` · `out_payload` / `out_valid` / `out_ready`），C++ 访问 MUST 为**同名平铺成员**（`io().<inst>.in0_payload`），MUST NOT 暴露索引形态（`io().<inst>.in[i].payload`）

#### Scenario: 平铺端口名与访问形态

- **WHEN** WHEN 仓外用户组装 `ChStreamMux<4, ch_uint<8>>`
- **THEN** THEN 端口表与产物顶层端口表逐根同名且无 `unnamed_*` 端口

### Requirement: select 宽度与越界语义

`select` MUST 为 `ch_in<ch_uint<compute_idx_width(N)>>`；`select ∉ [0,N)` MUST 导致 `out_valid == 0` 且全部 `in[i]_ready == 0`（既有 `chlib::stream_mux` 语义原样转出，不新增）

#### Scenario: select 越界

- **WHEN** WHEN select 取越界编码
- **THEN** THEN 输出 valid 为 0 且全部输入 ready 为 0

### Requirement: 路数支持集与编译期守卫

路数 MUST 属于 `{2,3,4,8}`；其他值 MUST 在**编译期**被拒且诊断含 token `ch_stream_component_n_violation`

#### Scenario: 路数守卫

- **WHEN** WHEN 以 `N=1` 或 `N=5` 实例化
- **THEN** THEN 编译失败且诊断含 `ch_stream_component_n_violation`

### Requirement: 零算法与行为委托

行为 / 握手 / 时序的唯一持有者 MUST 是 `chlib::stream_mux`；本库 MUST NOT 直接调用 `stream_fork` / `stream_demux` / `stream_arbiter` / `stream_mux_with_select` / `mux<` 等直接算法符号，也 MUST NOT 擅自加 select 锁存（普通 select 的 stall 期稳定性是**调用方义务**）

#### Scenario: 薄适配器与调用面白名单

- **WHEN** WHEN 剥注释后扫描本库对 `chlib` 的行为调用符号
- **THEN** THEN 仅出现 `stream_mux`

### Requirement: 依赖 denylist 与反向禁止

本库 include 闭包 MUST NOT 含 `axi4/` · `interconnect/` · `cpu/` · `ch-cpu/` · `ch-cache/` · `ch-dev/`；且允许集成员 MUST NOT 反向 include 本库（含 `chlib/**`）

#### Scenario: 依赖边界

- **WHEN** WHEN 剥注释后扫描 include 闭包
- **THEN** THEN 命中任一禁止路径即判红
