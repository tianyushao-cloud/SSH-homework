#!/usr/bin/env python3
import csv
import json
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
CAP = ROOT / "work" / "capacity"
OUT = ROOT / "capacity_report"
OUT.mkdir(parents=True, exist_ok=True)


COUNTS = [300, 500, 650, 750, 850, 950, 1000, 1100, 1250, 1500,
          2000, 2500, 3000, 3500, 4000, 5000, 5500, 6000]


def load_rows():
    rows = []
    for count in COUNTS:
        path = CAP / f"result-{count}.json"
        if path.exists():
            row = json.loads(path.read_text(encoding="utf-8"))
            row["parallel"] = 25
            rows.append(row)
    return rows


def get_font(size):
    path = Path(r"C:\Windows\Fonts\consola.ttf")
    if path.exists():
        return ImageFont.truetype(str(path), size)
    return ImageFont.load_default()


def write_outputs(rows):
    fields = [
        "requested", "parallel", "connected", "failed", "admin_sessions", "result",
        "connect_seconds", "connections_per_second", "peak_proxy_threads",
        "peak_proxy_handles", "peak_proxy_rss_mib", "peak_proxy_vms_mib",
        "peak_proxy_cpu_percent", "peak_system_cpu_percent",
        "peak_system_memory_percent", "first_failure", "resource_samples_path",
    ]
    with (OUT / "capacity_results_summary.csv").open("w", newline="", encoding="utf-8-sig") as f:
        writer = csv.DictWriter(f, fieldnames=fields)
        writer.writeheader()
        for row in rows:
            writer.writerow({key: row.get(key) for key in fields})

    passed = [r for r in rows if r["result"] == "PASS"]
    failed = [r for r in rows if r["result"] != "PASS"]
    best = max(passed, key=lambda r: r["requested"])
    first_fail = min(failed, key=lambda r: r["requested"]) if failed else None
    lines = [
        "# SSH Guardian capacity test summary\n\n",
        f"- Best passed concurrency: {best['requested']} sessions.\n",
        f"- Best passed result: connected={best['connected']}, failed={best['failed']}, admin_sessions={best['admin_sessions']}.\n",
    ]
    if first_fail:
        lines.append(
            f"- First failed point in this run: {first_fail['requested']} requested, "
            f"connected={first_fail['connected']}, failed={first_fail['failed']}.\n"
        )
        lines.append(
            f"- Practical boundary: {best['requested']} to {first_fail['requested']} sessions "
            f"(within {first_fail['requested'] - best['requested']} sessions).\n"
        )
    lines.append("\n| requested | result | connected | failed | seconds | peak_threads | peak_handles | peak_rss_mib | sys_cpu_peak |\n")
    lines.append("|---:|---|---:|---:|---:|---:|---:|---:|---:|\n")
    for row in rows:
        lines.append(
            f"| {row['requested']} | {row['result']} | {row['connected']} | {row['failed']} | "
            f"{row['connect_seconds']} | {row.get('peak_proxy_threads')} | "
            f"{row.get('peak_proxy_handles')} | {row.get('peak_proxy_rss_mib')} | "
            f"{row.get('peak_system_cpu_percent')} |\n"
        )
    (OUT / "capacity_summary.md").write_text("".join(lines), encoding="utf-8")


def draw_chart(rows):
    passed = [r for r in rows if r["result"] == "PASS"]
    failed = [r for r in rows if r["result"] != "PASS"]
    font_title = get_font(34)
    font = get_font(20)
    small = get_font(15)

    img = Image.new("RGB", (1600, 900), "white")
    d = ImageDraw.Draw(img)
    best = max(passed, key=lambda r: r["requested"])
    first_fail = min(failed, key=lambda r: r["requested"]) if failed else None
    d.text((40, 30), "SSH Guardian Capacity Test", fill=(20, 40, 70), font=font_title)
    subtitle = f"Best PASS: {best['requested']} sessions"
    if first_fail:
        subtitle += f" | First FAIL: {first_fail['requested']} sessions"
    d.text((40, 80), subtitle, fill=(30, 100, 50), font=font)

    left, top, width, height = 90, 160, 1420, 560
    maxv = max(r["requested"] for r in rows)
    d.line((left, top + height, left + width, top + height), fill="black", width=2)
    d.line((left, top, left, top + height), fill="black", width=2)
    gap = 8
    bar_w = max(18, int((width - (len(rows) + 1) * gap) / len(rows)))
    for i, row in enumerate(rows):
        x = left + gap + i * (bar_w + gap)
        bar_h = int(height * row["connected"] / maxv)
        color = (40, 160, 90) if row["result"] == "PASS" else (210, 70, 70)
        d.rectangle((x, top + height - bar_h, x + bar_w, top + height), fill=color)
        d.text((x - 8, top + height + 8), str(row["requested"]), fill="black", font=small)
        if row["requested"] in (1000, 2500, 4000, 5000, 5500, 6000):
            d.text((x - 8, top + height - bar_h - 22), row["result"], fill=color, font=small)
    for val in [0, 1000, 2000, 3000, 4000, 5000, 6000]:
        y = top + height - int(height * val / maxv)
        d.line((left - 5, y, left + width, y), fill=(230, 230, 230))
        d.text((25, y - 10), str(val), fill="black", font=small)
    d.text((left + width // 2 - 140, top + height + 60), "requested sessions", fill="black", font=font)
    img.save(OUT / "01_capacity_boundary_chart.png")

    # terminal style latest important result
    for count in [4000, 5000, 5500, 6000]:
        row = next((r for r in rows if r["requested"] == count), None)
        if not row:
            continue
        subset = {
            key: row.get(key)
            for key in ["requested", "connected", "failed", "admin_sessions",
                        "connect_seconds", "peak_proxy_threads",
                        "peak_proxy_handles", "peak_proxy_rss_mib", "result"]
        }
        text = json.dumps(subset, indent=2)
        term = Image.new("RGB", (1450, 720), (12, 12, 12))
        td = ImageDraw.Draw(term)
        y = 28
        td.text((30, y), f"capacity_test.py -n {count} --parallel 25", fill=(240, 220, 90), font=get_font(24))
        y += 40
        for line in text.splitlines():
            color = (220, 220, 220)
            if "PASS" in line:
                color = (100, 240, 130)
            if "FAIL" in line:
                color = (255, 100, 100)
            td.text((30, y), line, fill=color, font=get_font(24))
            y += 34
        term.save(OUT / f"terminal_result_{count}.png")


def main():
    rows = load_rows()
    write_outputs(rows)
    draw_chart(rows)
    print(OUT)


if __name__ == "__main__":
    main()
