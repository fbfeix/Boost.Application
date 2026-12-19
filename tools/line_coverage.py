#!/usr/bin/env python3
"""Line coverage of include/boost/application from gcov JSON.

A line counts once. When several translation units compile the same header,
the highest count wins. Files outside that tree are ignored. The process
exits 1 when there is nothing to measure or the percentage is under --min.
"""

import argparse
import json
import os
import subprocess
import sys
from pathlib import Path

SCRIPT = Path(__file__).resolve()
HEADER = "include/boost/application/"


def summarize(documents):
    counts = {}
    for document in documents:
        for entry in document.get("files", []):
            path = entry.get("file", "").replace("\\", "/")
            if HEADER not in path:
                continue
            for line in entry.get("lines", []):
                key = (path, line["line_number"])
                count = line.get("count") or 0
                previous = counts.get(key)
                if previous is None or count > previous:
                    counts[key] = count
    total = len(counts)
    covered = sum(1 for count in counts.values() if count > 0)
    return covered, total


def below_floor(covered, total, minimum):
    if total <= 0:
        return True
    return covered * 100 < total * minimum


def documents_from_build(build_dir):
    documents = []
    for dirpath, _, filenames in os.walk(build_dir):
        for name in filenames:
            if not name.endswith(".gcda"):
                continue
            completed = subprocess.run(
                ["gcov", "--json-format", "--stdout", "-o", dirpath,
                 os.path.join(dirpath, name)],
                check=True, capture_output=True, text=True)
            documents.append(json.loads(completed.stdout))
    return documents


def documents_from_json(paths):
    documents = []
    for path in paths:
        documents.append(json.loads(Path(path).read_text(encoding="utf-8")))
    return documents


def report(covered, total, minimum):
    if total <= 0:
        print("no application headers were measured", file=sys.stderr)
        return 1
    percent = covered * 100 / total
    print(f"{covered}/{total} lines ({percent:.1f}%)")
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with open(summary, "a", encoding="utf-8") as handle:
            handle.write(f"Header line coverage: {covered}/{total} ({percent:.1f}%)\n")
    if below_floor(covered, total, minimum):
        print(f"line coverage {percent:.1f}% is below {minimum}%", file=sys.stderr)
        return 1
    return 0


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build_dir", nargs="?")
    parser.add_argument("--json", action="append", default=[])
    parser.add_argument("--min", type=int, required=True)
    args = parser.parse_args(argv)
    if not args.build_dir and not args.json:
        parser.error("pass a build directory or at least one --json file")
    documents = documents_from_json(args.json)
    if args.build_dir:
        documents.extend(documents_from_build(args.build_dir))
    covered, total = summarize(documents)
    return report(covered, total, args.min)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
