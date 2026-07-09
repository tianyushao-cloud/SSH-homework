#!/usr/bin/env python3
"""Find the highest SSH Guardian concurrency level which passes locally.

This script runs capacity_test.py logic repeatedly. Each round starts a fresh
backend, RPC service, and ssh-guardian.exe instance, so results are easier to
compare and failed rounds do not poison later rounds.
"""
import argparse
import asyncio
import json
from pathlib import Path
import time

from capacity_test import ROOT, run_capacity


def planned_counts(start, step, maximum):
    if start <= 0 or step <= 0 or maximum < start:
        raise ValueError("start and step must be positive, max must be >= start")
    value = start
    while value <= maximum:
        yield value
        value += step


async def run_search(proxy, start, step, maximum, parallel, sample_interval,
                     stop_on_fail):
    work = ROOT / "work" / "capacity"
    work.mkdir(parents=True, exist_ok=True)
    rounds = []
    best = None
    started = time.monotonic()

    for count in planned_counts(start, step, maximum):
        print(f"\n=== capacity round: requested={count}, parallel={parallel} ===",
              flush=True)
        try:
            result = await run_capacity(
                proxy, count, parallel, sample_interval=sample_interval)
        except Exception as exc:
            result = {
                "requested": count,
                "connected": 0,
                "failed": count,
                "result": "ERROR",
                "error": repr(exc),
            }
            print(json.dumps(result, ensure_ascii=False), flush=True)

        rounds.append(result)
        if result.get("result") == "PASS":
            best = result
        elif stop_on_fail:
            break

        # Give Windows a short window to release sockets and process handles.
        await asyncio.sleep(3)

    summary = {
        "mode": "step-search",
        "start": start,
        "step": step,
        "max": maximum,
        "parallel": parallel,
        "rounds": rounds,
        "best_passed": best,
        "best_passed_requested": best["requested"] if best else 0,
        "elapsed_seconds": round(time.monotonic() - started, 3),
    }
    output = work / "max-capacity-summary.json"
    output.write_text(json.dumps(summary, indent=2), encoding="utf-8")
    print("\n=== max capacity summary ===", flush=True)
    print(json.dumps(summary, ensure_ascii=False), flush=True)
    return summary


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--start", type=int, default=1000)
    parser.add_argument("--step", type=int, default=250)
    parser.add_argument("--max", type=int, default=3000)
    parser.add_argument("--parallel", type=int, default=75)
    parser.add_argument("--sample-interval", type=float, default=1.0)
    parser.add_argument("--keep-going", action="store_true",
                        help="continue testing after a failed round")
    parser.add_argument(
        "--proxy", type=Path,
        default=ROOT / "work" / "real-build" / "ssh-guardian.exe")
    args = parser.parse_args()
    summary = asyncio.run(run_search(
        args.proxy.resolve(), args.start, args.step, args.max, args.parallel,
        args.sample_interval, stop_on_fail=not args.keep_going))
    raise SystemExit(0 if summary["best_passed_requested"] > 0 else 1)
