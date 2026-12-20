"""Collect the leading copyright/licence notices of the bundled native sources."""
from collections import defaultdict
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
notices = defaultdict(list)
for path in sorted((root / "webkit/Source").rglob("*")):
    if path.suffix not in {".h", ".cpp", ".cc", ".c", ".hpp", ".inc", ".inl", ".idl"}:
        continue
    source = path.read_text(errors="replace")
    lead = re.match(r"(?:\s*(?://[^\n]*|/\*.*?\*/))+", source, re.S)
    if lead and re.search("copyright|license|licence", lead[0], re.I):
        notices[lead[0].strip()].append(path.relative_to(root).as_posix())

with (root / "THIRD_PARTY_NOTICES.md").open("w") as output:
    output.write("# Native source notices\n\nCollected from the bundled source files. See LICENSE.md and the accompanying licence texts for more information.\n")
    for header, paths in notices.items():
        output.write("\n## " + paths[0] + "\n\n")
        if len(paths) > 1:
            output.write(f"This notice also occurs in {len(paths)-1} other files.\n\n")
        output.write("~~~\n" + "\n".join(line.rstrip() for line in header.splitlines()) + "\n~~~\n")
