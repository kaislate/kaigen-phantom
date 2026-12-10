#!/usr/bin/env python3
"""Generate Kaigen Phantom factory presets and the preset library doc.

Why a generator instead of hand-edited .fxp files:
  * every preset must carry a value for every APVTS parameter, otherwise
    loading it silently keeps whatever the previous preset left behind;
  * the parameter list, defaults and ranges live in one place
    (Source/Parameters.h) and drift over time;
  * the library doc and the preset descriptions stay in sync by
    construction.

Run from the repo root:

    python tools/generate_factory_presets.py

Outputs:
    Source/FactoryPacks/Factory/pack.json
    Source/FactoryPacks/Factory/<Preset Name>.fxp   (one XML ValueTree each)
    docs/PRESET_LIBRARY.md
"""

from __future__ import annotations

import os
from xml.sax.saxutils import escape, quoteattr

# ─────────────────────────────────────────────────────────────────────────
# Parameter universe
# ─────────────────────────────────────────────────────────────────────────
# Mirrors createParameterLayout() in Source/Parameters.h. Per-engine params
# exist twice (a_ / b_); globals once. Values are the RAW values APVTS stores
# in the state tree (choice = index, bool = 0/1, everything else = its
# unnormalised value).

ENGINE_DEFAULTS = {
    "mode": 0, "ghost": 100, "ghost_mode": 0, "phantom_threshold": 120,
    "phantom_strength": 80, "output_gain": 0,
    "recipe_h2": 100, "recipe_h3": 0, "recipe_h4": 70, "recipe_h5": 0,
    "recipe_h6": 50, "recipe_h7": 0, "recipe_h8": 30,
    "recipe_preset": 4, "harmonic_saturation": 0,
    "synth_step": 0, "synth_duty": 50, "synth_skip": 0,
    "env_attack_ms": 1, "env_release_ms": 50, "env_source": 0,
    "midi_trigger_enabled": 0, "midi_gate_release": 0,
    "synth_lpf_hz": 20000, "synth_hpf_hz": 20, "synth_filter_slope": 1,
    "synth_wavelet_length": 100, "synth_gate_threshold": 0,
    "synth_h1": 100, "synth_sub": 0, "synth_trim": 100,
    "synth_min_samples": 11, "synth_max_samples": 5513,
    "tracking_speed": 15, "punch_enabled": 0, "punch_amount": 100,
    "synth_boost_threshold": 0, "synth_boost_amount": 0,
    "binaural_mode": 0, "binaural_width": 50, "stereo_width": 100,
}

GLOBAL_DEFAULTS = {
    "bypass": 0, "input_gain": 0, "input_gain_auto": 0, "advanced_open": 0,
    "morph_amount": 0, "morph_curve": 0, "morph_a_level_db": 0,
    "morph_b_level_db": 0, "morph_bypass_idle_engine": 1,
    "input_source": 0, "sampler_root_note": 60, "sampler_loop": 0,
    "sampler_gain": 0, "sampler_attack": 0.005, "sampler_decay": 0.2,
    "sampler_sustain": 0.8, "sampler_release": 0.2, "sampler_start": 0,
    "sampler_end": 1, "sampler_slice_mode": 0, "sampler_reverse": 0,
    "sampler_loop_xfade_ms": 5, "sampler_warp_mode": 0, "sampler_quantize": 0,
    "sampler_vel_fixed": 0, "sampler_vel_value": 100, "sampler_auto_slice": 1,
    "macro1": 0, "macro2": 0, "macro3": 0, "macro4": 0,
    "reverb_mix": 0, "reverb_source": 0,
}

# Built-in recipe tables, in percent (Source/Parameters.h kWarmAmps etc.).
RECIPES = {
    "Warm":       [80, 60, 40, 28, 18, 10, 5],
    "Aggressive": [50, 70, 85, 75, 55, 35, 20],
    "Hollow":     [0, 80, 0, 60, 0, 40, 0],
    "Dense":      [70, 70, 70, 70, 70, 70, 70],
    "Stable":     [100, 0, 70, 0, 50, 0, 30],
    "Weird":      [0, 100, 0, 80, 0, 60, 0],
}

