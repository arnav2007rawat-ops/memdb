from pathlib import Path
import subprocess
import sys


PROJECT_ROOT = Path(__file__).resolve().parent.parent
BUILD_DIR = PROJECT_ROOT / "build"


def server_path():
    candidates = [
        BUILD_DIR / "memdb_server",
        BUILD_DIR / "memdb_server.exe",
        BUILD_DIR / "Debug" / "memdb_server.exe",
        BUILD_DIR / "Release" / "memdb_server.exe",
    ]
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    raise FileNotFoundError("memdb_server executable")


def main():
    if len(sys.argv) < 2 or len(sys.argv) > 4:
        print("Usage: python scripts/dev.py <file> [port] [ttl_ms]",
              file=sys.stderr)
        return 2

    try:
        subprocess.run(
            [
                "cmake",
                "-S",
                ".",
                "-B",
                str(BUILD_DIR),
            ],
            cwd=PROJECT_ROOT,
            check=True,
        )
        subprocess.run(
            [
                "cmake",
                "--build",
                str(BUILD_DIR),
                "--target",
                "memdb_server",
                "--parallel",
            ],
            cwd=PROJECT_ROOT,
            check=True,
        )
        subprocess.run(
            [str(server_path()), *sys.argv[1:]],
            cwd=PROJECT_ROOT,
            check=True,
        )
    except FileNotFoundError as error:
        print(f"Required command or executable not found: {error.filename}",
              file=sys.stderr)
        return 1
    except subprocess.CalledProcessError as error:
        return error.returncode

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
