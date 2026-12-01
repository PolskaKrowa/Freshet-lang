#!/usr/bin/env python3
"""Freshet-lang benchmark driver.

Builds and runs each kernel implementation, checksum-gates every built
implementation, times the program-reported hot region (best of N repetitions),
and writes results.json + results.md.

Implementations:
  freshet         idiomatic Freshet (freshet.fsht)
  freshet_tuned   hand-tuned Freshet (tuned.fsht; optional per kernel)
  idiomatic       idiomatic C++17
  tuned           hand-tuned C++17
  rust            safe Rust

usage:
  benchmarks/bench.py [--kernels k1,k2] [--reps 5] [--workdir DIR]
      [--penstock PATH] [--cxx PATH] [--rustc PATH]
      [--freshet-flags "..."] [--freshet-tuned-flags "--aggressive"]
      [--skip rust] [--timeout 180] [--out results.json] [--list]

A missing toolchain is skipped with a note; an optional missing tuned.fsht
source is reported as -- (not-provided). A build/run failure or checksum
mismatch is a suite failure.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
KDIR = os.path.join(HERE, "kernels")

LANGS = ("freshet", "freshet_tuned", "idiomatic", "tuned", "rust")
FILES = {
    "freshet": "freshet.fsht",
    "freshet_tuned": "tuned.fsht",
    "idiomatic": "idiomatic.cpp",
    "tuned": "tuned.cpp",
    "rust": "safe.rs",
}
LABELS = {
    "freshet": "idiomatic Freshet",
    "freshet_tuned": "hand-tuned Freshet",
    "idiomatic": "idiomatic C++",
    "tuned": "hand-tuned C++",
    "rust": "safe Rust",
}


def log(msg):
    print(msg, flush=True)


def find_tool(flag_val, env_name, path_names, sibling_probe):
    """flag > environment > PATH > sibling checkout probe."""
    if flag_val:
        return flag_val if os.path.isfile(flag_val) or shutil.which(flag_val) else None
    if env_name and os.environ.get(env_name):
        cand = os.environ[env_name]
        return cand if os.path.isfile(cand) or shutil.which(cand) else None
    for name in path_names:
        w = shutil.which(name)
        if w:
            return w
    if sibling_probe:
        here = HERE
        for _ in range(3):
            cand = os.path.join(os.path.dirname(here), sibling_probe)
            if os.path.isfile(cand):
                return cand
            here = os.path.dirname(here)
    return None


def run_cmd(cmd, timeout, cwd=None, env=None):
    try:
        return subprocess.run(cmd, capture_output=True, text=True,
                              timeout=timeout, cwd=cwd, env=env)
    except subprocess.TimeoutExpired:
        return None
    except (FileNotFoundError, OSError):
        return None


def parse_output(output):
    """Parse TIME/CS lines. Returns (time_ns, checksum) or (None, None)."""
    if output is None:
        return None, None
    elapsed = checksum = None
    for line in output.splitlines():
        line = line.strip()
        if line.startswith("TIME ") and elapsed is None:
            try:
                elapsed = int(line[5:].strip())
            except ValueError:
                pass
        elif line.startswith("CS ") and checksum is None:
            checksum = line[3:].strip()
    return elapsed, checksum


def shlex_split(value):
    if not value:
        return []
    import shlex
    return shlex.split(value)


class Toolchain:
    def __init__(self, args):
        self.penstock = find_tool(args.penstock, "PENSTOCK",
                                  ["penstock"], "bin/penstock")
        self.cxx = find_tool(args.cxx, "CXX", ["clang++", "g++", "c++"], None)
        self.rustc = find_tool(args.rustc, "RUSTC", ["rustc"], None)
        self.freshet_flags = shlex_split(args.freshet_flags)
        self.freshet_tuned_flags = shlex_split(args.freshet_tuned_flags)

    def available(self, lang):
        return {
            "freshet": self.penstock,
            "freshet_tuned": self.penstock,
            "idiomatic": self.cxx,
            "tuned": self.cxx,
            "rust": self.rustc,
        }[lang]

    def build(self, lang, source, executable, workdir, timeout):
        if lang in ("freshet", "freshet_tuned"):
            flags = (self.freshet_flags if lang == "freshet"
                     else self.freshet_tuned_flags)
            cmd = [self.penstock] + flags + [source, "-o", executable]
        elif lang in ("idiomatic", "tuned"):
            cmd = [self.cxx, "-O2", "-std=c++17", "-ffp-contract=off",
                   source, "-o", executable, "-lm"]
        else:
            cmd = [self.rustc, "--edition", "2021", "-C", "opt-level=3",
                   source, "-o", executable]
        proc = run_cmd(cmd, timeout, cwd=workdir)
        if proc is None:
            return False, "build timeout or executable unavailable"
        if proc.returncode != 0:
            return False, (proc.stderr or proc.stdout).strip()[-1500:]
        return True, ""


def build_env():
    env = dict(os.environ)
    env.setdefault("FRT_SERIAL_CUTOFF", "256")
    # Only paired parfor regions use this route; ordinary regions are
    # unaffected. --aggressive can emit the paired dispatch call.
    env.setdefault("FRT_SMT_INTERLEAVE", "1")
    return env


def fmt_ns(ns):
    if ns >= 1_000_000_000:
        return "%.2fs" % (ns / 1e9)
    if ns >= 1_000_000:
        return "%.1fms" % (ns / 1e6)
    return "%dus" % (ns // 1000)


def classify_ratio(ratio):
    """Classify first/second: <1 means first is faster."""
    if ratio > 1.05:
        return "loss"
    if ratio < 1 / 1.05:
        return "win"
    return "parity"


def comparison_cell(comparison):
    if not comparison:
        return ""
    return "%s (%.2fx)" % (comparison["verdict"], comparison["ratio"])


def write_markdown(path, results):
    lines = [
        "# Freshet-lang benchmark results (fsht-03:03)", "",
        "Best of the configured repetitions, hot-region time "
        "(program-reported `TIME`). `CS` must agree across every built "
        "implementation — a disagreement is a suite failure. Optional "
        "hand-tuned Freshet sources that are not present are shown as `--`.", "",
        "| kernel | idiomatic Freshet | hand-tuned Freshet | idiomatic C++ | "
        "hand-tuned C++ | safe Rust | tuned Freshet vs idiomatic | "
        "Freshet vs idiomatic C++ | vs hand-tuned C++ | vs Rust |",
        "|---|---|---|---|---|---|---|---|---|---|",
    ]
    for row in results:
        def cell(lang):
            status = row["status"].get(lang)
            if status == "ok":
                return fmt_ns(row["times"][lang])
            if status in ("skipped", "not-provided"):
                return "--"
            return "FAIL"

        def verdict(lang):
            if (row["status"].get(lang) != "ok" or
                    row["status"].get("freshet") != "ok"):
                return ""
            ratio = row["times"]["freshet"] / row["times"][lang]
            return "%s (%.2fx)" % (row["verdicts"][lang], ratio)

        lines.append("| %s | %s | %s | %s | %s | %s | %s | %s | %s | %s |" % (
            row["kernel"], cell("freshet"), cell("freshet_tuned"),
            cell("idiomatic"), cell("tuned"), cell("rust"),
            comparison_cell(row.get("freshet_tuned_comparison")),
            verdict("idiomatic"), verdict("tuned"), verdict("rust")))

    lines += ["", "Notes:"]
    for row in results:
        for note in row["notes"]:
            lines.append("- `%s`: %s" % (row["kernel"], note))
    if not any(row["notes"] for row in results):
        lines.append("- none")
    with open(path, "w", encoding="utf-8") as stream:
        stream.write("\n".join(lines) + "\n")


def main():
    parser = argparse.ArgumentParser(description="Freshet-lang benchmark suite")
    parser.add_argument("--kernels", help="comma-separated subset")
    parser.add_argument("--reps", type=int, default=5)
    parser.add_argument("--workdir", default="/tmp/freshet-lang-bench")
    parser.add_argument("--penstock")
    parser.add_argument("--cxx")
    parser.add_argument("--rustc")
    parser.add_argument("--freshet-flags", default="--aggressive",
                        help="Penstock flags for idiomatic Freshet "
                             "(default: --aggressive)")
    parser.add_argument("--freshet-tuned-flags", default="--aggressive",
                        help="Penstock flags for hand-tuned Freshet "
                             "(default: --aggressive)")
    parser.add_argument("--skip", default="",
                        help="comma-separated implementation IDs to skip")
    parser.add_argument("--timeout", type=int, default=180)
    parser.add_argument("--out", default=None, help="results.json path")
    parser.add_argument("--list", action="store_true")
    args = parser.parse_args()

    if args.reps < 1:
        log("--reps must be at least 1")
        return 2

    kernels = sorted(
        name for name in os.listdir(KDIR)
        if os.path.isfile(os.path.join(KDIR, name, "kernel.json"))
    )
    if args.kernels:
        requested = [name.strip() for name in args.kernels.split(",")
                     if name.strip()]
        unknown = [name for name in requested if name not in kernels]
        if unknown:
            log("unknown kernels: %s (have: %s)" %
                (unknown, ", ".join(kernels)))
            return 2
        kernels = requested
    if args.list:
        log("\n".join(kernels))
        return 0

    skip = {item.strip() for item in args.skip.split(",") if item.strip()}
    invalid_skip = sorted(skip.difference(LANGS))
    if invalid_skip:
        log("unknown --skip implementation(s): %s (have: %s)" %
            (", ".join(invalid_skip), ", ".join(LANGS)))
        return 2

    toolchain = Toolchain(args)
    log("Freshet-lang benchmarks (fsht-03:03)")
    for lang in LANGS:
        if lang in skip:
            state = "skipped by --skip"
        elif not toolchain.available(lang):
            state = "toolchain not found -> skipped"
        else:
            state = str(toolchain.available(lang))
        log("  %-18s %s" % (LABELS[lang] + ":", state))
    log("")

    os.makedirs(args.workdir, exist_ok=True)
    results = []
    failures = 0

    for kernel in kernels:
        kernel_dir = os.path.join(KDIR, kernel)
        with open(os.path.join(kernel_dir, "kernel.json"),
                  encoding="utf-8") as stream:
            metadata = json.load(stream)
        row = {
            "kernel": kernel,
            "title": metadata.get("title", ""),
            "cs_type": metadata.get("cs"),
            "times": {}, "cs": {}, "status": {},
            "fail": False, "notes": [],
        }
        reference_checksum = None

        for lang in LANGS:
            if lang in skip or not toolchain.available(lang):
                row["status"][lang] = "skipped"
                continue

            source = os.path.join(kernel_dir, FILES[lang])
            if not os.path.isfile(source):
                row["status"][lang] = "not-provided"
                continue

            executable = os.path.join(args.workdir, "%s_%s" % (kernel, lang))
            ok, error = toolchain.build(lang, source, executable,
                                        args.workdir, args.timeout)
            if not ok:
                row["status"][lang] = "build-failed"
                row["fail"] = True
                row["notes"].append("%s build failed: %s" %
                                    (lang, error[:300]))
                failures += 1
                continue

            best_time = None
            checksum_seen = None
            failed_run = False
            for _ in range(args.reps):
                proc = run_cmd([executable], timeout=args.timeout,
                               cwd=args.workdir, env=build_env())
                if proc is None or proc.returncode != 0:
                    failed_run = True
                    row["notes"].append("%s run failed (rc=%s)" % (
                        lang, "timeout" if proc is None else proc.returncode))
                    break
                elapsed, checksum = parse_output(proc.stdout)
                if elapsed is None or checksum is None:
                    failed_run = True
                    row["notes"].append(
                        "%s violated the TIME/CS contract: %r" %
                        (lang, (proc.stdout or "")[:120]))
                    break
                if checksum_seen is None:
                    checksum_seen = checksum
                elif checksum_seen != checksum:
                    failed_run = True
                    row["notes"].append("%s unstable checksum" % lang)
                    break
                best_time = (elapsed if best_time is None
                             else min(best_time, elapsed))

            if failed_run:
                row["status"][lang] = "run-failed"
                row["fail"] = True
                failures += 1
                continue

            row["status"][lang] = "ok"
            row["times"][lang] = best_time
            row["cs"][lang] = checksum_seen
            if reference_checksum is None:
                reference_checksum = checksum_seen
            elif checksum_seen != reference_checksum:
                row["fail"] = True
                row["notes"].append(
                    "CHECKSUM MISMATCH within %s (first=%s, %s=%s)" %
                    (kernel, reference_checksum, lang, checksum_seen))
                failures += 1

        # Compare the idiomatic Freshet baseline with other languages.
        verdicts = {}
        if row["status"].get("freshet") == "ok":
            baseline_time = row["times"]["freshet"]
            for lang in ("idiomatic", "tuned", "rust"):
                if row["status"].get(lang) != "ok":
                    continue
                ratio = baseline_time / row["times"][lang]
                verdicts[lang] = classify_ratio(ratio)
        row["verdicts"] = verdicts

        # A dedicated comparison reports the improvement direction clearly:
        # ratio < 1.0 means hand-tuned Freshet is faster than idiomatic Freshet.
        if (row["status"].get("freshet") == "ok" and
                row["status"].get("freshet_tuned") == "ok"):
            ratio = (row["times"]["freshet_tuned"] /
                     row["times"]["freshet"])
            row["freshet_tuned_comparison"] = {
                "ratio": ratio,
                "verdict": classify_ratio(ratio),
            }
        else:
            row["freshet_tuned_comparison"] = None

        results.append(row)
        summary = "  %-14s" % kernel
        for lang in LANGS:
            state = row["status"].get(lang)
            if state != "ok":
                summary += "%-12s" % ("--" if state in
                                      ("skipped", "not-provided") else "FAIL")
            else:
                summary += "%-12s" % fmt_ns(row["times"][lang])
        log(summary + "   " + ("FAIL" if row["fail"] else "ok"))
        for note in row["notes"]:
            log("      ! " + note)

    out_json = args.out or os.path.join(args.workdir, "results.json")
    out_parent = os.path.dirname(os.path.abspath(out_json))
    os.makedirs(out_parent, exist_ok=True)
    with open(out_json, "w", encoding="utf-8") as stream:
        json.dump({
            "driver": os.path.abspath(__file__),
            "reps": args.reps,
            "results": results,
        }, stream, indent=2)
    markdown_path = os.path.splitext(out_json)[0] + ".md"
    write_markdown(markdown_path, results)
    log("")
    log("results: %s" % out_json)
    log("summary: %s" % markdown_path)
    if failures:
        log("%d failure(s) — see notes above" % failures)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
