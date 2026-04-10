#pragma once

#include <cstddef>
#include <optional>
#include <unordered_map>

// 幽灵列表基类：仅保存 Key，不保存 Value（双向链表 + 哈希表，O(1)）
template <typename Key>
class GhostListBase {
 public:
  explicit GhostListBase(std::size_t capacity) : capacity_(capacity) {
    head_ = new Node();
    tail_ = new Node();
    head_->next = tail_;
    tail_->prev = head_;
  }

  virtual ~GhostListBase() {
    clear();
    delete head_;
    delete tail_;
  }

  bool add(const Key& key) {
    if (capacity_ == 0) return false;

    auto it = index_.find(key);
    if (it != index_.end()) {
      moveToFront(it->second);
      return true;
    }

    if (index_.size() >= capacity_) {
      auto victim = popVictim();
      (void)victim;
    }

    Node* node = new Node(key);
    attachAfter(head_, node);
    index_[key] = node;
    return true;
  }

  bool remove(const Key& key) {
    auto it = index_.find(key);
    if (it == index_.end()) return false;

    Node* node = it->second;
    unlink(node);
    index_.erase(it);
    delete node;
    return true;
  }

  // get 仅表示是否命中该 key；命中时按 LRU 语义提升到表头
  bool get(const Key& key) {
    auto it = index_.find(key);
    if (it == index_.end()) return false;

    moveToFront(it->second);
    return true;
  }

  std::optional<Key> popVictim() {
    if (index_.empty()) return std::nullopt;

    Node* victim = tail_->prev;
    Key out = *(victim->key);
    unlink(victim);
    index_.erase(out);
    delete victim;
    return out;
  }

  bool contains(const Key& key) const { return index_.find(key) != index_.end(); }
  std::size_t size() const { return index_.size(); }
  std::size_t capacity() const { return capacity_; }

 protected:
  struct Node {
    std::optional<Key> key;
    Node* prev{nullptr};
    Node* next{nullptr};

    Node() = default;
    explicit Node(const Key& k) : key(k) {}
  };

  void attachAfter(Node* pos, Node* node) {
    node->next = pos->next;
    node->prev = pos;
    pos->next->prev = node;
    pos->next = node;
  }

  void unlink(Node* node) {
    node->prev->next = node->next;
    node->next->prev = node->prev;
    node->prev = nullptr;
    node->next = nullptr;
  }

  void moveToFront(Node* node) {
    unlink(node);
    attachAfter(head_, node);
  }

  void clear() {
    Node* cur = head_->next;
    while (cur != tail_) {
      Node* next = cur->next;
      delete cur;
      cur = next;
    }
    head_->next = tail_;
    tail_->prev = head_;
    index_.clear();
  }

  std::size_t capacity_;
  Node* head_{nullptr};
  Node* tail_{nullptr};
  std::unordered_map<Key, Node*> index_;
};

template <typename Key>
class GhostLRU : public GhostListBase<Key> {
 public:
  using GhostListBase<Key>::GhostListBase;
};

template <typename Key>
class GhostLFU : public GhostListBase<Key> {
 public:
  using GhostListBase<Key>::GhostListBase;
};
