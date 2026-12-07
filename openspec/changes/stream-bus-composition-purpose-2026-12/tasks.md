# Tasks: `## Purpose` 适用对象段手工补写（skip_specs）

> **配套**：`stream-bus-composition-2026-12`（先落地并归档）
> **性质**：**零 spec 合并**（`skip_specs: true`）⇒ 本 change 的"产出"是归档后的一次手工编辑。

## 1. 立项

- [ ] T1.1 核对 `.openspec.yaml` 带 `skip_specs: true`，且本 change **无** `specs/` 目录。
- [ ] T1.2 `openspec validate stream-bus-composition-purpose-2026-12` 通过。

## 2. 前置（等 change A 归档）

- [ ] T2.1 `stream-bus-composition-2026-12` 已归档（3 条 MODIFIED 已合并进主 spec）。

## 3. 归档与手工补写

- [ ] T3.1 `openspec archive stream-bus-composition-purpose-2026-12 --skip-specs`。
- [ ] T3.2 归档**后**手工编辑主 spec `openspec/specs/axi-interconnect-routing/spec.md` 的
      `## Purpose` 适用对象段：补第 4 个互连组件（通用 stream 路由引擎）+ 端口结构体形态管辖口径。
- [ ] T3.3 复核：`## Requirements` 内的 3 条 MODIFIED **未被本 change 触碰**（逐字与 change A 合并结果一致）。
