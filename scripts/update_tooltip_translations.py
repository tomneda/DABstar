#!/usr/bin/env python3
"""
Updates the tooltip translations in res/i18n/*.ts after tooltips were added or changed.

Only tooltips are translated in DABstar (see README.md). So this script calls lupdate and removes all texts of the
.ui files which are not used as a tooltip. In the C++ code tr() is only used for tooltips, so all its texts are kept.

Usage: scripts/update_tooltip_translations.py [path to the lupdate of Qt 6]

Exit code: 0 = all texts are translated, 1 = there are open translations, 2 = error
"""
import re
import subprocess
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC_DIR = ROOT / "src"
TS_DIR = ROOT / "res" / "i18n"


def find_lupdate():
    candidates = sys.argv[1:2] or ["lupdate6", "lupdate-qt6", "/usr/lib/qt6/bin/lupdate", "lupdate"]
    for candidate in candidates:
        try:
            version = subprocess.run([candidate, "-version"], capture_output=True, text=True, check=True).stdout
        except (OSError, subprocess.CalledProcessError):
            continue
        if re.search(r"version 6\.", version):
            return candidate
    print("No lupdate of Qt 6 found, provide its path as argument", file=sys.stderr)
    sys.exit(2)


def read_ui_texts():
    """returns the tooltips and the other translatable texts of the .ui files per context (= class name)"""
    tooltips, others = {}, {}
    for ui_file in SRC_DIR.rglob("*.ui"):
        root = ET.parse(ui_file).getroot()
        context = root.findtext("class")
        tooltip_elems = {s for p in root.iter("property") if p.get("name") == "toolTip" for s in p.iter("string")}
        for elem in root.iter("string"):
            if elem.text and elem.get("notr") != "true":
                (tooltips if elem in tooltip_elems else others).setdefault(context, set()).add(elem.text)
    return tooltips, others


def update_ts_file(ts_file, lupdate, tooltips, others):
    """returns the number of open translations"""
    subprocess.run([lupdate, "-silent", "-no-obsolete", "-locations", "absolute", str(SRC_DIR), "-ts", str(ts_file)], check=True)
    tree = ET.parse(ts_file)
    root = tree.getroot()
    num_all, num_open = 0, 0

    for context in list(root.findall("context")):
        name = context.findtext("name")
        for message in list(context.findall("message")):
            source = message.findtext("source")
            locations = message.findall("location")
            is_code = any(not loc.get("filename").endswith(".ui") for loc in locations)
            is_tooltip = source in tooltips.get(name, set())

            if not is_code and not is_tooltip:
                context.remove(message)
                continue

            if source in others.get(name, set()):
                print(f"WARNING: text is used as tooltip and as other GUI text, both would be translated: {name}: {source}")

            for location in locations:
                message.remove(location)  # the line numbers would cause needless changes in the file

            num_all += 1
            if message.find("translation").get("type") == "unfinished":
                num_open += 1
                print(f"open: {name}: {source}")

        if context.find("message") is None:
            root.remove(context)

    ET.indent(tree, "    ")
    body = ET.tostring(root, encoding="unicode")
    ts_file.write_text(f'<?xml version="1.0" encoding="utf-8"?>\n<!DOCTYPE TS>\n{body}\n', encoding="utf-8")
    print(f"{ts_file.relative_to(ROOT)}: {num_all} texts, {num_open} open")
    return num_open


def main():
    lupdate = find_lupdate()
    tooltips, others = read_ui_texts()
    num_open = sum(update_ts_file(ts_file, lupdate, tooltips, others) for ts_file in sorted(TS_DIR.glob("*.ts")))
    return 1 if num_open else 0


if __name__ == "__main__":
    sys.exit(main())
