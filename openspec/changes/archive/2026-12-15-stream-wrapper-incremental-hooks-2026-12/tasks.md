## Tasks

- [x] ### Task 1: D6 —— 封装三钩子判据（B 回传 / SLVERR / per-leg）
      <!-- 实测：D6 = 1 TEST_CASE / 3 SECTION / 19 断言全绿；全文件 9 TEST_CASE / 114 断言全绿。
           判据形态（手推）：
           ① B 回传：mapped 写（kDtcm→s1）· bready=0 期间 m0.bvalid=1 + bid=7 回显 · B 握手后清
           ② SLVERR 透传：写 bresp=2 / 读 4 beat 每拍 rresp=2（仅末拍 rlast）⇒ master 侧逐值 2
           ③ per-leg：第一笔在途时第二笔（同腿 m0 · 另一空闲从口 s0）⇒ m0.awready=0 + s0.awvalid=0；
              B 握手后第二笔才转发（s0.awvalid=1） -->
- [x] ### Task 2: 变异自证 #3 + 回归 / 锚点 / 文档收口
      <!-- 变异自证（引擎层 · 临时改后还原重建）：
           M1 B 平面 m[i]->bvalid 恒 0 ⇒ D6 红（3 断言）⇒ 还原+重建 ⇒ 绿
           M2 bresp/rresp 吞成 OKAY(0) ⇒ D6 红（2 断言）⇒ 还原+重建 ⇒ 绿
           M3 删 AW req 的 act[i]==false 门控 ⇒ D6 红（4 断言）⇒ 还原+重建 ⇒ 绿
           实测：ctest -R test_stream_full_decerr 1/1 PASS（76s）·
           verify_test_counts / verify_example_assertion_quality PASS ·
           engine 头还原后 `git diff include/axi4/stream_interconnect_s6.h` 为空。
           ⚠️ 全量 `ctest -L base` 由 P3 verifier 在合并后执行。 -->