# Short aliases used by the preset specs below.
ALIASES = {
    "mode": "mode", "ghost": "ghost", "gmode": "ghost_mode",
    "thr": "phantom_threshold", "strength": "phantom_strength",
    "out": "output_gain", "sat": "harmonic_saturation",
    "step": "synth_step", "duty": "synth_duty", "skip": "synth_skip",
    "att": "env_attack_ms", "rel": "env_release_ms", "envsrc": "env_source",
    "midi": "midi_trigger_enabled", "midigr": "midi_gate_release",
    "lp": "synth_lpf_hz", "hp": "synth_hpf_hz", "slope": "synth_filter_slope",
    "len": "synth_wavelet_length", "gate": "synth_gate_threshold",
    "h1": "synth_h1", "sub": "synth_sub", "trim": "synth_trim",
    "mins": "synth_min_samples", "maxs": "synth_max_samples",
    "track": "tracking_speed", "punch": "punch_enabled",
    "punchamt": "punch_amount", "boostt": "synth_boost_threshold",
    "boosta": "synth_boost_amount", "binmode": "binaural_mode",
    "binw": "binaural_width", "stereo": "stereo_width",
}

GLOBAL_ALIASES = {
    "morph": "morph_amount", "curve": "morph_curve",
    "amix": "morph_a_level_db", "bmix": "morph_b_level_db",
    "idle": "morph_bypass_idle_engine", "ingain": "input_gain",
    "auto": "input_gain_auto", "rev": "reverb_mix", "revsrc": "reverb_source",
    "source": "input_source", "macro1": "macro1", "macro2": "macro2",
    "macro3": "macro3", "macro4": "macro4",
}


def engine(**kw):
    """Translate a spec using short aliases into leaf → value overrides."""
    out = {}
    for key, value in kw.items():
        if key == "h":
            for i, v in enumerate(value):
                out[f"recipe_h{i + 2}"] = v
            continue
        if key not in ALIASES:
            raise KeyError(f"unknown engine alias: {key}")
        out[ALIASES[key]] = value
    return out


def glob(**kw):
    out = {}
    for key, value in kw.items():
        if key not in GLOBAL_ALIASES:
            raise KeyError(f"unknown global alias: {key}")
        out[GLOBAL_ALIASES[key]] = value
    return out


def recipe_index(h_values):
    """Return the recipe-preset index matching a harmonic table.

    Built-in tables keep the wheel's OLED showing their name; anything else
    uses Custom 1. (Loading preserves the stored H values either way.)
    """
    table = list(h_values) + [0] * (7 - len(h_values))
    for i, name in enumerate(["Warm", "Aggressive", "Hollow", "Dense", "Stable", "Weird"]):
        if [round(v) for v in RECIPES[name]] == [round(v) for v in table[:7]]:
            return i
    return 6


# ─────────────────────────────────────────────────────────────────────────
# Preset library
# ─────────────────────────────────────────────────────────────────────────
# a / b = per-engine overrides (b defaults to a when absent).
# g     = global overrides.

