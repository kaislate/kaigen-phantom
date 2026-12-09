// Source/Modulation/ModulationEngine.h
#pragma once
#include "Modulator.h"
#include "Routing.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <memory>
#include <vector>

namespace kaigen::phantom
{

/** Per-engine modulation container. Owns a set of Modulator instances
 *  scoped to one PhantomEngine (e.g., engine A's instance owns Macro 1
 *  and Macro 2; engine B's owns Macro 3 and Macro 4). Holds the routing
 *  table for that scope. Provides per-param value lookup that combines
 *  the APVTS base with all matching routings.
 *
 *  Per-engine scope is enforced structurally: addRouting() rejects any
 *  routing whose paramId doesn't start with the engine's prefix
 *  (constructor parameter, e.g., "a_" or "b_").
 *
 *  Thread-safety: routings live in immutable heap snapshots. The message
 *  thread builds a new snapshot and publishes it through an atomic raw
 *  pointer; the audio thread reads it inside a lightweight reader scope.
 *  Retired snapshots are freed on the message thread only, once no reader
 *  is inside a scope, so the audio thread never touches a lock and never
 *  frees memory. (std::atomic<std::shared_ptr> was previously used here,
 *  but it is spin-lock based on MSVC and the audio thread could drop the
 *  last reference.)
 *
 *  addModulator() is construction-time only (message thread, before
 *  playback starts).
 */
class ModulationEngine
{
public:
    using RoutingsList = std::vector<Routing>;

    /** UI/test convenience snapshot. This is a COPY of the current routing
     *  list (safe to keep); the audio path does not use it. */
    using RoutingsSnapshot = std::shared_ptr<const RoutingsList>;

    /** Construct.
     *  @param apvtsRef  the APVTS instance (for reading the modulated param's range)
     *  @param prefix    "a_" or "b_" — the engine's APVTS prefix; routings to params
     *                   not starting with this prefix are rejected.
     */
    ModulationEngine(juce::AudioProcessorValueTreeState& apvtsRef, juce::String prefix);

    void addModulator(std::unique_ptr<Modulator> m);

    /** Returns false if the routing's paramId doesn't match the engine's
     *  prefix, its sourceId doesn't match a known modulator, or an
     *  identical source+param routing already exists. */
    bool addRouting(const Routing& r);

    void removeRouting(const juce::String& sourceId, const juce::String& paramId);
    void clearRoutings();

    /** Update the depth of an existing routing. Returns false if no routing
     *  matches sourceId+paramId. */
    bool setRoutingDepth(const juce::String& sourceId, const juce::String& paramId, float newDepth);

    /** Returns a copy of the current routing list. */
    RoutingsSnapshot getRoutingsSnapshot() const;

    /** Convenience: by-value copy of the current routing list. */
    std::vector<Routing> getRoutings() const;

    /** Lookup the modulated value for a given param. Returns base + Σ
     *  (depth × modulator_value × range) clamped to [min, max]. If no
     *  routings match, returns base unchanged. Audio-thread safe. */
    float getModulatedValue(const juce::String& paramId, float base) const;

    /** Hot-path overload: caller has already resolved the param pointer
     *  (avoids the apvts.getParameter() hash lookup per call). Used by
     *  DualEngineHost's cached-pointer sync path. */
    float getModulatedValue(const juce::String& paramId,
                            juce::RangedAudioParameter* param,
                            float base) const noexcept;

    /** Persistence: writes <Engine prefix="a_">[modulators...][routings...]</Engine>. */
    juce::ValueTree toValueTree() const;
    void fromValueTree(const juce::ValueTree& engineNode);

    /** For testing + debug. */
    int  getNumModulators() const noexcept { return (int) modulators.size(); }
    Modulator* findModulator(const juce::String& sourceId) const;

private:
    struct Snapshot
    {
        RoutingsList routes;
    };

    // Audio-thread read scope: increments the reader count BEFORE loading the
    // current pointer, so a concurrent publisher can never free a snapshot
    // that is about to be used.
    const Snapshot* beginRead() const noexcept;
    void endRead() const noexcept;

    void publish(std::unique_ptr<Snapshot> next);
    void reclaimRetiredSnapshots();

    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    std::vector<std::unique_ptr<Modulator>> modulators;

    std::atomic<const Snapshot*> currentSnapshot { nullptr };
    mutable std::atomic<int>     activeReaders   { 0 };

    // Message-thread-owned storage for every published snapshot. Entries are
    // erased only when they are no longer current and no reader is active.
    std::vector<std::unique_ptr<Snapshot>> retiredSnapshots;
};

} // namespace kaigen::phantom
