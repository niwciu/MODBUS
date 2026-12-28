# Release procedure

> **Release blocked.** This is a proposed procedure. Resolve the [review findings](migration.md), rerun validation and remove the explicit stop for both release and pages in a reviewed change before using release mode.

Use vMAJOR.MINOR.PATCH. Increase major for incompatible public API or driver
changes, minor for compatible features and patch for compatible fixes.
Review the diff from the preceding tag and add a dated section under
[Changelog](changelog.md) with migration notes before merging.

## Before enabling publication

Protect main and version tags. Configure the release and github-pages environments
to allow only main with required reviewers. Select GitHub Actions for Pages.
Set the repository variable `PUBLICATION_ENABLED` to `true` only after verifying these restrictions.
Require CI Pipeline and documentation checks. Review the CI logs for skipped
checks and attach [hardware evidence](testing.md) to the review.

## Manual run

1. Dispatch the publication workflow on main in check mode. Inspect the archive
   and checksum artifact. The package contains source, CMake files, MIT license
   only. Board projects and vendor SDKs remain in the full checkout.
2. After approval, a maintainer creates a protected tag on the tested main tip.
   Run release mode on main with the existing tag. Compare the resolved commit
   and successful push CI before approving the environment.
3. Run pages mode on main after verifying the release. Approve github-pages
   and check navigation and search. For documentation-only corrections use
   pages mode after CI. The site tracks the last approved deployment.
4. For rollback redeploy a reviewed revert on main. Correct released code with
   a new patch version and preserve existing tags.
