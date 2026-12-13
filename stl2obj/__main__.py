import argparse
import sys
from collections.abc import Sequence

from . import convert, stl_mode_converter


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        prog="stl2obj",
        description="Convert between STL and OBJ or between ASCII and binary STL.",
    )
    parser.add_argument("src", help="source mesh path")
    parser.add_argument("dst", help="destination mesh path")
    parser.add_argument(
        "--mode",
        choices=("AUTO", "ASCII", "BIN"),
        help="input encoding for STL-to-STL conversion (AUTO detects it)",
    )
    args = parser.parse_args(argv)

    try:
        if args.mode is None:
            convert(args.src, args.dst)
        else:
            stl_mode_converter(args.src, args.dst, args.mode)
    except (OSError, RuntimeError, TypeError, ValueError) as error:
        print(f"{parser.prog}: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
