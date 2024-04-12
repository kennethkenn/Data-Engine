import argparse
import subprocess
import sys


def parse_args():
    parser = argparse.ArgumentParser(description="HPDE benchmark orchestrator")
    parser.add_argument("--iterations", type=int, default=200000)
    parser.add_argument("--duration_ms", type=int, default=0)
    parser.add_argument("--work", type=int, default=128)
    parser.add_argument("--warmup", type=int, default=1000)
    parser.add_argument("--workers", type=int, default=2)
    parser.add_argument("--no_drop", action="store_true")
    parser.add_argument("--bin", default="./hpde_benchmark")
    return parser.parse_args()


def main():
    args = parse_args()
    cmd = [
        args.bin,
        "--iterations",
        str(args.iterations),
        "--work",
        str(args.work),
        "--workers",
        str(args.workers),
        "--warmup",
        str(args.warmup),
    ]
    if args.duration_ms:
        cmd += ["--duration_ms", str(args.duration_ms)]
    if args.no_drop:
        cmd.append("--no_drop")

    print("Running:", " ".join(cmd))
    result = subprocess.run(cmd, capture_output=True, text=True)
    print(result.stdout, end="")
    if result.returncode != 0:
        print(result.stderr, end="", file=sys.stderr)
    return result.returncode


if __name__ == "__main__":
    raise SystemExit(main())
