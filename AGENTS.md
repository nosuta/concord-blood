# AGENTS.md

Guidance for AI coding agents working in the **concord-blood** repository.

concord-blood is the Blood implementation of the Concord Protocol
(CORD-01..09) over Nostr, replacing `../concord-go`. The Go repository
remains the behavioral reference: its wire format, protocol logic, and test
suites define correctness. This repository depends on `../nostr-blood`
(sibling checkout), never on the Go `../nostr` module.

## Ground rules

- **Comments and docs in English**, even if the user writes in another language.
- **Do not commit** unless explicitly asked.
- **Pre-alpha Blood**: pin the toolchain in `package.blood`; expect breaking
  compiler/stdlib changes. Blood crypto/TLS are unaudited.
- `blood check` and `blood test` must pass before finishing any change.
  Use `blood guide` / `blood guide std` locally instead of guessing syntax.
- **Never echo or commit secrets.** The Go repo root `.env` used for live
  tests in `../concord-go` must not be copied here; keep test keys in
  environment variables only, out of logs and fixtures.

## Architecture rules (inherited from concord-go, adapted to Blood)

- **The engine knows nothing about I/O.** Low-level packages must not print,
  read stdin/stdout, or run processes. Host access is declared as Blood
  services (`needs { std.sys.Fs, ... }`, the nostr-blood transport, …) and
  provided by frontends. Long-running work runs as Blood tasks; cancellation
  is structured (scoped tasks), replacing `context.Context`.
- **`client` is the only frontend entry point.** CLI, GUI (via blooder), and
  tests talk to the `client` facade only. Low-level packages (`wire`, `ckdf`,
  `community`, `store`, …) are building blocks the client composes; do not
  add frontend concerns there.
- **Frontend shells stay thin.** `cmd/` owns the process boundary (args,
  files, signals) and delegates all protocol work to `client`.
- **`wire` is a public protocol contract.** Byte-level conventions (JSON
  field order, decimal/hex forms, size/timestamp checks) must stay
  byte-identical to `../concord-go/pkg/wire`. Any change here is a protocol
  change and needs vectors from the Go implementation.
- **Consumers**: the Flutter GUI consumes this engine through
  `../blooder` handlers, mirroring how it consumed concord-go through godash.
  The engine must remain usable headless (CLI, tests) without blooder.

## Dependencies

- **nostr-blood is a sibling Blood package**, consumed via a path dependency
  (`Dep { name: "nostr", source: .Path { path: "../nostr-blood" } }` in a
  workspace, exact spelling per `blood guide packages`). Do not vendor or
  fork its internals here; crypto/transport gaps are fixed in nostr-blood.
- **SQLite**: native via `bsqlite` + `sql.sqlite` (Blood packages). The web
  persistence story (OPFS via a JS host shim) is a later phase — see
  `docs/TODO.md`. Keep the `store` boundary driver-agnostic: `MemStore` for
  tests, SQLite store for production.
- **`av/` is undecided.** ../concord-go's separate `av` module uses
  LiveKit/Pion WebRTC + Opus, for which Blood has no equivalent package.
  Do not start an `av` port until the decision in `docs/TODO.md` is made.

## Verify before finishing

```sh
blood check
blood test
# Wasm builds need the wasi environment first:
source ~/.local/wasi-sdk-env.sh
```

- Port test vectors from `../concord-go` alongside the code they cover;
  a package without passing vectors is not done. The Go client test suite
  is large (~17k lines) — prioritize fold/state-machine vectors that pin
  wire-visible behavior.
- Interop is the acceptance bar: events produced here must verify and fold
  identically in the Go implementation and vice versa.

## Repo map (target layout, mirrors ../concord-go)

| path | what it is |
|---|---|
| `pkg/wire/` | byte-level wire conventions (public contract) |
| `pkg/ckdf/` | key derivation (needs secp scalar ops from nostr-blood) |
| `pkg/community/`, `pkg/stream/`, `pkg/giftwrap/`, `pkg/invite/`, `pkg/join/`, `pkg/rekey/`, `pkg/ephemeral/`, `pkg/pins/`, `pkg/typing/`, `pkg/voice/`, `pkg/dm/`, `pkg/discover/`, `pkg/ordering/` | low-level protocol packages |
| `pkg/store/` | Store boundary, MemStore, SQLite store, syncer |
| `client/` | engine facade: Client, session, event bus, warm-open caches |
| `cmd/concord-cli/`, `cmd/concord-broker/` | thin CLI + blind SFU token broker (HTTP) |
| `docs/TODO.md` | phased plan and open decisions |

## Status

Scaffolding phase. `docs/TODO.md` holds the order of work and the `av`
decision gate.
