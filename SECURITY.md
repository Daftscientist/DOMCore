# Security

DOMCore parses HTML and XML in native code. A bug in the parser or the tree can be a memory-safety bug. The library does not sandbox the input and does not execute script. If you parse untrusted markup, run the process with the privileges you would give any native parser of that input.

## Reporting

Please report a vulnerability privately through [GitHub security advisories](https://github.com/Daftscientist/DOMCore/security/advisories/new) for this repository. Do not open a public issue for an unfixed memory-safety bug.

Include a short description, a crashing or incorrect input if you have one, and the revision you built. We will acknowledge the report and agree on a disclosure window before a fix is public.

## What this is not

There is no network stack, no JavaScript engine, and no browser sandbox in this tree. Reports about the absence of those features are product gaps, tracked as ordinary issues, not security incidents. Historical WebKit vulnerabilities in revisions that still contained WebCore do not apply to the current sources; those sources were removed.
