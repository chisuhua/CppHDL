# Capability: verilator-hier-input

## MODIFIED Requirements

### Requirement: VerilatorBackend MUST 不把有 driver 的 ch_in 展平为顶层 port

带 driver 的 `inputimpl` 节点（`type_input`）在 Verilog 中 MUST NOT 呈现为顶层 `input` port，而 MUST 声明为内部 `logic` wire；其值由对应的 `assign <name> = <driver_name>;` 语句提供（driver name 走 proxy chain walk，与 `type_output` 同型）。仿真主程序的端口写表与端口访问表 MUST 同步过滤这些 input，否则 `set_input_Vtop` / `get_field_ptr_Vtop` switch case 会引用不存在的 Vtop 字段，verilator 编译失败。

#### Scenario: 顶层 ch_in + ch_module 子输入 + ch_reg + 顶层 ch_out 层次化设计

- **WHEN** fixture 为 `ch_in<ch_uint<32>> a` + `ch_in<ch_bool> b` + `ch::ch_module<SubComp>` + `sub.io().a_in <<= a`（带 driver） + `sub.io().b_in <<= b`（带 driver） + `sub.io().out <<= sub.reg`（reg-driven ch_out）
- **AND** 跑 verilator 仿真
- **THEN** 生成的 Verilog `top.v` 中 `input [31:0] a` 与 `input top_b` **仍存在**（顶层 ch_in 无 driver 保持为 input port），但**子模块输入被降级**：`sub.io().a_in` 不再是顶层 input port 而是 `logic [31:0] sub_io_a_in;`，并 emit `assign sub_io_a_in = a;`（driver 通过 fixture 内部传递）
- **AND** `sub.reg` 的 always_ff @posedge clk 触发后，`sub.io().out`（ch_out 端口）的 Vtop 字段在 `sync_outputs_from_vtop()` 后可被 `data_map_[id]` 读出
- **NOTE**: 这个 invariant 是 verilator-rv32i-pipeline-e2e (2026-10-14) 与 test_axi_lite_verilator_e2e WriteReadReg0 真正缺失的能力，issue #25 的残余症状（"M0.5 dispatch 不传播寄存器"）是被误诊的

#### Scenario: 无 driver 的顶层 ch_in 仍为 input port

- **WHEN** fixture 只有 `ch_in<ch_uint<32>> a`（无内部 driver，靠 testbench `set_input_value` 驱动）
- **THEN** 生成的 Verilog `top.v` 中**存在** `input [31:0] a;`（不 filter），`verilator_backend.cpp::sync_inputs_to_vtop` 正常工作
- **NOTE**: 这与有 driver 的 ch_in 形成对比

#### Scenario: CounterFixture（无 ch_module 嵌套）继续工作

- **WHEN** fixture 为 `ch_reg<ch_uint<32>> reg(0_d); reg->next = reg + 1_d; io().out = reg;`（无任何 ch_module 嵌套）
- **THEN** 修复不引入回归，CounterFiftyCycles / SamplesCounter4Bit50CyclesMod16 仍通过
- **NOTE**: 修复只影响 `ch_module` 嵌套场景的子模块 input；顶层无 driver 的 input 仍为 input port