PRESETS = [
    # ── Bass ─────────────────────────────────────────────────────────────
    dict(name="Sub Foundation", type="Bass",
         desc="Warm H2/H3 shell under a strong fundamental. RESYN with slow tracking keeps sustained sub notes stable; the 1.2 kHz LPF removes fizz without touching the dry top end.",
         a=engine(mode=1, h=[100, 45, 25, 10, 0, 0, 0], thr=90, strength=90, h1=130, track=12, lp=1200, out=-1)),
    dict(name="Finger Round", type="Bass",
         desc="40% dry blend (Combine) keeps finger noise and dynamics while the synth adds a rounded H2/H3 body. Medium release follows decaying notes naturally.",
         a=engine(mode=1, ghost=45, gmode=1, h=[90, 50, 30, 12, 6, 0, 0], thr=120, strength=75, h1=110, rel=90, lp=3500, out=-1)),
    dict(name="Pick Growl", type="Bass",
         desc="Picked attack with a denser upper recipe and moderate waveshaping. Faster tracking follows the transient; Replace mode keeps the low band fully synthetic.",
         a=engine(mode=1, h=[80, 70, 55, 35, 20, 10, 0], step=25, thr=140, strength=85, track=22, rel=60, lp=6000, out=-2)),
    dict(name="Slap Bite", type="Bass",
         desc="Effect mode emphasises the attack: bright odd/even recipe, punch enabled and upward expansion on the peaks. Use it when the slap transient should cut through a mix.",
         a=engine(mode=0, ghost=60, gmode=1, h=[70, 80, 90, 70, 45, 20, 10], step=35, thr=150, strength=90,
                  punch=1, boostt=30, boosta=40, lp=8000, out=-3)),
    dict(name="Fretless Glide", type="Bass",
         desc="Slow tracking and a long envelope release produce the singing, slide-friendly fretless character. Only H2/H3 reinforce the fundamental.",
         a=engine(mode=1, h=[100, 35, 20, 8, 0, 0, 0], track=8, h1=120, att=15, rel=200, lp=2500, out=-1)),
    dict(name="Sub Drop", type="Bass",
         desc="Phantom Only mutes the dry band so all you hear is the synthesised sub (H1 plus a 60% sub-harmonic). Low crossover and 800 Hz LPF keep it purely weight.",
         a=engine(mode=1, gmode=2, h=[100, 25, 10, 0, 0, 0, 0], sub=60, thr=70, strength=100, track=10, lp=800, out=-2)),
    dict(name="Motown Warmth", type="Bass",
         desc="Mostly dry (Combine at 35) with a soft H2/H3 lift and a slow release. Reads as a warmer, rounder upright without changing the player's touch.",
         a=engine(mode=1, ghost=35, gmode=1, h=[95, 55, 35, 15, 5, 0, 0], thr=110, strength=70, h1=105, lp=2800, rel=120, out=0)),
    dict(name="Acid Squelch", type="Bass",
         desc="Sharp 24 dB low-pass at 900 Hz plus a H3-heavy recipe gives the classic squelch. Higher crossover and fast tracking keep it reactive on slides.",
         a=engine(mode=1, h=[60, 80, 60, 30, 15, 5, 0], step=45, thr=180, strength=90, lp=900, slope=2, track=25, out=-3)),
    dict(name="Dub Weight", type="Bass",
         desc="Heavy fundamental with a touch of H2 and a 25% reverb send. Low crossover leaves kick and sub content intact while the synth thickens the bass line.",
         a=engine(mode=1, ghost=50, gmode=1, h=[100, 30, 20, 10, 0, 0, 0], sub=40, thr=80, lp=1500, out=-1),
         g=glob(rev=0.25)),
    dict(name="Upright Body", type="Bass",
         desc="Woody H3 emphasis with a slow-ish release mimics an upright's body resonance. Keeps 40% dry so string detail survives.",
         a=engine(mode=1, ghost=40, gmode=1, h=[95, 45, 30, 12, 5, 0, 0], thr=100, strength=75, h1=110, rel=140, lp=2500, out=0)),
    dict(name="Octaver Fat", type="Bass",
         desc="Even harmonics only (H2/H4/H6) produce a clean octave-up stack in Effect mode, blended 55% under the dry signal. Great on single-note lines.",
         a=engine(mode=0, ghost=55, gmode=1, h=[100, 0, 60, 0, 35, 0, 15], thr=100, strength=85, out=-1)),
    dict(name="Drive Bass", type="Bass",
         desc="Saturated, dense upper harmonics for a driven DI sound. Replace mode and a 5 kHz LPF keep the grit musical instead of brittle.",
         a=engine(mode=0, ghost=90, h=[85, 75, 65, 45, 30, 15, 5], sat=35, step=30, thr=130, lp=5000, out=-3)),
    dict(name="Hollow Wood", type="Bass",
         desc="The Hollow recipe (odd harmonics, no H2) through Replace mode: a nasal, woody tone that sits well under acoustic material. H1 is pulled back so the phantom band breathes.",
         a=engine(mode=1, h=[40, 85, 20, 60, 10, 35, 0], thr=110, strength=85, h1=80, lp=3000, out=-2)),
    dict(name="Buzz Saw", type="Bass",
         desc="Dense recipe plus heavy waveshaping for an aggressive saw-like bass. Use the -4 dB output trim and 7 kHz LPF as the escape hatch if it gets fizzy.",
         a=engine(mode=0, h=[70, 85, 95, 80, 60, 40, 20], step=50, sat=20, thr=160, lp=7000, out=-4)),
    dict(name="Low Rider", type="Bass",
         desc="Punch adds transient snap to a sub-heavy bass with a mild H2/H3 halo. Slow tracking keeps low notes from wobbling; 1.8 kHz LPF rounds the top.",
         a=engine(mode=1, h=[100, 40, 25, 10, 5, 0, 0], thr=90, track=14, punch=1, lp=1800, out=-1)),
    dict(name="Rubber Bass", type="Bass",
         desc="Short wavesets (70%) with a small gate give a bouncy, rubbery envelope. Faster tracking follows funk lines; a little Step adds gritty edge.",
         a=engine(mode=1, h=[80, 60, 40, 25, 12, 5, 0], step=20, len=70, gate=5, track=30, thr=140, lp=4000, out=-2)),
    dict(name="Tape Sub", type="Bass",
         desc="Nearly pure fundamental with a hint of H2, soft saturation and a short reverb tail. Sounds like a sub printed to tape.",
         a=engine(mode=1, ghost=60, gmode=1, h=[100, 20, 8, 0, 0, 0, 0], sub=30, sat=15, thr=70, lp=1200, out=-1),
         g=glob(rev=0.1)),
    dict(name="Cinematic Sub", type="Bass",
         desc="Phantom Only with an 80% sub-harmonic and a very low crossover: pure rumble for trailers and transitions. Slow tracking keeps it from chattering.",
         a=engine(mode=1, gmode=2, h=[100, 15, 8, 0, 0, 0, 0], sub=80, thr=50, strength=100, track=8, lp=600, out=-3),
         g=glob(rev=0.2)),

    # ── Synth ─────────────────────────────────���──────────────────────────
    dict(name="Warm Poly Pad", type="Synth",
         desc="Long attack and release turn the resynthesised band into a pad; wide stereo and a 30% reverb make it sit in the room. Phantom Only removes the dry transient.",
         a=engine(mode=1, gmode=2, h=[100, 60, 45, 25, 15, 8, 4], thr=200, att=300, rel=800, stereo=140, lp=5000, out=-1),
         g=glob(rev=0.3)),
    dict(name="Glass Lead", type="Synth",
         desc="Sparse H2 with strong H4/H6/H8 gives a glassy, bell-like lead in Effect mode. 12 kHz LPF keeps the sparkle open.",
         a=engine(mode=0, h=[100, 20, 70, 15, 50, 10, 35], thr=300, lp=12000, out=-2)),
    dict(name="Square Chip", type="Synth",
         desc="Narrow duty cycle plus nearly-square shaping for an 8-bit pulse lead. Skip 1 thins the wavesets for that chiptune stair-step.",
         a=engine(mode=0, h=[80, 90, 70, 55, 40, 30, 20], step=85, duty=25, skip=1, thr=400, lp=9000, out=-4)),
    dict(name="Saw Stack", type="Synth",
         desc="All seven harmonics near equal with heavy shaping: a thick supersaw-like stack. The -4 dB trim leaves headroom for chords.",
         a=engine(mode=0, h=[90, 80, 75, 65, 55, 45, 35], step=60, thr=250, lp=8000, out=-4)),
    dict(name="Pluck Sequence", type="Synth",
         desc="Short wavesets with a gate and fast release give a plucky, sequenced feel. Fast tracking keeps repeated notes articulated.",
         a=engine(mode=1, h=[100, 50, 30, 15, 8, 0, 0], len=60, gate=8, att=1, rel=120, track=35, thr=180, out=-2)),
    dict(name="Brass Swell", type="Synth",
         desc="Slow attack with a bright recipe builds a brass-like swell; the release lets it fall away naturally. 4.5 kHz LPF tames the top.",
         a=engine(mode=1, h=[100, 70, 50, 30, 18, 10, 5], att=200, rel=300, thr=220, lp=4500, out=-2)),
    dict(name="Formant Vox", type="Synth",
         desc="Alternating harmonics (H3/H5/H7) suggest vowel formants. A 150 Hz HPF and band-limited LPF squeeze it into a vocal pocket.",
         a=engine(mode=1, h=[100, 10, 80, 5, 60, 0, 40], thr=250, lp=3500, hp=150, out=-2,
                  binmode=1, binw=60)),
    dict(name="Bell Tine", type="Synth",
         desc="Skipped wavesets with only even harmonics produce inharmonic bell partials. A 20% reverb send completes the electric-piano tine.",
         a=engine(mode=0, h=[100, 0, 30, 0, 45, 0, 25], skip=2, thr=400, lp=14000, out=-3),
         g=glob(rev=0.2)),
    dict(name="FM Grit", type="Synth",
         desc="Odd/even mixture with saturation and waveshaping: a gritty FM-ish digital lead. Turn the LPF down for lo-fi flavours.",
         a=engine(mode=0, h=[70, 85, 60, 75, 40, 55, 25], step=55, sat=30, thr=300, lp=7000, out=-4)),
    dict(name="Soft Keys", type="Piano",
         desc="A gentle H2/H3 body under a natural attack and a 250 ms release: useful as a keys layer that thickens without masking. Touch of reverb.",
         a=engine(mode=1, h=[100, 45, 25, 12, 6, 0, 0], att=5, rel=250, thr=150, lp=4000, out=0),
         g=glob(rev=0.15)),
    dict(name="Neon Arp", type="Synth",
         desc="Bright skip-based arpeggio tone with strong H3/H5/H7. Sits above a mix without needing much level.",
         a=engine(mode=0, h=[90, 40, 80, 20, 60, 10, 40], step=40, skip=1, thr=350, lp=11000, out=-3)),
    dict(name="Wide Strings", type="Synth",
         desc="Slow attack, long release, spread binaural mode and extra stereo width: a string-ensemble pad. Reverb 25% glues it together.",
         a=engine(mode=1, h=[100, 55, 40, 25, 15, 8, 4], att=120, rel=400, stereo=160, binmode=1, thr=200, lp=6000),
         g=glob(rev=0.25)),
    dict(name="Muted Pluck", type="Synth",
         desc="Very fast release with a band-limited recipe gives a muted, staccato pluck. Good for tight rhythmic parts.",
         a=engine(mode=0, h=[100, 30, 50, 10, 30, 0, 15], att=1, rel=40, thr=250, lp=3000, out=-2)),
    dict(name="Digital Choir", type="Synth",
         desc="Formant-ish odd harmonics with a slow envelope and a big reverb: a synthetic choir. Stereo 130 widens the ensemble.",
         a=engine(mode=1, h=[100, 20, 70, 10, 50, 0, 30], att=180, rel=500, thr=220, stereo=130, out=-2),
         g=glob(rev=0.35)),

    # ── Drone ──────────────────────────��─────────────────────────────────
    dict(name="Cathedral Drone", type="Drone",
         desc="Very slow attack and release with a broad harmonic bed and a long reverb: an organ-like cathedral drone.",
         a=engine(mode=1, h=[100, 50, 35, 20, 12, 6, 3], att=800, rel=1500, thr=100, stereo=150, out=-3),
         g=glob(rev=0.5)),
    dict(name="Deep Space", type="Drone",
         desc="Dark low harmonic cluster with a 50% sub and a huge reverb tail. Leave it running under a scene; it barely changes note to note.",
         a=engine(mode=1, h=[100, 10, 20, 5, 10, 0, 5], sub=50, att=1000, rel=2000, thr=80, out=-3),
         g=glob(rev=0.4)),
    dict(name="Breathing Pad", type="Drone",
         desc="Mid-length envelope and wide stereo give a slow-breathing pad. The harmonic set stays consonant for long holds.",
         a=engine(mode=1, h=[100, 40, 30, 15, 8, 3, 0], att=600, rel=1200, stereo=140, thr=120, out=-2),
         g=glob(rev=0.35)),
    dict(name="Metal Resonance", type="Drone",
         desc="Skipped wavesets with high odd harmonics ring like struck metal. The reverb turns it into a resonance field.",
         a=engine(mode=0, h=[100, 0, 40, 0, 60, 0, 50], skip=3, thr=250, lp=6000, out=-4),
         g=glob(rev=0.3)),
    dict(name="Dark Matter", type="Drone",
         desc="Almost pure sub with a 70% sub-harmonic and a slow, dark envelope. Feels like pressure more than pitch.",
         a=engine(mode=1, h=[100, 20, 10, 5, 0, 0, 0], sub=70, thr=60, att=500, rel=1800, out=-3),
         g=glob(rev=0.3)),
    dict(name="Shimmer Field", type="Drone",
         desc="Bright dense harmonics in Effect mode with wide stereo and heavy reverb: a shimmering high texture over whatever you feed it.",
         a=engine(mode=0, h=[100, 30, 60, 20, 50, 10, 40], thr=300, lp=10000, stereo=150, out=-4),
         g=glob(rev=0.45)),
    dict(name="Tape Loop Drone", type="Drone",
         desc="Soft saturation and a long envelope evoke a worn tape loop. Moderate reverb keeps the loop from smearing.",
         a=engine(mode=1, h=[100, 45, 20, 10, 5, 0, 0], sat=15, att=400, rel=900, thr=100, out=-2),
         g=glob(rev=0.25)),
    dict(name="Sub Choir", type="Drone",
         desc="A choir of sub harmonics: H1 pushed to 120% with a 60% sub and a very slow envelope. Low crossover keeps it in the floor.",
         a=engine(mode=1, h=[100, 35, 25, 12, 6, 0, 0], sub=60, h1=120, att=700, rel=1400, thr=70, out=-3),
         g=glob(rev=0.3)),

    # ── Piano ────────────────────────────────────────────────────────────
    dict(name="Grand Body", type="Piano",
         desc="Adds a harmonic body under a piano without smearing the attack. Fast attack, 300 ms release and a 6 kHz LPF keep it natural.",
         a=engine(mode=1, h=[100, 50, 35, 20, 10, 5, 0], att=1, rel=300, thr=150, lp=6000, out=0),
         g=glob(rev=0.2)),
    dict(name="Felt Piano", type="Piano",
         desc="Soft, dark reinforcement: fewer upper harmonics, a 3 kHz LPF and a longer release. For intimate, close-miked piano.",
         a=engine(mode=1, h=[100, 35, 20, 8, 4, 0, 0], att=5, rel=350, thr=120, lp=3000, out=0),
         g=glob(rev=0.25)),
    dict(name="Rhodes Warmth", type="Piano",
         desc="Electric-piano warmth with a touch of saturation and H2/H3. A small reverb send suggests the amp's room.",
         a=engine(mode=1, h=[100, 55, 30, 12, 6, 0, 0], sat=10, att=2, rel=260, thr=140, lp=4000, out=-1),
         g=glob(rev=0.15)),
    dict(name="Prepared Piano", type="Experimental",
         desc="Skipped, clangorous harmonics turn piano notes into prepared-piano strikes. Use it as a texture layer, not a clean piano.",
         a=engine(mode=1, h=[80, 20, 70, 10, 50, 0, 30], skip=2, thr=180, lp=5000, out=-2),
         g=glob(rev=0.2)),

    # ── Experimental ─────────────────────────────────────────────────────
    dict(name="Broken Radio", type="Experimental",
         desc="Extreme waveshaping, skipping and a narrow band-pass evoke a broken radio. Crossover 220 Hz keeps the effect on the low-mid content.",
         a=engine(mode=0, h=[100, 80, 20, 90, 10, 70, 30], step=70, skip=4, thr=220, lp=4500, hp=300, out=-5)),
    dict(name="Ghost Whistle", type="Experimental",
         desc="Max H1 with almost no other harmonics and a high gate: only the strongest wavesets pass, producing a whistling ghost of the input.",
         a=engine(mode=1, h=[100, 5, 10, 0, 5, 0, 0], h1=200, gate=20, len=45, track=50, thr=300, lp=9000, out=-4)),
    dict(name="Bit Rot", type="Experimental",
         desc="Square-shaped, skipped to destruction with a narrow duty cycle. Sounds like data falling apart; keep the output trim low.",
         a=engine(mode=0, h=[60, 100, 40, 80, 20, 60, 10], step=90, duty=15, skip=6, thr=350, lp=6000, out=-6)),
    dict(name="Alien Transmission", type="Experimental",
         desc="Sparse odd harmonics with heavy skipping and a short wavelet length: a warbling transmission from somewhere else.",
         a=engine(mode=1, h=[100, 10, 90, 0, 70, 0, 50], skip=5, len=55, gate=15, track=60, thr=260, lp=8000, out=-5),
         g=glob(rev=0.2)),
    dict(name="Wormhole", type="Drone",
         desc="Very slow tracking over a sub-heavy recipe bends pitch downward as notes change: a collapsing wormhole. Long reverb.",
         a=engine(mode=1, h=[100, 20, 15, 10, 5, 0, 0], sub=100, track=5, att=400, rel=1200, thr=60, out=-4),
         g=glob(rev=0.4)),
    dict(name="Stutter Study", type="Experimental",
         desc="30% wavesets and a gate chop the input into rhythmic stutters. Fast tracking keeps each fragment on pitch.",
         a=engine(mode=1, h=[100, 50, 30, 15, 8, 0, 0], len=30, gate=10, track=45, thr=200, out=-3)),
    dict(name="Harmonic Storm", type="Experimental",
         desc="Every harmonic at once, saturated and shaped: a dense harmonic storm. Best on sustained material with the trim down.",
         a=engine(mode=0, h=[90, 95, 85, 80, 70, 60, 50], step=65, sat=40, thr=280, lp=7500, out=-6)),
    dict(name="Quiet Machine", type="Experimental",
         desc="A gated, narrow-wavelet machine hum with a long release. Subtle enough to sit under dialogue or a quiet passage.",
         a=engine(mode=1, h=[100, 15, 8, 3, 0, 0, 0], gate=25, len=65, track=20, att=20, rel=400, thr=100, out=-2),
         g=glob(rev=0.3)),

    # ── Dual-engine / morph demos ────────────────────────────────────────
    dict(name="Morph Split", type="Synth",
         desc="Engine A is a warm round tone; engine B is aggressive and shaped. Morph at 35% blends them \u2014 automate Morph for a build-up.",
         a=engine(mode=1, h=[100, 50, 30, 15, 8, 0, 0], thr=160, lp=4500, out=-1),
         b=engine(mode=1, h=[70, 80, 60, 70, 40, 50, 20], step=55, thr=220, lp=8000, out=-3),
         g=glob(morph=0.35)),
    dict(name="A-B Contrast", type="Experimental",
         desc="A is a pure sub; B is a metallic skipped texture. Morph 50% gives both at once \u2014 a good way to hear what the crossfader does.",
         a=engine(mode=1, h=[100, 15, 8, 0, 0, 0, 0], sub=50, thr=80, lp=900, out=-2),
         b=engine(mode=1, h=[100, 10, 70, 0, 60, 0, 40], skip=3, gate=8, thr=200, lp=7000, out=-4),
         g=glob(morph=0.5)),
]


