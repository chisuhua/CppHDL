// @file raw_string.cpp
// @brief fixture：raw string（`R"<delim>( ... )<delim>"`）的**内容**是数据，
//        MUST NOT 参与 brace-matching / 断言计数；但**所在用例**照常计入。
// 钉住的机制（2026-12-03 · C-D2 g2）：
//   旧扫描器只认 `"..."` ⇒ raw string 内容里的裸 `"` / `{` / `}` 会让它**提前收尾**
//   ⇒ 后续字符按普通代码处理 ⇒ brace 深度失衡 ⇒ 该用例的 `C` 行消失。
//   本 fixture 的第二条 raw string 内容里带一个**孤立 `}`**（`tail " } brace`）
//   ⇒ 旧扫描器必定失衡（判别力来源）。
// 期望：
// EXPECT: A=2 S=0 E=1 C=[2]
//
// ⚠️ 本文件是**静态分析 fixture**，**不参与编译**（tests/CMakeLists.txt 用显式源文件
//    列表，无 GLOB_RECURSE）⇒ 语法只需「能被分析器读懂」，无需可编译。
// ⚠️ 本目录的文件 MUST NOT 出现「组件实例化」相关的三个 token
//    （`scripts/verify_rst_n_wiring.sh` 按它们扫 tests/ ⇒ 出现即把本文件
//    收进那条护栏的扫描集 ⇒ 引入未预期的耦合）。该约定由 fixture 自检的 C5 强制。
TEST_CASE("raw string contents are data", "[aq]") {
    const char* a = R"json({"a": {"b": 1}})json";
    const char* b = R"(tail " } brace)";
    REQUIRE(a[0] == '{');
    REQUIRE(b[0] == 't');
}
