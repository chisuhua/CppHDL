# Capability: verilator-reg-init

## MODIFIED Requirements

### Requirement: print_reg 字面量 MUST 按 reg 宽规范化

`src/codegen_verilog.cpp::print_reg()` 在生成复位分支字面量时 MUST 先用 `sdata_type(static_cast<uint64_t>(lit->value()), node->size())` 规范化到 reg 宽，再调用 `get_literal_str()` emit。生成的 Verilog 字面量 MUST 形如 `<reg_width>'h<value>`，不允许 `4'ha` 这类窄宽（< reg 宽）字面量出现在复位分支。

#### Scenario: ch_reg<ch_uint<8>>(10_d) 复位字面量宽度 == 8

- **WHEN** fixture 为 `ch_reg<ch_uint<8>> reg(10_d); reg->next = reg;`
- **AND** 生成 Verilog
- **THEN** 复位分支形如 `reg <= 8'ha;`（宽度 8，与 reg 宽匹配），**不是** `4'ha`

#### Scenario: ch_reg<ch_uint<64>>(0xFFFFFFFFFFFFFFFFULL) 复位字面量宽度 == 64

- **WHEN** fixture 为 `ch_reg<ch_uint<64>> reg(0xFFFFFFFFFFFFFFFFULL);`（边界 max 值）
- **AND** 生成 Verilog
- **THEN** 复位分支形如 `reg <= 64'hffffffffffffffff;`（宽度 64）

#### Scenario: ch_reg<ch_uint<8>>(ch_bool(true)) init 不走 type_lit 路径

- **WHEN** fixture init 为非字面量表达式（如 `ch_bool(true)`）
- **AND** 生成 Verilog
- **THEN** 复位分支回落到 `1'b0`，且产出含 `init_node is not type_lit` 的 `CHWARN` 告警（实现文案：`[print_reg] ch_reg init_node is not type_lit (type=%d, size=%u, name=%s)`）
- **NOTE**: 当前 `regimpl` 的 init_val 只支持 `type_lit`（src/core/node_builder.h:160-200），非 type_lit 路径实际不可达；警告是防御性的。
