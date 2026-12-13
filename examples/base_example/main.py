from argparse import ArgumentParser
from pathlib import Path

from stl2obj import Stl2Obj


def main():
    parser = ArgumentParser(description="Convert a mesh between STL and OBJ.")
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    Stl2Obj().convert(args.source, args.destination, debug=False)


if __name__ == "__main__":
    main()
