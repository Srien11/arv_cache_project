# 可视化压测报告

- 预设：`quick`
- 参数：capacity=256, key-space=2048, threads=4, ops/thread=20000, read-ratio=70%
- batch-sizes：1,2,4,8,16
- 数据文件：`benchmark_results.csv`
- 吞吐图：`throughput.svg`
- 命中率图：`hit_rate.svg`

## 结论摘要
- 吞吐最优 batch-size：`8`（4464410.00 ops/s）
- 命中率最优 batch-size：`2`（0.1269）

## 明细数据
| batch-size | throughput (ops/s) | hit-rate |
|---:|---:|---:|
| 1 | 3842590.00 | 0.1257 |
| 2 | 3920680.00 | 0.1269 |
| 4 | 4030410.00 | 0.1258 |
| 8 | 4464410.00 | 0.1241 |
| 16 | 4199120.00 | 0.1261 |

## 图表
![throughput](throughput.svg)
![hit-rate](hit_rate.svg)
