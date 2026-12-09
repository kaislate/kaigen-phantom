// Source/Modulation/ModulationEngine.cpp
#include "ModulationEngine.h"
#include <algorithm>

namespace kaigen::phantom
{

ModulationEngine::ModulationEngine(juce::AudioProcessorValueTreeState& apvtsRef,
                                   juce::String prefixStr)
    : apvts(apvtsRef), prefix(std::move(prefixStr))
{
    auto initial = std::make_unique<Snapshot>();
    currentSnapshot.store(initial.get(), std::memory_order_release);
    retiredSnapshots.push_back(std::move(initial));
}

void ModulationEngine::addModulator(std::unique_ptr<Modulator> m)
{
    // Construction-time only: the audio thread reads `modulators` through
    // findModulator() without synchronization.
    modulators.push_back(std::move(m));
}

Modulator* ModulationEngine::findModulator(const juce::String& sourceId) const
{
    for (auto& m : modulators)
        if (m->getId() == sourceId) return m.get();
    return nullptr;
}

// ── Snapshot lifetime ─────────────────────────────────────────────────

const ModulationEngine::Snapshot* ModulationEngine::beginRead() const noexcept
{
    activeReaders.fetch_add(1, std::memory_order_acq_rel);
    return currentSnapshot.load(std::memory_order_acquire);
}

void ModulationEngine::endRead() const noexcept
{
    activeReaders.fetch_sub(1, std::memory_order_acq_rel);
}

void ModulationEngine::publish(std::unique_ptr<Snapshot> next)
{
    auto* raw = next.get();
    retiredSnapshots.push_back(std::move(next));
    currentSnapshot.store(raw, std::memory_order_release);
    reclaimRetiredSnapshots();
}

void ModulationEngine::reclaimRetiredSnapshots()
{
    // Message thread only. Readers increment before loading the pointer, so
    // once the count is zero no one can still be holding a retired snapshot:
    // a reader that arrives later will load the new current pointer.
    if (activeReaders.load(std::memory_order_acquire) != 0)
        return;

    auto* current = currentSnapshot.load(std::memory_order_acquire);
    retiredSnapshots.erase(
        std::remove_if(retiredSnapshots.begin(), retiredSnapshots.end(),
            [current](const std::unique_ptr<Snapshot>& s) { return s.get() != current; }),
        retiredSnapshots.end());
}

// ── Routing table ────────────────────────────────────────────────────

bool ModulationEngine::addRouting(const Routing& r)
{
    if (! r.paramId.startsWith(prefix)) return false;
    if (findModulator(r.sourceId) == nullptr) return false;

    auto next = std::make_unique<Snapshot>();
    next->routes = currentSnapshot.load(std::memory_order_acquire)->routes;

    for (const auto& existing : next->routes)
        if (existing.sourceId == r.sourceId && existing.paramId == r.paramId)
            return false;   // duplicate: one routing per source+param pair

    next->routes.push_back(r);
    publish(std::move(next));
    return true;
}

void ModulationEngine::removeRouting(const juce::String& sourceId, const juce::String& paramId)
{
    auto next = std::make_unique<Snapshot>();
    next->routes = currentSnapshot.load(std::memory_order_acquire)->routes;
    next->routes.erase(std::remove_if(next->routes.begin(), next->routes.end(),
        [&](const Routing& r) { return r.sourceId == sourceId && r.paramId == paramId; }),
        next->routes.end());
    publish(std::move(next));
}

void ModulationEngine::clearRoutings()
{
    publish(std::make_unique<Snapshot>());
}

bool ModulationEngine::setRoutingDepth(const juce::String& sourceId,
                                       const juce::String& paramId,
                                       float newDepth)
{
    auto next = std::make_unique<Snapshot>();
    next->routes = currentSnapshot.load(std::memory_order_acquire)->routes;

    bool found = false;
    for (auto& r : next->routes)
    {
        if (r.sourceId == sourceId && r.paramId == paramId)
        {
            r.depth = newDepth;
            found = true;
            break;
        }
    }
    if (! found) return false;

    publish(std::move(next));
    return true;
}

ModulationEngine::RoutingsSnapshot ModulationEngine::getRoutingsSnapshot() const
{
    return std::make_shared<const RoutingsList>(getRoutings());
}

std::vector<Routing> ModulationEngine::getRoutings() const
{
    const auto* snapshot = beginRead();
    auto copy = snapshot->routes;
    endRead();
    return copy;
}

// ── Value lookup ─────────────────────────────────────────────────────

float ModulationEngine::getModulatedValue(const juce::String& paramId, float base) const
{
    return getModulatedValue(paramId, apvts.getParameter(paramId), base);
}

float ModulationEngine::getModulatedValue(const juce::String& paramId,
                                          juce::RangedAudioParameter* param,
                                          float base) const noexcept
{
    if (param == nullptr) return base;

    // Cheap early-out for the common case (no routings at all) without
    // entering the reader scope.
    if (currentSnapshot.load(std::memory_order_acquire)->routes.empty())
        return base;

    const auto* snapshot = beginRead();

    const auto& range = param->getNormalisableRange();
    const float span  = range.end - range.start;

    float modulated = base;
    for (const auto& r : snapshot->routes)
    {
        if (r.paramId != paramId) continue;
        auto* m = findModulator(r.sourceId);
        if (m == nullptr) continue;
        const float modVal = m->getCurrentValue();
        const float effDepth = r.polarityInverted ? -r.depth : r.depth;
        modulated += effDepth * modVal * span;
    }

    endRead();

    return juce::jlimit(range.start, range.end, modulated);
}

// ── Persistence ──────────────────────────────────────────────────────

juce::ValueTree ModulationEngine::toValueTree() const
{
    juce::ValueTree node("Engine");
    node.setProperty("prefix", prefix, nullptr);
    juce::ValueTree mods("Modulators");
    for (auto& m : modulators) m->writeToTree(mods);
    node.appendChild(mods, nullptr);

    juce::ValueTree routes("Routings");
    for (const auto& r : getRoutings()) routes.appendChild(r.toValueTree(), nullptr);
    node.appendChild(routes, nullptr);
    return node;
}

void ModulationEngine::fromValueTree(const juce::ValueTree& engineNode)
{
    if (! engineNode.hasType("Engine")) return;
    if (engineNode.getProperty("prefix").toString() != prefix) return;

    auto modsNode = engineNode.getChildWithName("Modulators");
    for (auto& m : modulators) m->readFromTree(modsNode);

    auto next = std::make_unique<Snapshot>();
    auto routesNode = engineNode.getChildWithName("Routings");
    for (int i = 0; i < routesNode.getNumChildren(); ++i)
    {
        auto child = routesNode.getChild(i);
        if (! child.hasType("Route")) continue;
        Routing r = Routing::fromValueTree(child);

        // Validate (same as addRouting): correct prefix, known modulator,
        // no duplicates.
        if (! r.paramId.startsWith(prefix)) continue;
        if (findModulator(r.sourceId) == nullptr) continue;
        const bool duplicate = std::any_of(next->routes.begin(), next->routes.end(),
            [&](const Routing& e) { return e.sourceId == r.sourceId && e.paramId == r.paramId; });
        if (duplicate) continue;

        next->routes.push_back(r);
    }
    publish(std::move(next));
}

} // namespace kaigen::phantom
