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

- **nostr-blood is a git submodule** at `third_party/nostr-blood`
  (github.com/nosuta/nostr-blood), consumed via path dependencies.
  Blood resolves `.Path` deps only between members of a workspace
  inside the checkout, so the workspace is this repo's tracked
  `workspace.blood`: members are `pkg/*`, `client`, `cmd/*`, and
  `third_party/nostr-blood`, and the pinned `toolchain:` lives
  there (root-only in a workspace; `nostr-blood/package.blood`
  deliberately declares none — standalone checkouts run unpinned).
  From a package in `pkg/<x>/` the dep path is
  `../../third_party/nostr-blood`; `client` uses
  `../third_party/nostr-blood`, `cmd/concord-cli`
  `../../third_party/nostr-blood`. A fresh
  `git clone --recurse-submodules` builds standalone; bump the
  submodule pin deliberately to consume nostr-blood changes (the
  old sibling layout with a parent `../workspace.blood` outside
  the repo is retired). Do not fork its internals here;
  crypto/transport gaps are fixed in nostr-blood.
- **SQLite**: native via `bsqlite` + `sql.sqlite` (Blood packages). The web
  persistence story (OPFS via a JS host shim) is a later phase — see
  `docs/TODO.md`. Keep the `store` boundary driver-agnostic: `MemStore` for
  tests, SQLite store for production.
- **`av/` is dropped (decided 2026-12-28, `docs/TODO.md` Phase 7).**
  ../concord-go's separate `av` module uses LiveKit/Pion WebRTC + Opus,
  for which Blood has no equivalent package; voice is frontend-provided
  (GUI/blooder) and SFU token brokering is served by `../av`
  (already running on Cloudflare), not reimplemented here. Do not start an `av`
  port unless that decision is revisited.

## Verify before finishing

```sh
# Scoped per package (this repo's gate):
blood check concord.wire concord.ckdf concord.community concord.communitylist concord.discover concord.dm concord.ephemeral concord.giftwrap concord.golink concord.invite concord.join concord.ordering concord.pins concord.rekey concord.store concord.stream concord.typing concord.voice concord.client concord.cli
blood test concord.wire concord.ckdf concord.community concord.communitylist concord.discover concord.dm concord.ephemeral concord.giftwrap concord.golink concord.invite concord.join concord.ordering concord.pins concord.rekey concord.store concord.stream concord.typing concord.voice concord.client concord.cli --all-reaching
# Wasm builds need the wasi environment first:
source ~/.local/wasi-sdk-env.sh
```

Plain `blood check` / `blood test` with no targets covers this
repo's whole workspace (including the `third_party/nostr-blood`
submodule member at its pin; the pin only moves deliberately,
so plain runs are stable). The scoped commands above are the
gate for this repo.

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
| `pkg/community/`, `pkg/stream/`, `pkg/giftwrap/`, `pkg/invite/`, `pkg/join/`, `pkg/rekey/`, `pkg/ephemeral/`, `pkg/pins/`, `pkg/typing/`, `pkg/voice/`, `pkg/dm/`, `pkg/discover/`, `pkg/ordering/`, `pkg/communitylist/`, `pkg/golink/` | low-level protocol packages |
| `pkg/store/` | Store boundary, MemStore, SQLite store, syncer |
| `client/` | engine facade: Client, session, event bus, warm-open caches |
| `cmd/concord-cli/` | thin verification shell over `client` (Phase 8, not a product CLI); no broker — `../av` serves SFU tokens |
| `docs/TODO.md` | phased plan and open decisions |

## Status

Phase 0 scaffolding done: per-package Blood packages under `pkg/`,
`client/`, and `cmd/` (stubs only), in-repo workspace at
`workspace.blood` (nostr-blood as the `third_party/` submodule)
with the toolchain pin and the `nostr` path dep
wired (wire -> nostr proven; client/cli chain on top). Test-vector
strategy in `docs/testing.md`. Phase 1 done: `pkg/wire` ported
byte-identically to Go (all Go vectors green in both repos). Phase 2
done except deferred items: `ordering` (fracdex inline), `golink`,
`giftwrap`, `ephemeral`, `typing`, `stream` core (Pool/subscribe/
send await a nostr-blood transport), `dm` (inline NIP-59),
`communitylist`. Deferred: `invite`/`join` (need Phase 3 ckdf +
Phase 5 community; its link and bundle layers have since
landed, as has `discover` on the link layer, and `pins` on the
Phase 5 foundation. Phase 3 done: `ckdf` (HKDF + scalar
rejection sampling), `voice` (CORD-07 protocol logic incl.
KeysFor/Room on the Phase 5 foundation), `rekey`
(blobs/locators/addresses/headers, Vac citation, and RollAccess
in `community` on the Phase 5 foundation). Phase 4 done: `store` boundary as a
service + layers (MemStore, SQLite on sql.sqlite incl. migrations,
trim/purge, blob ranges), codec, storetest suite green on both
backends; Syncer deferred (needs the transport Fetcher). Phase 5
foundation done: `pkg/community` wire layer (edition, access,
roles, locators, planes, entities, channel, banlist, registry,
media incl. manual arbitrary-nonce AES-GCM, timer, history); the
fold is next in slices (Roster v1 + Fold chain + State landed
Roles v2 DAG landed,
disappearing-message enforcement remains), and `join` landed on
it (`pins`, voice KeysFor/Room, rekey RollAccess/Vac, discover,
and the invite link/bundle layers already landed on the
foundation). Client Session core landed (`client/client.blood`:
Session container, Control/Guestbook application paths, read views),
as did the Client registry (`client/registry.blood`: Config, local
keyring, session registration) and the event bus
(`client/events.blood`: ClientEvent payloads, value Bus, Session
Control/Guestbook emission, chat fold core, ephemeral folds,
reactions, threads, History reads, persistence codecs,
warm-open restore, external signers, Run core, chat send,
send options, send variants, create/join, manage core and
plain channels/categories, sealed channels, Roles v2
activation, pins, DM core, direct invites, invite links and
media upload, paged sync/run pump, leave tombstones, key backfills
and held-post rejudgement, retained chatPast scopes,
expired/trim maintenance, client rekey, CLI verification shell
(remaining commands ported) + cross-impl checks, dissolution
ingest, genesis, discover, fold snapshot, communitylist sync,
invite refresh/prune/rotation, kind-0 profiles, join requests, received-invite inbox, history frontier/backfill, live rekey watch scopes, presence reads, call lifecycle, invite list recovery, reference fetches, emoji lists, relay lists, blossom media upload, bunker RPC/registration + transport-backed remote signing, mentions inbox, warmup, chat tails, live groups, latest watermarks, leave durability, Run driver semantics in run_once/run_start); frontend task composition remains.
`docs/TODO.md` holds the
order of work (the `av` gate is decided: no headless bot).
