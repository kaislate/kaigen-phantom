## [Unreleased]

## [0.9.0] - 2026-12-10

Release candidate 1 (RC1), published as a GitHub pre-release.

### Added
- **0.9.0 release-candidate line** (`project VERSION 0.9.0`), with the
  corner build stamp now `RC1`.
- **Binaural Voice-Split** is implemented: the mono content runs through
  eight decorrelated allpass voices, each panned independently
  (`setVoicePan`), and the side signal is rebuilt from the panned sum.
  Unlike Spread it creates width from mono sources. Exposed in Settings
  (Off / Spread / Voice-Split).
- **Advanced-card RESET** in the expanded advanced card: a two-step pill
  (first click arms as "SURE?", second applies, 3 s timeout) that restores
  the active engine's advanced parameters to their defaults.
- **"Advanced card expanded"** toggle in the Settings pane, bound to the
  same `advanced_open` parameter as the top-bar chevron and the card's eye.
- **Optional Authenticode code signing** via CMake, supporting both a PFX
  (`-DKAIGEN_SIGN_CERT=...`) and a certificate in the Windows store
  (`-DKAIGEN_SIGN_THUMBPRINT=...`): signtool signs the VST3 binary and the
  standalone, and the post-build VST3 copy is disabled while signing so an
  unsigned copy can't leak into the plugin folder.
- **In-app update check + downloader** (Settings → UPDATES): fetches an
  HTTPS JSON manifest, compares dotted versions, downloads the update on a
  worker thread, verifies its SHA-256 before staging it under the user data
  folder, and reveals it for manual install. When a signer pin is configured,
  the manifest itself must carry a valid CMS signature from the pinned
  certificate and is parsed from the verified content, so a compromised
  server alone cannot publish an update. User-initiated only (no background
  check, no telemetry). Configure with `-DKAIGEN_UPDATE_MANIFEST_URL=...` and
  `-DKAIGEN_UPDATE_SIGNER_THUMBPRINT=...`; see `docs/UPDATE_SYSTEM.md`.
- **Native guided tour.** A `?` button in the top bar opens a step-by-step
  overlay that spotlights each editor region (preset library, engine tabs,
  recipe wheel, ghost/filters, harmonics/levels, visualizers, advanced
  controls, modulation, morph). It auto-opens once on first run;
  completion is persisted as `tutorialCompleted` in `<EditorView>`.
  Written companion: `docs/TUTORIAL.md`.
- **54 factory presets** (Bass / Synth / Drone / Piano / Experimental),
  each with a design explanation in its `<Metadata>` and in
  `docs/PRESET_LIBRARY.md`. Generated from a reviewable spec:
  `tools/generate_factory_presets.py`.
- **Factory preset validation test** (`tests/FactoryPresetLibraryTests.cpp`)
  checks every shipped preset against the real parameter layout: complete
  parameter set, no unknown ids, in-range values, and an APVTS round-trip.
- **README.md** with build steps, docs index and repo layout.
- **Codebase analysis** (`docs/CODEBASE_ANALYSIS.md`) covering architecture,
  correctness, real-time safety, performance, dead code, use cases and a
  roadmap.
- **Preset pack system.** Any folder in the preset root is a pack. Optional
  `pack.json` provides display name, description, and designer; optional
  `cover.png`/`cover.jpg` provides album art. Factory and User always
  appear, even when empty.
- **Explore grid view** in the preset browser — shows a card for each pack
  with cover art (gradient fallback when no image), preset count, and a
  hover-preview panel with pack metadata.
- **Description field on presets** — optional multi-line notes stored
  inside the preset's ValueTree, captured in the Save modal, displayed in
  the preview panel.
- **Preset count indicator** in the browser header ("XXX presets") that
  updates live with the current view and search filter.
- **Favorite indicator in the dropdown** — ♥ marker next to favorited
  presets in the category preset list.

### Changed
- **Native UI is the only UI.** The WebView editor and its assets were
  removed; the native editor is canonical. Windows VST3 remains the
  primary product.
- **Tutorial cards are more specific**: each card now spotlights only the
  section it describes (recipe card, ghost card, filter card, harmonic card,
  levels card, visualizers, advanced card, modulation buttons, macro/morph
  cluster) and explains what the control changes, when to use it, and gives
  an example.
- **Embedded factory packs merge with the on-disk pack** instead of
  shadowing it: disk presets win on name collisions and the writable
  on-disk `PackInfo` survives in designer builds.
