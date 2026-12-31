## Tasks

> **本 change 已实施**（2026-12-30/31 · builder）⇒ 全部 task 已勾选；每个 task 附**落地载体**与**判据**。
> 判据与 `.rddf/improvements/ch-verif-dev-cache-scenarios-2026-12.md` 的 AC-1..AC-8 对应。

- [x] ### Task 1: ch-dev 器件真值表（测试侧 · 激励与期望同源 + `id` 编译期守卫）
  - 载体：`examples/ch-dev/tests/ch_verif_dev_device_truth_table.h`（`Row` 表 7 行 RAM + 9 行 RegBlock）
  - 判据：AC-2 / AC-3 / E-2（`static_assert(ids_fit(rows, kIDW))` ×2）
- [x] ### Task 2: ch-dev 场景（RAM：整字写→读回 · 字节道部分写→读回 · 窗口外读/窄读/窗口外写）
  - 载体：`examples/ch-dev/tests/test_ch_verif_dev_scenario.cpp`（`RamT` 的 `DUAL_BACKEND_TEST_PAIR`）
  - 判据：AC-1 / AC-4 / E-1
- [x] ### Task 3: ch-dev 场景（写提交观测：脉冲仅合法写产生）
  - 载体：同文件 `RamWrObsSpy`（逐拍采样 `wr_obs_valid`）+ 期望步（脉冲数 == 2 · 地址/数据序列）
  - 判据：AC-4 / E-3（cache 侧同型：新增 `DownWriteSpy`）
- [x] ### Task 4: ch-dev 场景（RegBlock：RW 读回 · RO 写不改值 · 副作用两次累计 · `wstrb=0` 不触发）
  - 载体：同文件 `RegT` 的 `DUAL_BACKEND_TEST_PAIR` + 真值表新增两行
  - 判据：AC-4
- [x] ### Task 5: ch-cache 场景（冷 miss 4 笔 · 温命中 0 笔 · 写穿下游 1 笔 · 字节道部分写 · 窗口外旁路）
  - 载体：`examples/ch-cache/tests/test_ch_verif_cache_scenario.cpp`（`DownReadSpy` + `DownWriteSpy`）
  - 判据：AC-1 / AC-2 / AC-4 / E-3 / E-4
- [x] ### Task 6: 两个 examples 目录的 CMake 注册（`add_executable` 与源**同行** + 四件套）
  - 载体：`examples/ch-dev/CMakeLists.txt` · `examples/ch-cache/CMakeLists.txt` · `examples/CMakeLists.txt`
  - 判据：AC-1（`LABELS "base;verilator_e2e"` + `RESOURCE_LOCK "verilator_backend"` + PATH env + `TIMEOUT 600`）
- [x] ### Task 7: 非产品线归属登记 + 派生物登记面刷新
  - 载体：`examples/.non-product-lines` · `.rddf/checks/product-lines.md`（由 `scripts/gen_product_lines.py` 生成）
  - 判据：AC-6
- [x] ### Task 8: 五个计数锚点 + 非锚点快照表刷新（只原地改数字）
  - 载体：根 `AGENTS.md`（`CTEST_TOTAL` lib 403→405 · `VERILATOR_E2E_TOTAL` lib 102→104 · `DUAL_BACKEND_PARITY_TOTAL` riscv-mini 89→91 · `DUAL_BACKEND_PARITY_PAIRS` 478→481 · `EXAMPLES_TEST_SOURCES` +`ch-dev=1` +`ch-cache=1` · 快照 `non-perf` 396→410 · `tests/test_*.cpp` 202→206）
  - 判据：AC-6（`verify_test_counts.sh` 逐项一致）
- [x] ### Task 9: 期望白名单护栏判据 ④（扫描面逃逸防线 · 依赖触发 · 零误杀）
  - 载体：`scripts/verify_ch_verif_oracle_whitelist.sh`（① 递归为 `tests/**/test_ch_verif_*.cpp` · 判据 ④ 依赖触发 · 豁免 ≠ 免检 · `--self-test` 增 3 例）
  - 判据：AC-5
- [x] ### Task 10: C4 断言数锚点 + 运行预算登记
  - 载体：`scripts/verify_example_assertion_quality.sh`（17 / 40）· `.rddf/checks/runtime-budget-registry.tsv`（2 条）
  - 判据：AC-6
- [x] ### Task 11: CI 双后端证据步改逐 target 核验
  - 载体：`.github/workflows/ci.yml`（手钉 marker 下界表 dev=2 / cache=1 + `-V` + 清单完整性 + 大小写不敏感的 5 个 WARN-skip 文案）
  - 判据：AC-7
- [x] ### Task 12: 全护栏复跑 + 验收报告落盘
  - 载体：`.rddf/reviews/ch-verif-dev-cache-scenarios-2026-12-verify.md`
  - 判据：AC-6 / AC-8

### 验证命令

```bash
ctest --test-dir build -R "test_ch_verif_(dev|cache)_scenario" --output-on-failure
```

```bash
bash scripts/verify_ch_verif_oracle_whitelist.sh --self-test
```

```bash
bash scripts/verify_example_assertion_quality.sh
```

```bash
bash scripts/verify_product_lines.sh
```

```bash
bash scripts/verify_test_counts.sh
```

```bash
bash scripts/verify_example_test_wiring.sh
```
