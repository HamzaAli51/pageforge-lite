#!/usr/bin/env python3
"""Run the 48 PageForge experiments and generate CSV and SVG charts."""
import argparse
import csv
import html
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
POLICIES = ("lru", "clock", "lru2", "arc")
WORKLOADS = (
    ("zipf_reads", "buffer", "traces/zipf_reads.trace"),
    ("scan_pollution", "buffer", "traces/scan_pollution.trace"),
    ("mixed", "buffer", "traces/mixed.trace"),
    ("idx_point", "hash", "traces/idx_point.ops"),
    ("idx_point", "btree", "traces/idx_point.ops"),
    ("idx_range", "btree", "traces/idx_range.ops"),
)
FIELDS = (
    "workload", "index", "frames", "policy", "hits", "misses", "evictions",
    "writebacks", "hit_ratio", "writeback_rate", "height", "nodes",
    "leaf_splits", "internal_splits", "global_depth", "buckets", "splits",
    "doublings", "gets_found", "range_keys", "accesses",
)


def executable(build, name):
    for folder in (build, build / "Release", build / "Debug"):
        for suffix in ("", ".exe"):
            path = folder / (name + suffix)
            if path.is_file():
                return path.resolve()
    raise FileNotFoundError(f"Cannot find {name} under {build}; build the project first")


def run_case(sim, index_sim, workload, kind, trace, frames, policy):
    command = ([str(sim), trace, str(frames), policy] if kind == "buffer"
               else [str(index_sim), trace, kind, str(frames), policy])
    result = subprocess.run(command, cwd=ROOT, text=True, capture_output=True, check=True)
    lines = result.stdout.strip().splitlines()
    if len(lines) != (1 if kind == "buffer" else 2):
        raise ValueError(f"Unexpected output from {command}: {result.stdout!r}")
    stats = lines[-1].split(",")
    if len(stats) != 7 or stats[0] != policy or int(stats[1]) != frames:
        raise ValueError(f"Invalid buffer statistics: {lines[-1]}")
    hits, misses, evictions, writebacks = map(int, stats[2:6])
    total = hits + misses
    row = dict(workload=workload, index=kind, frames=frames, policy=policy,
               hits=hits, misses=misses, evictions=evictions, writebacks=writebacks,
               hit_ratio=stats[6], writeback_rate=f"{writebacks / total if total else 0:.4f}")
    if kind != "buffer":
        structure = lines[0].split(",")
        fields = (("global_depth", "buckets", "splits", "doublings", "gets_found", "accesses")
                  if kind == "hash" else
                  ("height", "nodes", "leaf_splits", "internal_splits", "gets_found", "range_keys", "accesses"))
        if structure[0] != kind or len(structure) != len(fields) + 1:
            raise ValueError(f"Invalid index statistics: {lines[0]}")
        row.update(zip(fields, map(int, structure[1:])))
        if row["accesses"] != total:
            raise ValueError(f"Index access count differs from pool count: {lines}")
    return row


def chart(path, title, groups, series, values):
    """Draw a grouped hit-ratio bar chart with a fixed 0–1 scale."""
    colors = ("#2563eb", "#ea580c", "#16a34a", "#9333ea")
    width, height = 760, 390
    left, top, bottom, right = 60, 55, 300, 735
    group_width = (right - left) / len(groups)
    bar_width = min(38, (group_width - 28) / len(series))
    parts = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} {height}" role="img">',
             '<rect width="100%" height="100%" fill="white"/>',
             '<g font-family="Arial, sans-serif" fill="#172033">',
             f'<text x="{width/2}" y="25" text-anchor="middle" font-size="18" font-weight="bold">{html.escape(title)}</text>']
    for tick in range(6):
        value = tick / 5
        y = bottom - value * (bottom - top)
        parts += [f'<path d="M {left} {y} H {right}" stroke="#d5dbe4"/>',
                  f'<text x="{left-9}" y="{y+4}" text-anchor="end" font-size="12">{value:.1f}</text>']
    for i, group in enumerate(groups):
        center = left + (i + .5) * group_width
        for j, name in enumerate(series):
            value = values[(group, name)]
            x = center + (j - len(series)/2) * bar_width
            h = value * (bottom - top)
            y = bottom - h
            parts += [f'<rect x="{x:.1f}" y="{y:.1f}" width="{bar_width-3:.1f}" height="{h:.1f}" fill="{colors[j]}"/>',
                      f'<text x="{x+(bar_width-3)/2:.1f}" y="{y-4:.1f}" text-anchor="middle" font-size="10">{value:.3f}</text>']
        parts.append(f'<text x="{center:.1f}" y="{bottom+21}" text-anchor="middle" font-size="13">{html.escape(str(group))}</text>')
    parts.append('<text x="16" y="180" transform="rotate(-90 16 180)" text-anchor="middle" font-size="13">Hit ratio</text>')
    legend_width = 145
    start = (width - len(series) * legend_width) / 2
    for j, name in enumerate(series):
        x = start + j * legend_width
        parts += [f'<rect x="{x}" y="346" width="14" height="14" fill="{colors[j]}"/>',
                  f'<text x="{x+20}" y="357" font-size="13">{html.escape(name)}</text>']
    parts.append("</g></svg>")
    path.write_text("\n".join(parts) + "\n", encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build")
    parser.add_argument("--output-dir", type=Path, default=ROOT / "results")
    args = parser.parse_args()
    sim = executable(args.build_dir, "sim")
    index_sim = executable(args.build_dir, "index_sim")
    rows = [run_case(sim, index_sim, workload, kind, trace, frames, policy)
            for workload, kind, trace in WORKLOADS
            for frames in (32, 128) for policy in POLICIES]
    args.output_dir.mkdir(parents=True, exist_ok=True)
    with (args.output_dir / "results.csv").open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=FIELDS)
        writer.writeheader()
        writer.writerows(rows)
    charts = args.output_dir / "charts"
    charts.mkdir(exist_ok=True)
    for workload in ("zipf_reads", "scan_pollution", "mixed"):
        values = {(r["policy"], str(r["frames"]) + " frames"): float(r["hit_ratio"])
                  for r in rows if r["workload"] == workload and r["index"] == "buffer"}
        chart(charts / f"{workload}.svg", workload.replace("_", " ").title(),
              POLICIES, ("32 frames", "128 frames"), values)
    for workload, indexes, filename in (("idx_point", ("hash", "btree"), "point_indexes"),
                                        ("idx_range", ("btree",), "range_btree")):
        frames = 128 if workload == "idx_point" else 32
        values = {(r["policy"], "B+tree" if r["index"] == "btree" else "Hash"): float(r["hit_ratio"])
                  for r in rows if r["workload"] == workload and r["frames"] == frames}
        names = tuple("B+tree" if index == "btree" else "Hash" for index in indexes)
        if workload == "idx_range":
            names = ("32 frames", "128 frames")
            values = {(r["policy"], f'{r["frames"]} frames'): float(r["hit_ratio"])
                      for r in rows if r["workload"] == workload}
        chart(charts / f"{filename}.svg", f"{workload.replace('_', ' ').title()} — {frames} frames"
              if workload == "idx_point" else "B+tree range workload",
              POLICIES, names, values)
    print(f"Wrote {len(rows)} runs to {args.output_dir}")


if __name__ == "__main__":
    main()
