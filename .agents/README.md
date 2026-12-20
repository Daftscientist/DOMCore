# Working on DOMCore

Keep the public entry point short. Follow the language links in README.md and verify installation from a clean directory before claiming support. The six guides use the same card, extraction and overflow tasks. Update examples and guides together. Leave the ABI under integration tests.

Use scripts/generate-bindings.py for changes to the source Web IDL manifest. scripts/generate-native.py and scripts/generate-clients.py read that manifest. Edit the generators and sdk/bindings templates, never build outputs. Run the packaged checks in CONTRIBUTING.md. A linked symbol or an incidental call does not establish conformance.

Preserve the engine thread and WebCore identity rules. Check callback reentry, error propagation, last-owner release and shared-object access after binding changes. Record upstream changes and retain licenses.
