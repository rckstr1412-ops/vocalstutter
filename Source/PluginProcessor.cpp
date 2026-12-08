#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

StutterProcessor::StutterProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    rateParam    = apvts.getRawParameterValue ("rate");
    repeatsParam = apvts.getRawParameterValue ("repeats");
    fadeParam    = apvts.getRawParameterValue ("fade");
    mixParam     = apvts.getRawParameterValue ("mix");
    triggerParam = apvts.getRawParameterValue ("trigger");
}

juce::AudioProcessorValueTreeState::ParameterLayout StutterProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "rate", 1 }, "Rate",
        juce::StringArray { "1/4", "1/8", "1/16", "1/32" }, 2));

    // 0 = keep repeating until the trigger is released
    layout.add (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID { "repeats", 1 }, "Repeats", 0, 16, 0));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "fade", 1 }, "Fade",
        juce::NormalisableRange<float> (0.5f, 20.0f, 0.1f), 3.0f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mix", 1 }, "Mix",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 1.0f));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "trigger", 1 }, "Trigger", false));

    return layout;
}

void StutterProcessor::prepareToPlay (double sampleRate, int)
{
    ringSize = (int) (sampleRate * 4.0);   // 4 s of history covers a 1/4 note down to ~20 BPM
    const int numCh = juce::jmax (1, getTotalNumOutputChannels());

    ring.setSize (numCh, ringSize);
    ring.clear();
    slice.setSize (numCh, ringSize);
    slice.clear();

    writePos = 0;
    sliceLen = 0;
    readPos = 0;
    repeatsDone = 0;
    heldNotes = 0;
    stuttering = false;
    finished = false;

    envSmooth.reset (sampleRate, 0.005);
    envSmooth.setCurrentAndTargetValue (0.0f);
    mixSmooth.reset (sampleRate, 0.02);
    mixSmooth.setCurrentAndTargetValue (mixParam->load());
}

bool StutterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void StutterProcessor::captureSlice (int length)
{
    sliceLen = length;
    for (int ch = 0; ch < ring.getNumChannels(); ++ch)
    {
        const float* src = ring.getReadPointer (ch);
        float* dst = slice.getWritePointer (ch);
        for (int k = 0; k < sliceLen; ++k)
            dst[k] = src[(writePos - sliceLen + k + ringSize) % ringSize];
    }
    readPos = 0;
    repeatsDone = 0;
    finished = false;
    stuttering = true;
}

void StutterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin (buffer.getNumChannels(), ring.getNumChannels());
    const double sr = getSampleRate();

    // Host tempo (falls back to 120 BPM if the host doesn't provide one)
    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto hostBpm = pos->getBpm())
                bpm = juce::jmax (20.0, *hostBpm);

    static const double beatsPerRate[] = { 1.0, 0.5, 0.25, 0.125 };
    const int rateIdx = juce::jlimit (0, 3, (int) rateParam->load());
    const int wantedLen = juce::jlimit (64, ringSize - 1,
                                        (int) std::round (60.0 / bpm * beatsPerRate[rateIdx] * sr));

    const int repeatLimit = (int) repeatsParam->load();
    const float fadeSamples = fadeParam->load() * 0.001f * (float) sr;
    mixSmooth.setTargetValue (mixParam->load());

    auto midiIt = midi.begin();

    for (int i = 0; i < numSamples; ++i)
    {
        // Sample-accurate MIDI: any held note triggers the stutter
        while (midiIt != midi.end() && (*midiIt).samplePosition <= i)
        {
            const auto msg = (*midiIt).getMessage();
            if (msg.isNoteOn())
                ++heldNotes;
            else if (msg.isNoteOff())
                heldNotes = juce::jmax (0, heldNotes - 1);
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
                heldNotes = 0;
            ++midiIt;
        }

        // Record input into the history
        for (int ch = 0; ch < numChannels; ++ch)
            ring.setSample (ch, writePos, buffer.getSample (ch, i));
        writePos = (writePos + 1) % ringSize;

        // Start / stop
        const bool active = triggerParam->load() > 0.5f || heldNotes > 0;
        if (active && ! stuttering)
            captureSlice (wantedLen);
        else if (! active && stuttering)
            stuttering = false;

        envSmooth.setTargetValue ((stuttering && ! finished) ? 1.0f : 0.0f);
        const float env = envSmooth.getNextValue();
        const float mix = mixSmooth.getNextValue() * env;

        // Short fade at each slice edge to avoid clicks
        float g = 1.0f;
        if (sliceLen > 0 && fadeSamples >= 1.0f)
        {
            const float f = juce::jmin (fadeSamples, 0.5f * (float) sliceLen);
            g = std::min ({ 1.0f, (float) readPos / f, (float) (sliceLen - readPos) / f });
        }

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float dry = buffer.getSample (ch, i);
            const float wet = sliceLen > 0 ? slice.getSample (ch, readPos) * g : 0.0f;
            buffer.setSample (ch, i, dry * (1.0f - mix) + wet * mix);
        }

        if (sliceLen > 0 && ++readPos >= sliceLen)
        {
            readPos = 0;
            if (stuttering && ! finished)
            {
                ++repeatsDone;
                if (repeatLimit > 0 && repeatsDone >= repeatLimit)
                    finished = true;
            }
        }
    }
}

juce::AudioProcessorEditor* StutterProcessor::createEditor()
{
    return new StutterEditor (*this);
}

void StutterProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void StutterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new StutterProcessor();
}
