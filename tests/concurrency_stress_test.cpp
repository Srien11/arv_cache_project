#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "../src/core/arc_cache.hpp"

struct StressConfig {
  std::size_t capacity = 256;
  int key_space = 4096;
  std::size_t threads = 8;
  std::size_t ops_per_thread = 60000;
  int read_ratio = 70;      // 0~100
  std::size_t batch_size = 1;
};

bool ParseFlagValue(const std::string& arg, const std::string& flag, std::string& out) {
  const std::string prefix = flag + "=";
  if (arg.rfind(prefix, 0) != 0) return false;
  out = arg.substr(prefix.size());
  return true;
}

StressConfig ParseArgs(int argc, char** argv) {
  StressConfig cfg;
  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    std::string val;

    if (ParseFlagValue(arg, "--capacity", val)) cfg.capacity = static_cast<std::size_t>(std::stoull(val));
    if (ParseFlagValue(arg, "--key-space", val)) cfg.key_space = std::stoi(val);
    if (ParseFlagValue(arg, "--threads", val)) cfg.threads = static_cast<std::size_t>(std::stoull(val));
    if (ParseFlagValue(arg, "--ops", val)) cfg.ops_per_thread = static_cast<std::size_t>(std::stoull(val));
    if (ParseFlagValue(arg, "--read-ratio", val)) cfg.read_ratio = std::stoi(val);
    if (ParseFlagValue(arg, "--batch-size", val)) cfg.batch_size = static_cast<std::size_t>(std::stoull(val));
  }

  cfg.capacity = std::max<std::size_t>(1, cfg.capacity);
  cfg.key_space = std::max(1, cfg.key_space);
  cfg.threads = std::max<std::size_t>(1, cfg.threads);
  cfg.ops_per_thread = std::max<std::size_t>(1, cfg.ops_per_thread);
  cfg.read_ratio = std::clamp(cfg.read_ratio, 0, 100);
  cfg.batch_size = std::max<std::size_t>(1, cfg.batch_size);

  return cfg;
}

int main(int argc, char** argv) {
  const StressConfig cfg = ParseArgs(argc, argv);
  ARCCache<int, int> cache(cfg.capacity);

  // 预热
  for (int i = 0; i < static_cast<int>(cfg.capacity); ++i) {
    cache.Put(i, i);
  }

  std::size_t total_gets = 0;
  std::size_t total_hits = 0;
  std::size_t total_puts = 0;

  auto start = std::chrono::steady_clock::now();

  std::vector<std::thread> workers;
  workers.reserve(cfg.threads);

  for (std::size_t t = 0; t < cfg.threads; ++t) {
    workers.emplace_back([&, t]() {
      std::mt19937 rng(static_cast<std::uint32_t>(1234 + t * 97));
      std::uniform_int_distribution<int> op_dist(0, 99);  // <read_ratio: Get
      std::uniform_int_distribution<int> key_dist(0, cfg.key_space - 1);

      // 优化：线程内局部计数，结束后一次性汇总，减少原子竞争
      std::size_t local_gets = 0;
      std::size_t local_hits = 0;
      std::size_t local_puts = 0;

      // 优化：复用批量容器，减少重复分配
      std::vector<int> get_keys;
      std::vector<typename ARCCache<int, int>::GetResult> get_results;
      std::vector<std::pair<int, int>> put_items;
      get_keys.reserve(cfg.batch_size);
      get_results.reserve(cfg.batch_size);
      put_items.reserve(cfg.batch_size);

      std::size_t done = 0;
      while (done < cfg.ops_per_thread) {
        const std::size_t n = std::min(cfg.batch_size, cfg.ops_per_thread - done);
        get_keys.clear();
        put_items.clear();

        for (std::size_t i = 0; i < n; ++i) {
          int key = key_dist(rng);
          int op = op_dist(rng);
          if (op < cfg.read_ratio) {
            get_keys.push_back(key);
          } else {
            put_items.emplace_back(key, key);
          }
        }

        if (!get_keys.empty()) {
          cache.GetBatch(get_keys, get_results);
          local_gets += get_keys.size();

          for (std::size_t i = 0; i < get_results.size(); ++i) {
            if (get_results[i].hit()) {
              local_hits++;
            } else {
              // miss 后回填写入，保持工作负载闭环
              put_items.emplace_back(get_keys[i], get_keys[i]);
            }
          }
        }

        if (!put_items.empty()) {
          cache.PutBatch(put_items);
          local_puts += put_items.size();
        }

        done += n;
      }

      static std::mutex agg_mu;
      std::lock_guard<std::mutex> g(agg_mu);
      total_gets += local_gets;
      total_hits += local_hits;
      total_puts += local_puts;
    });
  }

  for (auto& th : workers) th.join();

  auto end = std::chrono::steady_clock::now();
  double seconds = std::chrono::duration<double>(end - start).count();

  double hit_rate =
      (total_gets == 0) ? 0.0 : static_cast<double>(total_hits) / static_cast<double>(total_gets);
  double qps = static_cast<double>(cfg.threads * cfg.ops_per_thread) / seconds;

  // 基本正确性校验
  assert(cache.size() <= cache.capacity());
  assert(cache.partition_p() <= cache.capacity());
  assert(hit_rate >= 0.0 && hit_rate <= 1.0);

  std::cout << "[stress-config] capacity=" << cfg.capacity << ", key-space=" << cfg.key_space
            << ", threads=" << cfg.threads << ", ops/thread=" << cfg.ops_per_thread
            << ", read-ratio=" << cfg.read_ratio << "%"
            << ", batch-size=" << cfg.batch_size << "\n";

  std::cout << "[stress] gets=" << total_gets << ", puts=" << total_puts
            << ", hits=" << total_hits << ", hit-rate=" << hit_rate << "\n";
  std::cout << "[stress] throughput=" << qps << " ops/s\n";
  std::cout << "[stress] final size=" << cache.size() << ", p=" << cache.partition_p() << "\n";
  std::cout << "[PASS] concurrency_stress_test\n";

  return 0;
}
