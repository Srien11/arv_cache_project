#pragma once

#include <algorithm>
#include <cstddef>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <utility>
#include <vector>

#include "../ghost/ghost_lists.hpp"
#include "../policies/lfu_list.hpp"
#include "../policies/lru_list.hpp"

template <typename Key, typename Value>
class ARCCache {
 public:
  enum class AccessState {
    kHitT1,
    kHitT2,
    kGhostHitB1,
    kGhostHitB2,
    kMiss,
  };

  struct GetResult {
    AccessState state;
    std::optional<Value> value;

    bool hit() const { return value.has_value(); }
  };

  explicit ARCCache(std::size_t capacity)
      : capacity_(capacity),
        p_(0),
        t1_(capacity),
        t2_(capacity),
        b1_(capacity),
        b2_(capacity) {}

  // 统一入口 Get(key)
  // 注意：Get 会触发状态迁移（T1->T2），因此必须使用写锁。
  GetResult Get(const Key& key) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    return GetUnlocked(key);
  }

  // 统一入口 Put(key, value)
  void Put(const Key& key, const Value& value) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    PutUnlocked(key, value);
  }

  // 批量读取：一次加锁处理多个 key，降低高并发下锁竞争与锁切换开销。
  std::vector<GetResult> GetBatch(const std::vector<Key>& keys) {
    std::vector<GetResult> out;
    out.reserve(keys.size());

    std::unique_lock<std::shared_mutex> lock(mutex_);
    for (const auto& key : keys) {
      out.push_back(GetUnlocked(key));
    }
    return out;
  }

  // 批量读取（复用外部缓冲区版本）：减少重复内存分配，等价于 Go 的 sync.Pool 思路。
  void GetBatch(const std::vector<Key>& keys, std::vector<GetResult>& out_buffer) {
    out_buffer.clear();
    out_buffer.reserve(keys.size());

    std::unique_lock<std::shared_mutex> lock(mutex_);
    for (const auto& key : keys) {
      out_buffer.push_back(GetUnlocked(key));
    }
  }

  // 批量写入：一次加锁处理多个 Put。
  void PutBatch(const std::vector<std::pair<Key, Value>>& items) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    for (const auto& kv : items) {
      PutUnlocked(kv.first, kv.second);
    }
  }

  std::size_t size() const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return t1_.size() + t2_.size();
  }

  std::size_t capacity() const { return capacity_; }

  std::size_t partition_p() const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return p_;
  }

  std::size_t t1_size() const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return t1_.size();
  }

  std::size_t t2_size() const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return t2_.size();
  }

  std::size_t b1_size() const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return b1_.size();
  }

  std::size_t b2_size() const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return b2_.size();
  }

 private:
  // 状态机：
  // 1) T1 命中 -> 提升到 T2
  // 2) T2 命中 -> 保持在 T2（提高频次）
  // 3) B1/B2 命中 -> 返回 ghost hit（无值，等待 Put 注入数据）
  // 4) 全未命中 -> miss
  GetResult GetUnlocked(const Key& key) {
    if (auto v = t1_.get(key); v.has_value()) {
      t1_.remove(key);
      t2_.add(key, *v);
      return {AccessState::kHitT1, v};
    }

    if (auto v = t2_.get(key); v.has_value()) {
      return {AccessState::kHitT2, v};
    }

    if (b1_.contains(key)) {
      b1_.get(key);
      return {AccessState::kGhostHitB1, std::nullopt};
    }

    if (b2_.contains(key)) {
      b2_.get(key);
      return {AccessState::kGhostHitB2, std::nullopt};
    }

    return {AccessState::kMiss, std::nullopt};
  }

  // 状态机：
  // A) 命中活动区(T1/T2) -> 更新并提升
  // B) 命中 B1/B2 -> 调整分区指针 p，replace，再注入 T2
  // C) 全新 key -> 按 ARC 规则腾挪 (T1/T2/B1/B2) 后插入 T1
  void PutUnlocked(const Key& key, const Value& value) {
    if (capacity_ == 0) return;

    // A) 活动缓存命中
    if (t1_.contains(key)) {
      t1_.remove(key);
      t2_.add(key, value);
      return;
    }

    if (t2_.contains(key)) {
      t2_.add(key, value);
      return;
    }

    // B1 命中：向近期区(T1)倾斜，p 增大
    if (b1_.contains(key)) {
      std::size_t delta = b1_.size() == 0 ? 1 : std::max<std::size_t>(1, b2_.size() / b1_.size());
      p_ = std::min(capacity_, p_ + delta);
      ReplaceUnlocked(key);
      b1_.remove(key);
      t2_.add(key, value);
      return;
    }

    // B2 命中：向高频区(T2)倾斜，p 减小
    if (b2_.contains(key)) {
      std::size_t delta = b2_.size() == 0 ? 1 : std::max<std::size_t>(1, b1_.size() / b2_.size());
      p_ = (delta > p_) ? 0 : (p_ - delta);
      ReplaceUnlocked(key);
      b2_.remove(key);
      t2_.add(key, value);
      return;
    }

    // C) 全新 key
    const std::size_t l1 = t1_.size() + b1_.size();
    if (l1 == capacity_) {
      if (t1_.size() < capacity_) {
        b1_.popVictim();
        ReplaceUnlocked(key);
      } else {
        auto victim = t1_.popVictim();
        if (victim.has_value()) b1_.add(victim->first);
      }
    } else if (l1 < capacity_) {
      const std::size_t total = t1_.size() + t2_.size() + b1_.size() + b2_.size();
      if (total >= capacity_) {
        if (total >= 2 * capacity_) {
          b2_.popVictim();
        }
        ReplaceUnlocked(key);
      }
    }

    t1_.add(key, value);
  }

  // ARC replace 子过程（O(1)）
  // 条件成立时从 T1 淘汰到 B1；否则从 T2 淘汰到 B2。
  void ReplaceUnlocked(const Key& incoming_key) {
    const bool from_t1 =
        (t1_.size() > p_) || (b2_.contains(incoming_key) && t1_.size() == p_ && t1_.size() > 0);

    if (from_t1) {
      auto victim = t1_.popVictim();
      if (victim.has_value()) b1_.add(victim->first);
      return;
    }

    auto victim = t2_.popVictim();
    if (victim.has_value()) {
      b2_.add(victim->first);
    } else {
      auto fallback = t1_.popVictim();
      if (fallback.has_value()) b1_.add(fallback->first);
    }
  }

  const std::size_t capacity_;
  std::size_t p_;  // T1 目标大小（分区指针）

  LRUList<Key, Value> t1_;
  LFUList<Key, Value> t2_;
  GhostLRU<Key> b1_;
  GhostLFU<Key> b2_;

  mutable std::shared_mutex mutex_;
};
