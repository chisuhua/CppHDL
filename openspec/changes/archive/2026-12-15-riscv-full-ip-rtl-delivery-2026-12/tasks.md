# Tasks — riscv-full-ip-rtl-delivery-2026-12

- [x] T1 新增 `examples/riscv-full/tb_rv32i_full_core.cpp`（自发射入口 + 默认 7 条判据）
- [x] T2 新增 `examples/riscv-full/tb_rv32i_full_core.sv`（手写独立 TB · 简化 I 侧 AXI 存储模型）
- [x] T3 CMake：`examples/riscv-full/CMakeLists.txt` 注册 target；`examples/CMakeLists.txt` 加入 `CH_TRACKED_EXAMPLE_TARGETS`
- [x] T4 登记 tsv 两行（target + hier）+ 锚点 18→19 / 4→5
- [x] T5 期望源节 `#riscv-full-rv32i-core` + `_RISCV_FULL_CORE` 117 根 tuple
- [x] T6 文档漂移清理（developer_guide / .rddf-line.yaml / product-lines / README）
- [x] T7 验证（见下方命令块）

```bash
cmake --build build --target tb_rv32i_full_core -j$(nproc)
./build/examples/riscv-full/tb_rv32i_full_core
bash scripts/verify_examples_rtl_sim.sh
bash scripts/verify_hierarchical_rtl.sh
bash scripts/verify_examples_rtl_sim_coverage.sh
```
