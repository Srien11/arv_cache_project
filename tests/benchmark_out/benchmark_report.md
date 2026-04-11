# 可视化压测报告

- 预设：`quick`
- 参数：capacity=256, key-space=2048, threads=4, ops/thread=20000, read-ratio=70%
- batch-sizes：1,2,4,8,16
- 数据文件：`benchmark_results.csv`
- 吞吐图：`throughput.svg`
- 命中率图：`hit_rate.svg`

## 结论摘要
- 吞吐最优 batch-size：`8`（4134130.00 ops/s）
- 命中率最优 batch-size：`16`（0.1255）

## 明细数据
| batch-size | throughput (ops/s) | hit-rate |
|---:|---:|---:|
| 1 | 3875890.00 | 0.1254 |
| 2 | 4011690.00 | 0.1242 |
| 4 | 3935870.00 | 0.1250 |
| 8 | 4134130.00 | 0.1237 |
| 16 | 4061610.00 | 0.1255 |

## 图表
![throughput](throughput.svg)
![hit-rate](hit_rate.svg)
