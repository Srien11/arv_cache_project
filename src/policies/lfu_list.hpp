#pragma once

#include <cstddef>
#include <optional>
#include <unordered_map>
#include <utility>

// T2: LFU list (O(1) 版本, 频次桶 + 双向链表 + 哈希表)
template <typename Key, typename Value>
class LFUList {
 public:
  explicit LFUList(std::size_t capacity) : capacity_(capacity) {
    bucket_head_ = new FreqBucket(0);
    bucket_tail_ = new FreqBucket(0);
    bucket_head_->next = bucket_tail_;
    bucket_tail_->prev = bucket_head_;
  }

  ~LFUList() {
    clear();
    delete bucket_head_;
    delete bucket_tail_;
  }

  bool add(const Key& key, const Value& value) {
    if (capacity_ == 0) return false;

    auto it = index_.find(key);
    if (it != index_.end()) {
      Node* node = it->second;
      node->value = value;
      touch(node);
      return true;
    }

    if (index_.size() >= capacity_) {
      auto victim = popVictim();
      (void)victim;
    }

    FreqBucket* bucket1 = getOrCreateFreq1Bucket();
    Node* node = new Node(key, value);
    node->freq = 1;
    addNodeToBucketFront(bucket1, node);
    index_[key] = node;
    min_freq_ = 1;
    return true;
  }

  bool remove(const Key& key) {
    auto it = index_.find(key);
    if (it == index_.end()) return false;

    Node* node = it->second;
    FreqBucket* b = node->bucket;
    int old_freq = node->freq;

    removeNodeFromBucket(node);
    index_.erase(it);
    delete node;

    if (isBucketEmpty(b)) {
      removeBucket(b);
      if (min_freq_ == old_freq) min_freq_ = firstRealBucketFreqOrZero();
    }
    return true;
  }

  std::optional<Value> get(const Key& key) {
    auto it = index_.find(key);
    if (it == index_.end()) return std::nullopt;

    Node* node = it->second;
    Value out = *(node->value);
    touch(node);
    return out;
  }

  std::optional<std::pair<Key, Value>> popVictim() {
    auto it = bucket_index_.find(min_freq_);
    if (it == bucket_index_.end()) return std::nullopt;

    FreqBucket* b = it->second;
    Node* victim = b->tail->prev;
    std::pair<Key, Value> out{*(victim->key), *(victim->value)};

    removeNodeFromBucket(victim);
    index_.erase(out.first);
    delete victim;

    if (isBucketEmpty(b)) {
      removeBucket(b);
      min_freq_ = firstRealBucketFreqOrZero();
    }
    return out;
  }

  bool contains(const Key& key) const { return index_.find(key) != index_.end(); }
  std::size_t size() const { return index_.size(); }
  std::size_t capacity() const { return capacity_; }

 private:
  struct FreqBucket;

  struct Node {
    std::optional<Key> key;
    std::optional<Value> value;
    int freq{1};
    Node* prev{nullptr};
    Node* next{nullptr};
    FreqBucket* bucket{nullptr};

    Node() = default;
    Node(const Key& k, const Value& v) : key(k), value(v) {}
  };

  struct FreqBucket {
    int freq;
    FreqBucket* prev{nullptr};
    FreqBucket* next{nullptr};
    Node* head{nullptr};
    Node* tail{nullptr};

    explicit FreqBucket(int f) : freq(f) {
      head = new Node();
      tail = new Node();
      head->next = tail;
      tail->prev = head;
    }

    ~FreqBucket() {
      delete head;
      delete tail;
    }
  };

  void addNodeToBucketFront(FreqBucket* b, Node* node) {
    node->bucket = b;
    node->next = b->head->next;
    node->prev = b->head;
    b->head->next->prev = node;
    b->head->next = node;
  }

  void removeNodeFromBucket(Node* node) {
    node->prev->next = node->next;
    node->next->prev = node->prev;
    node->prev = nullptr;
    node->next = nullptr;
    node->bucket = nullptr;
  }

  bool isBucketEmpty(FreqBucket* b) const { return b->head->next == b->tail; }

  void insertBucketAfter(FreqBucket* pos, FreqBucket* b) {
    b->next = pos->next;
    b->prev = pos;
    pos->next->prev = b;
    pos->next = b;
    bucket_index_[b->freq] = b;
  }

  void removeBucket(FreqBucket* b) {
    b->prev->next = b->next;
    b->next->prev = b->prev;
    bucket_index_.erase(b->freq);
    delete b;
  }

  FreqBucket* getOrCreateFreq1Bucket() {
    auto it = bucket_index_.find(1);
    if (it != bucket_index_.end()) return it->second;

    FreqBucket* b = new FreqBucket(1);
    insertBucketAfter(bucket_head_, b);
    return b;
  }

  int firstRealBucketFreqOrZero() const {
    if (bucket_head_->next == bucket_tail_) return 0;
    return bucket_head_->next->freq;
  }

  void touch(Node* node) {
    FreqBucket* old_bucket = node->bucket;
    int old_freq = node->freq;
    int new_freq = old_freq + 1;

    removeNodeFromBucket(node);

    FreqBucket* target = nullptr;
    if (old_bucket->next != bucket_tail_ && old_bucket->next->freq == new_freq) {
      target = old_bucket->next;
    } else {
      target = new FreqBucket(new_freq);
      insertBucketAfter(old_bucket, target);
    }

    node->freq = new_freq;
    addNodeToBucketFront(target, node);

    if (isBucketEmpty(old_bucket)) {
      bool was_min = (min_freq_ == old_freq);
      removeBucket(old_bucket);
      if (was_min) min_freq_ = new_freq;
    }
  }

  void clear() {
    for (auto& kv : index_) delete kv.second;
    index_.clear();

    FreqBucket* cur = bucket_head_->next;
    while (cur != bucket_tail_) {
      FreqBucket* next = cur->next;
      delete cur;
      cur = next;
    }

    bucket_head_->next = bucket_tail_;
    bucket_tail_->prev = bucket_head_;
    bucket_index_.clear();
    min_freq_ = 0;
  }

  std::size_t capacity_;
  int min_freq_{0};

  FreqBucket* bucket_head_{nullptr};
  FreqBucket* bucket_tail_{nullptr};

  std::unordered_map<Key, Node*> index_;
  std::unordered_map<int, FreqBucket*> bucket_index_;
};
