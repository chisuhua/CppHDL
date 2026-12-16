## Tasks

- [x] ### Task 1 (V1/V2): 核心接口 + FIFO 任意深度/flush
      <!-- `isFree()` / `queue<DEPTH>()`（stream_bundle.h + member_inlines.h）；
           `sync_fifo` 扩 DEPTH + 末尾 flush 入参（fifo.h）；`stream_fifo`/`stream_queue`
           支持任意 DEPTH 与 flush 转发/接口门控；R2/R4 canonical 实参保持。
           判据：tests/chlib/test_stream_gap.cpp（v1/v2 共 8 TEST_CASE）+
           tests/test_stream_gap_dual.cpp pair1（DEPTH=3+flush 双后端）。 -->
- [x] ### Task 2 (V3): Bundle payload 封闭清单
      <!-- `detail::stream_payload_traits` pack/unpack（stream.h）；
           fifo/queue/pipe×3/mux/demux/fork/join/join_combine/arbiter 全支持 Bundle；
           禁 `ch_reg<Bundle>`。判据：test_stream_gap v3（4 TEST_CASE，含 join_combine 异型）
           + test_stream_gap_dual pair6（Bundle fifo 双后端）。
           变异 M4：unpack→全 0 位串 ⇒ 4 failed ✓。 -->
- [x] ### Task 3 (V4): 仲裁单引擎 + 策略×锁矩阵
      <!-- `stream_arbiter_engine`（higher_first/lower_first/round_robin/sequential_order
           × no_lock/transaction_lock）；旧三仲裁器薄封装；round_robin last_grant 仅
           out.fire 推进（M3 变异自证：2 failed）；sequential_order 头阻塞/回绕；
           非法组合 static_assert。判据：test_stream_gap v4（4 TEST_CASE）+
           test_stream_gap_dual pair2（sequentialOrder 双后端）+ 既有 arbiter dual 回归。 -->
- [x] ### Task 4 (V5): 异步 fork（D3.6 方程）
      <!-- `stream_fork(..., false)` 按 consumed[i] 方程实现；旧「必须抛异常」用例迁移为
           异步行为用例；同步回归不变。判据：test_stream_gap v5 + test_stream_gap_dual
           pair3（双后端 6 拍表）；M6 变异（去 in.fire 清 consumed）⇒ 1 failed ✓。 -->
- [x] ### Task 5 (V6/V7): Safe-select 路由 + 事务展长/计数
      <!-- `stream_mux_with_select` / `stream_demux_with_select`（joinSel 全同步握手 + 越界对称）；
           `stream_transaction_extender` / `stream_transaction_counter`（noDelay=false）。
           判据：test_stream_gap v6/v7（4 TEST_CASE）+ test_stream_gap_dual pair4
           （extender 双后端）。 -->
- [x] ### Task 6 (V8/V9/V10): WidthAdapter 选项 + Join 缺陷/combine + s2m skid
      <!-- width adapter order/padding + 大位宽编译期移位（test_stream_gap v8 + dual pair5 +
           编译拒收负例 ×2 CTest）；join ready 门控订正 + join_combine（v9 + v3 判据，
           M2 变异 ✓）；s2m skid（kS2M 表迁移，M1 变异 ✓）；width padding M5 变异 ✓。 -->
- [x] ### Task 7 (V11): 文档/登记/护栏/spec delta/锚点
      <!-- docs/usage_guide/06-spinalhdl-comparison.md 现行 API + 工具清单 + §8.5 Dispatcher
           替代范式；chlib-naming-honesty-registry 28 组件（+10 新 + 5 行订正）；
           stream_ready_ownership R8 扫描全 stream*.h + 新投毒；spec deltas（semantics /
           ready-ownership / arbitration）；Purpose skip_specs 载体 change；
           锚点更新（CTEST 291→295 · VERILATOR 87→88 · PARITY 75→76 · PAIRS 341→347）+
           product-lines.md 重生成。 -->
- [x] ### Task 8 (V12): 边界与共享回归
      <!-- 无 CDC / 无 fragment 组合子 / stream_arbiter_sequence 不存在 / 未改 stream-bus 与
           include/axi4/stream_interconnect* / selector 原语保留。
           回归：ctest -L base + ./run_all_ported_tests.sh + scripts/run_all_samples.sh
           （见验收记录）。 -->
