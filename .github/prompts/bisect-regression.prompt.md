# Bisect and fix a regression

Start with `docs/bisect.md`. Use Git history to find candidate endpoints
and verify both with the same input, build settings and expected verdict.

1. Confirm the regression at the failing revision and a passing revision.
   Check the tool and working directory against `Testing/README.md`.
2. Keep unrelated builds intact. If a revision cannot be built or lacks
   a required fixture, mark it untestable. See `docs/testing.md` for
   interpreting process status and diagnostics.
3. Review the first failing change with `git show`. Check whether the
   implementation, test expectation or fixture changed. For paired XML
   and JSON cases, compare both using the same profile.
4. Make the smallest correction. Recheck the failing case and its positive
   control. Prefer extending the nearest relevant regression test.
5. Report the revisions, observed difference and any limits on the result.
   Keep drafts and artifacts local unless publication is authorized.
