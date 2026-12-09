# Bank import and export

@page bank_import_export Bank import and export

The Patch Browser can export multiple selected banks, folders, and preset
files. Archive paths are relative to the configured preset root, and folder
hierarchy is preserved. Only `.helm` and `.helmboy` preset files are exported.

The importer accepts `.helm` and `.helmboy` files, as well as `.helmbank` and
`.helmBoyBank` archives. Legacy `.helm` conversion adds active parameter
defaults, retains existing values and metadata, excludes deprecated parameter
defaults, and uses the `.helmboy` extension. This follows the conversion rules
in `utilities/Convert-Patch.ps1`.

Versioned preset migrations are intentionally not written during import.
`LoadSave::prepareState` remains the single runtime migration path when an
imported preset is loaded, preventing the same migration from being applied
and persisted twice. Existing destination files are identified before import;
replacement is performed only after the user confirms overwrite.

The focused `HELMBOY_BUILD_PATCH_BANK_TESTS` target covers legacy conversion,
selected-file and folder export, hierarchy preservation, archive determinism,
overwrite behavior, unsafe paths, and import/export round trips.

## Shared Metadata and Private Catalog

Source implementation added on 2026-11-10; owner build, tests, native GUI,
host recall, cross-compiler and listening validation remain pending.

Optional shared JSON is outside `settings`:

```json
{"metadata":{"helmboy":{"version":1,"tags":["lead","bright"],"comment":"Two lines\nare supported."}}}
```

`LoadSave::PresetMetadata` is the typed boundary. Tags are lowercase, trimmed,
deduplicated and limited to 32 entries of 32 characters; whitespace and path
separators are normalized, commas delimit browser input. Comments are trimmed,
retain internal line breaks and are limited to 512 characters. Wrong field
types and unsupported metadata versions read as empty metadata, not invalid
musical settings. Unsupported versions cannot be edited in the UI and remain
preserved when ordinary state is saved. The earlier `helmboy_metadata` alias
is still readable. Invalid UTF-8 is decoded through JUCE's bounded text reader
fallback; its shared metadata is discarded rather than interpreted as valid.

`prepareState` clears previous tags/comments, retains optional root properties
and the original settings in prepared non-musical state, and uses the existing
parameter/migration path. `stateToVar` merges edited metadata into retained
namespaces. `preserveUnchangedMusicalContent` compares canonical control and
modulation values using `prepareState`; unchanged sound retains original sparse
settings, version and license. Musical edits continue to use normal current
serialization/migration. Author/name/folder changes remain explicit save actions.
`Startup::updateAllPatches` now carries that metadata through reconstruction.

Browser-only edits of a nonloaded preset use `savePresetMetadata`, which changes
only shared metadata, retaining the original settings and other root values.
The tags workflow specifically uses `savePresetTags`: under its non-audio
process/thread guards it compares the displayed tags with the current file,
rejects stale edits and preserves the latest comment rather than writing an
outdated browser copy. `prepareState` migrates a private JSON clone and retains
the original properties/settings before migration; file loading prepares once.
Save/Save As serializes a captured state without changing the live name/author
before writing. Its actual output path is returned explicitly; a host state
replacement during the write prevents reassociating or clearing the new patch.
The current patch stages edits in `SynthBase` until Save/Save As. Its separate
metadata-dirty flag does not enter parameter undo history. Plugin metadata
edits notify the host through JUCE's non-parameter-state change notification.
Patch revisions prevent a stale asynchronous comment editor from overwriting
a replacement patch. Host-driven state replacement is authoritative; browser
loads and Init confirm before discarding staged metadata.

Native bank exports copy preset bytes; legacy conversion retains root properties.
Import functions optionally return the paths actually committed, including on
partial install failure, so the caller updates the catalog without a global scan.
Archive path validation is unchanged. Export includes supported preset extensions
only, never `index.json`/`favorites.json`. Existing archive installation is not an
all-or-nothing transaction: a later install failure can leave earlier files
installed, and the reported committed paths reflect that fact.

`PresetCatalog` is one shared service per process, not per editor/voice. Its
per-user `preset-library/index.json` snapshot includes version, root, ordered
entries (path, author, license, metadata, size, modification time) and directories,
including empty folders. Startup reads at most 32 MiB and 32,768 presets/folders;
it never recursively scans from plugin construction or normal program-list setup.
First use/missing/corrupt/version-mismatched indexes rebuild on the catalog thread.
The iterator follows symbolic links without cycling. Partial index status is
persisted, and favorites errors are tracked independently from cache write or
rebuild results. Moving a preset outside the configured root persists its
removal from program enumeration while transferring its private favorite path.
Warm startup trusts the cache; explicit Refresh reconciles external changes,
reusing size/time-matching entries. Saves, Save As, tag edits, directory creation,
import, delete and in-app moves update it incrementally. Factory installation
requests a background refresh after copying. `wasUpgraded` no longer recursively
counts presets at every launch; version/configuration and root availability
remain the startup upgrade checks. Cached programs are sorted with the existing
file sorter; a selected file is remapped after list changes. Hosts are notified,
but dynamic-list handling must be checked in each maintained host.

Private `favorites.json` is a separate durable, version-1 record in the catalog
directory: `{"version":1,"paths":["/absolute/preset.helmboy"]}`. It is not
disposable cache. The old config `preset_favorites` is imported once if this
file does not exist; later changes do not use that legacy property. Identity
is the full file path, separator-normalized and case-normalized on Windows.
In-app renames transfer identity; external renames/copies require explicit
reconciliation and are not matched heuristically by patch name/content.

