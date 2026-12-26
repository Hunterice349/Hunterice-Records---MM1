#include "PluginEditor.h"
#include <cmath>

MM1AudioProcessorEditor::MM1AudioProcessorEditor(MM1AudioProcessor& processor)
    : AudioProcessorEditor(&processor), audioProcessor(processor)
{
    titleLabel.setText("HUNTERICE RECORDS  /  MM1", juce::dontSendNotification);
    titleLabel.setJustificationType(juce::Justification::centredLeft);
    titleLabel.setFont(juce::Font(juce::FontOptions(18.0f).withStyle("Bold")));
    titleLabel.setColour(juce::Label::textColourId, juce::Colour(0xffe6dfd0));
    addAndMakeVisible(titleLabel);

    instrumentCategorySelector.addItemList({ "BASS", "GUITAR", "SYNTH", "DRUMS", "VOCALS", "KEYS" }, 1);
    instrumentCategorySelector.setSelectedId(1, juce::dontSendNotification);
    instrumentCategorySelector.setTooltip("Choose the source instrument category");
    instrumentCategorySelector.onChange = [this] { updateQuickPresetList(); };
    addAndMakeVisible(instrumentCategorySelector);
    quickPresetSelector.setTooltip("Choose a quick processing preset");
    addAndMakeVisible(quickPresetSelector);
    quickPresetApplyButton.setTooltip("Apply this preset to the current Mixing or Mastering chain");
    quickPresetApplyButton.onClick = [this] { applyQuickPreset(); };
    quickPresetApplyButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff174b36));
    quickPresetApplyButton.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe6dfd0));
    addAndMakeVisible(quickPresetApplyButton);
    updateQuickPresetList();

    modeSelector.addItem("MIXING", 1);
    modeSelector.addItem("MASTERING", 2);
    addAndMakeVisible(modeSelector);
    modeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::modeParameterId, modeSelector);

    eqEnabledButton.setColour(juce::ToggleButton::textColourId, juce::Colour(0xffe6dfd0));
    addAndMakeVisible(eqEnabledButton);

    configureRotary(eqMixSlider, "%");
    eqMixSlider.setRange(0.0, 100.0, 0.1);
    eqMixLabel.setText("EQ MIX", juce::dontSendNotification);
    eqMixLabel.setJustificationType(juce::Justification::centred);
    eqMixLabel.setColour(juce::Label::textColourId, juce::Colour(0xffa8c8b4));
    addAndMakeVisible(eqMixLabel);

    const juce::StringArray filterNames { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch" };
    for (int band = 0; band < MM1AudioEngine::eqBandCount; ++band)
    {
        const auto index = static_cast<size_t>(band);
        bandLabels[index].setText("BAND " + juce::String(band + 1), juce::dontSendNotification);
        bandLabels[index].setJustificationType(juce::Justification::centred);
        bandLabels[index].setColour(juce::Label::textColourId, juce::Colour(0xff48d597));
        addAndMakeVisible(bandLabels[index]);
        eqBandEnabledButtons[index].setButtonText("ON");
        eqBandEnabledButtons[index].setColour(juce::ToggleButton::textColourId, juce::Colour(0xffe6dfd0));
        eqBandEnabledButtons[index].setTooltip("Enable or bypass this EQ band");
        addAndMakeVisible(eqBandEnabledButtons[index]);

        filterSelectors[index].addItemList(filterNames, 1);
        filterSelectors[index].setTooltip("EQ filter type");
        addAndMakeVisible(filterSelectors[index]);

        const std::array<juce::String, 3> suffixes { " Hz", " dB", "" };
        const std::array<juce::String, 3> tooltips { "Band frequency", "Band gain", "Band Q / bandwidth" };
        const std::array<juce::String, 3> ids {
            MM1AudioProcessor::eqFrequencyId(band), MM1AudioProcessor::eqGainId(band), MM1AudioProcessor::eqQId(band)
        };
        for (int control = 0; control < 3; ++control)
        {
            auto& slider = eqSliders[index][static_cast<size_t>(control)];
            configureRotary(slider, suffixes[static_cast<size_t>(control)]);
            slider.setTooltip(tooltips[static_cast<size_t>(control)]);
            addAndMakeVisible(slider);
        }
    }

    configureRotary(mixingOutputGain, " dB");
    configureRotary(masteringOutputGain, " dB");
    mixingOutputGain.setRange(-24.0, 12.0, 0.01);
    masteringOutputGain.setRange(-24.0, 12.0, 0.01);
    mixingLabel.setText("MIXING OUTPUT", juce::dontSendNotification);
    masteringLabel.setText("MASTERING OUTPUT", juce::dontSendNotification);
    for (auto* label : { &mixingLabel, &masteringLabel })
    {
        label->setJustificationType(juce::Justification::centred);
        label->setColour(juce::Label::textColourId, juce::Colour(0xffa8c8b4));
        addAndMakeVisible(*label);
    }
    mixingGainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::mixingGainParameterId, mixingOutputGain);
    masteringGainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::masteringGainParameterId, masteringOutputGain);

    compressorEnabledButton.setColour(juce::ToggleButton::textColourId, juce::Colour(0xffe6dfd0));
    addAndMakeVisible(compressorEnabledButton);
    compressorEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::compressorEnabledId, compressorEnabledButton);

    const juce::StringArray moduleOrders {
        "EQ > COMP > LIM > DYN", "COMP > EQ > LIM > DYN",
        "EQ > LIM > COMP > DYN", "LIM > EQ > COMP > DYN",
        "COMP > LIM > EQ > DYN", "LIM > COMP > EQ > DYN",
        "EQ > COMP > DYN > LIM", "COMP > EQ > DYN > LIM",
        "EQ > DYN > COMP > LIM", "DYN > EQ > COMP > LIM",
        "COMP > DYN > EQ > LIM", "DYN > COMP > EQ > LIM",
        "EQ > LIM > DYN > COMP", "LIM > EQ > DYN > COMP",
        "EQ > DYN > LIM > COMP", "DYN > EQ > LIM > COMP",
        "LIM > DYN > EQ > COMP", "DYN > LIM > EQ > COMP",
        "COMP > LIM > DYN > EQ", "LIM > COMP > DYN > EQ",
        "COMP > DYN > LIM > EQ", "DYN > COMP > LIM > EQ",
        "LIM > DYN > COMP > EQ", "DYN > LIM > COMP > EQ"
    };
    for (int i = 0; i < moduleOrders.size(); ++i)
        moduleOrderSelector.addItem(moduleOrders[i], i + 1);
    moduleOrderSelector.setTooltip("Choose the processing order of all four modules");
    addAndMakeVisible(moduleOrderSelector);
    moduleOrderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::moduleOrderId, moduleOrderSelector);

    const std::array<juce::String, 8> compressorNames {
        "THRESHOLD", "RATIO", "ATTACK", "RELEASE", "KNEE", "MAKEUP", "MIX", "SC HPF"
    };
    const std::array<juce::String, 8> compressorIds {
        MM1AudioProcessor::compressorThresholdId, MM1AudioProcessor::compressorRatioId,
        MM1AudioProcessor::compressorAttackId, MM1AudioProcessor::compressorReleaseId,
        MM1AudioProcessor::compressorKneeId, MM1AudioProcessor::compressorMakeupId,
        MM1AudioProcessor::compressorMixId, MM1AudioProcessor::compressorDetectorHpfId
    };
    const std::array<juce::String, 8> compressorSuffixes { " dB", ":1", " ms", " ms", " dB", " dB", "%", " Hz" };
    for (int i = 0; i < 8; ++i)
    {
        const auto index = static_cast<size_t>(i);
        compressorLabels[index].setText(compressorNames[index], juce::dontSendNotification);
        compressorLabels[index].setJustificationType(juce::Justification::centred);
        compressorLabels[index].setColour(juce::Label::textColourId, juce::Colour(0xff48d597));
        addAndMakeVisible(compressorLabels[index]);
        configureRotary(compressorSliders[index], compressorSuffixes[index]);
        compressorSliders[index].setTooltip(compressorNames[index]);
        compressorAttachments[index] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.parameters, compressorIds[index], compressorSliders[index]);
    }

    limiterEnabledButton.setColour(juce::ToggleButton::textColourId, juce::Colour(0xffe6dfd0));
    addAndMakeVisible(limiterEnabledButton);
    limiterEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::limiterEnabledId, limiterEnabledButton);
    const std::array<juce::String, 3> limiterNames { "CEILING", "RELEASE", "MIX" };
    const std::array<juce::String, 3> limiterIds {
        MM1AudioProcessor::limiterCeilingId, MM1AudioProcessor::limiterReleaseId, MM1AudioProcessor::limiterMixId
    };
    const std::array<juce::String, 3> limiterSuffixes { " dB", " ms", "%" };
    for (int i = 0; i < 3; ++i)
    {
        const auto index = static_cast<size_t>(i);
        limiterLabels[index].setText(limiterNames[index], juce::dontSendNotification);
        limiterLabels[index].setJustificationType(juce::Justification::centred);
        limiterLabels[index].setColour(juce::Label::textColourId, juce::Colour(0xff48d597));
        addAndMakeVisible(limiterLabels[index]);
        configureRotary(limiterSliders[index], limiterSuffixes[index]);
        limiterAttachments[index] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.parameters, limiterIds[index], limiterSliders[index]);
    }

    dynamicsEnabledButton.setColour(juce::ToggleButton::textColourId, juce::Colour(0xffe6dfd0));
    addAndMakeVisible(dynamicsEnabledButton);
    dynamicsEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::dynamicsEnabledId, dynamicsEnabledButton);
    const std::array<juce::String, 4> dynamicsNames { "RATE", "VOLUME DEPTH", "PAN DEPTH", "PHASE" };
    const std::array<juce::String, 4> dynamicsIds {
        MM1AudioProcessor::dynamicsRateId, MM1AudioProcessor::dynamicsDepthId,
        MM1AudioProcessor::dynamicsPanId, MM1AudioProcessor::dynamicsPhaseOffsetId
    };
    const std::array<juce::String, 4> dynamicsSuffixes { " Hz", "%", "%", " deg" };
    for (int i = 0; i < 4; ++i)
    {
        const auto index = static_cast<size_t>(i);
        dynamicsLabels[index].setText(dynamicsNames[index], juce::dontSendNotification);
        dynamicsLabels[index].setJustificationType(juce::Justification::centred);
        dynamicsLabels[index].setColour(juce::Label::textColourId, juce::Colour(0xff48d597));
        addAndMakeVisible(dynamicsLabels[index]);
        configureRotary(dynamicsSliders[index], dynamicsSuffixes[index]);
        dynamicsAttachments[index] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.parameters, dynamicsIds[index], dynamicsSliders[index]);
    }
    dynamicsShapeSelector.addItem("SINE", 1);
    dynamicsShapeSelector.addItem("TRIANGLE", 2);
    dynamicsShapeSelector.addItem("SQUARE", 3);
    addAndMakeVisible(dynamicsShapeSelector);
    dynamicsShapeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::dynamicsShapeId, dynamicsShapeSelector);

    dynamicsSyncButton.setColour(juce::ToggleButton::textColourId, juce::Colour(0xffe6dfd0));
    dynamicsSyncButton.setTooltip("Synchronize the Dynamics LFO to the DAW transport tempo");
    addAndMakeVisible(dynamicsSyncButton);
    dynamicsSyncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::dynamicsSyncId, dynamicsSyncButton);

    const juce::StringArray beatDivisions {
        "4 BARS", "2 BARS", "1 BAR", "1/2", "1/4", "1/8", "1/16", "1/8 TRIPLET", "1/8 DOTTED"
    };
    dynamicsDivisionSelector.addItemList(beatDivisions, 1);
    dynamicsDivisionSelector.setTooltip("Tempo-synchronized LFO cycle length");
    addAndMakeVisible(dynamicsDivisionSelector);
    dynamicsDivisionAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::dynamicsDivisionId, dynamicsDivisionSelector);

    juce::PropertiesFile::Options settingsOptions;
    settingsOptions.applicationName = "HuntericeRecords";
    settingsOptions.filenameSuffix = "settings";
    settingsOptions.folderName = "HuntericeRecords";
    settingsOptions.osxLibrarySubFolder = "Application Support";
    uiSettings = std::make_unique<juce::PropertiesFile>(settingsOptions);
    setResizable(true, true);
    setResizeLimits(800, 450, 1600, 900);
    const int storedWidth = juce::jlimit(800, 1600, uiSettings->getIntValue("MM1EditorWidth", 1100));
    restoringStoredSize = true;
    setSize(storedWidth, juce::roundToInt(storedWidth * 0.5625f));
    restoringStoredSize = false;
    lastWidth = getWidth();
    lastHeight = getHeight();
    bindEQAttachments();
    startTimerHz(30);
}

