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

TBD

## Offline queue and venue codes

TBD

## Round end

TBD
