import argparse
import math
import sys
from collections.abc import Sequence
from pathlib import Path

from . import convert, stl_mode_converter


def _weld_tolerance(value: str) -> float | None:
    if value == "off":
        return None
    try:
        tolerance = float(value)
    except ValueError:
        pass
    else:
        if math.isfinite(tolerance) and tolerance >= 0:
            return tolerance
    raise argparse.ArgumentTypeError("expected a finite nonnegative distance or 'off'")


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        prog="stl2obj",
        description="Convert between STL and OBJ or between ASCII and binary STL.",
    )
    parser.add_argument("src", help="source mesh path")
    parser.add_argument("dst", help="destination mesh path")
    parser.add_argument(
        "--strict",
        action="store_true",
        help="reject empty meshes and zero-area triangles",
    )
    options = parser.add_mutually_exclusive_group()
    options.add_argument(
        "--mode",
        choices=("AUTO", "ASCII", "BIN"),
        help="input encoding for STL-to-STL conversion (AUTO detects it)",
    )
    options.add_argument(
        "--weld-tolerance",
        type=_weld_tolerance,
        default=1e-4,
        metavar="DISTANCE|off",
        help="STL to OBJ vertex distance (default 1e-4, 0 for exact matches, off to keep every corner)",
    )
    args = parser.parse_args(argv)
    if args.weld_tolerance != 1e-4 and Path(args.src).suffix.lower() == ".obj":
        parser.error("--weld-tolerance can only be changed for STL to OBJ")

    try:
        if args.mode is None:
            convert(
                args.src,
                args.dst,
                weld_tolerance=args.weld_tolerance,
                strict=args.strict,
            )
        else:
            stl_mode_converter(args.src, args.dst, args.mode, strict=args.strict)
    except (OSError, RuntimeError, TypeError, ValueError) as error:
        print(f"{parser.prog}: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
