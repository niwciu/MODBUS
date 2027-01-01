# CI and release procedure

**Publication is disabled.** All four workflows have read-only repository access. Manual runs create short-lived Actions artifacts only. No run creates tags, releases or Pages deployments.

| Workflow | Trigger | Checks and artifacts |
|---|---|---|
| CI Pipeline | Push, pull request, manual | Unity and gcovr (90% line minimum), formatting, Cppcheck, Lizard, ASan/UBSan, Debug and Release firmware logs, Doxygen HTML |
| Documentation | Push, pull request, manual, Pages call | [Snippets](testing.md), strict MkDocs build, internal links, EN/PL switch and site archive |
| Pages dry run | Manual | Reuses Documentation to build the site archive |
| Release dry run | Manual | Packages `lib/modbus` and `LICENSE` from the selected commit with SHA-256 |

The MIT archive contains the library core and CMake files. For board drivers, templates and examples use the full checkout at the same revision. Check third-party notices separately before redistributing the full tree.

## Verify a revision

1. In Actions select the branch and confirm the commit SHA in both automatic runs. Check every job and download reports within seven days. Firmware checks build the bench projects. Physical HIL is optional.
2. Once the workflow exists on the default branch, use **Run workflow** and choose the branch explicitly. Inspect the site under a project subpath. Download the source artifact, unpack it and run `sha256sum -c SHA256SUMS`.
3. Before any future publication, obtain maintainer approval for a separate workflow change, protected environments and a reviewed commit. Review [migration](migration.md) and update the [changelog](changelog.md). Use vMAJOR.MINOR.PATCH for incompatible changes, compatible features and fixes respectively.

## Manual publication plan (disabled)

1. Resolve the open items in `THIRD_PARTY.md`, approve the version, update the changelog and Doxygen, and review the release PR. After a separately approved merge, record the full main SHA. Require successful push runs of CI Pipeline and Documentation at that SHA.
2. Dispatch both dry runs on main. Stop if either run has a different SHA. Verify the source checksum and inspect the site under `/MODBUS/`. Recheck main before each publication. Never replace an existing tag.
3. **Release** — only after explicit approval, the maintainer creates a signed tag at the recorded SHA and pushes only that tag. Verify the remote tag resolves to that commit. In GitHub Releases select the existing tag, attach the verified archive and SHA256SUMS, add the migration notes and save a draft. Check the draft and attachments before publishing manually. No workflow needs write access for this path.
4. **Pages** — use a separate reviewed, manual-only workflow after approval. Require main and a matching full SHA input, a protected github-pages environment restricted to main with a required reviewer, and a fresh check of main after approval. Build and validate the site read-only, package it with actions/upload-pages-artifact and use actions/deploy-pages in a separate deployment job. Pin actions to reviewed commit SHAs. Only that job needs pages: write and id-token: write. Keep the dry runs unchanged.
