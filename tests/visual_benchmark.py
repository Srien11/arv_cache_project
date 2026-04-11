#!/usr/bin/env python3
"""
可视化基准脚本：批量运行 test_concurrency_stress 并输出 CSV / SVG / Markdown。

用法示例：
  python tests/visual_benchmark.py --build-dir build --preset quick
  python tests/visual_benchmark.py --build-dir build --preset full
  python tests/visual_benchmark.py --build-dir build --threads 8 --ops 60000 --read-ratio 70 --batch-sizes 1,2,4,8,16,32,64
"""

from __future__ import annotations

import argparse
import csv
import re
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Iterable, List


@dataclass
class BenchRow:
    batch_size: int
    throughput_ops: float
    hit_rate: float


@dataclass
class BenchConfig:
    capacity: int
    key_space: int
    threads: int
    ops: int
    read_ratio: int
    batch_sizes: List[int]


def find_binary(build_dir: Path, explicit_binary: str | None) -> Path:
    if explicit_binary:
        p = Path(explicit_binary)
        if p.exists():
            return p
        raise FileNotFoundError(f"指定的可执行文件不存在: {p}")

    candidates = [
        build_dir / "test_concurrency_stress",
        build_dir / "test_concurrency_stress.exe",
        build_dir / "Debug" / "test_concurrency_stress.exe",
        build_dir / "Release" / "test_concurrency_stress.exe",
    ]

    for c in candidates:
        if c.exists():
            return c

    raise FileNotFoundError(
        "未找到 test_concurrency_stress 可执行文件，请先构建，或通过 --binary 指定路径。"
    )


def parse_metrics(output: str) -> tuple[float, float]:
    # 支持普通小数与科学计数法（例如 1.23e+06）
    num = r"[+-]?(?:[0-9]+(?:\.[0-9]+)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?"
    m_hit = re.search(rf"hit-rate=({num})", output)
    m_tp = re.search(rf"throughput=({num})\s+ops/s", output)

    if not m_hit or not m_tp:
        raise ValueError(
            "无法从输出中解析指标，请检查 test_concurrency_stress 的输出格式。\n"
            f"原始输出:\n{output}"
        )

    return float(m_tp.group(1)), float(m_hit.group(1))


def run_one(binary: Path, capacity: int, key_space: int, threads: int, ops: int, read_ratio: int, batch: int) -> BenchRow:
    cmd = [
        str(binary),
        f"--capacity={capacity}",
        f"--key-space={key_space}",
        f"--threads={threads}",
        f"--ops={ops}",
        f"--read-ratio={read_ratio}",
        f"--batch-size={batch}",
    ]

    proc = subprocess.run(cmd, capture_output=True, text=True)
    output = (proc.stdout or "") + ("\n" + proc.stderr if proc.stderr else "")

    if proc.returncode != 0:
        raise RuntimeError(f"命令执行失败: {' '.join(cmd)}\n\n{output}")

    tp, hr = parse_metrics(output)
    return BenchRow(batch_size=batch, throughput_ops=tp, hit_rate=hr)


