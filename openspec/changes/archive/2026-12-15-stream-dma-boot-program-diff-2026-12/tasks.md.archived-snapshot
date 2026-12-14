## Tasks

- [x] ### Task 1: 抽取共享 DMA boot 程序头（legacy negative control）
      <!-- 实测：抽头后 legacy test_dma_boot 仍 11 断言全绿（store=5 · wb≥7 · line_id=2） -->
- [x] ### Task 2: 扩 `run<Top>()` 支持初值包 + tail 观测
      <!-- 实测：J1–J5 默认参数路径全绿（与改前等价）· 新增 tail_stores/tail_wbs -->
- [x] ### Task 3: J6 —— DMA boot 同程序差分（命中 / 不命中两变体）
      <!-- 实测：J6 25 断言全绿（match 5 / mismatch 4 · 两线逐值相等 · 差恒 1 · wb≥9 · 尾段稳定）
           变异自证（全部程序侧 / 装载位置）：
           M1 match 变体的比较值 1→2（match 退化为 mismatch）⇒ J6 红（3 断言）⇒ 还原+重建 ⇒ 绿
           M2 BNE imm 8→4（分支落回 SW）⇒ J6 红（3 断言）⇒ 还原+重建 ⇒ 绿
           M3 src_init 误传到 dtcm_init 位置（二级镜像缺失）⇒ J6 红（3 断言）⇒ 还原+重建 ⇒ 绿 -->
- [x] ### Task 4: 回归 / 锚点 / 文档收口
      <!-- 实测：ctest -R 'test_dma_boot|test_stream_full_diff' 2/2 PASS ·
           verify_test_counts / verify_example_test_wiring / verify_example_assertion_quality 3/3 PASS ·
           openspec validate = valid（skip_specs）· 无新增 target/测试源 ⇒ 锚点不变。
           ⚠️ 全量 `ctest -L base` 由 P3 verifier 在合并后执行（本 worktree 构建为 BUILD_VERILATOR=OFF，
           不构成本线的全量证据）。 -->