MM1AudioProcessorEditor::~MM1AudioProcessorEditor()
{
    if (uiSettings != nullptr)
    {
        uiSettings->setValue("MM1EditorWidth", getWidth());
        uiSettings->saveIfNeeded();
    }
}

void MM1AudioProcessorEditor::timerCallback()
{
    const auto* mode = audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::modeParameterId);
    const int selected = mode != nullptr && mode->load() >= 0.5f ? 1 : 0;
    if (selected != boundEQMode) bindEQAttachments();
    if (pendingSizeSave && uiSettings != nullptr
        && static_cast<uint32>(juce::Time::getMillisecondCounter() - lastResizeTime) >= 500u)
    {
        uiSettings->setValue("MM1EditorWidth", getWidth());
        uiSettings->saveIfNeeded();
        pendingSizeSave = false;
    }
    repaint();
}

void MM1AudioProcessorEditor::bindEQAttachments()
{
    const auto* mode = audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::modeParameterId);
    boundEQMode = mode != nullptr && mode->load() >= 0.5f ? 1 : 0;
    const auto id = [this](const juce::String& base) {
        return MM1AudioProcessor::chainEQId(boundEQMode, base);
    };
    eqEnabledAttachment.reset();
    eqMixAttachment.reset();
    for (auto& a : filterAttachments) a.reset();
    for (auto& a : eqBandEnabledAttachments) a.reset();
    for (auto& row : eqAttachments) for (auto& a : row) a.reset();
    eqEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, id(MM1AudioProcessor::eqEnabledParameterId), eqEnabledButton);
    eqMixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, id(MM1AudioProcessor::eqMixParameterId), eqMixSlider);
    compressorEnabledAttachment.reset();
    for (auto& a : compressorAttachments) a.reset();
    limiterEnabledAttachment.reset();
    for (auto& a : limiterAttachments) a.reset();
    dynamicsEnabledAttachment.reset();
    dynamicsSyncAttachment.reset();
    dynamicsDivisionAttachment.reset();
    dynamicsShapeAttachment.reset();
    for (auto& a : dynamicsAttachments) a.reset();
    const auto moduleId = [this](const juce::String& base) {
        return MM1AudioProcessor::chainModuleId(boundEQMode, base);
    };
    compressorEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, moduleId(MM1AudioProcessor::compressorEnabledId), compressorEnabledButton);
    const std::array<juce::String, 8> compIds {
        MM1AudioProcessor::compressorThresholdId, MM1AudioProcessor::compressorRatioId,
        MM1AudioProcessor::compressorAttackId, MM1AudioProcessor::compressorReleaseId,
        MM1AudioProcessor::compressorKneeId, MM1AudioProcessor::compressorMakeupId,
        MM1AudioProcessor::compressorMixId, MM1AudioProcessor::compressorDetectorHpfId
    };
    for (int i = 0; i < 8; ++i)
        compressorAttachments[static_cast<size_t>(i)] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.parameters, moduleId(compIds[static_cast<size_t>(i)]),
                compressorSliders[static_cast<size_t>(i)]);
    limiterEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, moduleId(MM1AudioProcessor::limiterEnabledId), limiterEnabledButton);
    const std::array<juce::String, 3> limIds {
        MM1AudioProcessor::limiterCeilingId, MM1AudioProcessor::limiterReleaseId,
        MM1AudioProcessor::limiterMixId
    };
    for (int i = 0; i < 3; ++i)
        limiterAttachments[static_cast<size_t>(i)] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.parameters, moduleId(limIds[static_cast<size_t>(i)]),
                limiterSliders[static_cast<size_t>(i)]);
    dynamicsEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, moduleId(MM1AudioProcessor::dynamicsEnabledId), dynamicsEnabledButton);
    dynamicsSyncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, moduleId(MM1AudioProcessor::dynamicsSyncId), dynamicsSyncButton);
    dynamicsShapeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.parameters, moduleId(MM1AudioProcessor::dynamicsShapeId), dynamicsShapeSelector);
    dynamicsDivisionAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.parameters, moduleId(MM1AudioProcessor::dynamicsDivisionId), dynamicsDivisionSelector);
    const std::array<juce::String, 4> dynIds {
        MM1AudioProcessor::dynamicsRateId, MM1AudioProcessor::dynamicsDepthId,
        MM1AudioProcessor::dynamicsPanId, MM1AudioProcessor::dynamicsPhaseOffsetId
    };
    for (int i = 0; i < 4; ++i)
        dynamicsAttachments[static_cast<size_t>(i)] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.parameters, moduleId(dynIds[static_cast<size_t>(i)]),
                dynamicsSliders[static_cast<size_t>(i)]);

    for (int band = 0; band < MM1AudioEngine::eqBandCount; ++band)
    {
        const auto index = static_cast<size_t>(band);
        eqBandEnabledAttachments[index] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            audioProcessor.parameters, id(MM1AudioProcessor::eqBandEnabledId(band)), eqBandEnabledButtons[index]);
        filterAttachments[index] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
            audioProcessor.parameters, id(MM1AudioProcessor::eqTypeId(band)), filterSelectors[index]);
        const std::array<juce::String, 3> ids {
            id(MM1AudioProcessor::eqFrequencyId(band)),
            id(MM1AudioProcessor::eqGainId(band)),
            id(MM1AudioProcessor::eqQId(band))
        };
        for (int control = 0; control < 3; ++control)
            eqAttachments[index][static_cast<size_t>(control)] =
                std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                    audioProcessor.parameters, ids[static_cast<size_t>(control)],
                    eqSliders[index][static_cast<size_t>(control)]);
    }
}


