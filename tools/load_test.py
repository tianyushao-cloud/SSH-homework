#!/usr/bin/env python3
"""Open N authenticated SSH sessions and hold them; requires asyncssh."""
import argparse
import asyncio
import time
import asyncssh


async def connect_one(args, ready, failures):
    try:
        conn = await asyncssh.connect(
            args.host, args.port, username=args.username, password=args.password,
            known_hosts=None, login_timeout=args.timeout)
        ready.append(conn)
    except Exception as exc:
        failures.append(repr(exc))


async def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("-n", type=int, default=1000)
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=2222)
    parser.add_argument("--username", default="tester@dev")
    parser.add_argument("--password", default="client-demo")
    parser.add_argument("--timeout", type=float, default=20)
    parser.add_argument("--hold", type=float, default=30)
    args = parser.parse_args()
    ready, failures = [], []
    started = time.monotonic()
    await asyncio.gather(
        *(connect_one(args, ready, failures) for _ in range(args.n)))
    elapsed = time.monotonic() - started
    print(f"connected={len(ready)} failed={len(failures)} elapsed={elapsed:.2f}s")
    if failures:
        print("first_failure=", failures[0])
    await asyncio.sleep(args.hold)
    for connection in ready:
        connection.close()
    await asyncio.gather(*(c.wait_closed() for c in ready))
    if len(ready) != args.n:
        raise SystemExit(1)


if __name__ == "__main__":
    asyncio.run(main())

