## Tasks

- [x] ### Task 1: 抽取共享 DMA boot 程序头（legacy negative control）
- [x] ### Task 2: 扩 `run<Top>()` 支持初值包 + tail 观测
- [x] ### Task 3: J6 —— DMA boot 同程序差分（命中 / 不命中两变体）
      <!-- 变异自证（全部程序侧 / 装载位置）：
           M1 match 变体的比较值 1→2（match 退化为 mismatch）⇒ J6 红（3 断言）⇒ 还原+重建 ⇒ 绿
           M2 BNE imm 8→4（分支落回 SW）⇒ J6 红（3 断言）⇒ 还原+重建 ⇒ 绿
           M3 src_init 误传到 dtcm_init 位置（二级镜像缺失）⇒ J6 红（3 断言）⇒ 还原+重建 ⇒ 绿 -->
- [ ] ### Task 4: 回归 / 锚点 / 文档收口
