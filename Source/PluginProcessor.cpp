#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters.h"
#include "Presets.h"

namespace
{
const char* const kIds[14] = { ids::wow, ids::wowRate, ids::flutter, ids::flutterRate, ids::drift, ids::splice, ids::heads,
                               ids::spacing, ids::wear, ids::saturation, ids::crosstalk, ids::stereo, ids::mix, ids::output };
}

BlackLightChorusProcessor::BlackLightChorusProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BLACKLIGHTCHORUS", params::createLayout())
{
    for (int i = 0; i < 14; ++i)
        ptr.p[i] = apvts.getRawParameterValue (kIds[i]);
}

bool BlackLightChorusProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    const auto in  = layouts.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    // mono in -> stereo out is allowed (the chorus makes the width)
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void BlackLightChorusProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    engine.setParams (readParams());
}

blc::Params BlackLightChorusProcessor::readParams() const
{
    auto v = [this] (int i) { return ptr.p[i]->load (std::memory_order_relaxed); };
    blc::Params p;
    p.wow         = v (0) * 0.01f;
    p.wowRate     = v (1);
    p.flutter     = v (2) * 0.01f;
    p.flutterRate = v (3);
    p.drift       = v (4) * 0.01f;
    p.splice      = v (5) * 0.01f;
    p.heads       = juce::jlimit (1, 4, (int) std::lround (v (6)));
    p.spacingMs   = v (7);
    p.wear        = v (8) * 0.01f;
    p.saturation  = v (9) * 0.01f;
    p.crosstalk   = v (10) * 0.01f;
    p.stereo      = v (11) * 0.01f;
    p.mix         = v (12) * 0.01f;
    p.outputDb    = v (13);
    return p;
}

float BlackLightChorusProcessor::settingsGlow() const
{
    const auto p = readParams();
    const float intensity = juce::jlimit (0.0f, 1.0f,
          0.38f * p.wow + 0.28f * p.flutter + 0.22f * p.drift + 0.18f * p.splice + 0.18f * p.saturation
        + 0.15f * p.stereo + 0.12f * p.wear + 0.10f * (float) (p.heads - 1) / 3.0f + 0.06f * p.crosstalk);
    return std::sqrt (p.mix) * (0.25f + 0.75f * std::sqrt (intensity));
}

void BlackLightChorusProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int inCh = getTotalNumInputChannels(), outCh = getTotalNumOutputChannels();

    // mono in, stereo out: copy the input to both sides first
    int filled = inCh;
    if (inCh == 1 && outCh > 1) { buffer.copyFrom (1, 0, buffer, 0, 0, n); filled = 2; }
    for (int ch = filled; ch < outCh; ++ch) buffer.clear (ch, 0, n);

    engine.setParams (readParams());
    float* l = buffer.getWritePointer (0);
    float* r = outCh > 1 ? buffer.getWritePointer (1) : nullptr;
    engine.process (l, r, n);

    const float dry = engine.meterDryRms(), diff = engine.meterDiffRms();
    uiInput.store (dry, std::memory_order_relaxed);
    uiActivity.store (dry > 1.0e-4f ? juce::jlimit (0.0f, 1.0f, diff / (dry + 1.0e-4f)) : 0.0f, std::memory_order_relaxed);
    uiTransport.store (engine.lastTransport() * 1000.0f, std::memory_order_relaxed);
}

// ------------------------------------------------------------------ programs
int BlackLightChorusProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const juce::String BlackLightChorusProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, getNumPrograms()) ? juce::String (factoryPresets()[(size_t) i].name) : juce::String();
}

void BlackLightChorusProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, getNumPrograms())) return;
    // Hosts (Cubase among them) can call this from the audio thread, and re-send the current program after
    // restoring a project. Loading a preset notifies the host about every parameter, which must never happen
    // on the audio thread, so it is always done on the message thread, and the current program is not re-applied
    // (that would wipe the settings just restored from the project).
    if (i == currentProgram && pendingProgram.load() < 0) return;
    if (juce::MessageManager::existsAndIsCurrentThread()) { applyProgram (i); return; }
    pendingProgram.store (i);
    triggerAsyncUpdate();
}

void BlackLightChorusProcessor::handleAsyncUpdate()
{
    const int i = pendingProgram.exchange (-1);
    if (i >= 0) applyProgram (i);
}

void BlackLightChorusProcessor::applyProgram (int i)
{
    currentProgram = i;
    // defaults first, then the preset's own values
    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
            rp->setValueNotifyingHost (rp->getDefaultValue());
    for (auto& [id, value] : factoryPresets()[(size_t) i].values)
        if (auto* rp = apvts.getParameter (id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (value));
}

// ------------------------------------------------------------------ state
void BlackLightChorusProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void BlackLightChorusProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* BlackLightChorusProcessor::createEditor() { return new BlackLightChorusEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BlackLightChorusProcessor(); }
