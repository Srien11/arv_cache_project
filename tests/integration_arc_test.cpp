#include <cassert>
#include <cstddef>
#include <iostream>
#include <random>
#include <vector>

#include "../src/core/arc_cache.hpp"

struct Stats {
  std::size_t requests{0};
  std::size_t hits{0};

  double hitRate() const {
    if (requests == 0) return 0.0;
    return static_cast<double>(hits) / static_cast<double>(requests);
  }
};

Stats RunWorkload(ARCCache<int, int>& cache, const std::vector<int>& keys) {
  Stats s;
  for (int key : keys) {
    auto r = cache.Get(key);
    s.requests++;
    if (r.hit()) {
      s.hits++;
    } else {
      cache.Put(key, key);
    }
  }
  return s;
}

std::vector<int> GenerateRandomUniform(std::size_t n, int key_space, std::uint32_t seed) {
  std::mt19937 rng(seed);
  std::uniform_int_distribution<int> dist(0, key_space - 1);

  std::vector<int> out;
  out.reserve(n);
  for (std::size_t i = 0; i < n; ++i) out.push_back(dist(rng));
  return out;
}

std::vector<int> GenerateHotspot(std::size_t n, int hot_set, int key_space, double hot_ratio,
                                 std::uint32_t seed) {
  std::mt19937 rng(seed);
  std::uniform_real_distribution<double> pick(0.0, 1.0);
  std::uniform_int_distribution<int> hot_dist(0, hot_set - 1);
  std::uniform_int_distribution<int> cold_dist(hot_set, key_space - 1);

  std::vector<int> out;
  out.reserve(n);
  for (std::size_t i = 0; i < n; ++i) {
    if (pick(rng) < hot_ratio) {
      out.push_back(hot_dist(rng));
    } else {
      out.push_back(cold_dist(rng));
    }
  }
  return out;
}

std::vector<int> GenerateScan(std::size_t rounds, int key_space) {
  std::vector<int> out;
  out.reserve(rounds * static_cast<std::size_t>(key_space));
  for (std::size_t r = 0; r < rounds; ++r) {
    for (int k = 0; k < key_space; ++k) out.push_back(k);
  }
  return out;
}

void TestAdaptivePointerP() {
  ARCCache<int, int> cache(2);

  cache.Put(1, 1);
  cache.Put(2, 2);
  cache.Get(1);      // 1: T1 -> T2
  cache.Put(3, 3);   // 2: T1 victim -> B1

  auto g2 = cache.Get(2);
  assert((g2.state == ARCCache<int, int>::AccessState::kGhostHitB1));

  std::size_t before = cache.partition_p();
  cache.Put(2, 2);  // B1 hit -> p 增大，同时可能把 T2 victim 放到 B2
  std::size_t increased = cache.partition_p();
  assert(increased > before);

  auto g1 = cache.Get(1);
  assert((g1.state == ARCCache<int, int>::AccessState::kGhostHitB2));

  cache.Put(1, 1);  // B2 hit -> p 减小
  std::size_t decreased = cache.partition_p();
  assert(decreased < increased);
}

void TestWorkloadHitRates() {
  constexpr std::size_t cache_cap = 64;
  constexpr std::size_t n = 20000;

  // 全随机
  {
    ARCCache<int, int> cache(cache_cap);
    auto keys = GenerateRandomUniform(n, 1024, 7);
    auto st = RunWorkload(cache, keys);
    std::cout << "[random] hit-rate=" << st.hitRate() << "\n";
  }

  // 热点访问：应明显高于全随机
  double random_rate = 0.0;
  double hotspot_rate = 0.0;
  double scan_rate = 0.0;

  {
    ARCCache<int, int> cache(cache_cap);
    auto keys = GenerateRandomUniform(n, 1024, 11);
    random_rate = RunWorkload(cache, keys).hitRate();
  }

  {
    ARCCache<int, int> cache(cache_cap);
    auto keys = GenerateHotspot(n, 16, 1024, 0.85, 19);
    hotspot_rate = RunWorkload(cache, keys).hitRate();
  }

  {
    ARCCache<int, int> cache(cache_cap);
    auto keys = GenerateScan(10, 1024);
    scan_rate = RunWorkload(cache, keys).hitRate();
  }

  std::cout << "[compare] random=" << random_rate << ", hotspot=" << hotspot_rate
            << ", scan=" << scan_rate << "\n";

  assert(hotspot_rate > random_rate);
  assert(scan_rate < hotspot_rate);
}

int main() {
  TestAdaptivePointerP();
  TestWorkloadHitRates();

  std::cout << "[PASS] integration_arc_test\n";
  return 0;
}
