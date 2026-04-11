@echo off
setlocal

cd /d "%~dp0"

if not exist "build\test_concurrency_stress.exe" (
  echo [error] 未找到 build\test_concurrency_stress.exe
  echo 请先编译：
  echo   cl /nologo /std:c++17 /EHsc /O2 /I src tests\concurrency_stress_test.cpp /Fe:build\test_concurrency_stress.exe
  pause
  exit /b 1
)

echo [info] 运行可视化压测（quick）...
python tests\visual_benchmark.py --binary "%CD%\build\test_concurrency_stress.exe" --preset quick
if errorlevel 1 (
  echo [error] 可视化压测执行失败
  pause
  exit /b 1
)

echo [done] 已生成：
echo   tests\benchmark_out\benchmark_results.csv
echo   tests\benchmark_out\throughput.svg
echo   tests\benchmark_out\hit_rate.svg
echo   tests\benchmark_out\benchmark_report.md

echo [info] 正在打开报告与图表...
start "" "tests\benchmark_out\benchmark_report.md"
start "" "tests\benchmark_out\throughput.svg"
start "" "tests\benchmark_out\hit_rate.svg"

pause
