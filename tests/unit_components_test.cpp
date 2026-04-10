#include <cassert>
#include <iostream>
#include <string>

#include "../src/ghost/ghost_lists.hpp"
#include "../src/policies/lfu_list.hpp"
#include "../src/policies/lru_list.hpp"

void TestLRUList() {
  LRUList<std::string, int> t1(2);

  assert(t1.add("a", 1));
  assert(t1.add("b", 2));
  assert(t1.size() == 2);

  auto va = t1.get("a");
  assert(va.has_value() && *va == 1);

  // 命中 a 后，b 应该成为牺牲者
  assert(t1.add("c", 3));
  assert(t1.contains("a"));
  assert(!t1.contains("b"));
  assert(t1.contains("c"));

  assert(t1.remove("a"));
  assert(!t1.contains("a"));
  assert(!t1.remove("not-exist"));

  auto victim = t1.popVictim();
  assert(victim.has_value());
  assert(t1.size() == 0);
}

void TestLFUList() {
  LFUList<std::string, int> t2(2);

  assert(t2.add("a", 1));
  assert(t2.add("b", 2));

  // 提高 a 的频次
  auto va = t2.get("a");
  assert(va.has_value() && *va == 1);

  // 插入 c 时应淘汰低频的 b
  assert(t2.add("c", 3));
  assert(t2.contains("a"));
  assert(!t2.contains("b"));
  assert(t2.contains("c"));

  // 更新已存在 key
  assert(t2.add("a", 10));
  auto va2 = t2.get("a");
  assert(va2.has_value() && *va2 == 10);

  assert(t2.remove("c"));
  assert(!t2.contains("c"));
}

template <typename GhostType>
void TestGhostListBehavior() {
  GhostType b(2);

  assert(b.add("k1"));
  assert(b.add("k2"));
  assert(b.size() == 2);

  // get 命中，提升顺序
  assert(b.get("k1"));

  // 再加入会淘汰最旧（k2）
  assert(b.add("k3"));
  assert(b.contains("k1"));
  assert(!b.contains("k2"));
  assert(b.contains("k3"));

  assert(b.remove("k1"));
  assert(!b.contains("k1"));
  assert(!b.remove("none"));

  auto victim = b.popVictim();
  assert(victim.has_value());
}

void TestGhostLists() {
  TestGhostListBehavior<GhostLRU<std::string>>();
  TestGhostListBehavior<GhostLFU<std::string>>();
}

int main() {
  TestLRUList();
  TestLFUList();
  TestGhostLists();

  std::cout << "[PASS] unit_components_test\n";
  return 0;
}
