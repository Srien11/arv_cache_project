#pragma once

#include <cstddef>
#include <optional>
#include <unordered_map>
#include <utility>

// T1: LRU list (双向链表 + 哈希表)
template <typename Key, typename Value>
class LRUList {
 public:
  explicit LRUList(std::size_t capacity) : capacity_(capacity) {
    head_ = new Node();
    tail_ = new Node();
    head_->next = tail_;
    tail_->prev = head_;
  }

  ~LRUList() {
    clear();
    delete head_;
    delete tail_;
  }

  bool add(const Key& key, const Value& value) {
    if (capacity_ == 0) return false;

    auto it = index_.find(key);
    if (it != index_.end()) {
      Node* node = it->second;
      node->value = value;
      moveToFront(node);
      return true;
    }

    if (index_.size() >= capacity_) {
      auto victim = popVictim();
      (void)victim;
    }

    Node* node = new Node(key, value);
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

  std::optional<Value> get(const Key& key) {
    auto it = index_.find(key);
    if (it == index_.end()) return std::nullopt;

    Node* node = it->second;
    moveToFront(node);
    return node->value;
  }

  std::optional<std::pair<Key, Value>> popVictim() {
    if (index_.empty()) return std::nullopt;

    Node* victim = tail_->prev;
    std::pair<Key, Value> out{*(victim->key), *(victim->value)};
    unlink(victim);
    index_.erase(out.first);
    delete victim;
    return out;
  }

  bool contains(const Key& key) const { return index_.find(key) != index_.end(); }
  std::size_t size() const { return index_.size(); }
  std::size_t capacity() const { return capacity_; }

 private:
  struct Node {
    std::optional<Key> key;
    std::optional<Value> value;
    Node* prev{nullptr};
    Node* next{nullptr};

    Node() = default;
    Node(const Key& k, const Value& v) : key(k), value(v) {}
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
