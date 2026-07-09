#!/usr/bin/env python3
"""Start a self-contained SSH Guardian lab and wait for the presenter."""
import argparse
import asyncio
import json
import os
from pathlib import Path
import subprocess
import threading

import asyncssh

from e2e_test import (
    ADMIN_TOKEN, BACKEND_PASSWORD, BackendServer, CLIENT_PASSWORD, ROOT,
    RPC_TOKEN, RpcHandler, RpcServer, backend_process, wait_port,
)


async def run(proxy_exe):
    work = ROOT / "work" / "demo"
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
            "host_key": str(proxy_key_path), "max_sessions": 2000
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
            "username": "backend-user", "credential_ref": "demo:backend",
            "host_key_sha256": backend_key.get_fingerprint("sha256")
        }],
        "rules": [
            {
                "id": "deny-rm", "pattern": r"(^|[;&|]\s*)rm\s+-rf\s+/",
                "action": "deny", "message": "危险删除命令已阻止"
            },
            {
                "id": "warn-sudo", "pattern": r"(^|\s)sudo(\s|$)",
                "action": "warn", "message": "检测到提权命令"
            }
        ]
    }
    config_path = work / "proxy.json"
    config_path.write_text(json.dumps(config, indent=2), encoding="utf-8")
    audit_path = work / "commands.jsonl"
    if audit_path.exists():
        audit_path.unlink()

    rpc = RpcServer(("127.0.0.1", 9000), RpcHandler)
    rpc_thread = threading.Thread(target=rpc.serve_forever, daemon=True)
    rpc_thread.start()
    backend = await asyncssh.create_server(
        BackendServer, "127.0.0.1", 2200,
        server_host_keys=[backend_key_path],
        process_factory=backend_process)

    env = os.environ.copy()
    env["PATH"] = str(Path("C:/msys64/ucrt64/bin")) + os.pathsep + env["PATH"]
    proxy = subprocess.Popen(
        [str(proxy_exe), str(config_path)], cwd=ROOT, env=env)
    try:
        await wait_port("127.0.0.1", 2222)
        await wait_port("127.0.0.1", 8080)
        print("\nSSH Guardian 演示环境已启动")
        print("SSH 地址: 127.0.0.1:2222")
        print("用户名: tester@dev")
        print(f"前端密码: {CLIENT_PASSWORD}")
        print("管理页: http://127.0.0.1:8080/?token=" + ADMIN_TOKEN)
        print("审计日志:", audit_path)
        print("\n按 Enter 停止演示环境。")
        await asyncio.to_thread(input)
    finally:
        proxy.terminate()
        try:
            proxy.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proxy.kill()
        backend.close()
        await backend.wait_closed()
        rpc.shutdown()
        rpc.server_close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--proxy", type=Path,
        default=ROOT / "work" / "real-build" / "ssh-guardian.exe")
    args = parser.parse_args()
    asyncio.run(run(args.proxy.resolve()))

