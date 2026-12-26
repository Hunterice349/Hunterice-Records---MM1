#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include <array>

class MM1AudioProcessorEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MM1AudioProcessorEditor(MM1AudioProcessor&);
    ~MM1AudioProcessorEditor() override = default;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { repaint(); }
    void configureRotary(juce::Slider& slider, const juce::String& suffix);
    MM1AudioProcessor& audioProcessor;
    juce::ComboBox modeSelector;
    juce::Slider mixingOutputGain, masteringOutputGain, eqMixSlider;
    juce::ToggleButton eqEnabledButton { "EQ ON" };
    juce::Label titleLabel, mixingLabel, masteringLabel, eqMixLabel;
    std::array<std::array<juce::Slider, 3>, MM1AudioEngine::eqBandCount> eqSliders;
    std::array<juce::Label, MM1AudioEngine::eqBandCount> bandLabels;
    std::array<juce::ComboBox, MM1AudioEngine::eqBandCount> filterSelectors;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixingGainAttachment, masteringGainAttachment, eqMixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> eqEnabledAttachment;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>, MM1AudioEngine::eqBandCount> filterAttachments;
    std::array<std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 3>, MM1AudioEngine::eqBandCount> eqAttachments;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MM1AudioProcessorEditor)
};
