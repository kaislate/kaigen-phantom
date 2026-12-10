# Kaigen Phantom — Factory Preset Library

54 factory presets ship inside the plugin binary (read-only Factory pack). Every preset stores a full APVTS state, so it loads bit-exactly regardless of what was set before it.

Audition notes: presets are tuned for bass and low-mid material. Feed a sustained note, watch the pitch OLED, and use the Crossover knob to choose how much of the source the engine rebuilds. The sound-design guide in `docs/sound-design-guide.md` explains what each control does when a preset needs adjusting.

| Type | Presets |
|------|---------|
| Bass | 18 |
| Synth | 14 |
| Drone | 9 |
| Piano | 4 |
| Experimental | 9 |

## Bass

| Preset | What it does |
|--------|--------------|
| **Sub Foundation** | Warm H2/H3 shell under a strong fundamental. RESYN with slow tracking keeps sustained sub notes stable; the 1.2 kHz LPF removes fizz without touching the dry top end. |
| **Finger Round** | 40% dry blend (Combine) keeps finger noise and dynamics while the synth adds a rounded H2/H3 body. Medium release follows decaying notes naturally. |
| **Pick Growl** | Picked attack with a denser upper recipe and moderate waveshaping. Faster tracking follows the transient; Replace mode keeps the low band fully synthetic. |
| **Slap Bite** | Effect mode emphasises the attack: bright odd/even recipe, punch enabled and upward expansion on the peaks. Use it when the slap transient should cut through a mix. |
| **Fretless Glide** | Slow tracking and a long envelope release produce the singing, slide-friendly fretless character. Only H2/H3 reinforce the fundamental. |
| **Sub Drop** | Phantom Only mutes the dry band so all you hear is the synthesised sub (H1 plus a 60% sub-harmonic). Low crossover and 800 Hz LPF keep it purely weight. |
| **Motown Warmth** | Mostly dry (Combine at 35) with a soft H2/H3 lift and a slow release. Reads as a warmer, rounder upright without changing the player's touch. |
| **Acid Squelch** | Sharp 24 dB low-pass at 900 Hz plus a H3-heavy recipe gives the classic squelch. Higher crossover and fast tracking keep it reactive on slides. |
| **Dub Weight** | Heavy fundamental with a touch of H2 and a 25% reverb send. Low crossover leaves kick and sub content intact while the synth thickens the bass line. |
| **Upright Body** | Woody H3 emphasis with a slow-ish release mimics an upright's body resonance. Keeps 40% dry so string detail survives. |
| **Octaver Fat** | Even harmonics only (H2/H4/H6) produce a clean octave-up stack in Effect mode, blended 55% under the dry signal. Great on single-note lines. |
| **Drive Bass** | Saturated, dense upper harmonics for a driven DI sound. Replace mode and a 5 kHz LPF keep the grit musical instead of brittle. |
| **Hollow Wood** | The Hollow recipe (odd harmonics, no H2) through Replace mode: a nasal, woody tone that sits well under acoustic material. H1 is pulled back so the phantom band breathes. |
| **Buzz Saw** | Dense recipe plus heavy waveshaping for an aggressive saw-like bass. Use the -4 dB output trim and 7 kHz LPF as the escape hatch if it gets fizzy. |
| **Low Rider** | Punch adds transient snap to a sub-heavy bass with a mild H2/H3 halo. Slow tracking keeps low notes from wobbling; 1.8 kHz LPF rounds the top. |
| **Rubber Bass** | Short wavesets (70%) with a small gate give a bouncy, rubbery envelope. Faster tracking follows funk lines; a little Step adds gritty edge. |
| **Tape Sub** | Nearly pure fundamental with a hint of H2, soft saturation and a short reverb tail. Sounds like a sub printed to tape. |
| **Cinematic Sub** | Phantom Only with an 80% sub-harmonic and a very low crossover: pure rumble for trailers and transitions. Slow tracking keeps it from chattering. |

## Synth

