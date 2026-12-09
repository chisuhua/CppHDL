## ADDED Requirements

### Requirement: stream 装配 MUST 走薄 wrapper 端口面

产品线装配 `EngineMS` 时，每个 M/S 腿 MUST 经 `FullAdapter`/`LiteAdapter` 归一，端口结构体 MUST 位于宿主 `__io`（文本护栏可见），`EngineMS::build` MUST 显式传入 rst_n

#### Scenario: 装配产品 TU 构建

- **WHEN** 产品 wrapper 完成装配
- **THEN** 端口面在 `__io` 反射可见且 build 携带 rst_n（复位面与 slave 同窗）

### Requirement: 地址表 MUST 满足 N==S 编译期不变量

stream 窗口表实例化处 MUST `static_assert(FullWindowDesc<Map>::N == EngineMS::kS)`，N 从表派生、S 从引擎编译期常量派生（第二真相被禁）

#### Scenario: 装配 TU 编译

- **WHEN** 窗口数与从口数不等
- **THEN** 编译失败（`N<S` 与 `N>S` 反例必红）

### Requirement: 未映射访问 MUST 由引擎自应答 DECERR 且系统不挂死

stream SoC MUST 对 `0xF000_0000`、未实现 MMIO 段与一切表外地址自应答：写侧末 W 被收后产生保持型 B（`bresp=DECERR`）；读侧返回 `arlen+1` 拍、每拍 DECERR、末拍 `rlast=1`、ID 回显

#### Scenario: master 发起表外读写

- **WHEN** 访问落在未映射段
- **THEN** 总线按上述形态应答且 master 不挂死；取指落未映射 ⇒ 按 ADR-071 v1.3 陷入（`mcause=2` · PC→mtvec）

### Requirement: 交付 MUST 通过 golden 差分回归

stream 线程序 MUST 与 legacy manifest golden 在共享语料上按观测矩阵逐程序一致（写路径带落点证据：总线监视或读回哨兵；`kReserved` 与未实现 MMIO 段自语料排除），期望值 MUST 手推

#### Scenario: verifier 执行差分

- **WHEN** 差分套件在 manifest 基线上运行
- **THEN** 观测矩阵全部成立且「末次 store W 拍删 ⇒ 红」变异有效

### Requirement: FullAdapter MUST 按逐字段契约转接

IP 的 len/size/burst/ID 类输出 MUST 转接（不得 tie），IP 缺失字段 MUST 按表 tie（D 腿 `bready=1` 同时保 mapped 与 ERR 两路；`awid/arid/wid/prot=0`）；可选字段 MUST 以 `if constexpr (requires)` 守卫适配异构腿

#### Scenario: 适配器实现与判据

- **WHEN** tie/转接任一字段被故意改错
- **THEN** 对应行为反例转红

