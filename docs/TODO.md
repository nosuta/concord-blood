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
      Resolved 2026-12-28: the workspace moved in-repo
      (`workspace.blood` + tracked `package.lock`) with nostr-blood
      as the `third_party/nostr-blood` git submodule (Blood rejects
      workspace members outside the checkout); a fresh
      `--recurse-submodules` clone builds standalone and the old
      parent `../workspace.blood` outside the repo is retired.
- [x] Layout decision mirroring `../concord-go`: `pkg/*` low-level
      packages, `client/` facade, `cmd/` shells. Each is its own Blood
      package (`concord.wire`, `concord.ckdf`, ..., `concord.client`,
      `concord.cli`) with a `scaffold_marker` stub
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

- [x] `pkg/ordering`: `fracdex` ported inline (single-file
      fractional-index algorithm, `KeyBetween`/`NKeysBetween` ->
      `between`/`between_n`); concord-go's `ordering` wrapper
      (valid, custom-map get/set, less/newer) ported on
      `Map<str, str>` raw-JSON customs. All fracdex reference vectors
      green.
- [x] `pkg/stream` (core): `KeySet`/`Opened`/`open_event`/
      `open_stored_event`, `publish`/`publish_signer`, census
      counters. Deferred: `Stream`/`Pool`/`Subscribe*`/`Send*` —
      nostr-blood has no relay Pool/transport yet; they land with the
      client facade (Phase 5) as scoped Blood tasks. Metrics
      counters are an explicit `Counters` handle (Blood has no
      package globals; Go's are process-global atomics).
- [x] `pkg/ephemeral`, `pkg/typing`: ported (durations as i64
      nanoseconds, `now` as unix seconds/milliseconds).
      `pkg/pins`: ported on the Phase 5 foundation (entries
      document/seal/open, one-shot keys via HKDF-expand + ChaCha20 +
      HMAC, `rumor` via `community.EditionRumor` and the new
      `community.pins_locator` golden vector). `pkg/discover`:
      ported on the invite link layer (below): a hand scanner
      reproducing Go's invite-link regexp (leftmost, lazy URL
      prefix, signer de-dup), announcements, and the Standing
      fold. `pkg/invite`'s bundle/direct/list layers have since landed.
- [x] `pkg/giftwrap`: seal/open ported on nostr-blood nip44 +
      signing (Go's `BuildSealSigner` API maps to `nostr.KeySigner`
      here).
- [x] `pkg/dm`, `pkg/communitylist`, `pkg/golink`: ported. DM
      implements the NIP-59 wrap inline from `../nostr/nip59`
      (nostr-blood has no nip59 package yet; delegate when it lands)
      over `nostr.KeySigner`. Communitylist is a raw-preserving
      JSON scanner + canonical renderer (sorted keys), byte-stable
      round-trips.
- [x] `pkg/invite`, `pkg/join`: deferred in Phase 2 — invite needs
      `community.CommunityID`/`MediaPointer` (Phase 5) and
      `ckdf.Derive32` (Phase 3); join needs `community.CommunityID`
      (Phase 5). The Phase 5 foundation has since landed (see
      below), so both are unblocked; their remaining logic
      (giftwrap/wire-based) ports mechanically next. The invite
      link layer (fragment codec, locator/link parsing) has
      landed and unblocked `pkg/discover`; the encrypted bundle
      layer (Bundle JSON/validate/sanitize, token sealing via the
      A.6 `invite_key` vectors, bundle/revocation events, and the
      join rendering) has since landed too. Direct invites landed too (`direct.blood`:
      NIP-59 giftwrap with the k tag signed in, raw-secret and
      signer variants). The invite list landed too (`invitelist.blood`: entry/tombstone codecs with unknown-field round-trips, coordination-free merge, self-sealed kind-13303 events). `pkg/join` landed too (`join` package: public cards, requests/decisions with gift wraps, and the inbox fold).

## Phase 3 — Crypto-dependent packages

- [x] `pkg/ckdf`: HKDF derivation + `ScalarNormalize` ported.
      No secp256k1 scalar tweak ops are needed after all: normalization is
      rejection sampling (try the seed, else HKDF counter retries),
      exactly as Go does it. HKDF fixed vectors byte-identical.
