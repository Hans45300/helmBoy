# Preset Library

## Tags and Search

Open the preset browser to see banks, folders, presets and the tag list.
Click a tag to select it; click it again to deselect it. Several tags can be
selected at once: presets must contain **all** selected tags. **Clear Tags**
removes the tag restriction without clearing the other filters.

Tag filters combine with the search field, bank/folder selection and the
**Favorites only** filter above the preset list. Search includes the preset name, author, license, tags
and comments. Filtering never loads another sound. Double-click a preset or
use **Done** to load it.

Select one preset, edit the comma-separated tags field, then use **Apply Tags**.
New tags can be entered directly; tags are trimmed, lowercased and deduplicated.
Up to 32 tags of 32 characters each are retained. For the currently loaded
patch, the change is pending until **Save** or **Save As**. For a different
browser preset, Apply Tags writes only its metadata. Filtering never edits tags.
If its tags changed in another instance since they were displayed, the edit is
rejected: use Refresh before editing again. Tag-only edits preserve the most
recent comment saved in the file.
Read-only presets cannot be tagged in place: save a user copy first.

## Comments

The loading window shows the selected preset's comments directly below its
license. Selecting another browser entry changes the displayed comments, not
the currently sounding patch.
Comments occupy the space above the bottom action row, where **Done** and
**Refresh** are side by side. The tag and comment fields use the information
panel's background and text colors.

The notepad icon immediately to the left of **Save** edits the **currently
loaded patch**, regardless of browser selection. Comments may contain several
lines, up to 512 characters. **Apply** updates the patch in memory; **Cancel**
leaves it unchanged. Save the patch to persist the edit. The modified-patch
indicator includes pending tag/comment changes.

Loading another patch or initializing prompts before discarding confirmed,
unsaved metadata. Host session/program changes remain controlled by the host;
an editor opened for an older patch cannot apply its text to a replacement
patch. For a read-only preset, the comment editor explicitly requests **Save As**.

## Private Favorites

The star immediately to the right of **Undo/Redo** toggles the loaded preset's
favorite status. A yellow-filled star means favorite; an unfilled star means
not favorite. This is separate from the browser's Favorites filter.
Loading another preset refreshes the toolbar star immediately. Favorite
presets also carry a yellow star in the browser list, and the selected
preset's details show **Favorite** or **Not favorite**. Select **Favorites only**
to restrict the results; this combines with tags, search and bank/folder filters.

Favorites are private to the local user library. Toggling the star does not
rewrite the preset, mark its sound modified or enter parameter undo history.
Favorites do not travel with copied/exported presets or banks. Tags and
comments do travel with them.

The star is disabled for Init and session states with no known preset file.
In-app moves/renames transfer favorite status; an external copy or rename is
a different file identity. Refresh after external changes. Local write or
concurrency failures are reported instead of pretending the update succeeded.

## Refresh and Recovery

The library normally opens from a cached local index. On first use, or if the
index is missing/corrupt, it is built in the background. The browser may be
temporarily empty while this happens. **Refresh** reconciles changes made
outside HelmBoy; typing and tag filtering do not rescan the library.

The catalog lives in `preset-library` beside HelmBoy's user configuration:
`index.json` is disposable cache; **do not delete `favorites.json`**, which
contains your private choices. Rebuilding the index never rebuilds or erases
favorites. Back up a corrupt favorites file before restoring a known good copy.
Quit HelmBoy instances before manually changing these local files.

The cache is limited to 32 MiB, 32,768 presets and 32,768 folders. Individual
metadata previews read by the catalog are limited to 4 MiB. Larger presets
remain loadable and savable; their metadata may be unavailable in the cached
preview until the patch is loaded. An incomplete/unwritable
catalog is reported; preset files are not deleted to satisfy these limits.

On a cold start, host program lists update after indexing. Hosts that cache
the initial list may require reopening the plugin. Build, host and UI behavior
for this implementation still require owner validation.

Older versions can load presets with the additional metadata, but the previous
save implementation reconstructed root properties and could drop it on rewrite.
Do not rely on an older HelmBoy version to preserve tags/comments when saving.
