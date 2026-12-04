#!/usr/bin/env python3
"""Writes a synthetic log for the benchmarks, one event per line:

    2026-12-01 10:00:01 web3 ERROR payments 512 timeout talking to db

The fields are the date, the time, the host, the level, the service, the latency in milliseconds
and a message of a few words. The same seed always gives the same bytes.

The word ERROR appears only as a level and the latency is always a whole number, so
`grep -F 'ERROR' | awk '$6 >= 500'` asks the same question as
`logsift '$4 == "ERROR" and $6 >= 500'`.

usage: gen_log.py --size 1G --seed 1 --out build-bench/logs/1G.log
"""

import argparse
import datetime
import random

START = datetime.datetime(2026, 12, 1, tzinfo=datetime.UTC)
HOSTS = [f"web{n}" for n in range(1, 9)] + [f"api{n}" for n in range(1, 5)]
SERVICES = ["payments", "auth", "search", "checkout", "inventory", "shipping", "users", "gateway"]

# Each level has its own messages, its share of the lines, and its typical latency in milliseconds.
LEVELS = {
    "INFO": (70, 40, ["request ok", "served from cache", "user signed in", "order created",
                      "payment accepted", "search returned results"]),
    "DEBUG": (15, 20, ["cache lookup", "opened connection to db", "pool has 32 connections"]),
    "WARN": (10, 150, ["slow query on orders table", "retrying after timeout",
                       "queue depth above 1000"]),
    "ERROR": (5, 400, ["timeout talking to db", "connection refused by upstream",
                       "read timeout from payments api", "disk full on /var",
                       "empty response from auth"]),
}

BATCH = 100_000  # lines made and written at a time


def parse_size(text):
    """1G, 512M, 64K or a plain number of bytes. A K is 1024 bytes."""
    units = {"K": 1 << 10, "M": 1 << 20, "G": 1 << 30}
    if text[-1].upper() in units:
        return int(text[:-1]) * units[text[-1].upper()]
    return int(text)


def make_lines(rng, seconds):
    """BATCH lines starting at `seconds` past START. Gives back the text and the next second."""
    levels = rng.choices(list(LEVELS), weights=[share for share, _, _ in LEVELS.values()], k=BATCH)
    hosts = rng.choices(HOSTS, k=BATCH)
    services = rng.choices(SERVICES, k=BATCH)
    stamp = (START + datetime.timedelta(seconds=seconds)).strftime("%Y-%m-%d %H:%M:%S")
    lines = []
    for level, host, service in zip(levels, hosts, services):
        # About 20 lines a second, so a 4 GB file covers about a month.
        if rng.random() < 0.05:
            seconds += 1
            stamp = (START + datetime.timedelta(seconds=seconds)).strftime("%Y-%m-%d %H:%M:%S")
        _, typical_ms, messages = LEVELS[level]
        latency = int(rng.expovariate(1 / typical_ms))
        lines.append(f"{stamp} {host} {level} {service} {latency} {rng.choice(messages)}\n")
    return "".join(lines), seconds


def write_log(path, size, seed):
    """Writes whole lines until the next batch would pass `size`, then as many as still fit."""
    rng = random.Random(seed)
    seconds = 0
    written = 0
    with open(path, "wb") as out:
        while written < size:
            text, seconds = make_lines(rng, seconds)
            chunk = text.encode()
            if written + len(chunk) > size:
                chunk = chunk[: chunk.rfind(b"\n", 0, size - written) + 1]
            if not chunk:
                break
            out.write(chunk)
            written += len(chunk)


def main():
    parser = argparse.ArgumentParser(description="Write a synthetic log for the benchmarks.")
    parser.add_argument("--size", required=True, help="such as 1G, 512M or 64K (K = 1024 bytes)")
    parser.add_argument("--seed", required=True, type=int)
    parser.add_argument("--out", required=True)
    args = parser.parse_args()
    write_log(args.out, parse_size(args.size), args.seed)


if __name__ == "__main__":
    main()