- [x] `pkg/voice`: CORD-07 call keys, grants, presence, moderation,
      media framing ported (protocol logic only — no transport, no
      SDES media; AES-128-GCM frame layer via std.crypto).
      `KeysFor`/`Room` since landed on the Phase 5 foundation
      (`community.ChannelSecret` visibility selection).
- [x] `pkg/rekey`: blob forms, recipient locators, rekey addresses,
      epoch commitment, rumor build/parse (header + sever), open/
      wrap, and base/channel read views ported on ckdf. Deferred:
      `RollAccess` (in `concord.community`, mirroring Go) and the
      Vac citation on RekeyRumor/RekeyHeader since landed on the
      Phase 5 foundation.

## Phase 4 — Store

- [x] `pkg/store`: Store boundary as a Blood service + layers
      (Go's interface becomes `service Store`; MemStore and SQLite
      are layers providing it), `MemStore`, `PutNew`/IDs, codec
      (binary v2 + legacy JSON decode) — all ported, `storetest`
      conformance suite green against both implementations.
      Pruner/RumorLookup/BlobAt are separate extension services
      (SQLite only, as in Go). The `Syncer` paging landed with
      the client transport composition (`client/sync.blood`:
      per-scope sequential fallback over `Pool.fetch` — since
      from cursor minus the 120s overlap, 500-per-page until
      windows walked backward, short-page stop for state
      planes, author/id acceptance; batch coalescing waits on
      a multi-filter Pool fetch in nostr-blood). `Unwrap`
      likewise deferred (no trait objects; concrete delegating
      wrappers in the client phase).
- [x] SQLite store on `sql.sqlite`/`bsqlite` (native files), incl.
      schema migration (v1/v2 → v3: rumor column, rumor_id backfill,
      expires_at legacy classification), history trim, expiry purge,
      blob ranges, and persistence across reopen. The sql.sqlite
      layer is provided by the caller (frontend/tests), keeping the
      driver boundary for the web store.
- [ ] Web persistence (later, with blooder): OPFS-backed store via JS
      host shim (export/import image), mirroring go-wasmsqlite usage in
      the Go stack. Update 2026-12-29: the blooder host FS shim
      has landed (in-memory store + OPFS image in worker.js);
      opening the sqlite store on web is now blocked only by
      Blood 0.0.25 wasm Fs/sqlite defects (writes never reach
      the host; Open fails after create+stat) — retest on
      toolchain upgrade.

## Phase 5 — Community fold + client facade

- [x] `pkg/community` foundation (the wire layer the fold
      consumes): `edition` (3308 rumors, marked hashes, vac,
      `VerifyEdition`), `access` (identity/community id, split
      control material), `roles` (permission bits/masks, Role/Grant
      views, permission parsing, grant/banlist locators),
      `locators` (CORD-02 A.6 coordinates, scope hashes, writer
      cert digest), `plane` (PlaneKeys, Control/Guestbook/Chat +
      channel access/writer/wrap-owner derivations, `ChannelSecret`
      — unblocks voice KeysFor), `entities` (Metadata/MediaPointer
      and ChannelMetadata codecs with raw-Extra round-trips),
      `channel` definitions/rumors, `banlist`, `registry` codec,
      `media` (AES-256-GCM implemented directly over an AES block
      in `media_gcm.blood`: Blood's std GCM accepts only 12-byte
      nonces, the media convention is 16-byte; Vector's golden
      vectors pin it), `timer` notices, `history` planes. Golden
      vectors: A.6 coordinates, Vector media cts, channel/metadata
      codecs from the Go tests.
