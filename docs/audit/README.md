# Web API declaration audit

The [support guide](../SUPPORT.md) describes tested use cases. Use these tables to investigate individual names.

| Table | Question |
| --- | --- |
| [Document APIs](document-apis.csv) | Is an operation or property declared in the Python interface for a document-related standard? |
| [Interfaces](interfaces.csv) | Which classes are visible? Which interface defines inherited members? |
| [All declarations](members.csv) | What does the installed wheel expose across the full pinned WebRef set? |
| [By specification](summary.csv) | How many declarations have the expected shape? |
| [Behavioral calls](../binding-tests.csv) | Which tests reached a generated getter, setter or method and returned successfully? |

These tables include experimental browser features and services outside DOMCore. A matching name and kind says nothing about arguments, behavior or timing. Browser-only services are outside the compatibility target. An absent Python class may still have internal engine support. Inherited members appear on their declaring interface. Static methods are looked up on the owning Window.

## Reproduce

Install the matching wheel and run these commands from this directory with Python 3.12 and Node 18 or newer.

```sh
npm ci --ignore-scripts
python inventory.py > /tmp/domcore-inventory.json
node audit.cjs /tmp/domcore-inventory.json
python ../../scripts/document-surface.py
python -m pytest -q ../../sdk/tests --binding-report=check
```

The lockfile pins @webref/idl and webidl2. Each row links to the source standard. See [WebRef](https://github.com/w3c/webref) for extraction details.
