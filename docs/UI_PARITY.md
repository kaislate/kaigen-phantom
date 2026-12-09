# UI Parity Notes

**Policy (2026-12):** the **native editor is canonical** and ships. The
WebView editor (`Source/WebUI` + `PhantomEditor` in `Source/PluginEditor.*`)
is a **frozen reference implementation** kept for troubleshooting and
historical comparison. It is not reachable from a normal build
(`PhantomProcessor::createEditor()` always returns the native editor).

Platform policy: **Windows VST3 is the primary product**. Standalone remains
as a development convenience. Other formats/platforms are deprecated until
explicitly revived.

Because the native UI is canonical, "parity" means: **nothing unique to the
WebView may be lost when it is retired.** When a feature lands in one UI, do
one of:

1. port it to the native UI, or
2. record the gap below with a verdict (drop / later / cosmetic), or
3. if it is a shared C++ behaviour, put it in the processor so both UIs get it.

---

## Shared behaviour (already parity by construction)

Both editors talk to the same `PhantomProcessor`, `PresetManager` and APVTS:
preset save/load/favorites, pack metadata, engine focus (A/B/LINK), morph
parameter, modulation routing, sampler state and plugin-state persistence all
behave identically. The engine-focus broadcast retargets per-engine widgets in
both UIs (WebView via logical wrappers, native via `setEnginePrefix`).

## Native-only (newer than the WebView)

| Feature | Notes |
|---|---|
| Guided tutorial (`?` button, first-run auto-open) | WebView has no onboarding. |
| Sampler strip UI | Full waveform, start/end, reverse, warp, quantize, slices. The WebView page has no sampler UI. |
| Pack animation preference in Settings | Persisted in `EditorViewState`. |
| Preset browser scrolling | Added on this branch. |
| Recipe wheel engine-A/B retarget + LINK mirroring | Added on this branch. |
| Advanced card expansion shared with the top-bar chevron | Added on this branch. |

## WebView-only items and verdicts

| Item | Verdict |
|---|---|
| Dedicated morph slider in the header strip | **Keep, native has an equivalent** — the Morph slot in the modulation footer drives the same parameter. Revisit if a hardware-style slider is wanted. |
| Circuit-board animation in the advanced panel | **Cosmetic** — native advanced card has no animation. Optional port. |
| Oscilloscope zoom buttons | **Drop** — the WebView buttons were never wired to anything. Add zoom properly in the native oscilloscope if wanted. |
| Filter link button | **Already in native** — `LinkButton` in `LeftPanel`. |
| `#mod-enable`, `#punch-btn` controls | **Drop** — dead references in the WebView page. |
| `env_source` settings select | **Already in native** — `SettingsOverlay` envelope-source selector. |
| Advanced-panel binaural select | **Already in native** — binaural toggle + width knob. |
| WebView `advanced_open` persistence | **Drop with the WebView** — native persists it through the APVTS parameter. |
| Shift+click UI switch (both directions) | **Drop** once the WebView is archived; it currently just flips a flag the editor factory ignores. |

## Known inconsistencies to fix when touching the area

- Build identity is triplicated: `DSP-11` badge and `MORPH-9` tag in the
  WebView page, `DSP-11` pill in native. Derive one value from CMake.
- The native spectrum split/combined toggle and the WebView pill should write
  the same `SpectrumViewMode` (verify when the visualizers are next touched).
- LFO/Random modulator slots are placeholders in both UIs; keep them disabled
  in both until the modulators exist.

## Rules of thumb

- New feature? Implement it in the native UI first; add a row here if the
  WebView is intentionally skipped.
- Shared logic belongs in `Source/` (processor/manager), not in either UI.
- Don't fix WebView-only bugs unless the WebView is being revived; record them
  here instead.
