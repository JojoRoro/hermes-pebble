# Repository release preference

The user has explicitly requested that completed app changes in this repository
be pushed so GitHub Actions builds and publishes the Hermes 2 watchapp (at the
repository root). Treat this as standing authorization for that release
workflow; do not stop at a local build or ask for the same permission again.

- Validate the intended changes before releasing (`npm test` and `pebble build`
  at the repository root) and commit only relevant files.
- Keep the version in `package.json`, the watch's About row (`src/c/menus.c`)
  and the settings page (`src/config.html`) consistent. Increment the version
  for each new app release.
- Push the release commit to `origin` `main`. `.github/workflows/v2.yml` runs on
  pushes to `main` that touch the root app and publishes a `pebble2-<version>`
  pre-release once per version. Do not create release tags by hand, and never
  move or overwrite an existing one.
- Verify the workflow and release result and report its link or any failure.

Legacy v1 (the Android companion, `v*` tags) lives in `v1/` and is no longer
built: its workflow is kept as `.github/workflows/android.yml.disabled`. Do not
release v1 unless asked.

Documentation-only changes do not require a separate app release unless asked.
