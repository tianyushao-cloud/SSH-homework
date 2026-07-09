#!/usr/bin/env python3
"""Authenticated SSH concurrency test against the local test backend."""
import argparse
import asyncio
import json
import os
from pathlib import Path
import subprocess
import threading
import time

import asyncssh
import psutil

from e2e_test import (
    ADMIN_TOKEN, BACKEND_PASSWORD, BackendServer, CLIENT_PASSWORD, ROOT,
    RPC_TOKEN, RpcHandler, RpcServer, backend_process, wait_for_sessions,
    wait_port,
)


class ResourceMonitor:
    """Sample proxy and system resource usage while the capacity test is running."""

    def __init__(self, pid, interval, output_path):
        self.process = psutil.Process(pid)
        self.interval = interval
        self.output_path = Path(output_path)
        self.samples = []
        self._stop = threading.Event()
        self._thread = threading.Thread(target=self._run, daemon=True)

    def start(self):
        # Prime CPU counters. The first cpu_percent() call is usually 0.
        try:
            self.process.cpu_percent(interval=None)
            psutil.cpu_percent(interval=None)
        except psutil.Error:
            pass
        self._thread.start()

    def stop(self):
        self._stop.set()
        self._thread.join(timeout=max(2.0, self.interval * 3))
        self._write_samples()

    def _run(self):
        started = time.monotonic()
        while not self._stop.is_set():
            try:
                mem = self.process.memory_info()
                sample = {
                    "t_seconds": round(time.monotonic() - started, 3),
                    "proxy_cpu_percent": round(self.process.cpu_percent(interval=None), 2),
                    "system_cpu_percent": round(psutil.cpu_percent(interval=None), 2),
                    "proxy_rss_mib": round(mem.rss / 1024 / 1024, 2),
                    "proxy_vms_mib": round(mem.vms / 1024 / 1024, 2),
                    "proxy_threads": self.process.num_threads(),
                    "system_memory_percent": round(psutil.virtual_memory().percent, 2),
                }
                if hasattr(self.process, "num_handles"):
                    sample["proxy_handles"] = self.process.num_handles()
                self.samples.append(sample)
            except psutil.Error as exc:
                self.samples.append({
                    "t_seconds": round(time.monotonic() - started, 3),
                    "error": repr(exc),
                })
                break
            self._stop.wait(self.interval)

    def _write_samples(self):
        self.output_path.parent.mkdir(parents=True, exist_ok=True)
        self.output_path.write_text(
            json.dumps(self.samples, indent=2), encoding="utf-8")

    def summary(self):
        good = [s for s in self.samples if "error" not in s]
        if not good:
            return {
                "resource_samples": 0,
                "peak_proxy_cpu_percent": None,
                "peak_system_cpu_percent": None,
                "peak_proxy_rss_mib": None,
                "peak_proxy_vms_mib": None,
                "peak_proxy_threads": None,
                "peak_proxy_handles": None,
                "peak_system_memory_percent": None,
            }
        out = {
            "resource_samples": len(good),
            "peak_proxy_cpu_percent": max(s["proxy_cpu_percent"] for s in good),
            "peak_system_cpu_percent": max(s["system_cpu_percent"] for s in good),
            "peak_proxy_rss_mib": max(s["proxy_rss_mib"] for s in good),
            "peak_proxy_vms_mib": max(s["proxy_vms_mib"] for s in good),
            "peak_proxy_threads": max(s["proxy_threads"] for s in good),
            "peak_system_memory_percent": max(s["system_memory_percent"] for s in good),
        }
        if any("proxy_handles" in s for s in good):
            out["peak_proxy_handles"] = max(
                s.get("proxy_handles", 0) for s in good)
        else:
            out["peak_proxy_handles"] = None
        return out


async def connect_and_hold(semaphore, connections, failures):
    async with semaphore:
        try:
            connection = await asyncssh.connect(
                "127.0.0.1", 2222, username="tester@dev",
                password=CLIENT_PASSWORD, known_hosts=None, login_timeout=180)
            process = await connection.create_process(term_type="xterm")
            ready = await asyncio.wait_for(process.stdout.readline(), 15)
            if "BACKEND_SHELL_READY" not in ready:
                raise RuntimeError(f"unexpected backend greeting: {ready!r}")
            connections.append((connection, process))
        except Exception as exc:
            failures.append(repr(exc))


