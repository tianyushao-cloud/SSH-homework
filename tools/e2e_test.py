#!/usr/bin/env python3
"""Self-contained end-to-end test with a real local SSH backend."""
import argparse
import asyncio
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import subprocess
import threading
import time
import urllib.request

import asyncssh

ROOT = Path(__file__).resolve().parents[1]
WORK = ROOT / "work" / "e2e"
RPC_TOKEN = "e2e-rpc-token"
ADMIN_TOKEN = "e2e-admin-token"
CLIENT_PASSWORD = "client-demo"
BACKEND_PASSWORD = "backend-demo"


class RpcHandler(BaseHTTPRequestHandler):
    def do_POST(self):
        length = int(self.headers.get("Content-Length", "0"))
        body = json.loads(self.rfile.read(length) or b"{}")
        if self.headers.get("Authorization") != f"Bearer {RPC_TOKEN}":
            return self.reply(401, {"error": "unauthorized"})
        if self.path == "/v1/client-auth/verify":
            return self.reply(200, {
                "allowed": body.get("username") == "tester"
                and body.get("password") == CLIENT_PASSWORD
            })
        if self.path == "/v1/credentials/resolve":
            return self.reply(200, {
                "type": "password", "password": BACKEND_PASSWORD
            })
        self.reply(404, {"error": "not found"})

    def reply(self, status, body):
        payload = json.dumps(body).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(payload)))
        self.end_headers()
        self.wfile.write(payload)

    def log_message(self, *_):
        pass


class RpcServer(ThreadingHTTPServer):
    request_queue_size = 1024
    daemon_threads = True


class BackendServer(asyncssh.SSHServer):
    def begin_auth(self, _username):
        return True

    def password_auth_supported(self):
        return True

    def validate_password(self, username, password):
        return username == "backend-user" and password == BACKEND_PASSWORD


async def backend_process(process):
    if process.command:
        process.stdout.write(f"BACKEND_EXEC:{process.command}\n")
        process.exit(0)
        return
    process.stdout.write("BACKEND_SHELL_READY\n")
    async for data in process.stdin:
        process.stdout.write(f"BACKEND_ECHO:{data}")
    process.exit(0)


def write_config(proxy_key, backend_fingerprint):
    config = {
        "listen": {
            "address": "127.0.0.1", "port": 2222,
            "host_key": str(proxy_key), "max_sessions": 1500
        },
        "max_line_bytes": 8192,
        "admin": {
            "address": "127.0.0.1", "port": 8080, "token": ADMIN_TOKEN
        },
        "audit": {"path": str(WORK / "commands.jsonl")},
        "credential_rpc": {
            "url": "http://127.0.0.1:9000", "token": RPC_TOKEN
        },
        "backends": [{
            "id": "dev", "host": "127.0.0.1", "port": 2200,
            "username": "backend-user", "credential_ref": "test:backend",
            "host_key_sha256": backend_fingerprint
        }],
        "rules": [
            {
                "id": "deny-rm", "pattern": r"(^|[;&|]\s*)rm\s+-rf\s+/",
                "action": "deny", "message": "destructive command blocked"
            },
            {
                "id": "warn-sudo", "pattern": r"(^|\s)sudo(\s|$)",
                "action": "warn", "message": "privileged command"
            }
        ]
    }
    path = WORK / "proxy.json"
    path.write_text(json.dumps(config, indent=2), encoding="utf-8")
    return path


async def wait_port(host, port, timeout=10):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        try:
            reader, writer = await asyncio.open_connection(host, port)
            writer.close()
            await writer.wait_closed()
            return
        except OSError:
            await asyncio.sleep(0.05)
    raise TimeoutError(f"{host}:{port} did not become ready")


async def query_sessions():
    request = urllib.request.Request(
        "http://127.0.0.1:8080/api/v1/sessions",
        headers={"Authorization": f"Bearer {ADMIN_TOKEN}"})
    return await asyncio.to_thread(
        lambda: json.loads(urllib.request.urlopen(request, timeout=3).read()))

async def wait_for_sessions(expected=1, timeout=10):
    deadline = time.monotonic() + timeout
    latest = []
    while time.monotonic() < deadline:
        latest = await query_sessions()
        if len(latest) == expected:
            return latest
        await asyncio.sleep(0.05)
    raise AssertionError(f"expected {expected} sessions, observed {latest}")


async def run_test(proxy_exe):
    WORK.mkdir(parents=True, exist_ok=True)
    audit = WORK / "commands.jsonl"
    if audit.exists():
        audit.unlink()

    backend_key = asyncssh.generate_private_key("ssh-ed25519")
    proxy_key = asyncssh.generate_private_key("ssh-ed25519")
    backend_key_path = WORK / "backend_host_key"
    proxy_key_path = WORK / "proxy_host_key"
    backend_key_path.write_bytes(backend_key.export_private_key("openssh"))
    proxy_key_path.write_bytes(proxy_key.export_private_key("openssh"))
    config_path = write_config(
        proxy_key_path, backend_key.get_fingerprint("sha256"))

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
    try:
        await wait_port("127.0.0.1", 2222)
        await wait_port("127.0.0.1", 8080)
        connection = await asyncssh.connect(
            "127.0.0.1", 2222, username="tester@dev",
            password=CLIENT_PASSWORD, known_hosts=None)

        sessions = await wait_for_sessions(timeout=60)
        assert len(sessions) == 1 and sessions[0]["backend"] == "dev", sessions

        allowed = await connection.run("echo hello", check=False)
        assert allowed.exit_status == 0, allowed
        assert "BACKEND_EXEC:echo hello" in allowed.stdout, allowed.stdout

        connection.close()
        await connection.wait_closed()

        denied = await asyncssh.connect(
            "127.0.0.1", 2222, username="tester@dev",
            password=CLIENT_PASSWORD, known_hosts=None)
        denied_result = await denied.run("rm -rf /", check=False)
        assert denied_result.exit_status == 126, denied_result
        assert "BLOCK" in denied_result.stdout, denied_result.stdout
        denied.close()
        await denied.wait_closed()

        warned = await asyncssh.connect(
            "127.0.0.1", 2222, username="tester@dev",
            password=CLIENT_PASSWORD, known_hosts=None)
        warn_result = await warned.run("sudo id", check=False)
        assert warn_result.exit_status == 0, warn_result
        assert "WARN" in warn_result.stdout, warn_result.stdout
        assert "BACKEND_EXEC:sudo id" in warn_result.stdout, warn_result.stdout
        warned.close()
        await warned.wait_closed()

        events = [json.loads(line) for line in audit.read_text(
            encoding="utf-8").splitlines()]
        assert [event["action"] for event in events] == [
            "allow", "deny", "warn"
        ], events
        print(json.dumps({
            "result": "PASS", "allowed_exit": allowed.exit_status,
            "denied_exit": denied_result.exit_status,
            "warned_exit": warn_result.exit_status,
            "audit_actions": [event["action"] for event in events],
            "admin_sessions_observed": len(sessions)
        }, ensure_ascii=False))
    finally:
        proxy.terminate()
        try:
            output, _ = proxy.communicate(timeout=5)
        except subprocess.TimeoutExpired:
            proxy.kill()
            output, _ = proxy.communicate()
        (WORK / "proxy.log").write_text(output, encoding="utf-8")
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
    asyncio.run(run_test(args.proxy.resolve()))

