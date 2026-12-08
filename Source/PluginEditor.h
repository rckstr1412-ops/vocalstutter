#pragma once
#include "PluginProcessor.h"

class StutterEditor : public juce::AudioProcessorEditor
{
public:
    explicit StutterEditor (StutterProcessor&);
    ~StutterEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // Momentary button: stutter plays while it is held down
    struct HoldButton : public juce::TextButton
    {
        juce::RangedAudioParameter* param = nullptr;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;
    };

    StutterProcessor& proc;

    juce::ComboBox rateBox;
    juce::Slider repeatsSlider, fadeSlider, mixSlider;
    juce::Label rateLabel, repeatsLabel, fadeLabel, mixLabel;
    HoldButton triggerButton;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<ComboAttachment> rateAtt;
    std::unique_ptr<SliderAttachment> repeatsAtt, fadeAtt, mixAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StutterEditor)
};