async def run_capacity(proxy_exe, count, parallel, sample_interval=1.0):
    work = ROOT / "work" / "capacity"
    work.mkdir(parents=True, exist_ok=True)
    backend_key = asyncssh.generate_private_key("ssh-ed25519")
    proxy_key = asyncssh.generate_private_key("ssh-ed25519")
    backend_key_path = work / "backend_host_key"
    proxy_key_path = work / "proxy_host_key"
    backend_key_path.write_bytes(backend_key.export_private_key("openssh"))
    proxy_key_path.write_bytes(proxy_key.export_private_key("openssh"))

    config = {
        "listen": {
            "address": "127.0.0.1", "port": 2222,
            "host_key": str(proxy_key_path), "max_sessions": max(1500, count + 50)
        },
        "max_line_bytes": 8192,
        "admin": {
            "address": "127.0.0.1", "port": 8080, "token": ADMIN_TOKEN
        },
        "audit": {"path": str(work / "commands.jsonl")},
        "credential_rpc": {
            "url": "http://127.0.0.1:9000", "token": RPC_TOKEN
        },
        "backends": [{
            "id": "dev", "host": "127.0.0.1", "port": 2200,
            "username": "backend-user", "credential_ref": "test:backend",
            "host_key_sha256": backend_key.get_fingerprint("sha256")
        }],
        "rules": []
    }
    config_path = work / "proxy.json"
    config_path.write_text(json.dumps(config, indent=2), encoding="utf-8")

    rpc = RpcServer(("127.0.0.1", 9000), RpcHandler)
    rpc_thread = threading.Thread(target=rpc.serve_forever, daemon=True)
    rpc_thread.start()
    backend = await asyncssh.create_server(
        BackendServer, "127.0.0.1", 2200, server_host_keys=[backend_key_path],
        process_factory=backend_process)
    env = os.environ.copy()
    env["PATH"] = str(Path("C:/msys64/ucrt64/bin")) + os.pathsep + env["PATH"]
    proxy = subprocess.Popen(
        [str(proxy_exe), str(config_path)], cwd=ROOT, env=env,
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    connections, failures = [], []
    monitor = None
    try:
        await wait_port("127.0.0.1", 2222)
        await wait_port("127.0.0.1", 8080)
        monitor = ResourceMonitor(
            proxy.pid, sample_interval, work / f"resources-{count}.json")
        monitor.start()
        started = time.monotonic()
        semaphore = asyncio.Semaphore(parallel)
        await asyncio.gather(*(
            connect_and_hold(semaphore, connections, failures)
            for _ in range(count)))
        elapsed = time.monotonic() - started
        observed = 0
        if len(connections) == count:
            sessions = await wait_for_sessions(count, timeout=30)
            observed = len(sessions)
        process = psutil.Process(proxy.pid)
        cpu_times = process.cpu_times()
        resource_summary = monitor.summary() if monitor else {}
        metrics = {
            "requested": count,
            "connected": len(connections),
            "failed": len(failures),
            "admin_sessions": observed,
            "connect_seconds": round(elapsed, 3),
            "connections_per_second": round(len(connections) / elapsed, 2),
            "proxy_rss_mib": round(process.memory_info().rss / 1024 / 1024, 2),
            "proxy_vms_mib": round(process.memory_info().vms / 1024 / 1024, 2),
            "proxy_threads": process.num_threads(),
            "proxy_cpu_user_seconds": round(cpu_times.user, 3),
            "proxy_cpu_system_seconds": round(cpu_times.system, 3),
            "system_cpu_count": psutil.cpu_count(logical=True),
            "system_memory_total_mib": round(
                psutil.virtual_memory().total / 1024 / 1024, 2),
            "resource_samples_path": str(work / f"resources-{count}.json"),
            "first_failure": failures[0] if failures else None,
            "result": "PASS" if len(connections) == count
                      and observed == count else "FAIL",
        }
        metrics.update(resource_summary)
        (work / f"result-{count}.json").write_text(
            json.dumps(metrics, indent=2), encoding="utf-8")
        print(json.dumps(metrics, ensure_ascii=False))
        return metrics
    finally:
        if monitor:
            monitor.stop()
        for connection, _ in connections:
            connection.close()
        await asyncio.gather(
            *(connection.wait_closed() for connection, _ in connections),
            return_exceptions=True)
        proxy.terminate()
        try:
            output, _ = proxy.communicate(timeout=10)
        except subprocess.TimeoutExpired:
            proxy.kill()
            output, _ = proxy.communicate()
        (work / f"proxy-{count}.log").write_text(output, encoding="utf-8")
        backend.close()
        await backend.wait_closed()
        rpc.shutdown()
        rpc.server_close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("-n", type=int, default=1000)
    parser.add_argument("--parallel", type=int, default=50)
    parser.add_argument(
        "--proxy", type=Path,
        default=ROOT / "work" / "real-build" / "ssh-guardian.exe")
    parser.add_argument(
        "--sample-interval", type=float, default=1.0,
        help="resource sampling interval in seconds")
    args = parser.parse_args()
    result = asyncio.run(
        run_capacity(args.proxy.resolve(), args.n, args.parallel,
                     args.sample_interval))
    raise SystemExit(0 if result["result"] == "PASS" else 1)
