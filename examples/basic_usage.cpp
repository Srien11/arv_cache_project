#include <iostream>
#include <string>

#include "../src/policies/lru_list.hpp"
#include "../src/policies/lfu_list.hpp"
#include "../src/ghost/ghost_lists.hpp"

int main() {
  LRUList<std::string, int> t1(2);
  LFUList<std::string, int> t2(2);
  GhostLRU<std::string> b1(2);
  GhostLFU<std::string> b2(2);

  t1.add("a", 1);
  t1.add("b", 2);
  auto v = t1.get("a");

  t2.add("x", 10);
  t2.add("y", 20);
  t2.get("x");

  b1.add("k1");
  b2.add("k2");

  std::cout << "T1 hit a: " << (v.has_value() ? "yes" : "no") << "\n";
  std::cout << "B1 has k1: " << (b1.get("k1") ? "yes" : "no") << "\n";
  return 0;
}