void MM1AudioProcessorEditor::updateQuickPresetList()
{
    static const std::array<juce::StringArray, 6> names {{
        { "Tight & Controlled", "Deep Sub" },
        { "Clean & Chime", "Driven Rock" },
        { "Warm & Wide", "Bright Lead" },
        { "Punchy Bus", "Electronic Impact" },
        { "Smooth Lead", "Forward Vocal" },
        { "Natural Keys", "Wide & Airy" }
    }};
    const int category = juce::jlimit(0, 5, instrumentCategorySelector.getSelectedId() - 1);
    quickPresetSelector.clear(juce::dontSendNotification);
    quickPresetSelector.addItem(names[static_cast<size_t>(category)][0], 1);
    quickPresetSelector.addItem(names[static_cast<size_t>(category)][1], 2);
    quickPresetSelector.setSelectedId(1, juce::dontSendNotification);
}

void MM1AudioProcessorEditor::applyQuickPreset()
{
    struct Preset
    {
        std::array<float, 6> gain;
        float threshold, ratio, attack, release, knee, makeup, detectorHpf;
        bool limiter;
        float ceiling, limiterRelease;
    };
    static constexpr std::array<Preset, 12> presets {{
        { { 2.0f, 1.2f, -1.5f, -0.5f, 0.8f, 1.0f }, -24.0f, 3.2f, 24.0f, 115.0f, 7.0f, 1.0f, 85.0f, false, -1.0f, 100.0f },
        { { 3.0f, 1.5f, -2.0f, -1.0f, 0.0f, -1.0f }, -28.0f, 2.5f, 32.0f, 150.0f, 8.0f, 1.5f, 110.0f, false, -1.0f, 100.0f },
        { { -1.0f, 0.0f, -1.0f, 0.5f, 2.0f, 2.0f }, -22.0f, 2.4f, 18.0f, 100.0f, 5.0f, 0.5f, 110.0f, false, -1.0f, 100.0f },
        { { 0.0f, 1.0f, 0.0f, 1.0f, 2.5f, 1.5f }, -25.0f, 4.0f, 12.0f, 90.0f, 5.0f, 1.0f, 130.0f, false, -1.0f, 100.0f },
        { { 1.0f, 0.5f, -1.5f, 1.0f, 2.0f, 2.5f }, -25.0f, 2.8f, 22.0f, 125.0f, 6.0f, 0.5f, 75.0f, false, -1.0f, 100.0f },
        { { 0.0f, -0.5f, -1.0f, 1.5f, 3.0f, 2.5f }, -26.0f, 3.5f, 8.0f, 85.0f, 4.0f, 1.0f, 150.0f, false, -1.0f, 100.0f },
        { { 0.0f, -1.0f, -1.5f, 0.0f, 1.5f, 2.0f }, -24.0f, 2.5f, 30.0f, 140.0f, 7.0f, 0.5f, 90.0f, false, -1.0f, 100.0f },
        { { 0.0f, 1.0f, -0.5f, 1.0f, 2.0f, 1.0f }, -27.0f, 4.5f, 10.0f, 95.0f, 5.0f, 1.5f, 120.0f, false, -1.0f, 100.0f },
        { { 1.0f, 0.5f, -1.0f, 1.5f, 2.0f, 1.0f }, -23.0f, 3.0f, 18.0f, 110.0f, 6.0f, 0.5f, 120.0f, true, -1.5f, 130.0f },
        { { 1.5f, 1.0f, -1.0f, 1.0f, 2.5f, 2.0f }, -25.0f, 4.0f, 7.0f, 80.0f, 4.0f, 1.0f, 160.0f, true, -1.0f, 110.0f },
        { { -1.0f, -0.5f, -1.0f, 0.5f, 1.5f, 2.0f }, -24.0f, 2.2f, 28.0f, 145.0f, 7.0f, 0.5f, 90.0f, false, -1.0f, 100.0f },
        { { 0.0f, 0.5f, -0.5f, 1.0f, 2.0f, 3.0f }, -26.0f, 2.8f, 24.0f, 130.0f, 6.0f, 0.5f, 100.0f, false, -1.0f, 100.0f }
    }};
    const int category = juce::jlimit(0, 5, instrumentCategorySelector.getSelectedId() - 1);
    const int variation = juce::jlimit(0, 1, quickPresetSelector.getSelectedId() - 1);
    const auto& preset = presets[static_cast<size_t>(category * 2 + variation)];
    const auto* modeValue = audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::modeParameterId);
    const int mode = modeValue != nullptr && modeValue->load() >= 0.5f ? 1 : 0;
    auto setValue = [this](const juce::String& id, float value)
    {
        if (auto* parameter = audioProcessor.parameters.getParameter(id))
        {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
            parameter->endChangeGesture();
        }
    };
    const auto eqId = [mode](const juce::String& id) { return MM1AudioProcessor::chainEQId(mode, id); };
    const auto moduleId = [mode](const juce::String& id) { return MM1AudioProcessor::chainModuleId(mode, id); };
    setValue(eqId(MM1AudioProcessor::eqEnabledParameterId), 1.0f);
    setValue(eqId(MM1AudioProcessor::eqMixParameterId), 100.0f);
    constexpr std::array<float, 6> frequencies { 55.0f, 140.0f, 350.0f, 1100.0f, 4200.0f, 12000.0f };
    constexpr std::array<float, 6> qs { 0.75f, 0.9f, 1.0f, 1.0f, 0.85f, 0.7f };
    for (int band = 0; band < MM1AudioEngine::eqBandCount; ++band)
    {
        setValue(eqId(MM1AudioProcessor::eqFrequencyId(band)), frequencies[static_cast<size_t>(band)]);
        setValue(eqId(MM1AudioProcessor::eqGainId(band)), preset.gain[static_cast<size_t>(band)]);
        setValue(eqId(MM1AudioProcessor::eqQId(band)), qs[static_cast<size_t>(band)]);
        setValue(eqId(MM1AudioProcessor::eqTypeId(band)), band == 0 ? 1.0f : (band == 5 ? 2.0f : 0.0f));
        setValue(eqId(MM1AudioProcessor::eqBandEnabledId(band)), 1.0f);
    }
    setValue(moduleId(MM1AudioProcessor::compressorEnabledId), 1.0f);
    setValue(moduleId(MM1AudioProcessor::compressorThresholdId), preset.threshold);
    setValue(moduleId(MM1AudioProcessor::compressorRatioId), preset.ratio);
    setValue(moduleId(MM1AudioProcessor::compressorAttackId), preset.attack);
    setValue(moduleId(MM1AudioProcessor::compressorReleaseId), preset.release);
    setValue(moduleId(MM1AudioProcessor::compressorKneeId), preset.knee);
    setValue(moduleId(MM1AudioProcessor::compressorMakeupId), preset.makeup);
    setValue(moduleId(MM1AudioProcessor::compressorMixId), 100.0f);
    setValue(moduleId(MM1AudioProcessor::compressorDetectorHpfId), preset.detectorHpf);
    setValue(moduleId(MM1AudioProcessor::limiterEnabledId), preset.limiter ? 1.0f : 0.0f);
    setValue(moduleId(MM1AudioProcessor::limiterCeilingId), preset.ceiling);
    setValue(moduleId(MM1AudioProcessor::limiterReleaseId), preset.limiterRelease);
    setValue(moduleId(MM1AudioProcessor::limiterMixId), 100.0f);
    setValue(moduleId(MM1AudioProcessor::dynamicsEnabledId), 0.0f);
}

