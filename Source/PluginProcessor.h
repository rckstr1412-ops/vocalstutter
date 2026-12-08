#pragma once
#include <JuceHeader.h>

class StutterProcessor : public juce::AudioProcessor
{
public:
    StutterProcessor();
    ~StutterProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Vocal Stutter"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void captureSlice (int length);

    // Circular input history and the captured slice that gets looped
    juce::AudioBuffer<float> ring, slice;
    int ringSize = 0;
    int writePos = 0;
    int sliceLen = 0;
    int readPos = 0;
    int repeatsDone = 0;
    int heldNotes = 0;
    bool stuttering = false;
    bool finished = false;

    juce::SmoothedValue<float> envSmooth, mixSmooth;

    std::atomic<float>* rateParam = nullptr;
    std::atomic<float>* repeatsParam = nullptr;
    std::atomic<float>* fadeParam = nullptr;
    std::atomic<float>* mixParam = nullptr;
    std::atomic<float>* triggerParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StutterProcessor)
};
