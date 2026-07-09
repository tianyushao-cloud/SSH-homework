#!/usr/bin/env python3
"""Development-only credential/auth RPC. Never deploy this mock."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os

TOKEN = os.environ.get("GUARDIAN_RPC_TOKEN", "replace-me")
CLIENT_PASSWORD = os.environ.get("GUARDIAN_CLIENT_PASSWORD", "client-demo")
BACKEND_PASSWORD = os.environ.get("GUARDIAN_BACKEND_PASSWORD", "backend-demo")


class Handler(BaseHTTPRequestHandler):
    def do_POST(self):
        if self.headers.get("Authorization") != f"Bearer {TOKEN}":
            self.reply(401, {"error": "unauthorized"})
            return
        length = int(self.headers.get("Content-Length", "0"))
        body = json.loads(self.rfile.read(length) or b"{}")
        if self.path == "/v1/client-auth/verify":
            self.reply(200, {
                "allowed": bool(body.get("username"))
                and body.get("password") == CLIENT_PASSWORD
            })
        elif self.path == "/v1/credentials/resolve":
            self.reply(200, {"type": "password", "password": BACKEND_PASSWORD})
        else:
            self.reply(404, {"error": "not found"})

    def reply(self, status, body):
        payload = json.dumps(body).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(payload)))
        self.end_headers()
        self.wfile.write(payload)

    def log_message(self, fmt, *args):
        print(fmt % args)


if __name__ == "__main__":
    ThreadingHTTPServer(("127.0.0.1", 9000), Handler).serve_forever()

