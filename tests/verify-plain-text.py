#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Every piece of text on screen says how its words are read.

Left to itself, QML's Text reads markup: a window, song or event titled
"<img src=...>" makes the desktop fetch that picture from the internet, and a
file named with a tag shows without it. A web page chooses its window's title,
so any Text whose words come from anywhere but a fixed sentence names its
textFormat: Text.PlainText, or another format where it writes, and escapes, the
markup itself.

A heading also says its name: given a role of its own, Text no longer lends the
screen reader its words, and the heading is met without any.
"""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ELEMENT = re.compile(r"(?<![\w.])(?:\w+\.)?(?:Text|Label|Heading)\s*\{")
NOT_SHIPPED = re.compile(r"(^|/)(tests?|autotests|docs|tools|preview|design)/")
FIXED = re.compile(r'text\s*:\s*(?:[\w.]*i18n\w*\()?"[^"<&]*"(?:,\s*"[^"<&]*")*\)?\s*(?:[;}].*)?$')


def own_bindings(source, start):
    """The element's own lines, without the elements inside it."""
    depth, quote, i, out = 1, None, start, []
    while i < len(source) and depth:
        c = source[i]
        if quote:
            if c == "\\":
                out.append(c)
                i += 1
                c = source[i]
            elif c == quote:
                quote = None
        elif c in "\"'`":
            quote = c
        elif source.startswith("//", i):
            i = source.find("\n", i)
            continue
        elif c == "{":
            depth += 1
        elif c == "}":
            depth -= 1
            i += 1
            continue
        if depth == 1:
            out.append(c)
        i += 1
    return "".join(out)


def problems(source):
    for element in ELEMENT.finditer(source):
        line = source[source.rfind("\n", 0, element.start()) + 1:element.start()]
        if line.lstrip().startswith(("//", "*", "/*")):
            continue
        own = own_bindings(source, element.end())
        at = source.count("\n", 0, element.start()) + 1
        if re.search(r"Accessible\.role\s*:[^\n]*Accessible\.Heading", own) and not re.search(r"Accessible\.name\s*:", own):
            yield at, "a screen reader finds no words in this heading; add Accessible.name: text"
        if re.search(r"(?:^|[\s;])textFormat\s*:", own):
            continue
        text = re.search(r"(?:^|[\s;])(text\s*:[^\n]*)", own)
        if not text or not FIXED.match(text.group(1).strip()):
            yield at, "this text doesn't say how its words are read; add textFormat: Text.PlainText"


failed = False
files = subprocess.run(["git", "-C", str(ROOT), "ls-files", "*.qml"], capture_output=True, text=True, check=True)
for name in files.stdout.splitlines():
    path = ROOT / name
    if NOT_SHIPPED.search(name) or not path.is_file():
        continue
    for line, problem in problems(path.read_text(encoding="utf-8")):
        failed = True
        print(f"{name}:{line}: {problem}")
if failed:
    sys.exit(1)
print("Every text says how its words are read.")
