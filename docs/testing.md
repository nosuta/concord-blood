# Test-vector strategy

Correctness is defined by `../concord-go`: its wire bytes, fold behavior,
and test suites. This repository ports the vectors alongside the code
they cover — a package without passing vectors is not done.

## Layout

- Vectors live **beside the code they cover**, mirroring the Go repo
  (which keeps vectors inline in `*_test.go`; the only `testdata/` tree
  is in `av/bot`, which is not ported) and the nostr-blood precedent
  (golden literals in sibling `*_tests.blood` files).
- One Go test file maps to one Blood `*_tests.blood` file in the same
  package directory, e.g. `../concord-go/pkg/wire/wire_test.go` ->
  `pkg/wire/wire_tests.blood`. Test names mirror the Go names
  (`TestNormalizeHex` -> `"normalize hex"`) so parity audits are
  grep-able across repositories.
- Each ported test file carries a header comment naming the Go source
  file it was ported from (the nostr-blood convention).
- There is no separate `testdata/` tree. Large fold snapshots are
  Blood literals in the `*_tests.blood` file; if a snapshot grows
  unwieldy, split it into a sibling `<name>_vectors.blood` in the same
  test batch rather than inventing a fixture format.

## Porting rules

1. **Vectors first or alongside** (AGENTS): port the Go test, then the
   code it pins. Phase 5's community fold starts from fold vectors,
   not from the fold.
2. **Byte-exact both directions** for anything wire-visible
   (`pkg/wire` gate, Phase 1): `encode(value) == golden`,
   `decode(golden) == value`, and `encode(decode(golden)) == golden`.
   Field order, decimal/hex forms, and rejection tables (noncanonical
   numbers, malformed tags, size boundaries) port verbatim from the
   Go tests.
3. **Traceability**: every golden byte string traces to Go test output
   or a Go test literal. Do not hand-invent goldens for protocol
   encodings; if the Go suite lacks a vector for a behavior being
   ported, add the vector to the Go test first and port both.
4. **Secrets never become fixtures**: live-test keys stay in
   environment variables only (AGENTS ground rules). Unit vectors use
   the published/dummy keys already present in the Go tests.

## Property tests

Parsers and folds also get property tests, using Blood's seeded tests
and the `verify` package (added per package as a `test_dep` when its
first property test lands):

- Seeded/Tape tests: `test "rt" (seed: u64, mut t: std.Tape) { ... }`
  for randomized round-trips; failures print a `--replay` token.
- `verify.property` / `verify.check` for properties with shrinking:
  parsers assert `decode(encode(x)) == x` on the valid domain and
  `encode(decode(b)) == b` on canonical bytes, plus rejection of
  noncanonical forms sampled from the Go rejection tables.
- `verify.compare` and `verify.Model` for folds: differential/model
  testing with the Go fold snapshots as the oracle (Phase 5).
- Keep `replay:`/`regress:` tokens from failures in the test source
  when fixing a shrunk counterexample.
- CLI: `blood test <pkgs>`, `--fuzz N`, `--replay TOKEN`,
  `--seeds START:COUNT` (see `blood guide testing`).

## Gates

- Phase 1 (`pkg/wire`): every Go wire vector round-trips
  byte-identically. Nothing else starts before this passes.
- Phase 8: cross-implementation checks against Go-created
  communities/events (env-provided keys only).
