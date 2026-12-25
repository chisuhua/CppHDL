# stream-component-library-2026-12 — Design

## 1. Task 1 探针结论（形态 A 可行性）

**结论：形态 A（`__io` 内 `std::array<StreamPorts<T>, N>`）不可行 ⇒ 采用形态 B（模板特化 + 显式平铺成员）。**

- 探针文件：`tests/fixtures/ch_stream_ports/ch_stream_ports_probe.h`（`ch_stream_probe::ProbeMux<2, ch_uint<8>>`）
- 探针用例：`tests/test_ch_stream_mux.cpp` 的 `[ch-stream][probe]` TEST_CASE
- 实测（`./build/tests/test_ch_stream_mux`）：`__io` 内 `std::array<StreamPorts<T>, N>` 的成员端口名全部是
  `top.unnamed_input` / `top.unnamed_output`（`ch_logic_in` / `ch_logic_out` 的默认构造名）⇒ 无 `in0_payload` …
  `in1_ready` 这类平铺具名端口 ⇒ 断言 `has_name(names, "top_in0_payload")` FAIL。
- 原因：端口名来自 `ch_logic_in/out(name)` 构造实参；`std::array` 默认构造元素 ⇒ 无法注入逐索引前缀名。
- 回退形态 B（**公开契约不变**）：`ChStreamMuxPorts<N, T>` 对 `N ∈ {2,3,4,8}` 做**模板特化** + **显式平铺成员**
  （`in0_payload` … `in{N-1}_ready` · `select` · `out_payload` / `out_valid` / `out_ready`），成员名与端口名同名同形。
- 公开支持集 `{2,3,4,8}` 与平铺访问面（`io().ports.in0_payload` …）**不变**。