void MM1AudioProcessorEditor::configureRotary(juce::Slider& slider, const juce::String& suffix)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 18);
    slider.setTextValueSuffix(suffix);
    slider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff48d597));
    slider.setColour(juce::Slider::thumbColourId, juce::Colour(0xffeee5d5));
    slider.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xffeee5d5));
    slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff202326));
    addAndMakeVisible(slider);
}

void MM1AudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff0c1011));
    const float sx = static_cast<float>(getWidth()) / 1600.0f;
    const float sy = static_cast<float>(getHeight()) / 900.0f;
    g.addTransform(juce::AffineTransform::scale(sx, sy));
    auto panel = [&g](float x, float y, float w, float h, const juce::String& name)
    {
        g.setColour(juce::Colour(0xff1a2221)); g.fillRoundedRectangle(x, y, w, h, 7.0f);
        g.setColour(juce::Colour(0xff397a5a)); g.drawRoundedRectangle(x, y, w, h, 7.0f, 1.5f);
        g.setColour(juce::Colour(0xff63dca1)); g.setFont(juce::Font(17.0f, juce::Font::bold));
        g.drawText(name, (int)x + 14, (int)y + 7, (int)w - 28, 28, juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xff365047)); g.drawHorizontalLine((int)y + 39, x + 12, x + w - 12);
    };
    g.setColour(juce::Colour(0xff151b1c)); g.fillRoundedRectangle(18, 12, 1564, 64, 8);
    g.setColour(juce::Colour(0xff397a5a)); g.drawRoundedRectangle(18, 12, 1564, 64, 8, 1.3f);
    g.setColour(juce::Colour(0xffe6dfd0)); g.setFont(juce::Font(23.0f, juce::Font::bold));
    panel(24, 90, 760, 460, "01  /  PARAMETRIC EQUALIZER");
    panel(800, 90, 776, 460, "02  /  DYNAMICS COMPRESSOR");
    panel(24, 570, 500, 306, "03  /  PEAK LIMITER");
    panel(540, 570, 700, 306, "04  /  CREATIVE DYNAMICS");
    panel(1256, 570, 320, 306, "05  /  OUTPUT");
    const juce::Rectangle<float> graph(46, 145, 716, 124);
    g.setColour(juce::Colour(0xff0d1414)); g.fillRoundedRectangle(graph, 5);
    g.setColour(juce::Colour(0xff35443e)); g.drawRoundedRectangle(graph, 5, 1);
    for (int db=-18; db<=18; db+=6) { const float y=graph.getCentreY()-(float(db)/36.0f)*graph.getHeight(); g.setColour(db==0?juce::Colour(0xff71877c):juce::Colour(0xff283630)); g.drawHorizontalLine((int)y, graph.getX()+6, graph.getRight()-6); }
    for (int i=0;i<=4;++i) { const float x=graph.getX()+6+(graph.getWidth()-12)*float(i)/4.0f; g.setColour(juce::Colour(0xff283630)); g.drawVerticalLine((int)x,graph.getY()+5,graph.getBottom()-5); }
    const auto* mode=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::modeParameterId);
    const int m=mode!=nullptr&&mode->load()>=0.5f?1:0;
    const auto* enabled=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(m,MM1AudioProcessor::eqEnabledParameterId));
    const auto* mix=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(m,MM1AudioProcessor::eqMixParameterId));
    const bool active=enabled!=nullptr&&enabled->load()>=0.5f; const float wet=mix!=nullptr?mix->load()*0.01f:1.0f;
    juce::Path curve; constexpr int points=700; const double sr=juce::jmax(22050.0,audioProcessor.getSampleRate());
    for(int x=0;x<points;++x) { const float f=20.0f*std::pow(1000.0f,float(x)/float(points-1)); float db=0.0f;
        for(int band=0;band<MM1AudioEngine::eqBandCount;++band) { const auto* fq=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(m,MM1AudioProcessor::eqFrequencyId(band))); const auto* gn=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(m,MM1AudioProcessor::eqGainId(band))); const auto* q=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(m,MM1AudioProcessor::eqQId(band))); const auto* ty=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(m,MM1AudioProcessor::eqTypeId(band))); const auto* en=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(m,MM1AudioProcessor::eqBandEnabledId(band)));
            if(fq&&gn&&q&&ty&&en&&en->load()>=0.5f) { MM1AudioEngine::EQBand b{fq->load(),gn->load(),q->load(),static_cast<MM1AudioEngine::EQFilterType>(juce::jlimit(0,5,(int)std::round(ty->load())))}; db+=MM1AudioEngine::getBandMagnitudeDb(sr,f,b); } }
        db=active?db*wet:0.0f; const float y=graph.getCentreY()-(juce::jlimit(-18.0f,18.0f,db)/36.0f)*graph.getHeight(); const float px=graph.getX()+9.0f+float(x); if(x==0)curve.startNewSubPath(px,y);else curve.lineTo(px,y); }
    g.setColour(active?juce::Colour(0xff5fe0a2):juce::Colour(0xff697477)); g.strokePath(curve,juce::PathStrokeType(2.4f));
    g.setColour(juce::Colour(0xffa9b5ad)); g.setFont(10.0f); g.drawText("20 Hz",48,274,55,14,juce::Justification::left); g.drawText("20 kHz",704,274,60,14,juce::Justification::right);
    // Black-and-neon-green analogue gain-reduction meter; needle remains tied to live compressor GR.
    const juce::Rectangle<float> vu(824,174,222,214);
    g.setColour(juce::Colour(0xff030907)); g.fillRoundedRectangle(vu,7);
    g.setColour(juce::Colour(0xff39d98a)); g.drawRoundedRectangle(vu,7,2.0f);
    g.setColour(juce::Colour(0xff64f5a8)); g.setFont(juce::Font(13.0f,juce::Font::bold));
    g.drawText("HUNTERICE  /  GR METER",vu.getX()+8,vu.getY()+8,vu.getWidth()-16,20,juce::Justification::centred);
    const juce::Point<float> pivot(vu.getCentreX(),vu.getBottom()-32.0f); const float radius=112.0f;
    for(int t=0;t<=10;++t) {
        const float angle=juce::MathConstants<float>::pi*(1.18f+0.064f*float(t));
        const auto in=pivot+juce::Point<float>(std::cos(angle),std::sin(angle))*(radius-15.0f);
        const auto out=pivot+juce::Point<float>(std::cos(angle),std::sin(angle))*radius;
        g.setColour(t>=8?juce::Colour(0xffb7ff42):juce::Colour(0xff42e995));
        g.drawLine(in.x,in.y,out.x,out.y,t%5==0?2.3f:1.2f);
        if(t%2==0){const auto p=pivot+juce::Point<float>(std::cos(angle),std::sin(angle))*(radius-31.0f);g.setFont(10.0f);g.setColour(juce::Colour(0xff8ef7b7));g.drawText(juce::String(t*2),p.x-10,p.y-7,20,14,juce::Justification::centred);}
    }
    const float gr=juce::jlimit(0.0f,20.0f,audioProcessor.getCompressorGainReductionDb());
    const float a=juce::MathConstants<float>::pi*(1.18f+0.064f*(gr/2.0f));
    const auto tip=pivot+juce::Point<float>(std::cos(a),std::sin(a))*(radius-20.0f);
    g.setColour(juce::Colour(0xff174c34)); g.drawLine(pivot.x,pivot.y,tip.x,tip.y,5.0f);
    g.setColour(juce::Colour(0xffb7ff42)); g.drawLine(pivot.x,pivot.y,tip.x,tip.y,2.2f);
    g.setColour(juce::Colour(0xff65f5a5)); g.fillEllipse(pivot.x-6,pivot.y-6,12,12);
    g.setColour(juce::Colour(0xff8ef7b7)); g.setFont(juce::Font(11.0f,juce::Font::bold));
    g.drawText("GAIN REDUCTION  /  dB",vu.getX()+8,vu.getBottom()-23,vu.getWidth()-16,16,juce::Justification::centred);
    g.setColour(juce::Colour(0xff65d99a)); g.setFont(10.0f); g.drawText("LIVE COMPRESSOR ACTIVITY",824,405,222,16,juce::Justification::centred);
}

