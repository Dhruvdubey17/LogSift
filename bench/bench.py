#!/usr/bin/env python3
"""Times LogSift against grep and awk on generated logs with hyperfine, and writes the results to
bench/results/<name>.json and the same numbers as Markdown tables to bench/results/<name>.md.

For each log it asks three questions both ways. Before timing a pair it runs both commands once
and stops if they don't print the same answer. Then LogSift answers each question on the largest
log at 1, 2, 4 and 8 threads.

Every command runs with LC_ALL=C, grep's fastest setting, and its output is piped to hyperfine and
thrown away, so each tool writes its whole answer. After each pair it records how much of the log
is in the page cache, since a log too large for memory is read from disk on every run.

usage: bench/bench.py --build build-bench --name 2026-12-04-apple-m3 build-bench/logs/1G.log ...
"""

import argparse
import ctypes
import json
import mmap
import os
import shlex
import subprocess
import tempfile
from pathlib import Path

GREP = "/usr/bin/grep"
AWK = "/usr/bin/awk"
WARMUP = 2
RUNS = 10
THREAD_COUNTS = [1, 2, 4, 8]
ENV = {**os.environ, "LC_ALL": "C"}

# The same question asked of grep and awk and of LogSift. awk prints its groups in no set order,
# so the count answers are compared after sorting their lines.
QUESTIONS = [
    {
        "name": "filter",
        "baseline": GREP + " -F 'ERROR' {log} | " + AWK + " '$6 >= 500'",
        "logsift": "{logsift} {threads}'$4 == \"ERROR\" and $6 >= 500' {log}",
        "sort": False,
    },
    {
        "name": "count by",
        "baseline": GREP + " -F 'ERROR' {log} | " + AWK
        + " '{{c[$5]++}} END {{for (k in c) print k, c[k]}}'",
        "logsift": "{logsift} {threads}'$4 == \"ERROR\" | count by $5' {log}",
        "sort": True,
    },
    {
        "name": "substring",
        "baseline": GREP + " -F 'timeout' {log}",
        "logsift": "{logsift} {threads}'line contains \"timeout\"' {log}",
        "sort": False,
    },
]


def command(question, side, logsift, log, threads=None):
    threads_option = f"--threads {threads} " if threads else ""
    return question[side].format(logsift=logsift, log=shlex.quote(str(log)),
                                 threads=threads_option)


def output_of(*args):
    return subprocess.run(args, capture_output=True, text=True, check=True).stdout.strip()


def answer(shell_command, sort):
    output = subprocess.run(["sh", "-c", shell_command], capture_output=True, env=ENV,
                            check=True).stdout
    return b"".join(sorted(output.splitlines(keepends=True))) if sort else output


def check_same_answer(question, logsift, log):
    """Stops the run when the two commands disagree. Gives back the answer's size."""
    baseline = answer(command(question, "baseline", logsift, log), question["sort"])
    ours = answer(command(question, "logsift", logsift, log), question["sort"])
    if baseline != ours:
        raise SystemExit(f"{question['name']} on {log}: grep and awk printed {len(baseline)} "
                         f"bytes, LogSift {len(ours)}; not timing a pair that disagrees")
    return {"bytes": len(ours), "lines": ours.count(b"\n")}


def time_commands(named_commands):
    """Runs hyperfine on {name: command} and gives back each command's times in seconds."""
    with tempfile.NamedTemporaryFile(suffix=".json") as export:
        args = ["hyperfine", "--shell=sh", "--output=pipe", f"--warmup={WARMUP}",
                f"--runs={RUNS}", f"--export-json={export.name}"]
        for name, shell_command in named_commands.items():
            args += ["--command-name", name, shell_command]
        subprocess.run(args, env=ENV, check=True)
        results = json.load(open(export.name))["results"]
    # hyperfine 2 reports the commands in the order they were given, each with a summary.
    timed = []
    for (name, shell_command), result in zip(named_commands.items(), results):
        wall = result["summary"]["time_wall_clock"]
        timed.append({
            "name": name, "command": shell_command, "median_s": wall["median"],
            "mean_s": wall["mean"], "stddev_s": wall["stddev"], "min_s": wall["min"],
            "max_s": wall["max"],
            "times_s": [run["time_wall_clock"]["value"] for run in result["measurements"]],
            "peak_memory_bytes": result["summary"]["memory_peak_resident"]["max"],
        })
    return timed


