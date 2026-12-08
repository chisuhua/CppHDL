# fixture：端口结构体形态（ADR-087 D3）

**归属**：change A `stream-bus-composition-2026-12` 的 P1（`T2.1`/`T2.2`）
**用途**：`verify_port_naming.sh` 等文本护栏的 **self-test 样本** + P3 新引擎的**形态参照**
**性质**：**不进构建**（不入 CMake）—— 手工编译验证 + 护栏 self-test 使用

## 形态

```cpp
template <unsigned AW, unsigned DW>
struct LiteMasterPorts {
    ch_in<ch_uint<AW>> awaddr;
    ...
    explicit LiteMasterPorts(const std::string &prefix)
        : awaddr{prefix + "awaddr"}, ... {}
};
using LiteM = LiteMasterPorts<32, 32>;

class StructPortDut : public ch::Component {
    __io(LiteM m0{"m0_"}; LiteM m1{"m1_"};)
    ...
};
```

端口名 = **实例前缀 + 成员名**（`m0_` + `awaddr` ⇒ `m0_awaddr`）。这是 ADR-087 D3.2 义务 3 的
「端口名 = 实例前缀 + 成员名」形态（Spike B2 的落盘参照）。

## 编译 + 注册验证

```bash
cd <repo-root>
/workspace/main/opt/bin/g++-14 -std=c++23 -O1 \
  -I include -I include/core -I include/ast -I include/abstract -I include/utils -I external/inipp \
  -I tests/fixtures/struct_ports \
  tests/fixtures/struct_ports/main.cpp build/libcpphdl.a \
  -L/usr/lib/llvm-18/lib -lLLVM-18 -lpthread -ldl -o /tmp/opencode/struct_fixture
/tmp/opencode/struct_fixture   # 期望：RESULT: PASS（产物端口名 top_m0_awaddr / top_m1_awaddr …）
```

## 护栏识别

`scripts/lib/port_naming.py` 的 `build_struct_index()` + `extract_ports(..., structs, aliases)` 会：
1. 全树索引 `struct Name { ch_in/ch_out … }` 的成员 + `using Alias = Base<...>` 别名；
2. 在 `__io(<Alias> <inst>{"<prefix>"})` 处**展开**成员 ⇒ 端口名 = `prefix + member`、判 `struct-member-ok`。

自证：`scripts/verify_port_naming.sh --self-test` 的 **M5** 用本 fixture 建独立临时 root
（扫到 18 端口；删 struct 定义 ⇒ 回 0 ⇒ 识别依赖索引）。
