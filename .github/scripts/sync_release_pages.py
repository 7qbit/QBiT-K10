#!/usr/bin/env python3
"""Bring the text of the published releases in line with .github/release-notes.md.

The release named in the notes gets the whole file. Older releases keep their own
change list and only take over the current title and warning block.
"""
import json
import os
import re
import subprocess
import sys
from pathlib import Path

NOTES = Path(__file__).resolve().parent.parent / "release-notes.md"


def split_warning(text):
    """Return the leading quote block and everything after it."""
    lines = text.replace("\r\n", "\n").split("\n")
    end = 0
    while end < len(lines) and lines[end].startswith(">"):
        end += 1
    return "\n".join(lines[:end]), "\n".join(lines[end:])


def new_body(tag, body, notes):
    if f"`{tag}`" in notes:
        return notes
    warning, _ = split_warning(notes)
    _, rest = split_warning(body)
    rest = "\n".join(x for x in rest.split("\n") if not x.startswith("- Receive-only build"))
    return warning + "\n" + rest


def title(tag):
    return f"QBiT-K10 {tag} (PreStable, experimental)"


def gh(*args, stdin=None):
    return subprocess.run(["gh", *args], input=stdin, text=True, check=True,
                          capture_output=True).stdout


def main():
    notes = NOTES.read_text(encoding="utf-8")
    repo = os.environ["GITHUB_REPOSITORY"]
    if not re.search(r"Version `v[^`]+`", notes):
        sys.exit("release notes name no version")
    for release in json.loads(gh("api", f"repos/{repo}/releases?per_page=100")):
        tag = release["tag_name"]
        body = new_body(tag, release["body"], notes)
        if (title(tag), body.strip()) != (release["name"], release["body"].replace("\r\n", "\n").strip()):
            gh("release", "edit", tag, "--title", title(tag), "--notes-file", "-", stdin=body)
            print("updated", tag)


if __name__ == "__main__":
    main()