def cached_share(log):
    """The share of the log's pages that are in the page cache now, from mincore(2)."""
    libc = ctypes.CDLL(None, use_errno=True)
    libc.mmap.restype = ctypes.c_void_p
    libc.mmap.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.c_int, ctypes.c_int,
                          ctypes.c_int, ctypes.c_long]
    libc.mincore.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.c_char_p]
    libc.munmap.argtypes = [ctypes.c_void_p, ctypes.c_size_t]
    size = log.stat().st_size
    pages = -(-size // mmap.PAGESIZE)
    with open(log, "rb") as file:
        address = libc.mmap(None, size, mmap.PROT_READ, mmap.MAP_SHARED, file.fileno(), 0)
    if address == ctypes.c_void_p(-1).value:
        raise OSError(ctypes.get_errno(), f"can't map {log}")
    status = ctypes.create_string_buffer(pages)
    libc.mincore(address, size, status)
    libc.munmap(address, size)
    return sum(byte & 1 for byte in status.raw) / pages


# shortcut: reads the machine with macOS's sysctl and sw_vers; read /proc to run it on Linux.
def machine():
    def sysctl(name):
        return output_of("sysctl", "-n", name)
    return {
        "model": sysctl("hw.model"),
        "cpu": sysctl("machdep.cpu.brand_string"),
        "cores": int(sysctl("hw.ncpu")),
        "performance_cores": int(sysctl("hw.perflevel0.physicalcpu")),
        "efficiency_cores": int(sysctl("hw.perflevel1.physicalcpu")),
        "memory_bytes": int(sysctl("hw.memsize")),
        "os": f"macOS {output_of('sw_vers', '-productVersion')}",
    }


def build_info(build):
    cache = dict(line.split("=", 1) for line in (build / "CMakeCache.txt").read_text().splitlines()
                 if line.startswith(("CMAKE_CXX_COMPILER:", "CMAKE_BUILD_TYPE:")))
    compiler = cache["CMAKE_CXX_COMPILER:FILEPATH"]
    return {"compiler": output_of(compiler, "--version").splitlines()[0],
            "build_type": cache["CMAKE_BUILD_TYPE:STRING"]}


def tool_versions():
    return {"grep": output_of(GREP, "--version").splitlines()[0],
            "awk": output_of(AWK, "--version").splitlines()[0],
            "hyperfine": output_of("hyperfine", "--version"),
            "logsift_threads": "the default, one per hardware thread"}


def git_commit():
    return {"commit": output_of("git", "rev-parse", "HEAD"),
            "uncommitted_changes": output_of("git", "status", "--porcelain") != ""}


def seconds(value):
    return f"{value:.2f} s"


def size_text(size):
    return f"{size / (1 << 30):.1f} GiB ({size:,} bytes)"


def markdown(results):
    m = results["machine"]
    lines = [
        f"{m['cpu']} ({m['performance_cores']} performance and {m['efficiency_cores']} efficiency "
        f"cores), {m['memory_bytes'] / (1 << 30):.0f} GB of memory, {m['os']}. LogSift built "
        f"with {results['build']['compiler']} ({results['build']['build_type']}) at commit "
        f"{results['git']['commit'][:7]}. {results['tools']['grep']}; {results['tools']['awk']}.",
        "",
        f"Each time is the median of {RUNS} runs after {WARMUP} warmup runs, with `LC_ALL=C` and "
        "the output piped and thrown away. LogSift uses one thread per hardware thread. "
        "\"In cache\" is the share of the log in the page cache just after its runs; the rest "
        "is read from the SSD on every run.",
        "",
        "| Log | Question | grep and awk | LogSift | Speedup | In cache |",
        "|---|---|---|---|---|---|",
    ]
    for pair in results["comparisons"]:
        baseline, ours = pair["results"]
        lines.append(f"| {size_text(pair['log_bytes'])} | {pair['question']} | "
                     f"{seconds(baseline['median_s'])} | {seconds(ours['median_s'])} | "
                     f"{baseline['median_s'] / ours['median_s']:.1f}x | "
                     f"{pair['cached_share_after_runs']:.0%} |")
    scaling = results["scaling"]
    lines += ["", f"LogSift on the {size_text(scaling[0]['log_bytes'])} log by thread count, "
              f"{min(s['cached_share_after_runs'] for s in scaling):.0%} or more of it in cache:",
              "",
              "| Threads | " + " | ".join(s["question"] for s in scaling) + " |",
              "|---|" + "---|" * len(scaling)]
    for row, threads in enumerate(THREAD_COUNTS):
        lines.append(f"| {threads} | "
                     + " | ".join(seconds(s["results"][row]["median_s"]) for s in scaling) + " |")
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description="Time LogSift against grep and awk.")
    parser.add_argument("--build", required=True, type=Path, help="a Release build folder")
    parser.add_argument("--name", required=True, help="the results' file name, without .json")
    parser.add_argument("logs", nargs="+", type=Path)
    args = parser.parse_args()
    logsift = shlex.quote(str(args.build / "logsift"))

    results = {"machine": machine(), "build": build_info(args.build), "tools": tool_versions(),
               "git": git_commit(), "warmup_runs": WARMUP, "timed_runs": RUNS,
               "environment": "LC_ALL=C", "comparisons": [], "scaling": []}
    for log in args.logs:
        for question in QUESTIONS:
            print(f"\n{question['name']} on {log}")
            size = check_same_answer(question, logsift, log)
            results["comparisons"].append({
                "log": log.name, "log_bytes": log.stat().st_size, "question": question["name"],
                "same_answer": True, "answer": size,
                "results": time_commands({
                    "grep and awk": command(question, "baseline", logsift, log),
                    "logsift": command(question, "logsift", logsift, log)}),
                "cached_share_after_runs": cached_share(log),
            })

    largest = max(args.logs, key=lambda log: log.stat().st_size)
    for question in QUESTIONS:
        print(f"\n{question['name']} on {largest} by thread count")
        timed = time_commands({f"{threads} threads": command(question, "logsift", logsift,
                                                             largest, threads)
                               for threads in THREAD_COUNTS})
        for threads, result in zip(THREAD_COUNTS, timed):
            result["threads"] = threads
        results["scaling"].append({"log": largest.name, "log_bytes": largest.stat().st_size,
                                   "question": question["name"], "results": timed,
                                   "cached_share_after_runs": cached_share(largest)})

    out = Path(__file__).parent / "results"
    out.mkdir(exist_ok=True)
    (out / f"{args.name}.json").write_text(json.dumps(results, indent=2) + "\n")
    (out / f"{args.name}.md").write_text(markdown(results))
    print(f"\nwrote {out / args.name}.json and .md")


if __name__ == "__main__":
    main()
