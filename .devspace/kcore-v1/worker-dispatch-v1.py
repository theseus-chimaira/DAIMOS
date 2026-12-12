#!/usr/bin/env python3
"""One fixed build/test job at a time per explicitly selected worker."""

import argparse
import concurrent.futures
import json
import os
from pathlib import Path
import queue
import subprocess
import tempfile
import time

JOBS = ("pdp6-gcc", "ka10-gcc", "ka10-kcc", "primary-compiler",
        "provider-lock", "static-libgcc")
HOSTS = ("basilisk", "android")


def ssh_command(host, known_hosts):
    command = ["ssh", "-o", "StrictHostKeyChecking=yes", "-o", "BatchMode=yes",
               "-o", "ForwardAgent=no", "-o", "ConnectTimeout=5"]
    if host == "basilisk":
        return command + ["theseus@192.168.178.90"]
    if host == "android":
        return command + ["-p", "8022", "-o", "UserKnownHostsFile=" + str(known_hosts),
                          "u0_a196@192.168.178.200"]
    raise ValueError("unsupported worker")


def dispatch(jobs, hosts, execute):
    """Consume a shared queue; no concurrent jobs on the same host."""
    pending = queue.Queue()
    for index, job in enumerate(jobs):
        pending.put((index, job))

    def worker(host):
        results = []
        while True:
            try:
                index, job = pending.get_nowait()
            except queue.Empty:
                return results
            result = execute(host, index, job)
            results.append(result)
            # Do not keep assigning work to an unreachable worker.
            if result["exit_code"] in (124, 255):
                return results

    with concurrent.futures.ThreadPoolExecutor(max_workers=len(hosts)) as pool:
        groups = list(pool.map(worker, hosts))
    results = [result for group in groups for result in group]
    while not pending.empty():
        index, job = pending.get_nowait()
        results.append({"index": index, "job": job, "host": None, "exit_code": 125})
    return sorted(results, key=lambda result: result["index"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--hosts", nargs="+", choices=HOSTS, required=True)
    parser.add_argument("--android-known-hosts", type=Path,
                        default=Path.home() / ".devspace/known-hosts-kcore-workers-v1")
    parser.add_argument("--jobs", nargs="+", choices=JOBS, required=True)
    args = parser.parse_args()
    if len(set(args.hosts)) != len(args.hosts):
        parser.error("select each host only once")
    if "android" in args.hosts and not args.android_known_hosts.is_file():
        parser.error("Android's previously verified known-hosts file is required")
    root = Path(os.environ.get("TMPDIR") or Path.home() / "tmp")
    root.mkdir(parents=True, exist_ok=True)
    evidence = Path(tempfile.mkdtemp(prefix="kcore-dispatch-v1.", dir=root))
    script = Path(__file__).with_name("worker-job-v1.sh").read_bytes()
    print("EVIDENCE", evidence, flush=True)

    def execute(host, index, job):
        log = evidence / ("%02d-%s-%s.log" % (index, host, job))
        start = time.monotonic()
        print("START", host, job, flush=True)
        with log.open("wb") as out:
            try:
                command = ssh_command(host, args.android_known_hosts)
                # Job names are fixed enum values, not arbitrary remote commands.
                result = subprocess.run(command + ["sh -s -- " + job], input=script,
                                        stdout=out, stderr=subprocess.STDOUT, timeout=660)
                code = result.returncode
            except subprocess.TimeoutExpired:
                code = 124
            except OSError as error:
                out.write(str(error).encode("ascii", errors="backslashreplace"))
                code = 255
        elapsed = round(time.monotonic() - start, 3)
        print("END", host, job, "exit=%d" % code, "seconds=%.3f" % elapsed, flush=True)
        return {"index": index, "job": job, "host": host, "exit_code": code,
                "seconds": elapsed, "log": log.name}

    results = dispatch(args.jobs, args.hosts, execute)
    (evidence / "results.json").write_text(json.dumps(results, indent=2) + "\n")
    print(json.dumps(results, indent=2))
    return int(any(result["exit_code"] for result in results))


if __name__ == "__main__":
    raise SystemExit(main())