def write_csv(rows: Iterable[BenchRow], path: Path) -> None:
    with path.open("w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        writer.writerow(["batch_size", "throughput_ops_per_sec", "hit_rate"])
        for r in rows:
            writer.writerow([r.batch_size, f"{r.throughput_ops:.3f}", f"{r.hit_rate:.6f}"])


def svg_bars(
    rows: List[BenchRow],
    metric_name: str,
    title: str,
    value_getter,
    out_path: Path,
    use_zoom_axis: bool = False,
) -> None:
    width = 900
    height = 420
    pad_l, pad_r, pad_t, pad_b = 70, 30, 55, 70
    plot_w = width - pad_l - pad_r
    plot_h = height - pad_t - pad_b

    values = [value_getter(r) for r in rows]
    if not values:
        values = [0.0]

    data_min = min(values)
    data_max = max(values)

    if use_zoom_axis:
        span = max(data_max - data_min, 1e-9)
        pad = max(span * 0.18, 0.0005)
        y_min = max(0.0, data_min - pad)
        y_max = data_max + pad
        value_fmt = "{:.4f}"
        tick_fmt = "{:.4f}"
    else:
        y_min = 0.0
        y_max = max(data_max, 1e-9)
        value_fmt = "{:.2f}"
        tick_fmt = "{:.2f}"

    denom = max(y_max - y_min, 1e-12)

    n = len(rows)
    bar_gap = 14
    bar_w = max(10, (plot_w - bar_gap * (n - 1)) / max(1, n))

    parts: list[str] = []
    parts.append(f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}">')
    parts.append('<style> text{font-family:Segoe UI,Arial,sans-serif;} .title{font-size:20px;font-weight:700;} .axis{font-size:12px;fill:#4b5563;} .bar{fill:#2563eb;} .value{font-size:11px;fill:#0f172a;} </style>')
    parts.append('<rect width="100%" height="100%" fill="#ffffff"/>')

    parts.append(f'<text class="title" x="{pad_l}" y="32">{title}</text>')

    x0, y0 = pad_l, pad_t + plot_h
    parts.append(f'<line x1="{x0}" y1="{y0}" x2="{x0 + plot_w}" y2="{y0}" stroke="#94a3b8"/>')
    parts.append(f'<line x1="{x0}" y1="{pad_t}" x2="{x0}" y2="{y0}" stroke="#94a3b8"/>')

    ticks = 5
    for i in range(ticks + 1):
        ratio = i / ticks
        y = y0 - ratio * plot_h
        val = y_min + (y_max - y_min) * ratio
        parts.append(f'<line x1="{x0}" y1="{y:.2f}" x2="{x0 + plot_w}" y2="{y:.2f}" stroke="#e2e8f0"/>')
        parts.append(f'<text class="axis" x="{x0 - 8}" y="{y + 4:.2f}" text-anchor="end">{tick_fmt.format(val)}</text>')

    x = x0
    for r in rows:
        v = value_getter(r)
        h = ((v - y_min) / denom) * plot_h
        h = max(0.0, min(plot_h, h))
        y = y0 - h
        parts.append(f'<rect class="bar" x="{x:.2f}" y="{y:.2f}" width="{bar_w:.2f}" height="{h:.2f}" rx="4"/>')
        parts.append(f'<text class="axis" x="{x + bar_w/2:.2f}" y="{y0 + 18}" text-anchor="middle">b{r.batch_size}</text>')
        parts.append(f'<text class="value" x="{x + bar_w/2:.2f}" y="{max(pad_t + 12, y - 6):.2f}" text-anchor="middle">{value_fmt.format(v)}</text>')
        x += bar_w + bar_gap

    parts.append(f'<text class="axis" x="{x0 + plot_w/2:.2f}" y="{height - 22}" text-anchor="middle">batch size</text>')
    parts.append(f'<text class="axis" transform="translate(20,{pad_t + plot_h/2:.2f}) rotate(-90)" text-anchor="middle">{metric_name}</text>')
    parts.append('</svg>')

    out_path.write_text("\n".join(parts), encoding="utf-8")


def write_report(rows: List[BenchRow], path: Path, csv_path: Path, svg_tp: Path, svg_hr: Path, cfg: BenchConfig, preset: str) -> None:
    best_tp = max(rows, key=lambda r: r.throughput_ops)
    best_hr = max(rows, key=lambda r: r.hit_rate)

    lines: list[str] = []
    lines.append("# 可视化压测报告\n")
    lines.append(f"- 预设：`{preset}`")
    lines.append(f"- 参数：capacity={cfg.capacity}, key-space={cfg.key_space}, threads={cfg.threads}, ops/thread={cfg.ops}, read-ratio={cfg.read_ratio}%")
    lines.append(f"- batch-sizes：{','.join(str(x) for x in cfg.batch_sizes)}")
    lines.append(f"- 数据文件：`{csv_path.name}`")
    lines.append(f"- 吞吐图：`{svg_tp.name}`")
    lines.append(f"- 命中率图：`{svg_hr.name}`\n")

    lines.append("## 结论摘要")
    lines.append(f"- 吞吐最优 batch-size：`{best_tp.batch_size}`（{best_tp.throughput_ops:.2f} ops/s）")
    lines.append(f"- 命中率最优 batch-size：`{best_hr.batch_size}`（{best_hr.hit_rate:.4f}）\n")

    lines.append("## 明细数据")
    lines.append("| batch-size | throughput (ops/s) | hit-rate |")
    lines.append("|---:|---:|---:|")
    for r in rows:
        lines.append(f"| {r.batch_size} | {r.throughput_ops:.2f} | {r.hit_rate:.4f} |")

    lines.append("\n## 图表")
    lines.append(f"![throughput]({svg_tp.name})")
    lines.append(f"![hit-rate]({svg_hr.name})")

    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def parse_batch_sizes(text: str) -> List[int]:
    return [int(x.strip()) for x in text.split(",") if x.strip()]


def build_config(args: argparse.Namespace) -> tuple[BenchConfig, str]:
    preset = args.preset

    if preset == "quick":
        cfg = BenchConfig(
            capacity=256,
            key_space=2048,
            threads=4,
            ops=20000,
            read_ratio=70,
            batch_sizes=[1, 2, 4, 8, 16],
        )
        return cfg, preset

    if preset == "full":
        cfg = BenchConfig(
            capacity=256,
            key_space=4096,
            threads=8,
            ops=80000,
            read_ratio=70,
            batch_sizes=[1, 2, 4, 8, 16, 32, 64],
        )
        return cfg, preset

    cfg = BenchConfig(
        capacity=args.capacity,
        key_space=args.key_space,
        threads=args.threads,
        ops=args.ops,
        read_ratio=args.read_ratio,
        batch_sizes=parse_batch_sizes(args.batch_sizes),
    )
    return cfg, "custom"


def main() -> int:
    parser = argparse.ArgumentParser(description="运行 ARC 并发压测并输出可视化结果")
    parser.add_argument("--build-dir", default="build", help="构建目录，默认 build")
    parser.add_argument("--binary", default=None, help="手动指定 test_concurrency_stress 可执行文件")
    parser.add_argument("--output-dir", default="tests/benchmark_out", help="输出目录")
    parser.add_argument("--preset", choices=["custom", "quick", "full"], default="custom", help="一键预设：quick / full")
    parser.add_argument("--capacity", type=int, default=256)
    parser.add_argument("--key-space", type=int, default=4096)
    parser.add_argument("--threads", type=int, default=8)
    parser.add_argument("--ops", type=int, default=60000)
    parser.add_argument("--read-ratio", type=int, default=70)
    parser.add_argument("--batch-sizes", default="1,2,4,8,16,32,64", help="逗号分隔，如 1,2,4,8,16")

    args = parser.parse_args()

    build_dir = Path(args.build_dir)
    output_dir = Path(args.output_dir)
    output_dir.mkdir(parents=True, exist_ok=True)

    binary = find_binary(build_dir, args.binary)
    cfg, preset = build_config(args)

    rows: List[BenchRow] = []
    print(f"[info] using binary: {binary}")
    print(f"[info] preset={preset}, batch-sizes={cfg.batch_sizes}")

    for b in cfg.batch_sizes:
        print(f"[run] batch-size={b}")
        row = run_one(
            binary=binary,
            capacity=cfg.capacity,
            key_space=cfg.key_space,
            threads=cfg.threads,
            ops=cfg.ops,
            read_ratio=cfg.read_ratio,
            batch=b,
        )
        rows.append(row)
        print(f"      throughput={row.throughput_ops:.2f} ops/s, hit-rate={row.hit_rate:.4f}")

    csv_path = output_dir / "benchmark_results.csv"
    svg_tp = output_dir / "throughput.svg"
    svg_hr = output_dir / "hit_rate.svg"
    report = output_dir / "benchmark_report.md"

    write_csv(rows, csv_path)
    svg_bars(rows, "ops/s", "ARC Concurrency Throughput vs Batch Size", lambda r: r.throughput_ops, svg_tp, use_zoom_axis=False)
    svg_bars(rows, "hit-rate", "ARC Hit Rate vs Batch Size (Zoomed)", lambda r: r.hit_rate, svg_hr, use_zoom_axis=True)
    write_report(rows, report, csv_path, svg_tp, svg_hr, cfg, preset)

    print("[done] output files:")
    print(f"  - {csv_path}")
    print(f"  - {svg_tp}")
    print(f"  - {svg_hr}")
    print(f"  - {report}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as e:
        print(f"[error] {e}", file=sys.stderr)
        raise
