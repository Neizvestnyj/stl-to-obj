import os
import re
import tomllib
from pathlib import Path
from subprocess import check_output


_COMPONENT = r"(0|[1-9][0-9]*)"
_VERSION = re.compile(rf"{_COMPONENT}\.{_COMPONENT}\.{_COMPONENT}")


def project_version() -> str:
    with Path("pyproject.toml").open("rb") as project:
        return tomllib.load(project)["project"]["version"]


def version_key(version: str) -> tuple[int, int, int] | None:
    match = _VERSION.fullmatch(version)
    if match is None:
        return None
    major, minor, patch = map(int, match.groups())
    return major, minor, patch


def release_notes(version: str) -> str:
    changelog = Path("CHANGELOG.md").read_text(encoding="utf-8")
    heading = rf"^## \[{re.escape(version)}\] - \d{{4}}-\d{{2}}-\d{{2}}$"
    matches = list(re.finditer(heading, changelog, re.MULTILINE))
    if len(matches) != 1:
        raise SystemExit(f'Expected one CHANGELOG.md section "## [{version}] - YYYY-MM-DD"')

    rest = changelog[matches[0].end():]
    notes = re.split(r"^## |^\[[^\]\n]+\]: ", rest, maxsplit=1, flags=re.MULTILINE)[0].strip()
    if not notes:
        raise SystemExit(f"CHANGELOG.md section {version} is empty")
    comparison = (
        rf"^\[{re.escape(version)}\]: (https://github\.com/[^/\s]+/[^/\s]+/compare/\S+\.\.\.v?{re.escape(version)})$"
    )
    links = re.findall(comparison, changelog, re.MULTILINE)
    if len(links) != 1:
        raise SystemExit(f"Expected one GitHub comparison link for version {version} in CHANGELOG.md")
    return f"**Full Changelog**: {links[0]}\n\n{notes}"


def release_tag(commit: str) -> str | None:
    version = project_version()
    candidate = version_key(version)
    if candidate is None:
        return None

    tag = f"v{version}"
    tags = check_output(["git", "tag", "--list", "v*"], text=True).splitlines()
    for existing_tag in tags:
        existing_version = version_key(existing_tag[1:])
        if existing_version is not None and existing_version > candidate:
            return None

    if tag in tags:
        tagged_commit = check_output(
            ["git", "rev-parse", f"refs/tags/{tag}^{{commit}}"], text=True
        ).strip()
        if tagged_commit != commit:
            return None

    release_notes(version)
    return tag


if __name__ == "__main__":
    tag = release_tag(os.environ["CI_SHA"])
    if tag is not None:
        print(tag)
