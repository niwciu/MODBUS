# CI and release procedure

**Release readiness requires verified public EN and PL documentation.** The four existing checks and dry runs remain read-only. Only the manual Pages deployment job can publish the site. No workflow creates a tag or GitHub Release.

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

## Required publication order

1. Review the version, changelog, migration, notices and Doxygen number in the release PR. **One-time exception for v0.1.0** — the release already exists. The manual workflow checks its lightweight tag and published release and builds the original commit, including its historical candidate wording. Never move that tag.
2. In the release PR set `VERSION` in deploy-pages.yml and update both home pages, changelogs and Doxygen. For versions after v0.1.0 the workflow uses the reviewed main SHA without requiring a tag or published release.
3. After merge, record the full main SHA. Require successful CI Pipeline, Documentation and both dry runs for that SHA. Check the package checksum. Configure the github-pages environment with a required reviewer and a single custom branch rule for main. Only the deploy job needs Pages and OIDC write access.
4. Dispatch deploy-pages.yml from main with the recorded SHA. Review the source and approve the deployment. Require a successful **verify-live** job comparing every public page and the banner with the build. Open both home pages under /MODBUS/ and /MODBUS/pl/ and check the version and language switch. Record the run URL and SHA in the release checklist. A skipped, missing or failed check blocks release readiness. If main changes, repeat the checks.
5. Only then, with approval, tag the verified commit and verify the remote tag. Attach the archive and SHA256SUMS to a draft, review the notes and publish manually. This checklist does not prevent someone with repository write access from bypassing it in the GitHub UI.