void MM1AudioProcessorEditor::resized()
{
    int w=getWidth(), h=getHeight();
    if(!correctingAspectRatio && std::abs(w*9-h*16)>16) { const int dw=std::abs(w-lastWidth), dh=std::abs(h-lastHeight); const int tw=juce::jlimit(800,1600,dw>=dh?w:juce::roundToInt(h*(16.0f/9.0f))); correctingAspectRatio=true; setSize(tw,juce::roundToInt(tw*0.5625f)); correctingAspectRatio=false; return; }
    w=getWidth(); h=getHeight(); lastWidth=w; lastHeight=h;
    if(!restoringStoredSize){pendingSizeSave=true;lastResizeTime=juce::Time::getMillisecondCounter();}
    const float sx=float(w)/1600.0f, sy=float(h)/900.0f;
    const auto px=[sx](int v){return juce::roundToInt(float(v)*sx);}; const auto py=[sy](int v){return juce::roundToInt(float(v)*sy);};
    const auto b=[&px,&py](int x,int y,int ww,int hh){return juce::Rectangle<int>(px(x),py(y),juce::jmax(1,px(ww)),juce::jmax(1,py(hh)));};
    const int vw=juce::jmax(28,px(58)), vh=juce::jmax(12,py(17)); const auto scaleBox=[vw,vh](juce::Slider& s){s.setTextBoxStyle(juce::Slider::TextBoxBelow,false,vw,vh);};
    scaleBox(eqMixSlider);scaleBox(mixingOutputGain);scaleBox(masteringOutputGain);for(auto& row:eqSliders)for(auto& s:row)scaleBox(s);for(auto& s:compressorSliders)scaleBox(s);for(auto& s:limiterSliders)scaleBox(s);for(auto& s:dynamicsSliders)scaleBox(s);
    titleLabel.setBounds(b(34,20,360,36)); titleLabel.setFont(juce::Font(juce::FontOptions(20.0f*sx).withStyle("Bold")));
    instrumentCategorySelector.setBounds(b(420,25,142,30)); quickPresetSelector.setBounds(b(574,25,238,30)); quickPresetApplyButton.setBounds(b(824,25,88,30));
    modeSelector.setBounds(b(1050,25,142,30)); moduleOrderSelector.setBounds(b(1204,25,356,30));
    eqEnabledButton.setBounds(b(42,105,112,28)); eqMixLabel.setBounds(b(166,105,70,28)); eqMixSlider.setBounds(b(236,99,110,42));
    for(int band=0;band<MM1AudioEngine::eqBandCount;++band){const auto i=(size_t)band;const int x=42+band*120;eqBandEnabledButtons[i].setBounds(b(x+2,292,46,22));bandLabels[i].setBounds(b(x+49,292,66,22));filterSelectors[i].setBounds(b(x+3,318,112,24));eqSliders[i][0].setBounds(b(x+5,344,108,58));eqSliders[i][1].setBounds(b(x+5,402,108,58));eqSliders[i][2].setBounds(b(x+5,460,108,58));}
    compressorEnabledButton.setBounds(b(824,128,124,28));
    const int cx[]={1062,1124,1186,1248,1310,1372,1434,1496};
    for(int i=0;i<8;++i){const auto k=(size_t)i;compressorLabels[k].setBounds(b(cx[i],158,58,22));compressorSliders[k].setBounds(b(cx[i],182,58,250));}
    limiterEnabledButton.setBounds(b(44,620,142,28));for(int i=0;i<3;++i){const int x=44+i*154;limiterLabels[(size_t)i].setBounds(b(x,674,140,22));limiterSliders[(size_t)i].setBounds(b(x,698,140,150));}
    dynamicsEnabledButton.setBounds(b(560,620,150,28));dynamicsShapeSelector.setBounds(b(720,620,150,28));const int dx[]={560,730,900,1070};
    for(int i=0;i<4;++i){dynamicsLabels[(size_t)i].setBounds(b(dx[i],674,150,22));dynamicsSliders[(size_t)i].setBounds(b(dx[i],698,150,130));}
    dynamicsSyncButton.setBounds(b(560,840,132,26));dynamicsDivisionSelector.setBounds(b(702,840,178,26));
    mixingLabel.setBounds(b(1270,650,132,22));mixingOutputGain.setBounds(b(1270,674,132,170));masteringLabel.setBounds(b(1410,650,150,22));masteringOutputGain.setBounds(b(1410,674,150,170));
}