- [ ] `pkg/community` fold: Roster v1 landed (`roster.blood` +
      `roster_ops.blood`: Role/Grant encode/decode/rumors, rank/
      can_act, the 100-role cap; Roles v2 hooks report inactive),
      and the Fold chain landed (`fold.blood`: linear accept/
      authorize with vac citations, compacted-head seeding and
      AcceptCompacted, channel terminal-deletion check, head/
      history/audit log; Roles v2 DAG and guestbook sync pending).
      State landed alongside (`state.blood`: apply/absorb for
      Roster, Banlist, Metadata, plain channels, the registry
      mirror, ACLs, Categories, and Syncs, plus active-channel/
      audit views and the Fold invite-link aggregation; the
      v2entities codecs are byte-pinned to Vector's vectors and
      the Fold's Category terminal-deletion check is in, and
      permissions resolution landed (`permissions.blood`:
      channel_permissions with Discord-order overwrites, private
      and sync handling, can_review_join_requests).
      The Writers ledger landed too (`writers.blood`: codec,
      active-window/cert verification, WriterPostStands, State
      projection), as did sealed channels (`channel_sealed.blood`:
      sealed plain encode/open with prev replay binding, reseal,
      State outer-metadata projection with private-epoch
      high-water marks, and State.OpenSealedChannel), and the
      Guestbook fold (`guestbook.blood` +
      `guestbook_moderation.blood`: join/leave/kick coalescing
      with synced-citation kicks, snapshot seeding, observe,
      attributions, timeouts and nicknames; snapshot Build waits
      for the plane-stream slice).
      Roles v2 landed too (`v2fold.blood`: rank-key authority,
      downward support, sealed Tenures, DAG fork settlement by
      extension/authority/rumor-id, v2 authorize, rolesView;
      Roster.v2 and Fold.v2 are kept in sync by State). The v2
      writing helpers landed too (`v2writer.blood`: BetweenRank,
      LegacyRankKeys, migration projections, marked rumor
      builders). Plane streams and control wraps landed too
      (`plane_stream.blood`, `controlwrap.blood`: enforced seal
      kinds, chat channel/epoch binding on open, staff-key wraps
      over raw-byte NIP-44).
      GuestbookSnapshot.Build landed too (chunked snapshot wraps
      on the new epoch's guestbook plane with exclusion lists
      and strict input validation).
      Key deliveries landed too (`delivery.blood`: access /
      history / writer-secret deliveries over the rekey blob
      layer, with cert-carrying writer deliveries).
      State snapshot/restore landed too (`snapshot.blood`: v3
      JSON, deterministic encoding, resume-apply parity, Roles v2
      rebuild on restore).
      Compaction landed too (`compaction.blood`: control-plane
      views per epoch, head re-wrapping with signature
      preservation, staged refounding publication with resume).
      Refoundings landed too (`refounding.blood` +
      `refounding_progress.blood`: authorize/build of base blobs,
      compaction, channel rekeys, and the guestbook snapshot as a
      resumable staged publication with durable progress
      checkpoints).
      Dissolution and mentions landed too (`dissolve.blood`,
      `mentions.blood`).
      Remaining: port the remaining Go fold vectors.
      Disappearing-message enforcement landed on the client
      chat plane (ingest refusal, read-side expiration
      filtering, and PurgeExpired store maintenance in
      `client/maintenance.blood`). Port fold vectors
      before the fold itself. `join` rides on this (`pins`, voice KeysFor/Room, rekey
      RollAccess/Vac, and discover + the invite link/bundle
      layers already landed on the foundation).
- [ ] `client`: `Client` facade, session, event bus, warm-open caches
      (persisted fold snapshot, opened rumors, latest watermark).
      Server-streaming equivalents become scoped Blood tasks; drop the
      Go `context.Context` parameter threading in favor of task scopes.
      Session core landed (`client/client.blood`: Session container,
      Control/Guestbook application paths, grouped-member and other
      read views), as did the Client registry (`client/registry.blood`:
      Config normalization, local keyring, session registration and
      lookup), as did the event bus (`client/events.blood`: the closed
      ClientEvent payload set and the value Bus with poll/drop/close
      semantics, wired into Client). Session Control/Guestbook
      emission landed too (the apply paths return their
      ClientEvents to the caller). Chat fold core landed too
      (`client/chat.blood`: future-hold/release, latest cache,
      observe/dedupe ingest, timer notices, MessageEvent with
      quote/subject/emoji/media/mention extraction).
      Presence/typing/directive folds landed
      (`client/ephemeral_chat.blood`), as did reactions and
      kind-5 deletes (`client/reactions.blood`) and the thread
      fold (`client/threads.blood`). Chat send core landed
      (`client/send.blood`: buildChatRumor binding tags, timer
      expiration, seal+publish+local fold), as did send options
      (quote/subject/imeta/emoji-content builders, role-mention
      cap), as did invite links (`client/invite_links.blood`:
      local list plain/sealed, remember/forget/retire, registry
      updates, CreateInvite, RevokeInvite), pins
      (`client/pins_admin.blood`), media upload
      (`client/media.blood`: BlossomUpload service injection,
      encrypted/plain pointers) and direct invites
      (`client/direct_invites.blood`: sent records, invite bundle
      construction, relay resolution, giftwrapped send).
      Chat send
      variants landed (thread replies with NIP-22 comment tags,
      ephemeral presence/typing/directive sends, reactions,
      retractions, authorized deletes), as did community
      creation and bundle join (`client/create_join.blood`), as did
      manage slice A (`client/manage.blood`: control publish,
      metadata+timer notices, guestbook moderation, banlist,
      roles/grants), as did manage slice B1
      (`client/manage_channels.blood`: plain channels,
      categories, overwrites, syncs), as did sealed channels
      (`client/manage_sealed.blood`: sealed content, v2 genesis
      rotation delivery, public-to-private conversion, sealed
      updates), as did Roles v2 activation
      (`client/activate.blood`: legacy carry-over, @everyone
      publication, reduction tenures wired into Grant). Leave tombstones landed
      (`client/leave.blood`: local records, open gate, join
      clear, LeaveCommunity/ForgetAccount local halves).
      Remaining: the Run loop driver (frontend task) and key
      backfills. Held/shown rejudgement landed (`client/heldposts.blood`: writers gate hold, quiet release, shown retraction on stop). Key
      backfill cores landed (`client/backfill.blood`: view
      snapshots on edition/guestbook folds, lost-view rotation
      suggestions, gained-view queue with drain delivery,
      join-time backfill sets).
      Moderator-judged delete emission landed (store-scan
      authorship judging in apply_message_delete). Run core landed (`client/run.blood`: plane scopes, subscribe/
      poll/persist/apply pump, publish helper; differential
      sync, cursors, and key backfills ride later). External
      signers landed (`client/signers.blood`: KeySigner accounts,
      raw-key gating via ExternalSigner, sign_event). Persistence
      codecs landed (`client/persistence.blood`:
      access/channel/relay/name/order blob formats plus the
      session index), as did warm-open Restore
      (`client/warmopen.blood`: refs walk with skip rules,
      hint/prior-root patching, ReadyEvent).
      History core landed (`client/history.blood`:
      store-backed History/HistoryBefore/MessageByID/
      LatestMessageAt with expiration and delete filtering;
      widening windows ride later).
      Retained chatPast scopes landed too
      (`client/chatpast.blood`: remember on add_channel rekey,
      newest-first cap 16, persisted blob and warm-open restore,
      history reads over current + retained + published-history
      + writer scopes).
      Expired/trim maintenance landed too
      (`client/maintenance.blood`: PurgeExpired and
      TrimChannelHistory over chat scopes, wired into every
      sync pass; the Syncer paging landed in the same
      composition, see Phase 4).
      Client rekey landed too (`client/rekey.blood`: adoptAccess
      with prior-root retention and public-definition carry-over,
      base/channel rotation adoption over fetches, the pending
      catch-up walk with throttling, sever link retirement, and
      the Refound send path over the staged publication; live
      rekey watch scopes in the Run set remain).
      Fold snapshot persistence landed too
      (`client/foldsnapshot.blood`: persisted state snapshot
      with wrap-set digest, byte-identical Go envelope, Load
      restore-or-fold wired into warm-open and sync).
      CommunityList sync landed too (`client/communitylist.blood`:
      publish/fetch/merge of the self-encrypted list, session
      snapshot entries with preserve/rev handling, held-roots
      seeding into chatPast, rail-order seeding and MoveCommunity;
      leave publishes the personal tombstone list; CLI communities
      syncs best-effort when relays are configured).
      Invite lifecycle completion landed too (`client/fetch.blood`,
      `client/discoverpublish.blood`: bundle resolution with
      revoked outcomes, Discover publish/unlist/list with resolve,
      RefreshInvite, PruneExpiredInvites, revoke channel rotation
      with sibling-link re-seal, invite join counts in CLI list).
      Kind-0 profiles landed too (`client/profiles.blood` +
      `client/profilepublish.blood`: TTL/LRU cache with persisted
      snapshots, name/short-npub matching, publish with
      unknown-field merge and same-second created_at bump;
      stale refresh is synchronous rather than background).
      Join requests landed too (`client/joinrequests.blood`:
      Public Card publish/fetch/list/verify, staff Join Inbox
      read with view evaluation, send/withdraw requests,
      approve/decline with Direct Invite delivery, resend;
      the live inbox subscription loop rides the frontend Run
      task). pkg/join gained an inline-predicate view variant
      so client closures can capture session state.
      Published Invite List recovery landed too
      (`client/invite_links.blood`: fetch the newest kind-13303
      copy, merge at most once per 10-minute claim window
      tracked on the Client, persist and republish on change;
      every mutating invite op now loads through
      load_invite_list_recovering, and load_invite_list
      remains the local-only read).
      Call lifecycle landed too (`client/presence.blood`
      CallOptions/announce_call/start_call/leave_call as
      best-effort one-shot announce steps frontends pump on
      the VoiceHeartbeatMs cadence, plus frame_sealer/
      open_frame session wrappers; the SFU broker itself is
      ../av per the Phase 7 decision, and chat-plane
      subscriptions now also carry kind 21059 ephemeral wraps
      so presence/typing/directives arrive live).
      Presence expiry surface landed too (`client/presence.blood`:
      VoiceKeys/VoiceRoom/SenderKey plus CallParticipants and
      CallRendezvous — expiry is read-side via the tracker's
      StaleAfter window, matching Go; no sweep events exist
      in Go either).
      Live rekey watch scopes landed too (`client/run.blood`
      scopes + pump routing, `client/deliveries.blood`:
      per-channel access scopes, next-epoch channel-rekey
      watches sealed under the prior root, and the base-rekey
      watch join the subscription set; run_poll routes by
      pool serial tag and adopts channel/base rotations and
      channel/history/writer deliveries live; sync skips the
      rotation watches and never folds access deliveries.
      Writer keys are held in memory for the writers-send
      slice). The writers-send slice has landed
      (`client/writers.blood`: RestrictChannel mint+ledger
      edition+owner delivery with certifier retention,
      StopWriter/OpenChannelWriters appends, Writers read;
      `send.blood` build_chat_rumor seals under the writer
      address with wepoch/wcert tags when the folded ledger
      is active and the secret is held). Writer fan-out has
      landed too (`backfill_channel_access` restricted half:
      per-recipient certificates minted with the held
      certifier secret, secret+cert delivered over the
      access plane). run_poll/run_once now take the client and the
      account signer explicitly.
      History frontier/backfill landed too (`client/historyfrontier.blood`:
      persisted per-channel frontier proofs with covers()
      ordering, BackfillChannelBefore probing every retained
      epoch (wrap-counted probe page, cursor wrap excluded,
      frontier noted on a full page), HistoryPage store-first
      reads, and HistoryFrom in `client/history.blood`; the
      frontier blob is read on demand rather than cached per
      session since Blood sessions are values).
      Received-invite inbox landed too (`client/inbox_invites.blood`:
      link extraction from chat/DM content with Japanese-prose
      token normalization, Go-compatible record blob with Direct
      Invite previews, handled/forget, join by stored ID; the
      live DM subscription loop that recordings ride is still
      part of the Run driver work).
- [ ] Client APIs: community/admin/DM/invite/media/pins/typing/reactions/
      quotes — port in dependency order; Go client tests (~17k lines)
      are the spec, prioritized by wire-visible behavior. Landed so
      far: chat send family, manage (plain+sealed channels,
      categories, overwrites, syncs, metadata, moderation, roles,
      grants, banlist, pins), Roles v2 activation, DM core
      (`client/dm.blood`: records store, conversations/messages,
      read markers, mute/block, send with relay resolution).

## Phase 6 — Frontends (dissolved, decided 2026-12-28)

There is no frontends phase in this repo:

- GUI integration is `../blooder`'s responsibility (handlers over
  `concord.client`, as godash served concord-go). It is neither a
  dependency nor a deliverable here; the engine stays usable
  headless (CLI verification shell, tests) without blooder.
