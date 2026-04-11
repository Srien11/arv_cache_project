# `tests/` 目录说明

本目录包含三类测试：

- `unit_components_test.cpp`：单元测试（T1/T2/B1/B2）
- `integration_arc_test.cpp`：集成测试（访问模式 + 命中率 + 自适应行为）
- `concurrency_stress_test.cpp`：并发压力测试（多线程读写 + 吞吐与基础正确性校验）

## 运行方式（CMake）

```bash
cmake -S . -B build
cmake --build build
./build/test_unit_components
./build/test_integration_arc
./build/test_concurrency_stress
```

## 并发压测参数（可配置）

`test_concurrency_stress` 支持命令行参数：

- `--capacity=<N>`：缓存容量（默认 256）
- `--key-space=<N>`：key 空间大小（默认 4096）
- `--threads=<N>`：线程数（默认 8）
- `--ops=<N>`：每线程操作数（默认 60000）
- `--read-ratio=<0~100>`：读取占比（默认 70）
- `--batch-size=<N>`：批量大小（默认 1）

示例：

```bash
./build/test_concurrency_stress --threads=16 --ops=120000 --read-ratio=80 --batch-size=32
```

## 可视化压测（CSV + SVG + Markdown）

脚本：`tests/visual_benchmark.py`

双击运行（无需终端）：

- 项目根目录 `run_visual_quick.bat`

一键预设（推荐先用）：

```bash
python tests/visual_benchmark.py --build-dir build --preset quick
python tests/visual_benchmark.py --build-dir build --preset full
```

自定义模式：

```bash
python tests/visual_benchmark.py --build-dir build --threads 8 --ops 60000 --read-ratio 70 --batch-sizes 1,2,4,8,16,32,64
```

输出目录默认：`tests/benchmark_out/`

- `benchmark_results.csv`
- `throughput.svg`
- `hit_rate.svg`
- `benchmark_report.md`

## 最近一次 Bug 迭代

- 修复 `integration_arc_test.cpp` 中 `assert(...)` 与模板类型组合时的宏参数解析问题。
- 处理方式是为相关断言表达式增加双括号，避免模板参数中的逗号被宏拆分。
- 修复 `visual_benchmark.py` 对科学计数法吞吐输出的解析失败问题。
- 调整命中率图为局部放大坐标轴，并提升标签精度，便于观察细小差异。

> Windows + MSVC 可执行文件名可能为 `test_unit_components.exe`、`test_integration_arc.exe`、`test_concurrency_stress.exe`。
