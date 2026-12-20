# Licensing: obligations and release checklist

Not legal advice. Have a lawyer review this before distributing binaries, especially the static-linking and relinking points.

## What applies

DOMCore (originally Margen) is a derivative of WebKit. The license map is in `LICENSE.md`; attribution and the trademark statement are in `NOTICE.md`.

This repository is initially private. Review all applicable obligations before sharing the source or distributing any packages or binaries; visibility alone does not determine whether a distribution occurs.

**When Margen is distributed** (LGPL 2.1; verify against the full text in `COPYING.LGPL-2.1`):

1. **Source.** Recipients get the complete corresponding source of the LGPL-covered library, including every Margen modification (or a written offer, valid for at least three years). The simplest way is a public repository at the exact release tag, linked from the package metadata.
2. **Modification notices (section 2a).** Every modified LGPL file carries a prominent notice that it was changed, and the date. The initial list of modified files is in [UPSTREAM-CHANGES.tsv](UPSTREAM-CHANGES.tsv) (status `M`); update the list for subsequent changes and review required notices.
3. **Keep notices.** All copyright and licence headers stay. Binary distributions include the LGPL text and the notices of the BSD and other bundled components (`THIRD_PARTY_NOTICES.md`, generated from the third-party directories that remain in the tree at release; many, such as ANGLE and pdf.js, are removed in Phase 1).
4. **Relinking (section 6).** Applications that use the library can have any licence, but users must be able to modify the library and relink the application against it. Ship `libmargen` as a shared library (simplest), or ship the object files needed to relink. Language packages that bundle the shared library satisfy this if a user can swap in their own build; document how.
5. **No extra restrictions** on the library, such as terms that forbid debugging a modified build.

**Why Margen's own code is LGPL-2.1-or-later.** Code that becomes part of the same library as WebCore must be distributed under the LGPL as a whole, so the new library code uses the same licence. Applications built on Margen are not affected.

**Naming.** Renaming is fine; the licence does not restrict the name. "WebKit" is Apple's trademark: use it descriptively ("based on WebKit"), do not imply endorsement, and keep the disclaimer in `NOTICE.md`.

**Mixed licences inside the tree.** WebCore, WTF and JavaScriptCore files are mostly LGPL-2-or-later with some BSD-2-clause files. All are compatible with LGPL distribution; keep each file's header. Nobody has audited the third-party directories for anything incompatible (for example GPL-only code); the checklist includes a scan.

## Release checklist (before the first binary distribution or the public flip)

- [ ] Run a licence scan over the shipped file set (SPDX identifiers and headers); investigate anything that is not LGPL-compatible.
- [ ] Add modification notices to every modified LGPL file (script, driven by the upstream change manifest and subsequent changes).
- [ ] Generate `THIRD_PARTY_NOTICES.md` from the third-party directories still present.
- [ ] Decide the copyright holder name for Margen files (placeholder: "Margen contributors") and set the real git author identity.
- [ ] Re-check tracked files and history for machine-specific or personal details (the imported repository starts with a new root commit).
- [ ] Choose the distribution form that satisfies relinking (shared library) and document how to swap it in each language package.
- [ ] Legal review.
- [ ] Tag the release; ensure recipients have the corresponding source and required notices.

## Replacing the shared library

Build a compatible revision from the corresponding tag with scripts/build-sdk.sh. For native applications, replace lib/libdomcore.so in the unpacked SDK or relink using the replacement library directory. For Python, locate the package with `python -c 'import domcore; print(domcore.__file__)'`. With the interpreter stopped, back up and replace libdomcore.so in that directory with build/profile-core/sdk/libdomcore.so. Restart the process and run the binding tests. Keep ABI signatures and ownership conventions compatible. The public distribution review above remains open.