| Preset | What it does |
|--------|--------------|
| **Warm Poly Pad** | Long attack and release turn the resynthesised band into a pad; wide stereo and a 30% reverb make it sit in the room. Phantom Only removes the dry transient. |
| **Glass Lead** | Sparse H2 with strong H4/H6/H8 gives a glassy, bell-like lead in Effect mode. 12 kHz LPF keeps the sparkle open. |
| **Square Chip** | Narrow duty cycle plus nearly-square shaping for an 8-bit pulse lead. Skip 1 thins the wavesets for that chiptune stair-step. |
| **Saw Stack** | All seven harmonics near equal with heavy shaping: a thick supersaw-like stack. The -4 dB trim leaves headroom for chords. |
| **Pluck Sequence** | Short wavesets with a gate and fast release give a plucky, sequenced feel. Fast tracking keeps repeated notes articulated. |
| **Brass Swell** | Slow attack with a bright recipe builds a brass-like swell; the release lets it fall away naturally. 4.5 kHz LPF tames the top. |
| **Formant Vox** | Alternating harmonics (H3/H5/H7) suggest vowel formants. A 150 Hz HPF and band-limited LPF squeeze it into a vocal pocket. |
| **Bell Tine** | Skipped wavesets with only even harmonics produce inharmonic bell partials. A 20% reverb send completes the electric-piano tine. |
| **FM Grit** | Odd/even mixture with saturation and waveshaping: a gritty FM-ish digital lead. Turn the LPF down for lo-fi flavours. |
| **Neon Arp** | Bright skip-based arpeggio tone with strong H3/H5/H7. Sits above a mix without needing much level. |
| **Wide Strings** | Slow attack, long release, spread binaural mode and extra stereo width: a string-ensemble pad. Reverb 25% glues it together. |
| **Muted Pluck** | Very fast release with a band-limited recipe gives a muted, staccato pluck. Good for tight rhythmic parts. |
| **Digital Choir** | Formant-ish odd harmonics with a slow envelope and a big reverb: a synthetic choir. Stereo 130 widens the ensemble. |
| **Morph Split** | Engine A is a warm round tone; engine B is aggressive and shaped. Morph at 35% blends them — automate Morph for a build-up. |

## Drone

| Preset | What it does |
|--------|--------------|
| **Cathedral Drone** | Very slow attack and release with a broad harmonic bed and a long reverb: an organ-like cathedral drone. |
| **Deep Space** | Dark low harmonic cluster with a 50% sub and a huge reverb tail. Leave it running under a scene; it barely changes note to note. |
| **Breathing Pad** | Mid-length envelope and wide stereo give a slow-breathing pad. The harmonic set stays consonant for long holds. |
| **Metal Resonance** | Skipped wavesets with high odd harmonics ring like struck metal. The reverb turns it into a resonance field. |
| **Dark Matter** | Almost pure sub with a 70% sub-harmonic and a slow, dark envelope. Feels like pressure more than pitch. |
| **Shimmer Field** | Bright dense harmonics in Effect mode with wide stereo and heavy reverb: a shimmering high texture over whatever you feed it. |
| **Tape Loop Drone** | Soft saturation and a long envelope evoke a worn tape loop. Moderate reverb keeps the loop from smearing. |
| **Sub Choir** | A choir of sub harmonics: H1 pushed to 120% with a 60% sub and a very slow envelope. Low crossover keeps it in the floor. |
| **Wormhole** | Very slow tracking over a sub-heavy recipe bends pitch downward as notes change: a collapsing wormhole. Long reverb. |

## Piano

| Preset | What it does |
|--------|--------------|
| **Soft Keys** | A gentle H2/H3 body under a natural attack and a 250 ms release: useful as a keys layer that thickens without masking. Touch of reverb. |
| **Grand Body** | Adds a harmonic body under a piano without smearing the attack. Fast attack, 300 ms release and a 6 kHz LPF keep it natural. |
| **Felt Piano** | Soft, dark reinforcement: fewer upper harmonics, a 3 kHz LPF and a longer release. For intimate, close-miked piano. |
| **Rhodes Warmth** | Electric-piano warmth with a touch of saturation and H2/H3. A small reverb send suggests the amp's room. |

## Experimental

| Preset | What it does |
|--------|--------------|
| **Prepared Piano** | Skipped, clangorous harmonics turn piano notes into prepared-piano strikes. Use it as a texture layer, not a clean piano. |
| **Broken Radio** | Extreme waveshaping, skipping and a narrow band-pass evoke a broken radio. Crossover 220 Hz keeps the effect on the low-mid content. |
| **Ghost Whistle** | Max H1 with almost no other harmonics and a high gate: only the strongest wavesets pass, producing a whistling ghost of the input. |
| **Bit Rot** | Square-shaped, skipped to destruction with a narrow duty cycle. Sounds like data falling apart; keep the output trim low. |
| **Alien Transmission** | Sparse odd harmonics with heavy skipping and a short wavelet length: a warbling transmission from somewhere else. |
| **Stutter Study** | 30% wavesets and a gate chop the input into rhythmic stutters. Fast tracking keeps each fragment on pitch. |
| **Harmonic Storm** | Every harmonic at once, saturated and shaped: a dense harmonic storm. Best on sustained material with the trim down. |
| **Quiet Machine** | A gated, narrow-wavelet machine hum with a long release. Subtle enough to sit under dialogue or a quiet passage. |
| **A-B Contrast** | A is a pure sub; B is a metallic skipped texture. Morph 50% gives both at once — a good way to hear what the crossfader does. |