# ─────────────────────────────────────────────────────────────────────────
# Emit
# ─────────────────────────────────────────────────────────────────────────

def fmt(value) -> str:
    if isinstance(value, bool):
        return "1.0" if value else "0.0"
    if isinstance(value, int):
        return f"{value:.1f}"
    return f"{float(value):.6g}"


def build_preset(spec):
    a_over = spec["a"]
    b_over = spec.get("b", a_over)
    g_over = spec.get("g", {})

    params = {}
    for leaf, default in ENGINE_DEFAULTS.items():
        params[f"a_{leaf}"] = a_over.get(leaf, default)
        params[f"b_{leaf}"] = b_over.get(leaf, default)
    for key, default in GLOBAL_DEFAULTS.items():
        params[key] = g_over.get(key, default)

    # Derive the recipe-preset index from the stored H values unless the
    # spec set it explicitly.
    for prefix, over in (("a_", a_over), ("b_", b_over)):
        if f"{prefix}recipe_preset" in over:
            continue
        hvals = [params[f"{prefix}recipe_h{i}"] for i in range(2, 9)]
        params[f"{prefix}recipe_preset"] = recipe_index(hvals)

    metadata = dict(name=spec["name"], type=spec["type"], designer="Kaigen",
                    description=spec["desc"], presetKind="single")
    return params, metadata


