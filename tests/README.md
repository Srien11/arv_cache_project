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

> Windows + MSVC 可执行文件名可能为 `test_unit_components.exe`、`test_integration_arc.exe`、`test_concurrency_stress.exe`。
