# Conventions

## Copyright

- Every modified file that already has a copyright notice must include the
  current calendar year in that notice.
- Preserve the existing copyright style. Most source files use either a year
  range (for example, `2009-2026`) or a comma-separated list of years.
- `configure.ac` also defines `TIARY_COPYRIGHT_YEAR` and
  `TIARY_COPYRIGHT_YEAR_WIDE`; keep these consistent when changing the
  advertised copyright years.

## New files

- Do not add editor modelines to new files. Modelines already present in old
  files do not need to be removed.
- New source files should use the project's standard BSD copyright header,
  without a modeline.
- New unit tests belong in `ut/` and must be registered in `ut/Makefile.am`.

## Source style

- Match the style of nearby code.
- Indentation normally uses tabs with four-column tab stops.
- C++ code is in the `tiary` namespace and currently requires C++23.
- User-facing text in this codebase is normally English.
- Prefer explicit, useful failure messages. Do not deliberately make error text
  vague on the theory that hiding details improves security.

## Build system

- Edit `configure.ac`, not the generated `configure` script.
- After changing `configure.ac`, run `autoreconf -fi` and `./configure`.
- Generated Autotools files are intentionally ignored; do not commit them.
- Do not introduce a new external dependency unless the task explicitly asks
  for one. If new functionality only needs additional symbols from an existing
  dependency, add checks in `configure.ac` instead.

## Encryption and file format

- Encrypted files are versioned by signature. The current format is
  `TiaryEncrypted3`: scrypt password derivation plus AES-256-GCM with a random
  salt, random nonce, authentication tag, and the file signature as AAD.
- The 2018 `TiaryEncrypted2` format remains readable for compatibility, but new
  saves must not write it. Loading a 2018 file should warn the user that saving
  will upgrade the format.
- Old-format encryption logic may be implemented in unit tests to verify
  compatibility, but should not be retained in production write paths.
- Do not add a fast password verifier such as an unhashed or lightly hashed
  password digest to new encrypted formats.

## Testing

- Use GoogleTest for unit tests.
- Add each test executable to `check_PROGRAMS` and `TESTS` in
  `ut/Makefile.am`.
- Run `make -j2 check` after source or build-system changes.
- Tests that create temporary files must remove those files before exiting.

## Git

- Use explicit paths when adding or committing changes; do not sweep unrelated
  untracked files into a commit.
- Do not commit unrelated untracked files.
