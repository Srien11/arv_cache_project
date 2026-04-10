#include <iostream>
#include <string>

#include "../src/core/arc_cache.hpp"

int main() {
  ARCCache<std::string, int> cache(3);

  cache.Put("a", 1);
  cache.Put("b", 2);
  cache.Put("c", 3);

  auto r1 = cache.Get("a");
  std::cout << "Get(a) hit: " << (r1.hit() ? "yes" : "no") << "\n";

  cache.Put("d", 4);
  cache.Put("a", 1);  // 可能触发 ghost 命中后的再注入

  std::cout << "T1=" << cache.t1_size() << ", T2=" << cache.t2_size() << "\n";
  std::cout << "B1=" << cache.b1_size() << ", B2=" << cache.b2_size() << "\n";
  std::cout << "p=" << cache.partition_p() << "\n";

  return 0;
}
