// @file digit_separator.cpp
// @brief fixture：C++14 **数字分隔符**（撇号）MUST 被当作**数值字面量**的一部分，
//        而**不是**字符字面量的起点。
// 钉住的机制（2026-12-03 · C-D2 g2 实测的**真实** 14≠15 根因）：
//   旧扫描器把撇号一律当字符字面量开引号 ⇒ `{1, 0x1234<sep>5000ull},` 里
//   `{` 在撇号**之前**、`}` 在**之后** ⇒ `}` 被吞 ⇒ brace 深度 +1/行
//   ⇒ 该用例的收尾 `}` 永远等不到 ⇒ **一条 `C` 行都产不出来**。
//   实测：`examples/riscv-mini/tests/test_rv32i_soc_dual_parity.cpp` 的最后一个用例
//   （写回期望表里全是 0x1234<sep>5000ull 这种形态）因此整条消失 ⇒ 14 ≠ 15。
// 期望：
// EXPECT: A=2 S=0 E=1 C=[2]
//
// ⚠️ 本文件是**静态分析 fixture**，**不参与编译**（tests/CMakeLists.txt 用显式源文件
//    列表，无 GLOB_RECURSE）⇒ 语法只需「能被分析器读懂」，无需可编译。
// ⚠️ 本目录的文件 MUST NOT 出现「组件实例化」相关的三个 token
//    （`scripts/verify_rst_n_wiring.sh` 按它们扫 tests/ ⇒ 出现即把本文件
//    收进那条护栏的扫描集 ⇒ 引入未预期的耦合）。该约定由 fixture 自检的 C5 强制。
TEST_CASE("digit separators are code", "[aq]") {
    // 每行的 `{` 在撇号之前、`}` 在撇号之后 —— 旧扫描器的失衡形态
    const unsigned rows[2][2] = {
        {0, 0x1234'5678u},
        {1, 1'000'000u},
    };
    REQUIRE(rows[0][1] == 0x1234'5678u);
    REQUIRE(rows[1][1] == 1'000'000u);
}