- **`build_release.bat`** resolves the build folder relative to the repo
  instead of a stale absolute path.
- **Preset system rewritten** (see *Removed* and *Fixed* for details):
  - `PresetManager` now owned by `AudioProcessor` instead of the Editor,
    fixing a latent lifetime hazard where WebView callbacks could outlive
    the Editor-scoped manager.
  - Presets are single `.fxp` files containing the APVTS `ValueTree` with
    a `<Metadata>` child node (name / type / designer / description);
    save and load are atomic.
  - Favorites persist in a separate `favorites.index` JSON file keyed by
    `pack/preset` — works for read-only pack directories.
  - All JSON is built and parsed through `juce::JSON` / `juce::DynamicObject`.
- **Preset dropdown** redesigned to Arturia's two-column layout:
  categories (with counts and ✓ marker for the active one) on the left,
  alphabetical preset list on the right.
- **Header pill** widened; heart (favorite) button moved inside the pill
  on the left.
- **JS preset UI consolidated** from three files (`preset-header.js`,
  `preset-dropdown.js`, `preset-browser.js`) into a single
  `preset-system.js` with a single init path.

### Fixed
- **Preset loads no longer clobber authored harmonics.** During
  `replaceState()` the `recipe_preset` parameter replayed its listener and
  overwrote the preset's stored H2–H8 with a built-in table or the user's
  Custom slot. Loading now goes through `PhantomProcessor::loadPreset()`,
  which guards the recipe listeners and refreshes the revert bookkeeping
  afterwards.
- **Keyboard pass-through to the DAW.** Spacebar, A–L (keyboard MIDI
  mode), arrow keys, Enter, Ctrl+S, Ctrl+Z, etc. all now reach the host
  even when the plugin UI has been interacted with. Implemented as a
  layered fix:
  - JUCE-level: `EDITOR_WANTS_KEYBOARD_FOCUS FALSE`,
    `setMouseClickGrabsKeyboardFocus(false)` on editor and WebView.
  - DOM-level: `mousedown preventDefault` on non-input targets blocks
    Chromium's default focus transfer during knob drags.
  - Win32 subclass on Chromium child windows returns `MA_NOACTIVATE` on
    `WM_MOUSEACTIVATE` and forwards `WM_KEYDOWN`/`KEYUP` to
    `GetAncestor(GA_ROOT)` when no text input is focused. Uses a
    long-running rescan timer so helper HWNDs created after first
    interaction are also subclassed.
  - JS `keydown`/`keyup` forwarder `PostMessage`s keys directly to the
    DAW's top-level window — the guarantee path, independent of focus
    state.
- **JS→C++ bridge calls** now use `window.Juce.getNativeFunction("name")`
  with `await`, per JUCE 8's bridge API. Previously every call was
  `undefined` and silently failed.
- **APVTS mutation on message thread** — `loadPreset` now marshals via
  `MessageManager::callAsync`; previously WebView callbacks mutated
  parameter state on arbitrary threads.
- **JSON escaping** of preset names / types / designers — previous
  hand-rolled concatenation broke on names containing `"` or `\`.
- **Accidental text selection during knob drags** — global
  `user-select: none` with re-enable on `<input>` / `<textarea>` /
  `[contenteditable]`.

### Removed
- `.json` sidecar metadata files (replaced by in-ValueTree metadata).
- Hand-rolled JSON parser (`PresetManager::extractJsonString`) and its
  dedicated test (`tests/PresetManagerTest.cpp`); replaced by
  `juce::JSON::parse`.
- `PresetTypes.h` (merged into `PresetManager.h`).
- `preset-header.js`, `preset-dropdown.js`, `preset-browser.js`
  (consolidated into `preset-system.js`).
- `PhantomProcessor::loadPresetFromFile` / `savePresetToFile` /
  `getStateAsMemoryBlock` (the logic now lives inside `PresetManager`
  and operates directly on the APVTS).
- **The WebView editor**: `Source/WebUI/` (HTML/CSS/JS), `PluginEditor.*`
  (`PhantomEditor`, resource provider, Win32 focus subclassing), the
  WebView2 SDK dependency, the `PhantomWebUI` binary-data target, and
  `EditorViewState::useNativeEditor`. History is preserved in the
  `docs/superpowers/` plans and `docs/thoughts-*` notes.
