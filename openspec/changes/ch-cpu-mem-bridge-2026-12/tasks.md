## Tasks

- [x] ### Task 1: 组件骨架 + 条件端口面 + 编译期守卫
- [x] ### Task 2: 读路径（Get → rd_req → rd_beat → R）+ 映射真值表 + tag 回填
- [x] ### Task 3: 写路径（PutFull / PutPartial）+ DW 从端契约 + `wr_addr` → `wr_beat` 顺序
- [x] ### Task 4: 响应合流仲裁 + `rd_beat.last != 1` 失败形态 + 复位行为
- [x] ### Task 5: `opcode_err` 观测（违例三类 + 空闲不误报）
- [x] ### Task 6: 双后端 parity + 计数锚点
- [x] ### Task 7: 字段契约表登记（`core:ch_cpu` bridge 行）
- [x] ### Task 8: `rst_n` 必需端口登记
- [x] ### Task 9: 文档同步（`include/ch-cpu/AGENTS.md` bridge 段）
- [x] ### Task 10: change-local spec delta（`ch-cpu-mem-bridge` capability）
- [x] ### Task 11: 收口（护栏全绿 + 全量构建 + 零回归）
