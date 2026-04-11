# 性能优化记录

本文档记录项目中已实现的性能优化点，便于回溯和评估。

## 1) 线程安全与锁策略

**位置**：`src/core/arc_cache.hpp`

- 使用 `std::shared_mutex` 保护 ARCCache 内部状态。
- 读统计接口（`size/partition_p/t1_size/t2_size/b1_size/b2_size`）使用共享锁。
- 会修改状态的接口（`Get/Put/GetBatch/PutBatch`）使用独占锁。

**收益**：

- 保证并发安全。
- 在只读统计场景中允许并发读取，减少互斥阻塞。

## 2) 批量 API（降低锁切换开销）

**位置**：`src/core/arc_cache.hpp`

- `GetBatch(const std::vector<Key>& keys)`
- `GetBatch(const std::vector<Key>& keys, std::vector<GetResult>& out_buffer)`
- `PutBatch(const std::vector<std::pair<Key, Value>>& items)`

**收益**：

- 多个请求在一次加锁周期内完成，减少高并发下频繁加解锁开销。
- 对吞吐提升明显，尤其在小对象高频访问场景。

## 3) 缓冲区复用（减少内存分配）

**位置**：`src/core/arc_cache.hpp` 与 `tests/concurrency_stress_test.cpp`

- 提供 `GetBatch(..., out_buffer)`，由调用方复用输出容器。
- 压测程序线程内复用 `get_keys/get_results/put_items` 容器并预留容量。

**收益**：

- 显著降低短生命周期临时对象分配频率。
- 思路等价于 Go 中 `sync.Pool` 的“对象复用”目标（C++中用容器复用实现）。

## 4) 局部统计后汇总（降低原子竞争）

**位置**：`tests/concurrency_stress_test.cpp`

- 压测线程使用局部计数（`local_gets/local_hits/local_puts`）。
- 线程结束后一次性加锁汇总到全局计数。

**收益**：

- 避免每次请求都执行原子加操作。
- 降低伪共享和原子指令开销。

## 5) 批量压测模式

**位置**：`tests/concurrency_stress_test.cpp`

- 新增 `--batch-size` 参数。
- 在压测中按批次调用 `GetBatch/PutBatch`。

**收益**：

- 可量化评估“批量处理”对吞吐与命中率的影响。
- 有助于找到实际部署时更优的批量大小。

## 6) 可配置压测参数

**位置**：`tests/concurrency_stress_test.cpp`

支持参数：

- `--capacity`
- `--key-space`
- `--threads`
- `--ops`
- `--read-ratio`
- `--batch-size`

**收益**：

- 可复现实验；便于在不同硬件/负载下对比性能。

## 7) 可视化基准工具（CSV + SVG + 报告）

**位置**：`tests/visual_benchmark.py`

- 自动批量运行并发压测（遍历 `batch-size`）。
- 自动产出：
  - `benchmark_results.csv`
  - `throughput.svg`
  - `hit_rate.svg`
  - `benchmark_report.md`

**收益**：

- 一次命令得到可对比的图表和结论。
- 方便将性能结果纳入项目文档和版本记录。

## 8) 一键预设（quick/full）

**位置**：`tests/visual_benchmark.py`

- 新增 `--preset quick`：快速出图，适合日常验证。
- 新增 `--preset full`：更重负载，适合基准对比。

**收益**：

- 减少手动拼参数成本。
- 提升基准测试可重复性与团队协作一致性。

## 9) Bug 迭代记录（测试与可视化链路）

**位置**：`tests/integration_arc_test.cpp` 与 `tests/visual_benchmark.py`

- 修复 `assert(...)` 在模板类型断言场景下的宏参数解析问题，避免 `ARCCache<int, int>` 触发 “macro passed 2 arguments” 编译错误。
- 修复基准脚本对科学计数法吞吐输出的解析失败问题，兼容如 `8.87e+06 ops/s` 的格式。
- 优化命中率图展示：采用局部放大坐标轴，并提升标签精度，让接近数值的差异更易读。

**收益**：

- 提高测试代码在不同编译环境下的兼容性。
- 提升可视化基准工具对真实输出格式的适配能力。
- 改善结果展示质量，便于汇报与对比分析。