- The blind SFU token broker is not implemented in Blood: `../av`
  already serves it (running on Cloudflare). The
  `cmd/concord-broker` scaffold is removed.
- `cmd/concord-cli` survives only as a thin verification shell,
  tracked under Phase 8 — not a product CLI.

## Phase 7 — `av` decision (decided 2026-12-28)

Decision: **(C) Drop the headless bot from the Blood stack.** Voice is
frontend-provided (GUI/blooder); SFU token brokering is served by
`../av` (already running on Cloudflare), not reimplemented here
(Phase 6). `../concord-go/av` (a separate Go
module: headless CORD-07 bot on LiveKit server-sdk + Pion WebRTC +
Opus, tied to the Go engine) is not ported — Blood has no
WebRTC/LiveKit equivalent and no Blood-native bot is a product
requirement. Revisit only if that changes; a port would start with an
FFI spike (libdatachannel + libopus via `c_sources`/`extern service`,
DTLS/SRTP/opus encode) before any estimate, as previously scoped
under option (B).

## Phase 8 — Interop & parity

- [ ] `cmd/concord-cli` verification shell: the thinnest possible
      process boundary over `concord.client` (hand-rolled parsing,
      SQLite default path `~/.concord/store.db`, `--offline` mode
      preserved) used to drive the cross-implementation checks
      below. It is a test/example harness, not a product CLI; no
      protocol logic in the shell. The cross-implementation subset
      landed (`cmd/concord-cli/main.blood`: keygen, create with
      genesis publish, communities, channels, members, history,
      channel-create, send, listen, help — Go's global flags and
      output formats; offline create/channel-create fold locally,
      send still needs a relay). The remaining protocol commands
      then landed too (channel-update/delete/move/rekey, metadata,
      refound, dissolve, roles/grant/ban/kick, invite
      create/list/revoke/forget, join --bundle-file), with client
      cores for move/rotate/dissolve and live smoke verification
      against a local relay in both directions. Discover then
      landed too (client fetch/discoverpublish cores, CLI
      discover + join --link/--locator, revoke/sever unlisting,
      smoke-verified live). Invite --refresh/--prune and the
      list join-counts have landed (cmd/concord-cli invite:
      refresh re-seals at the current epoch, prune retires
      expired links with registry-failure reporting — the
      Blood result carries signer keys only, so the CLI prints
      a generic registry failure reason where Go prints the
      error text). Call (voice broker) remains deferred,
      dropped per the Phase 7 decision.
