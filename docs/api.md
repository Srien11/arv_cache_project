# ARC API 文档

本文档描述 `ARCCache` 与四个核心组件的对外接口。

## 1. 核心类：`ARCCache<Key, Value>`

头文件：`src/core/arc_cache.hpp`

### 构造函数

- `explicit ARCCache(std::size_t capacity)`
  - `capacity`：缓存总容量。

### 访问状态

- `enum class AccessState`
  - `kHitT1`：命中近期区 T1。
  - `kHitT2`：命中高频区 T2。
  - `kGhostHitB1`：命中幽灵近期区 B1（仅 key，未携带 value）。
  - `kGhostHitB2`：命中幽灵高频区 B2。
  - `kMiss`：完全未命中。

### 返回结构

- `struct GetResult`
  - `AccessState state`
  - `std::optional<Value> value`
  - `bool hit() const`

### 主要方法

- `GetResult Get(const Key& key)`
  - 统一读取入口；若命中 T1 会触发提升到 T2。
- `void Put(const Key& key, const Value& value)`
  - 统一写入入口；按 ARC 规则插入与淘汰。
- `std::vector<GetResult> GetBatch(const std::vector<Key>& keys)`
  - 批量读取（内部一次加锁）。
- `void GetBatch(const std::vector<Key>& keys, std::vector<GetResult>& out_buffer)`
  - 批量读取（复用输出缓冲，减少分配）。
- `void PutBatch(const std::vector<std::pair<Key, Value>>& items)`
  - 批量写入。

### 观测方法

- `size()` / `capacity()`
- `partition_p()`
- `t1_size()` / `t2_size()` / `b1_size()` / `b2_size()`

### 并发语义

- 内部使用 `std::shared_mutex`。
- 读统计接口使用共享锁；会引起状态变化的接口使用独占锁。

### 性能相关说明

- 支持批量接口（`GetBatch/PutBatch`），可减少锁切换开销。
- 支持外部缓冲区复用版本 `GetBatch(..., out_buffer)`，减少内存分配。
- 详细优化记录见：`docs/performance-optimizations.md`。

---

## 2. 策略组件

### `LRUList<Key, Value>`（T1）

头文件：`src/policies/lru_list.hpp`

- `add(key, value)`
- `remove(key)`
- `get(key)`
- `popVictim()`
- `contains(key)`, `size()`, `capacity()`

### `LFUList<Key, Value>`（T2）

头文件：`src/policies/lfu_list.hpp`

- `add(key, value)`
- `remove(key)`
- `get(key)`
- `popVictim()`
- `contains(key)`, `size()`, `capacity()`

---

## 3. 幽灵列表组件

头文件：`src/ghost/ghost_lists.hpp`

- `GhostLRU<Key>`（B1）
- `GhostLFU<Key>`（B2）

公共能力：

- `add(key)`
- `remove(key)`
- `get(key)`（命中并提升顺序）
- `popVictim()`
- `contains(key)`, `size()`, `capacity()`

> 幽灵列表仅存储 key，不存 value。
