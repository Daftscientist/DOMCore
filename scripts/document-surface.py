"""Compare the installed Document class with the pinned WebRef declarations."""
import csv
import inspect
from pathlib import Path
from domcore import Document, Window

window = Window()

docs = Path(__file__).resolve().parents[1] / "docs"
with (docs / "audit/document-apis.csv").open() as source:
    rows = [row for row in csv.DictReader(source) if row["Interface"] == "Document"]

with (docs / "document-surface.csv").open("w", newline="") as dest:
    writer = csv.writer(dest, lineterminator="\n")
    writer.writerow(["Spec", "Member", "Kind", "Python declaration", "WebRef declaration"])
    for row in rows:
        name, kind = row["Name"], row["Kind"]
        attr = inspect.getattr_static(Document, name, None)
        if kind == "constructor":
            matches = callable(window.Document)
        elif kind == "operation":
            owner = window.Document if row["Declaration"].startswith("static ") else Document
            matches = callable(getattr(owner, name, None))
        else:
            matches = isinstance(attr, property) and attr.fget and (kind == "readonly" or attr.fset)
        status = "matched" if matches else "missing" if attr is None else "different kind"
        writer.writerow([row["Spec"], name, kind, status, row["Declaration"]])