Favorite read-modify-write uses a named JUCE interprocess lock with `enter(0)`;
acquisition failure is returned for retry, not waited on. Corrupt/unsupported
favorites are not overwritten. Catalog snapshots can be replaced by another
instance because they are recoverable cache; persisted favorite updates merge
the latest durable file. Existing preset files remain the shared-metadata source
of truth. Full snapshots are protected by a non-audio critical section; GUI
updates are asynchronous `ChangeBroadcaster` notifications on the message thread.

Preset/cache/favorite writes use a sibling JUCE `TemporaryFile`, a checked/closed
output stream, then `overwriteTargetFileWithTemporary`. The checked-in JUCE
implementation delegates to `File::replaceFileIn`, with bounded retries on
failure. These operations are **non-real-time**, can block/retry in JUCE/filesystem
code and must never be called from processing. This is not a power-loss/fsync
transaction guarantee or a promise for every network filesystem. Atomic replace,
permissions and cross-process behavior require owner checks on Windows, Linux
and macOS. No changes were made to DSP, host parameter IDs/order/ranges or MIDI
dispatch. Existing host program loading already performs state/file work outside
`processBlock`; the new catalog is not called by audio rendering.
The 4 MiB read cap is confined to catalog metadata previews, not canonical
musical load/save; large existing presets remain accepted by the latter path.

Older readers' `prepareState` reads named root fields and `settings`, tolerating
additional properties. The prior `stateToVar` rebuilt root JSON, so it could
discard tags/comments on save. New-version round trips are covered by source
tests, not an assertion that old binaries preserve new metadata.

## Owner Validation

The toolbar favorite state is refreshed directly by `FullInterface::notifyFresh`
and browser load notifications, not only by its fallback timer. Browser rows
render cached favorite paths through `FileListBoxModel` without filesystem
access during painting. The selected-preset status is separate from the loaded
patch's star. The Favorites only filter sits above results; Done/Refresh share
the bottom row and comments extend to the status/footer area. Tag/comment/search
editors explicitly use the information panel background and value text colors.

Additional manual regression checks (pending): load a favorite then a
non-favorite, repeat through the host program list and with the browser closed,
and confirm immediate star changes without changing the preset JSON. In the
browser, verify row stars, selected Favorite/Not favorite status, combined
Favorites only/tag/text filters, equal Done/Refresh bottom alignment, increased
comment height, matching editor colors and no overlaps at supported scales.
`PresetLibraryTests` additionally covers cached favorite row identity through
filter/reorder and favorite removal; it has not been executed in this session.

Proposed PowerShell commands from the repository root, **not executed**:

```powershell
cmake -S . -B build -DHELMBOY_RUN_TESTS=ON -DHELMBOY_BUILD_PRESET_LIBRARY_TESTS=ON -DHELMBOY_BUILD_PATCH_BANK_TESTS=ON -DHELMBOY_BUILD_UNDO_HISTORY_TESTS=ON -DHELMBOY_BUILD_HOST_RESET_TESTS=ON
cmake --build build --config Release --target HelmBoyPresetLibraryTests HelmBoyPatchBankTests HelmBoyUndoHistoryTests HelmBoyHostResetTests
ctest --test-dir build -C Release -R '^(PresetLibraryTests|PatchBankArchiveTests|UndoHistoryTests|HostResetTests)$' --output-on-failure
cmake --build build --config Release --target HelmBoyStandalone HelmBoyPlugin_VST3
```

The same CMake/CTest commands apply to maintained Linux/macOS generators; also
build `HelmBoyPlugin_LV2` on LV2 configurations and the configured AU/AUv3 targets
on Apple systems. Do not silently disable existing formats to make tests pass.
Repeat compilation with MSVC, GCC and Apple Clang. Library tests use temporary
catalog paths and do not toggle real user favorites; native GUI/host tests below
are still manual. No automated test was run during this implementation session.

| Check | Expected Result | Status |
| --- | --- | --- |
| Cold/warm startup and empty folders | Background initial index; warm launch without recursive scan; navigation retains empty folders | Pending |
| Multi-tag click/reclick, Clear Tags, no matches | AND filtering; selected tags remain available; sound unchanged | Pending |
| Search + bank/folder + favorites | Filters combine without library reads per keystroke | Pending |
| Create/remove tags, comments, Cancel, switch patch | Correct selected-vs-loaded identity, pending-edit prompt and no stale editor writes | Pending |
| Star after redo; notepad before Save | Stable bounds, tooltips/accessibility, filled/unfilled star, usable at maintained scales | Pending |
| Comments below license | Multiline readable; no stale content after selection/empty/multiselect | Pending |
| Save/Save As, read-only and failed writes | Metadata persists; errors retain edits/original; explicit user-copy policy | Pending |
| Old/new presets, metadata-only save, host recall | Same controls/modulations/audio; unknown properties/license preserved | Pending |
| Legacy/native bank export/import/export | Same musical data and shared metadata; no favorites/index in archive | Pending |
| Move/delete, external edits, stale/corrupt index | Correct local updates; Refresh recovers cache without rewriting presets | Pending |
| Two instances, favorite write failure/corruption | No successful-update claim on failure; rebuild never erases favorites | Pending |
| Standalone/VST3/LV2 and other configured formats | Presets/program identity, MIDI, automation, Undo/Redo, load/unload and sound remain compatible | Pending |
