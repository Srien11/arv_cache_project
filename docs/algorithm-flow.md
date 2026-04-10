# ARC 算法流程说明

本文档聚焦 `ARCCache` 的内部状态机、替换流程和自适应策略。

## 1. 数据区定义

- `T1`：近期访问区（LRU，保存 key/value）
- `T2`：高频访问区（LFU，保存 key/value）
- `B1`：近期幽灵区（仅 key）
- `B2`：高频幽灵区（仅 key）
- `p`：分区指针，表示 T1 的目标大小（越大越偏向“近期”）

## 2. Get 状态机

输入：`key`

1. 若命中 `T1`：
   - 取值并将条目从 `T1` 提升到 `T2`
   - 返回 `kHitT1 + value`
2. 否则若命中 `T2`：
   - 按 LFU 规则提升频次
   - 返回 `kHitT2 + value`
3. 否则若命中 `B1`：
   - 返回 `kGhostHitB1`（不返回 value）
4. 否则若命中 `B2`：
   - 返回 `kGhostHitB2`
5. 否则：
   - 返回 `kMiss`

## 3. Put 状态机

输入：`key, value`

### A) key 已在活动区

- 命中 `T1`：移动到 `T2` 并更新值。
- 命中 `T2`：更新值并增加频次。

### B) key 命中幽灵区

- 命中 `B1`：
  - 增大 `p`（向近期区倾斜）
  - 执行 `Replace(key)`
  - 从 `B1` 删除该 key，注入 `T2`
- 命中 `B2`：
  - 减小 `p`（向高频区倾斜）
  - 执行 `Replace(key)`
  - 从 `B2` 删除该 key，注入 `T2`

### C) 全新 key

按 ARC 规则清理空间（包括必要时驱逐 `B1/B2` 幽灵项），再插入 `T1`。

## 4. Replace 子过程

`Replace(incoming_key)` 负责决定淘汰来源：

- 当 `T1.size() > p`，或 `incoming_key` 在 `B2` 且 `T1.size() == p` 时：
  - 从 `T1` 淘汰一项到 `B1`
- 否则：
  - 从 `T2` 淘汰一项到 `B2`
  - 若 `T2` 为空则回退到 `T1 -> B1`

## 5. 复杂度

在当前实现中，核心容器操作均基于哈希表 + 双向链表（LFU 使用频次桶），`Get/Put` 的关键路径平均为 O(1)。

## 6. 并发控制

- 使用 `std::shared_mutex` 保护内部状态。
- 会修改状态的 `Get/Put/GetBatch/PutBatch` 使用独占锁。
- 观测类接口（size/p/分区大小）使用共享锁。

## 7. 性能优化要点（已实现）

- 批量接口：`GetBatch/PutBatch`，减少频繁加解锁开销。
- 输出缓冲复用：`GetBatch(..., out_buffer)`，减少临时分配。
- 压测支持 `batch-size`，可评估批量处理收益。

详细见：`docs/performance-optimizations.md`。
