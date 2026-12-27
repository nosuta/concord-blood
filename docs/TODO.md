# concord-blood TODO

Blood replacement for `../concord-go` (~44.1k non-test lines, ~29.9k test
lines). Depends on `../nostr-blood`. Reference: Go repo behavior, wire
format, and test vectors. The engine is already I/O-free (structs +
channels in Go ⇒ `needs`/`provide` services + tasks in Blood), so the
bulk ports mechanically; the real work is vectors and the `av` question.

## Phase 0 — Scaffolding

- [x] Workspace with `nostr` as a path dependency on `../nostr-blood`;
      pinned `toolchain:`. Blood resolves `.Path` deps only between
      members of a workspace declared at the packages' common ancestor,
      so the workspace lives at `../workspace.blood` (parent of this
      repo, not part of it) with members `concord-blood/pkg/*`,
      `concord-blood/client`, `concord-blood/cmd/*`, and `nostr-blood`;
      the `toolchain: "0.0.25"` pin is there (root-only in a workspace).
      `nostr-blood/package.blood` dropped its own `toolchain:` row for
      the same reason. Consequence: this repo only builds in the
      sibling layout (`concord-blood/` beside `nostr-blood/`).
- [x] Layout decision mirroring `../concord-go`: `pkg/*` low-level
      packages, `client/` facade, `cmd/` shells. Each is its own Blood
      package (`concord.wire`, `concord.ckdf`, ..., `concord.client`,
      `concord.cli`, `concord.broker`) with a `scaffold_marker` stub
      until its phase ports it; inter-package deps are declared per
      package as the port needs them (Phase 0 wires only
      wire -> nostr -> client/cli to prove the chain).
- [x] Test-vector strategy: see `docs/testing.md` — vectors inline in
      sibling `*_tests.blood` beside the code (mirroring Go and
      nostr-blood; no `testdata/` tree), names mirroring Go test names,
      byte-exact round-trips for wire-visible behavior, seeded/Tape +
      `verify` property tests for parsers/folds.

Verified at scaffold time: the scoped per-package `blood check` /
`blood test` over all 21 concord packages pass (21/21 tests), and a
plain workspace-wide run also passed including the `nostr-blood`
member. Plain runs cover that separately-developed member, so its
in-progress changes can transiently break them; the scoped commands
are this repo's gate (see AGENTS.md).

## Phase 1 — `pkg/wire` (gate for everything)

- [x] Port byte-level conventions: JSON field order, decimal/hex forms,
      size/timestamp validation — byte-identical to
      `../concord-go/pkg/wire`. Done in `pkg/wire/wire.blood`:
      `tag_number`/`parse_tag_number` (canonical decimal, overflow
      rejected), `normalize_hex` (64-char, lowercased), `ms`/`parse_ms`
      (`Millis` struct; Go's negative-`Millis` wrap preserved), size
      caps, and an `Error` enum mirroring Go's sentinel errors.
- [x] Gate: every Go wire vector round-trips byte-identically (encode
      and decode). `pkg/wire/wire_tests.blood` ports all four Go tests
      (exact `ParseMS` values where Go asserted ranges; specific
      `Error` variants where Go compared sentinels) plus a
      `verify.property` round-trip and an `ms` round-trip covering
      `MS()`, which Go tests only indirectly. `go test ./pkg/wire/`
      passes in `../concord-go`; scoped Blood check/test green.

## Phase 2 — Low-level protocol packages (pure logic)

- [ ] `pkg/ordering`: port `fracdex` (single-file fractional-index
      algorithm, `KeyBetween`/`NKeysBetween`).
- [ ] `pkg/stream`: rumor encoding/decoding + metrics.
- [ ] `pkg/ephemeral`, `pkg/typing`, `pkg/pins`, `pkg/discover`:
      small state machines.
- [ ] `pkg/giftwrap`: seal/open on nostr-blood nip59.
- [ ] `pkg/invite`, `pkg/join`, `pkg/dm`, `pkg/communitylist`,
      `pkg/golink`: invite/join-request/DM flows.

## Phase 3 — Crypto-dependent packages

- [ ] `pkg/ckdf`: HKDF derivation (nostr-blood/nip44 helpers) +
      `ScalarNormalize` — needs secp256k1 scalar tweak/add operations
      exposed by nostr-blood's C shim (seckey_tweak_add, pubkey tweak,
      combine). Coordinate the shim extension in ../nostr-blood Phase 3.
