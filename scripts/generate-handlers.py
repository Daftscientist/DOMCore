"""Extract synthetic handler names from the pinned WebRef inventory."""
import csv
import json
from pathlib import Path

root = Path(__file__).resolve().parents[1]
names = {}
with (root / "docs/audit/document-apis.csv").open() as source:
    for row in csv.DictReader(source):
        cls = row["Interface"]
        if cls in ("Document", "HTMLElement", "Animation") and ("attribute EventHandler on" in row["Declaration"] or row["Name"] == "onerror"):
            names.setdefault(cls, set()).add(row["Name"])
(root / "sdk/domcore/handlers.json").write_text(json.dumps(
    {key: sorted(values) for key, values in names.items()}, indent=2, sort_keys=True) + "\n")
