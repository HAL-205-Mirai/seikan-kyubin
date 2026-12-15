# Record server

The ranking record server (issue #135): submits a round's score and max combo, shows the player's rank, issues
venue codes when offline and re-uploads queued plays later. This file grows one section per task.

## Setup

`Config/Secrets.ini` holds the environment and the Cloudflare Access token for the ranking API:

```ini
[RecordServer]
Environment=dev
ClientId=...
ClientSecret=...
```

Copy `Config/Secrets.ini.example` to `Config/Secrets.ini` and fill it from 1Password. The real file is git-ignored;
never commit it and never paste its values into a log, a report or a test.

The file decides two things: the environment (`Environment`) and the Cloudflare Access credentials (`ClientId`,
`ClientSecret`). The addresses the game talks to come from `USKKBRecordSettings` instead: `DevBaseUrl` /
`DevCardUrlTemplate` for dev and `ProdBaseUrl` / `ProdCardUrlTemplate` for prod, all in `Config/DefaultGame.ini`. The
build check only checks that the file exists, that `Environment` is `dev` or `prod`, and that both credential fields
are present; it does not compare them with the configured addresses.

The editor does not need the file: without it the record subsystem stays disabled and the game is otherwise
unchanged. A **game target build fails without it** (see Packaging).

Parsing rules (the C++ parser in `Record/SKKBRecordSecrets.cpp` and the C# check in `SeikanKyubin.Build.cs` apply
the same ones, so a file copied from 1Password works in both):

- At most one leading U+FEFF is removed; a second one is an ordinary character. Line breaks are CRLF, LF and a lone
  CR.
- "Whitespace" here means only space (U+0020) and tab (U+0009). Leading whitespace before a line is ignored; keys and
  values are trimmed at both ends with those two characters only, so other spaces (for example the non-breaking space
  U+00A0) are kept. Empty lines are skipped; lines starting with `;` or `#` are comments; `[Name]` is a section
  header.
- Only the `[RecordServer]` section is read (section and key names are case-insensitive); another section header
  ends it.
- A key and its value are split at the first `=`. If the value starts and ends with a double quote, one pair of
  quotes is removed (a value may contain `=`).
- A repeated key keeps its last value.
- `Environment` must be `dev` or `prod`. `ClientId` and `ClientSecret` must not be empty.
- A missing file and an unreadable file both report `file not found`.

`USKKBRecordSettings` (Project Settings > Game > SKKB Record Server) holds the server addresses, the venue machine
prefix, the probe/submit timings and the round view name. Its defaults are written to `Config/DefaultGame.ini`. The
four URL values there are quoted: the engine's config reader swallows an unquoted `//` as a comment, so
`https://...` without quotes would load as `https:`.

## Packaging

- Where the check is: `Source/SeikanKyubin/SeikanKyubin.Build.cs`, and only when `Target.Type == TargetType.Game`.
  Editor targets (and project-file generation) never read `Secrets.ini`. The check runs when the module rules are
  built, so a game target fails with `Config/Secrets.ini: <problem>. Copy Config/Secrets.ini.example ...` until the
  file is complete.
- The file is in the game module's `ExternalDependencies`: editing or deleting it invalidates UBT's makefile, so
  the next build re-runs the check instead of reusing cached binaries.
- `+AllowedConfigFiles=SeikanKyubin/Config/Secrets.ini` in `DefaultGame.ini`'s `[Staging]` section stages the file
  into the package. `Config/Secrets.ini.example` has no `.ini` extension, so it is never staged.
- `-skipbuild` skips the check. A packaged game whose `Config/Secrets.ini` is missing, unreadable or incomplete
  then starts the record subsystem as Disabled and will log an Error (the subsystem that logs it comes in a later
  task); do not produce a venue build with `-skipbuild`.
- Never enable `LogHttp` at Verbose with a real token in the file: the engine prints the full request headers,
  including `CF-Access-Client-Id` and `CF-Access-Client-Secret`. The record server's own logging never prints them.

## API

Get the **SKKB Record Subsystem** from the game instance. In the editor it stays disabled by default.
Set `skkb.Record.Editor 1` before starting PIE to enable it with a valid `Secrets.ini`. Changes take effect
at the start of the **next PIE session**. Set it back to `0` for local play.

### Blueprint results

- Call `SubmitScore(Score, MaxCombo)` once per play. Each submission gets a new request ID.
- Bind `OnPlayRecorded` before submitting because some outcomes are immediate. A screen that opens later
  can read `GetLastPlayRecord()` and check `IsPlayRecordPending()`.
- Use `BeginPendingRecord()` to clear the old result while the score is being finalized.
  `ClearLastPlayRecord()` clears the display for a new round. Each of these calls and each submission
  starts a new display generation. Only the current generation can update the display and broadcast a
  result, at most once. Submitting again cancels the previous attempt or scheduled retry.
- `GetRankings(Offset, Count, OnLoaded)` returns success and an array of entries with player ID, score,
  max combo, rank and the server's ISO 8601 timestamp. Failure returns false and an empty array.

| Play status | What the screen can show |
| --- | --- |
| None | No result yet or the display was cleared. |
| Pending | Waiting for the score or the submission result. |
| Online | The server confirmed the play. Use `PlayCode`, `CardUrl`, `Rank` and `Total`. |
| Offline | No confirmed server result. Rank and total are zero. Check for a code before showing a card. |
| Failed | The server rejected the score. The client logs the request ID and server error. |
| Disabled | Recording is off. The submitted score and max combo are still available. |

When disabled, the subsystem creates no client or transport. Submitting immediately broadcasts Disabled.
Beginning a pending record does nothing, the pending check returns false, clearing returns the display to
None, and rankings immediately report failure.

### Retries and console checks

The defaults allow 10 seconds per attempt and two retries one second apart, using the same request ID.
The entire submission has a 15-second deadline. Each attempt gets at most the remaining time. A retry
must start before the deadline. A response arriving exactly at the deadline already counts as offline.
Connection failures, timeouts, server outages and invalid success bodies (including login pages) can
retry. An API rejection or a blocked or missing submission route ends the attempt immediately.

In PIE or a development game, `skkb.Record.Status` prints the environment, base URL, enabled state,
reason if disabled and last play. `skkb.Record.Submit 50 3` submits a score of 50 and a max combo of 3
through the same path as Blueprint. This writes a real record when enabled, so check the environment first.

## Online state

The subsystem probes the record server in the background and exposes the result to Blueprint through
`GetOnlineState()`, `IsOnline()` and the `OnOnlineStateChanged` event. The event fires only when the state
actually changes.

| State | Meaning |
| --- | --- |
| Unknown | No result yet: before the first probe, or after forced offline is released. |
| Online | A probe returned valid rankings and no submit is blocked. `IsOnline()` is true only in this state. |
| Offline | The server could not be reached, timed out, answered with a server error, or returned a body that is not a valid rankings array (HTML login pages and portal JSON included). Submits fall back to the offline path without waiting for the network. |
| Misconfigured | A request hit a configuration problem: a 4xx with a non-JSON body (blocked or wrong route), or a 4xx rejection on the probe. The server may still be readable; check whether writes are blocked. |
| Disabled | The subsystem is disabled (editor cvar 0, missing or invalid `Secrets.ini`). `GetOnlineState()` reports Disabled and `GetClockSkewSeconds()` returns false. |

**Probing.** With `ProbeIntervalS` above zero (default 30 seconds) the first client tick sends
`GET <BaseUrl>/api/rankings?count=1` with the Cloudflare Access headers and `Accept: application/json`, and
times out after `ProbeTimeoutS` (default 5 seconds). After that a new probe starts once the interval has
elapsed since the previous probe was sent. Only one probe is in flight at a time; a probe and a score
submission can run at the same time. `ProbeIntervalS <= 0` turns probing off. While forced offline the client
cancels an in-flight probe, reports Offline and stops probing; after it is released the state is Unknown and
the next tick probes immediately. Late probe results never change the state after forced offline. A submission
never changes the online state by itself; the submission result does (success to Online, exhausted transient
failures to Offline), so a failed submit recovers through the next successful probe.

**Reading but not writing.** The GET endpoint can answer while the POST is blocked at the WAF. A submit
configuration error sets an internal "write blocked" flag and makes the state Misconfigured; a later successful
probe does not clear the flag or report Online. Only a successful POST clears it. While the flag is set,
`IsOnline()` stays false even though the server is reachable.

**Clock skew.** A successful probe compares the response `Date` header with this machine's UTC.
`GetClockSkewSeconds(OutSeconds)` returns true and this machine's UTC minus the server's, in seconds, once a
header has been parsed. When the absolute value exceeds 60 seconds the client logs one Warning such as
`Clock is 120 s ahead of the server`, and logs again only when the value has changed by at least 30 seconds
since the last warning. The server rejects re-uploads dated more than five minutes in the future, so
`skkb.Record.Status` prints the state and the skew to check a venue PC's clock.

## Offline queue and venue codes

The game keeps separate `dev` and `prod` folders under `%LOCALAPPDATA%\SeikanKyubin\RecordQueue`.
Check `skkb.Record.Status` for the active folder, machine prefix and queued count. Blueprint's
`GetQueuedCount()` counts plays with a venue code awaiting confirmation, including an upload in flight.

### Files and recovery

Each `pending/<request_id>.json` holds one play. It contains `request_id`, `env`, `state`, `score`,
`max_combo`, `datetime` (play time in UTC), `created_utc`, upload `attempts` and `last_error`.
The game writes a temporary file before replacing the previous copy.

| State | What happens |
| --- | --- |
| `submitting` | Saved before the first POST without a `player_id`. On restart the game issues a venue code and queues the play silently. |
| `queued` | The venue code is stored as `player_id`. The result screen gets Offline, the code and the card URL. |
| `done` | The server confirmed the play but deletion failed. The file holds the confirmed code and is retired at startup. |

If the network is unavailable, writes are blocked, time runs out or another play takes priority,
the client reserves a unique X or Y code and appends it to `issued-codes.txt` (one per line) before
saving the coded play. Only the current play updates the screen. A failed code allocation gives
Failed and leaves the submission for restart. If the log reports an unsaved play, keep the game
open until it uploads. The in-memory queue can still send it.

### Uploads and console controls

A successful probe, a successful foreground submission or `skkb.Record.Flush` starts uploads.
They share one POST channel with submissions. A new submission cancels an upload and leaves it
queued. Plays go oldest first by `created_utc`, then `request_id`, using the original ID, code and
play time. Only a valid success with the same code confirms an upload. A connection failure,
invalid success body, mismatched code or configuration problem stops the run and retains the play.
There is no attempt limit.

When writes are blocked, a successful probe or Flush tries one play. A matching success or an API
rejection proves the write route works, clears the block and continues the queue. With no queued
play, a successful probe clears the block so the next submission can try. Flush works even when the
last probe reported Offline. In PIE or a development game, `skkb.Record.ForceOffline 1` cancels probes
and uploads, forces submissions onto the offline path and disables Flush. Use
`skkb.Record.ForceOffline 0` to resume probing on the next tick.

### Venue checklist

- Add `-SKKBMachine=X` to one PC's shortcut and `-SKKBMachine=Y` to the other. Confirm both prefixes
  and environments in the startup log. Sharing a prefix risks code collisions.
- Synchronize both PC clocks. The server rejects play times before 2026-07-01 or more than five
  minutes ahead of its clock.
- Use the same Windows account throughout the event on each PC. If a machine changes, close the
  game and copy the entire `%LOCALAPPDATA%\SeikanKyubin\RecordQueue` folder to the replacement
  under the event account. Keep the original machine prefix.
- Review `dropped/<request_id>.json` for API rejections such as 400 and 409. It includes
  `server_error` and `dropped_utc`. Keep the file and match the logged `request_id` and venue code
  (if issued) against the CMS. An earlier online record may still exist under a different code.
  Dropped plays are excluded from automatic uploads.

## Round end

`USKKBRecordRoundHook` is a world subsystem (game and PIE worlds) that submits the play when the round's countdown
reaches zero, and clears the previous result when the next round starts. It follows the game state's
`UGameRoundClockComponent`, so a new game state gets a new subscription.

- On `OnRoundEnded` it begins the pending record at once, which clears the previous play's display. On the next tick
  it reads the player ship's `USKKBScoreComponent` snapshot, after `SettleMatchEnd` has settled the open combo, and
  calls `SubmitScore(ToApiInt(TotalScore), ToApiInt(BestComboScore))`. `BestComboScore` is the round's best single
  combo payout (issue #149). The conversion is the same floor-to-int used by the result card.
- It does **not** submit when the play is a debug skip: a running `AViewFlowDirector` was not in the round view
  (`USKKBRecordSettings::RoundViewName`, `gameplay`) at the hook's last tick before the end, including while the flow
  was transitioning. The decision uses that tick's sample, so it does not depend on which `OnRoundEnded` listener runs
  first.
- It **clears instead of submitting** when the player's ship or its score component is gone (Warning), or when the
  next round has already started by the time the next tick reads the snapshot.
- A new round's `IsInPlay()` turning true clears the last play, so a skipped round never shows the previous play's
  result.
- The countdown is off by default (`USKKBGameRoundSettings::bRoundEnabled`). Only a round that runs the countdown
  broadcasts `OnRoundEnded`, so start the session with `skkb.Round.Enabled 1` to exercise the hook. The console
  variable is read when a round starts.
- For the result screen (#151): bind `OnPlayRecorded`, or read `GetLastPlayRecord()` and check
  `IsPlayRecordPending()` when the screen opens after the round has ended, since the submission may still be running.