- [x] Cross-implementation checks: communities/events created by the Go
      CLI fold identically here and vice versa (verified 2026-12-28
      against a local `nak serve` relay with env-only keys, never
      committed: Blood genesis+send folds in the Go CLI and Go
      genesis+send ingests into Blood via listen/paged sync; the
      shared SQLite store also opens cross-implementation, which is
      how each side's CLI reached the other's sessions).
- [ ] Disappearing-message, compaction/refounding, and rekeying edge
      cases from Go tests all green. Representative cross-impl legs
      verified live: Go refound → Blood catch-up adoption → history
      spans both epochs (chatPast); Go metadata timer → Blood send
      applies expiration → history expiry filtering. Full Go
      test-suite parity remains tracked at the unit level.
      Update 2026-12-29: `pkg/community/rekey_read_tests.blood`
      ports Go's TestRollAccessAndRekeyHelpers + TestSeverTag
      verbatim, and `client/send_tests.blood` gained the
      disappearing-timer rumor-layer assertions from Go's
      TestDisappearingMessagesTimer. The offline-refound
      adoption scenario now has a live env-gated port
      (`client/rekey_tests.blood`: member closed across two
      refoundings adopts both via catch-up and history spans
      the epochs) — porting it surfaced and fixed three
      Blood divergences: refound stage wraps are now
      persisted like Go's PublishControl (a second refounding
      previously found no control heads), adopt_access
      carries guestbook+roster across the fold reset (a
      second refounding previously delivered blobs to the
      owner only), and sync scopes include retained
      past-epoch chat scopes (pre-refound history now
      fetches). Remaining gap: Go's other fake-pool
      scenarios (SyncState/Run adoption variants,
      refound-derived member retention) still want a fake
      transport harness; compositionally covered by the
      adopt_*_opened units + catch-up throttle + drivers.
      Update 2026-12-29 (later): the offline-refound scenario
      itself is now ported as an env-gated live test
      (`client/rekey_tests.blood`: member closed across two
      refoundings adopts both via catch-up, second walk is a
      no-op, history spans epochs; separate MemStores per
      device against a local relay). Porting it exposed and
      fixed three Blood divergences from Go: refound stage
      wraps are persisted to the store like Go's
      PublishControl (a second refounding previously found
      no control heads), adopt_access carries guestbook+
      roster across the fold reset (a second refounding
      previously delivered base blobs to the owner only),
      and sync/`sync_channel` scopes include retained
      past-epoch chat scopes (pre-refound history was never
      fetched). Offline rotate-gate assertions (unknown/
      public/non-staff) also landed in rekey_tests. Remaining
      fake-pool-only scenarios: SyncState/Run adoption
      variants and refound-derived member retention.
      Update 2026-12-29 (slice 31): Sync/SyncState/SyncChannel
      now run Go's entry catch-up (`sync_catch_up` in
      sync.blood: adopt missed rotations with the account's
      local key before deriving scopes; the three signatures
      take the Client, warmup/CLI/nosuta callers updated).
      The env-gated live test gained fresh-device
      SyncChannel-entry and SyncState-entry scenarios
      (both rotations adopted at the entry, channel adopted
      from the compacted Control Plane, new-epoch post
      visible). Remaining fake-pool-only: the Run-start
      adoption live variant and refound-derived member
      retention (TestRefoundDerivedMembersKeepsJoiners).
      Parity audit (2026-12-28): pkg/* is at/above Go test counts
      (community 128 vs 131, voice 29=29, store 14 vs 16 the only
      shortfalls); the client gap concentrates in Go's 308 tests
      vs Blood's ~170. Transport-backed bunker signing landed
      (nostr-blood `KeySigner` is now Local/Remote enum; each
      remote op opens a short-lived pool and rides BunkerClient
      RPCs, `add_bunker_keyer` attaches the remote signer so all
      send paths sign through the bunker; verified live against
      a `nak bunker` daemon, both in nostr-blood keys tests and
      through the concord client registry).
      (Blossom upload
      already had a service port; its Go vectors — BUD-11 token
      verification, ciphertext round-trip, explicit-server and
      descriptor-URL fallback — were ported into
      client/media_tests.blood.)
      Relay list publishing landed too (`client/relaylists.blood`:
      PublishRelayList markers/dedupe, PublishDmRelayList,
      SyncRelayLists newest-wins with discovery fallback; no
      outbox cache — Blood fetches fresh).
      Emoji favorites landed too (`client/emojilists.blood`:
      list+set resolution with private arrays, favorite toggles
      preserving private items). Reference fetches landed
      (`client/fetch.blood` FetchNaddr/FetchNevent/PreviewInvite).
      Test-only gaps where
      the implementation exists: (none known — remaining items
      are frontend task composition and the blooder tie-in).
      Ported so far: transport-backed bunker signing (remote
      KeySigner in nostr-blood + registry wiring, incl. the
      pool idle-timeout fix it exposed), Run driver semantics (run_start catch-up
      composition, scope-change resubscribe, closed-plane
      backoff gate in run_once), leave durability matrix (tombstone publish
      on forget too, dead-relay tolerance, remote tombstone
      blocks re-adoption after local wipe, rejoin clears),
      latest-message persisted watermarks,
      profile cache bounds, live-group coalescing + liveSince bounds,
      opened-rumor cache folds (all planes cache opened
      rumors now),
      order moves (legacy positions, member gate, seed LWW,
      live reorder + unfolded-skip), subject truncation +
      titled/quote history round trips, foreign-vs-own delete
      history filtering + live delete round trip.
- [ ] Release/tie-in note: GUI (`../nosuta`) pins concord via blooder;
      publish tags here first, then bump there (same flow as Go).

## Open questions

- `fracdex`: port the algorithm or find a Blood-native equivalent?
- Web store: OPFS shimming ownership — decided 2026-12-29:
  the blooder web host owns the FS surface (`web/worker.js`
  satisfies the wasi-libc FS imports from an in-memory store
  persisted as one OPFS image); concord-blood needs no shim.
  Remaining blocker is toolchain-side: Blood 0.0.25's wasm Fs
  writes never reach the host and sql.sqlite Open fails on
  wasm (spike-verified from the blooder side), so web Init
  still fails closed until a toolchain fix lands.
- Which Go client test subsets are must-pass v1 vs follow-up?