def xml_attr(value: str) -> str:
    # quoteattr picks the quote style and escapes &, <, > and the quote char.
    return quoteattr(value)


def write_preset(path, params, metadata):
    lines = ['<?xml version="1.0" encoding="UTF-8"?>', "", "<PHANTOM_STATE>"]
    for key, value in params.items():
        lines.append(f'  <PARAM id={xml_attr(key)} value={xml_attr(fmt(value))}/>')
    meta_attrs = " ".join(f"{k}={xml_attr(v)}" for k, v in metadata.items())
    lines.append(f"  <Metadata {meta_attrs}/>")
    lines.append("</PHANTOM_STATE>")
    lines.append("")
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(lines))


def write_doc(path):
    groups = {}
    for spec in PRESETS:
        groups.setdefault(spec["type"], []).append(spec)

    order = ["Bass", "Synth", "Drone", "Piano", "Experimental"]
    out = ["# Kaigen Phantom \u2014 Factory Preset Library", ""]
    out.append(f"{len(PRESETS)} factory presets ship inside the plugin binary "
               "(read-only Factory pack). Every preset stores a full APVTS state, "
               "so it loads bit-exactly regardless of what was set before it.")
    out.append("")
    out.append("Audition notes: presets are tuned for bass and low-mid material. "
               "Feed a sustained note, watch the pitch OLED, and use the Crossover "
               "knob to choose how much of the source the engine rebuilds. The "
               "sound-design guide in `docs/sound-design-guide.md` explains what "
               "each control does when a preset needs adjusting.")
    out.append("")
    out.append("| Type | Presets |")
    out.append("|------|---------|")
    for t in order:
        if t in groups:
            out.append(f"| {t} | {len(groups[t])} |")
    out.append("")

    for t in order:
        if t not in groups:
            continue
        out.append(f"## {t}")
        out.append("")
        out.append("| Preset | What it does |")
        out.append("|--------|--------------|")
        for spec in groups[t]:
            desc = spec["desc"].replace("|", "\\|")
            out.append(f"| **{spec['name']}** | {desc} |")
        out.append("")

    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(out))


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    pack_dir = os.path.join(root, "Source", "FactoryPacks", "Factory")
    os.makedirs(pack_dir, exist_ok=True)

    names = set()
    for spec in PRESETS:
        if spec["name"] in names:
            raise SystemExit(f"duplicate preset name: {spec['name']}")
        names.add(spec["name"])

        params, metadata = build_preset(spec)
        write_preset(os.path.join(pack_dir, spec["name"] + ".fxp"), params, metadata)

    with open(os.path.join(pack_dir, "pack.json"), "w", encoding="utf-8", newline="\n") as fh:
        fh.write('{\n'
                 '  "name": "Factory",\n'
                 '  "description": "Kaigen\'s signature library: bass reinforcement, '
                 'resynthesis textures, pads, drones and experiments.",\n'
                 '  "designer": "Kaigen"\n'
                 '}\n')

    write_doc(os.path.join(root, "docs", "PRESET_LIBRARY.md"))
    print(f"wrote {len(PRESETS)} presets to {pack_dir}")


if __name__ == "__main__":
    main()
