#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include <array>

class MM1KnobLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    void setKnobImage(juce::Image image) { knobImage = std::move(image); }
    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider& slider) override;
private:
    juce::Image knobImage;
};

class MM1AudioProcessorEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MM1AudioProcessorEditor(MM1AudioProcessor&);
    ~MM1AudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void bindEQAttachments();
    void configureRotary(juce::Slider& slider, const juce::String& suffix);
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    void updateEQPointFromMouse(juce::Point<int> position);
    MM1AudioProcessor& audioProcessor;
    MM1KnobLookAndFeel knobLookAndFeel;
    juce::Image chassisImage, knobImage, vuNeedleImage;
    int boundEQMode = -1;
    int selectedEqBand = -1;
    int eqGestureMode = 0;
    bool eqPointGestureActive = false;
    juce::RangedAudioParameter* eqFrequencyGestureParameter = nullptr;
    juce::RangedAudioParameter* eqGainGestureParameter = nullptr;
    juce::RangedAudioParameter* eqEnabledGestureParameter = nullptr;
    std::unique_ptr<juce::PropertiesFile> uiSettings;
    bool correctingAspectRatio = false;
    bool pendingSizeSave = false;
    bool restoringStoredSize = false;
    uint32 lastResizeTime = 0;
    int lastWidth = 1200, lastHeight = 675;
    juce::ComboBox modeSelector;
    juce::Slider mixingOutputGain, masteringOutputGain, eqMixSlider;
    juce::ToggleButton eqEnabledButton { "EQ ON" };
    juce::Label titleLabel, mixingLabel, masteringLabel, eqMixLabel;
    std::array<std::array<juce::Slider, 3>, MM1AudioEngine::eqBandCount> eqSliders;
    std::array<juce::Label, MM1AudioEngine::eqBandCount> bandLabels;
    std::array<juce::ToggleButton, MM1AudioEngine::eqBandCount> eqBandEnabledButtons;
    std::array<juce::ComboBox, MM1AudioEngine::eqBandCount> filterSelectors;
    std::array<juce::Slider, 8> compressorSliders;
    std::array<juce::Label, 8> compressorLabels;
    juce::ToggleButton compressorEnabledButton { "COMP ON" };
    juce::ComboBox moduleOrderSelector;
    juce::ToggleButton limiterEnabledButton { "LIMITER ON" };
    std::array<juce::Slider, 3> limiterSliders;
    std::array<juce::Label, 3> limiterLabels;
    juce::ToggleButton dynamicsEnabledButton { "DYNAMICS ON" };
    std::array<juce::Slider, 4> dynamicsSliders;
    std::array<juce::Label, 4> dynamicsLabels;
    juce::ComboBox dynamicsShapeSelector, dynamicsDivisionSelector;
    juce::ToggleButton dynamicsSyncButton { "HOST SYNC" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixingGainAttachment, masteringGainAttachment, eqMixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> eqEnabledAttachment;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>, MM1AudioEngine::eqBandCount> eqBandEnabledAttachments;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>, MM1AudioEngine::eqBandCount> filterAttachments;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 8> compressorAttachments;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> compressorEnabledAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> moduleOrderAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> limiterEnabledAttachment;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 3> limiterAttachments;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> dynamicsEnabledAttachment, dynamicsSyncAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> dynamicsDivisionAttachment;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 4> dynamicsAttachments;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> dynamicsShapeAttachment;
    std::array<std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 3>, MM1AudioEngine::eqBandCount> eqAttachments;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MM1AudioProcessorEditor)
};
