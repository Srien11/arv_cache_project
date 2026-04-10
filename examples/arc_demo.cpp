#include <iostream>
#include <string>
#include <vector>

#include "../src/core/arc_cache.hpp"

int main() {
  ARCCache<std::string, int> cache(4);

  // 写入数据
  cache.Put("A", 100);
  cache.Put("B", 200);
  cache.Put("C", 300);
  cache.Put("D", 400);

  // 读取：命中后会触发 ARC 内部状态迁移
  auto r1 = cache.Get("A");
  std::cout << "Get(A): " << (r1.hit() ? "hit" : "miss") << "\n";

  // 批量请求示例
  std::vector<std::string> keys = {"A", "B", "X", "A", "C", "Y"};
  auto batch = cache.GetBatch(keys);
  for (std::size_t i = 0; i < batch.size(); ++i) {
    if (!batch[i].hit()) {
      cache.Put(keys[i], static_cast<int>(i));
    }
  }

  std::cout << "size=" << cache.size() << ", p=" << cache.partition_p() << "\n";
  std::cout << "T1=" << cache.t1_size() << ", T2=" << cache.t2_size() << ", B1=" << cache.b1_size()
            << ", B2=" << cache.b2_size() << "\n";

  return 0;
}
