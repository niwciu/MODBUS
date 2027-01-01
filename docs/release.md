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
