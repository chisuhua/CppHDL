## MODIFIED Requirements

### Requirement: hit-path uses aread (combinational read)

The cache **判定读口**（`tag` / `valid`）SHALL use `ch_mem::aread(addr)` (combinational `assign`, 0-cycle) so that the hit/miss decision is available in the same tick as the presented `addr`. This aligns with the `mem-read-timing` capability's `aread emits combinational assign in Verilog` requirement.

**快照口径**（ADR-080 D1/D6 · 不按端口类型一刀切）：hit 判定的**比较操作数** MUST 与该拍呈现的地址来自**同一快照**；**数据读口**（`line`）MAY 用 `sread`（保 BRAM）或 `aread`，但 MUST 与 `lane` 同源。

- I 侧合规形态 = **判定 `aread` + line `sread`**（大阵列仍映射 BRAM）；
- D 侧合规形态 = 判定 `aread` + line `aread`（现状即合规）。

#### Scenario: aread usage in hit detection

- **WHEN** the cache describes the hit-path
- **THEN** tag read SHALL be `tag_mems[way].aread(index)`
- **AND** valid bit read SHALL be `valid_mems[way].aread(index)`
- **AND** LRU read SHALL be `lru_mem.aread(index)`
- **AND** the data (line) read SHALL be `sread` for the I-side (`ICacheSync`) and MAY be `aread` for the D-side (`DCacheSync`) — in both cases the selected lane SHALL come from the **same address snapshot** as the line

#### Scenario: Hit/miss decision is same-tick

- **WHEN** `req=1` and `addr=X` are set as inputs in the same `tick()` input phase
- **THEN** `io().miss` output SHALL reflect whether `addr=X` hit or missed in the same cycle (no 1-cycle lag)
- **AND** on hit, `io().data` SHALL reflect the cached value on the **next** cycle (`ready` = accept at the presenting tick, `data` = `ready` + 1)
- **AND** the comparison operands SHALL NOT mix snapshots from different cycles (adjacent lines with equal `tag` but different `index` MUST NOT produce a false hit)

### Requirement: cache variant selection (Sync default, Async for TCM-style)

The cache subsystem SHALL provide two latency variants for both instruction and data cache, allowing users to select based on integration context. ADR-041 documents the rationale (Fmax, RV32I pipeline pc_lag alignment, industry convention).

#### Scenario: Sync variant (1-cycle sread, default for RV32I L1)

- **WHEN** the cache is instantiated as `ICacheSync` or `DCacheSync` (or legacy alias `ICacheComplete` / `DCacheComplete`)
- **THEN** the hit-path SHALL use `ch_mem::aread(addr)` for the **decision** read (`tag` / `valid`) and `ch_mem::sread` for the **line** read (I-side) ⇒ the line array still maps to BRAM
- **AND** the data latency SHALL be 1 cycle after the accepting tick (`ready` at the presenting tick, `data` at `ready` + 1) ⇒ the RV32I 5-stage pipeline aligns it via `fetch_pc_reg` (ADR-048), **not** by an implicit same-cycle `ready`
- **AND** this variant SHALL be the default (recommended for RV32I L1 imem/dmem)

#### Scenario: Async variant (0-cycle aread, for soft-core TCM)

- **WHEN** the cache is instantiated as `ICacheAsync` or `DCacheAsync`
- **THEN** the hit-path SHALL use `ch_mem::aread(addr)` for tag/data/valid read
- **AND** the hit latency SHALL be 0 cycle (aread is combinational)
- **AND** the Fmax SHALL be lower than Sync (due to longer combinational read path)
- **AND** this variant SHALL be appropriate for soft-core TCM-style designs (low-frequency, latency-critical)
- **AND** this variant SHALL NOT be used for RV32I imem (verilator-e2e-coverage spec §R1 invariant 3 requires imem sread)

#### Scenario: legacy `*_complete` shim alias

- **WHEN** the legacy class name `ICacheComplete` or `DCacheComplete` is used
- **THEN** it SHALL resolve to `ICacheSync` / `DCacheSync` (default) via `using` type alias
- **AND** no behavior change SHALL occur for existing callers

#### Scenario: variant equivalence on identical fill sequence

- **WHEN** the same fill sequence (addr + axi_data + axi_resp_valid=1) is executed on Sync and Async variants
- **THEN** the final cache state (memory contents) SHALL be identical after fill + 1-cycle NOP
- **AND** the test_case `Sync vs Async same fill behavior` in `tests/chlib/test_cache_complete.cpp` SHALL verify this equivalence

### Requirement: `miss` 期间的地址稳定性

地址稳定性要求的覆盖窗 = **`outstanding` 期间**（从请求被接受起、到该请求的数据返回为止；`miss` 采样拍之后的整个填充窗都落在其中）⇒ **调用方 MUST 在 `outstanding` 期间保持 `addr` 不变**。

⚠️ **重定向例外**：`outstanding` 窗内发生 `flush` / `trap` 时，流水线 MUST 重定向 PC ⇒ 该窗内 `addr` 会变 ⇒ 此时调用方 MUST **先撤销/完成**在途请求再改地址（撤销 = 让 `miss` 不复用旧采样），MUST NOT 让 `axi_addr` 与新 `addr` 静默错位。

#### Scenario: 遵守约束

- **WHEN** 调用方在 `outstanding` 期间保持 `addr` 不变
- **THEN** `axi_addr` MUST 等于 `addr & 0xFFFFFFF0`（块地址）
- **AND** MUST 与 `miss` / 接受拍所指的那次请求一致

#### Scenario: 违反约束的后果可观测

- **WHEN** 调用方在 `outstanding` 期间改变 `addr`（且未撤销在途请求）
- **THEN** `axi_addr` MUST 跟随当拍地址
- **AND** MUST 不再等于原请求的块地址 ⇒ 取回的是新块的数据（**该差异 MUST 可被判据观测**）
