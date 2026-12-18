# Contributing to DOMCore

DOMCore is in early development. Keep changes focused and explain their effect on the document, layout or embedding API. Preserve upstream copyright and licence notices.

- Start with the build instructions in the README when ready to compile.
- For behaviour changes, add or update a regression case in the existing tests.
- Keep the host/engine boundary explicit: application logic and platform services belong to the host.
- See the existing architecture, API and snapshot schema documents in `docs/`. These reflect the inherited Margen baseline.
- Record changes to upstream files and complete the licensing review before a public release.

There is no CI or release automation configured for this initial import.
