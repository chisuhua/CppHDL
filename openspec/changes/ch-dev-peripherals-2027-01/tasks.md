## Tasks

- [x] ### Task 1: 共享骨架 `ChDevSlaveCore` + cross-view helper
- [x] ### Task 2: `ChMemMappedRegBlock` 内部委托收敛（golden 零回归）
- [x] ### Task 3: `ChGpio`
- [x] ### Task 4: `ChUart`
- [x] ### Task 5: `ChTimer`
- [x] ### Task 6: `ChPwm`
- [x] ### Task 7: `ChI2c`（路线 A）
- [x] ### Task 8: `ChSpi`
- [x] ### Task 9: 编译期守卫负例 TU + 正例对照 + 端口封闭清单判据
- [x] ### Task 10: 同拍竞争 + 通用机制最小夹具（V5）
- [x] ### Task 11: V9 装配级链路（两条腿）—— IDW≠1 腿 `tests/test_ch_dev_periph_assembly.cpp`（canonical-only）；AXI 腿 `examples/ch-dev/tests/test_periph_assembly_axi.cpp` + `test_periph_assembly_axi` target（V9 两腿载体分离 · ADR-106 dated addendum 2027-01-01）
- [x] ### Task 12: V10 ch-verif 场景（6 IP）+ coverage tsv + CMake + CI EXPECT —— `examples/ch-dev/tests/test_ch_verif_{gpio,uart,timer,pwm,i2c,spi}_scenario.cpp` + 6 target（四件套）· `ch-verif-coverage.tsv` baseline/excluded 行 · `CH4_ANCHOR` 增行 · CI `EXPECT` 增 6 项 · §10.1 dated 注
- [x] ### Task 13: 登记面 / 文档 / 锚点 / CHANGELOG（V7）—— input-port-required-registry 6 行 + V3 单测 rst_n 直驱 · example-only-headers 6 叶头（EXPECTED 71→77）· 字段契约 `core:ch_dev` 6 新行 · ODR 双 TU `test_ch_dev_periph_odr` · include/ch-dev/AGENTS.md/主题文档/CHANGELOG/根 AGENTS 指针 · 锚点同步