- [ ] `pkg/voice`: CORD-07 call keys, grants, presence, moderation,
      media framing (protocol logic only — no transport, no SDES media).
- [ ] `pkg/rekey` + `pkg/community` epoch rekeying on top of ckdf.

## Phase 4 — Store

- [ ] `pkg/store`: Store boundary, `MemStore`, `PutNew`/IDs, `Syncer`,
      codec — port `storetest` suite first (it defines the contract).
- [ ] SQLite store on `bsqlite`/`sql.sqlite` (native files). Keep the
      driver boundary so the web store can swap in later.
- [ ] Web persistence (later, with blooder): OPFS-backed store via JS
      host shim (export/import image), mirroring go-wasmsqlite usage in
      the Go stack.

## Phase 5 — Community fold + client facade

- [ ] `pkg/community`: community state, channels, roles, permissions,
      compaction/refounding seed paths (CORD-02/06), disappearing
      messages. Port fold vectors before the fold itself.
- [ ] `client`: `Client` facade, session, event bus, warm-open caches
      (persisted fold snapshot, opened rumors, latest watermark).
      Server-streaming equivalents become scoped Blood tasks; drop the
      Go `context.Context` parameter threading in favor of task scopes.
- [ ] Client APIs: community/admin/DM/invite/media/pins/typing/reactions/
      quotes — port in dependency order; Go client tests (~17k lines)
      are the spec, prioritized by wire-visible behavior.

## Phase 6 — Frontends

- [ ] `cmd/concord-cli`: thin shell (`@derive(cli)`-generated parsing or
      hand-rolled), SQLite default path `~/.concord/store.db`, `--offline`
      mode preserved. Keep it thin: no protocol logic in the shell.
- [ ] `cmd/concord-broker`: blind CORD-07 SFU token broker as a Blood
      `http` server (TLS termination in front, per Blood's unaudited-TLS
      guidance).
- [ ] GUI integration path: consumed via ../blooder handlers (same role
      concord-go played through godash). No direct GUI dependency here.

## Phase 7 — `av` decision gate (blocks nothing else; decide before Phase 5 ends)

`../concord-go/av` is a separate Go module: headless CORD-07 bot on
LiveKit server-sdk + Pion WebRTC + Opus. Blood has no WebRTC/LiveKit
equivalent. Options:

- [ ] **(A) Keep `av` in Go**, tied to the Go concord-go engine (the bot
      then does not benefit from concord-blood; two engines to maintain).
- [ ] **(B) Rewrite `av` in Blood over FFI** (e.g. libdatachannel +
      libopus via `c_sources`/`extern service`): largest single chunk,
      needs its own spike (DTLS/SRTP/opus encode) before estimating.
- [ ] **(C) Drop the headless bot** from the Blood stack; voice is
      frontend-provided (GUI/blooder), broker stays (Phase 6).

Recommendation to evaluate: A short-term, C only if a Blood-native bot
becomes a product requirement.

## Phase 8 — Interop & parity

- [ ] Cross-implementation checks: communities/events created by the Go
      CLI fold identically here and vice versa (use the Go repo's live
      fixture communities via env-provided keys; never commit keys).
- [ ] Disappearing-message, compaction/refounding, and rekeying edge
      cases from Go tests all green.
- [ ] Release/tie-in note: GUI (`../nosuta`) pins concord via blooder;
      publish tags here first, then bump there (same flow as Go).

## Open questions

- `av`: A / B / C above.
- `fracdex`: port the algorithm or find a Blood-native equivalent?
- Web store: OPFS shimming ownership (here vs blooder web host)?
- Which Go client test subsets are must-pass v1 vs follow-up?
