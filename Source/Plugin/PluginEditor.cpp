#include "PluginEditor.h"
#include "MM1Assets.h"
#include <cmath>
#include <limits>

void MM1KnobLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                                float sliderPos, float, float, juce::Slider&)
{
    if (!knobImage.isValid())
        return;
    const float diameter = static_cast<float>(juce::jmin(width, height)) * 0.94f;
    const float left = static_cast<float>(x) + (static_cast<float>(width) - diameter) * 0.5f;
    const float top = static_cast<float>(y) + (static_cast<float>(height) - diameter) * 0.5f;
    constexpr float minimumAngle = juce::MathConstants<float>::pi;
    constexpr float maximumAngle = juce::MathConstants<float>::twoPi;
    constexpr float sourcePointerAngle = 1.955f;
    const float targetAngle = minimumAngle + juce::jlimit(0.0f, 1.0f, sliderPos)
        * (maximumAngle - minimumAngle);
    // Scale the PNG first, place it in its own slider bounds, then rotate
    // around the image centre. The previous transform scaled a negative
    // half-image translation as well, shifting the knob out of its bounds.
    const auto transform = juce::AffineTransform::scale(
            diameter / static_cast<float>(knobImage.getWidth()),
            diameter / static_cast<float>(knobImage.getHeight()))
        .followedBy(juce::AffineTransform::translation(left, top))
        .followedBy(juce::AffineTransform::rotation(targetAngle - sourcePointerAngle,
                                                     left + diameter * 0.5f, top + diameter * 0.5f));
    g.drawImageTransformed(knobImage, transform, false);
}

MM1AudioProcessorEditor::MM1AudioProcessorEditor(MM1AudioProcessor& processor)
    : AudioProcessorEditor(&processor), audioProcessor(processor)
{
    // Load the two embedded PNGs by the generated resource table rather than
    // guessing JUCE's Unicode-to-identifier conversion for their filenames.
    // CMake lists the chassis first and the knob second in MM1Assets.
    int chassisBytes = 0, knobBytes = 0, needleBytes = 0;
    const char* chassisName = MM1Assets::namedResourceListSize > 0
        ? MM1Assets::namedResourceList[0] : nullptr;
    const char* knobName = MM1Assets::namedResourceListSize > 1
        ? MM1Assets::namedResourceList[1] : nullptr;
    const char* needleName = MM1Assets::namedResourceListSize > 2
        ? MM1Assets::namedResourceList[2] : nullptr;
    const auto* chassisData = chassisName != nullptr
        ? MM1Assets::getNamedResource(chassisName, chassisBytes) : nullptr;
    const auto* knobData = knobName != nullptr
        ? MM1Assets::getNamedResource(knobName, knobBytes) : nullptr;
    const auto* needleData = needleName != nullptr
        ? MM1Assets::getNamedResource(needleName, needleBytes) : nullptr;
    if (chassisData != nullptr && chassisBytes > 0)
        chassisImage = juce::ImageFileFormat::loadFrom(chassisData, static_cast<size_t>(chassisBytes));
    if (knobData != nullptr && knobBytes > 0)
        knobImage = juce::ImageFileFormat::loadFrom(knobData, static_cast<size_t>(knobBytes));
    if (needleData != nullptr && needleBytes > 0)
        vuNeedleImage = juce::ImageFileFormat::loadFrom(needleData, static_cast<size_t>(needleBytes));
    // Chassis, rotary control and VU needle are embedded resources, not external files.
    knobLookAndFeel.setKnobImage(knobImage);
    jassert(chassisImage.isValid());
    jassert(knobImage.isValid());
    jassert(vuNeedleImage.isValid());

    titleLabel.setText("HUNTERICE RECORDS  /  MM1", juce::dontSendNotification);
    titleLabel.setJustificationType(juce::Justification::centredLeft);
    titleLabel.setFont(juce::Font(juce::FontOptions(18.0f).withStyle("Bold")));
    titleLabel.setColour(juce::Label::textColourId, juce::Colour(0xffe6dfd0));
    addAndMakeVisible(titleLabel);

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
    setResizeLimits(1000, 328, 1800, 591);
    const int storedWidth = juce::jlimit(800, 1600, uiSettings->getIntValue("MM1EditorWidth", 1100));
    restoringStoredSize = true;
    setSize(storedWidth, juce::roundToInt(storedWidth * (672.0f / 2048.0f)));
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



void MM1AudioProcessorEditor::mouseDown(const juce::MouseEvent& event)
{
    if (!event.mods.isLeftButtonDown() && !event.mods.isRightButtonDown())
        return;

    const float sx = static_cast<float>(getWidth()) / 1600.0f;
    const float sy = static_cast<float>(getHeight()) / 900.0f;
    const float x = static_cast<float>(event.getPosition().x) / juce::jmax(0.001f, sx);
    const float y = static_cast<float>(event.getPosition().y) / juce::jmax(0.001f, sy);
    constexpr float graphLeft = 55.0f, graphRight = 754.0f;
    constexpr float graphTop = 145.0f, graphBottom = 269.0f;
    if (x < graphLeft || x > graphRight || y < graphTop || y > graphBottom)
        return;

    const auto* mode = audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::modeParameterId);
    eqGestureMode = mode != nullptr && mode->load() >= 0.5f ? 1 : 0;
    float bestDistance = std::numeric_limits<float>::max();
    int nearestBand = 0;
    for (int band = 0; band < MM1AudioEngine::eqBandCount; ++band)
    {
        const auto* frequency = audioProcessor.parameters.getRawParameterValue(
            MM1AudioProcessor::chainEQId(eqGestureMode, MM1AudioProcessor::eqFrequencyId(band)));
        const auto* gain = audioProcessor.parameters.getRawParameterValue(
            MM1AudioProcessor::chainEQId(eqGestureMode, MM1AudioProcessor::eqGainId(band)));
        if (frequency == nullptr || gain == nullptr)
            continue;
        const float nodeX = graphLeft + std::log(juce::jlimit(20.0f, 20000.0f, frequency->load()) / 20.0f)
            / std::log(1000.0f) * (graphRight - graphLeft);
        const float nodeY = 207.0f - juce::jlimit(-18.0f, 18.0f, gain->load()) / 36.0f * 124.0f;
        const float dx = nodeX - x, dy = nodeY - y;
        const float distance = std::sqrt(dx * dx + dy * dy);
        if (distance < bestDistance) { bestDistance = distance; nearestBand = band; }
    }

    selectedEqBand = nearestBand;
    const auto frequencyId = MM1AudioProcessor::chainEQId(eqGestureMode,
        MM1AudioProcessor::eqFrequencyId(selectedEqBand));
    const auto gainId = MM1AudioProcessor::chainEQId(eqGestureMode,
        MM1AudioProcessor::eqGainId(selectedEqBand));
    const auto enabledId = MM1AudioProcessor::chainEQId(eqGestureMode,
        MM1AudioProcessor::eqBandEnabledId(selectedEqBand));
    eqFrequencyGestureParameter = audioProcessor.parameters.getParameter(frequencyId);
    eqGainGestureParameter = audioProcessor.parameters.getParameter(gainId);
    eqEnabledGestureParameter = audioProcessor.parameters.getParameter(enabledId);
    if (eqFrequencyGestureParameter == nullptr || eqGainGestureParameter == nullptr
        || eqEnabledGestureParameter == nullptr)
        return;

    eqFrequencyGestureParameter->beginChangeGesture();
    eqGainGestureParameter->beginChangeGesture();
    eqEnabledGestureParameter->beginChangeGesture();
    eqPointGestureActive = true;
    updateEQPointFromMouse(event.getPosition());
}

void MM1AudioProcessorEditor::mouseDrag(const juce::MouseEvent& event)
{
    if (eqPointGestureActive)
        updateEQPointFromMouse(event.getPosition());
}

void MM1AudioProcessorEditor::mouseUp(const juce::MouseEvent&)
{
    if (!eqPointGestureActive)
        return;
    if (eqFrequencyGestureParameter != nullptr) eqFrequencyGestureParameter->endChangeGesture();
    if (eqGainGestureParameter != nullptr) eqGainGestureParameter->endChangeGesture();
    if (eqEnabledGestureParameter != nullptr) eqEnabledGestureParameter->endChangeGesture();
    eqPointGestureActive = false;
    eqFrequencyGestureParameter = nullptr;
    eqGainGestureParameter = nullptr;
    eqEnabledGestureParameter = nullptr;
}

void MM1AudioProcessorEditor::updateEQPointFromMouse(juce::Point<int> position)
{
    if (!eqPointGestureActive || selectedEqBand < 0
        || eqFrequencyGestureParameter == nullptr || eqGainGestureParameter == nullptr
        || eqEnabledGestureParameter == nullptr)
        return;
    const float sx = static_cast<float>(getWidth()) / 1600.0f;
    const float sy = static_cast<float>(getHeight()) / 900.0f;
    const float x = static_cast<float>(position.x) / juce::jmax(0.001f, sx);
    const float y = static_cast<float>(position.y) / juce::jmax(0.001f, sy);
    constexpr float graphLeft = 55.0f, graphRight = 754.0f;
    constexpr float graphTop = 145.0f, graphBottom = 269.0f;
    const float normalizedX = juce::jlimit(0.0f, 1.0f, (x - graphLeft) / (graphRight - graphLeft));
    const float frequency = 20.0f * std::pow(1000.0f, normalizedX);
    const float gain = juce::jlimit(-18.0f, 18.0f, (207.0f - juce::jlimit(graphTop, graphBottom, y)) / 124.0f * 36.0f);
    eqFrequencyGestureParameter->setValueNotifyingHost(eqFrequencyGestureParameter->convertTo0to1(frequency));
    eqGainGestureParameter->setValueNotifyingHost(eqGainGestureParameter->convertTo0to1(gain));
    eqEnabledGestureParameter->setValueNotifyingHost(1.0f);
    repaint();
}

void MM1AudioProcessorEditor::configureRotary(juce::Slider& slider, const juce::String& suffix)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setRotaryParameters(juce::MathConstants<float>::pi, juce::MathConstants<float>::twoPi, true);
    slider.setLookAndFeel(&knobLookAndFeel);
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
    g.fillAll(juce::Colour(0xff080a09));
    // The supplied chassis is the actual panel surface. Draw it first, at the
    // editor's full bounds; all live controls and meters are painted above it.
    if (chassisImage.isValid())
        g.drawImage(chassisImage, getLocalBounds().toFloat());
    // The original drawing coordinates are 1600x900. Map them onto the
    // 2048x672 chassis with one uniform scale so circles and meters stay round.
    const float uiScale = static_cast<float>(getWidth()) / 2048.0f;
    g.addTransform(juce::AffineTransform::scale(uiScale * 1.28f, uiScale * (672.0f / 900.0f)));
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
    // Six draggable EQ handles. Left-drag moves frequency and gain; a click on empty
    // graph space repositions the nearest band, so all six bands are directly reachable.
    const std::array<juce::Colour, MM1AudioEngine::eqBandCount> nodeColours {{
        juce::Colour(0xff69e5b0), juce::Colour(0xff6ec8ff), juce::Colour(0xffffd166),
        juce::Colour(0xffff9f80), juce::Colour(0xffc7a6ff), juce::Colour(0xffa4ef75)
    }};
    for (int band=0; band<MM1AudioEngine::eqBandCount; ++band) {
        const auto* fq=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(m,MM1AudioProcessor::eqFrequencyId(band)));
        const auto* gn=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(m,MM1AudioProcessor::eqGainId(band)));
        const auto* en=audioProcessor.parameters.getRawParameterValue(MM1AudioProcessor::chainEQId(m,MM1AudioProcessor::eqBandEnabledId(band)));
        if(!fq||!gn||!en) continue;
        const float nx=graph.getX()+9.0f+(std::log(juce::jlimit(20.0f,20000.0f,fq->load())/20.0f)/std::log(1000.0f))*(graph.getWidth()-18.0f);
        const float ny=graph.getCentreY()-(juce::jlimit(-18.0f,18.0f,gn->load())/36.0f)*graph.getHeight();
        const bool bandActive=en->load()>=0.5f;
        const auto colour=bandActive?nodeColours[static_cast<size_t>(band)]:juce::Colour(0xff56635d);
        g.setColour(juce::Colour(0xff07100c)); g.fillEllipse(nx-7.0f,ny-7.0f,14.0f,14.0f);
        g.setColour(colour); g.drawEllipse(nx-6.0f,ny-6.0f,12.0f,12.0f,2.0f);
        if(band==selectedEqBand){g.setColour(juce::Colour(0xffeafff2));g.drawEllipse(nx-9.0f,ny-9.0f,18.0f,18.0f,1.3f);}
        g.setFont(8.0f); g.drawText(juce::String(band+1),nx-5.0f,ny-5.0f,10.0f,10.0f,juce::Justification::centred);
    }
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
    if (vuNeedleImage.isValid())
    {
        // The selected compact PNG points up-left and its hub is at the lower-right.
        // Map that exact hub to the VU pivot, then rotate the image around it.
        const float sourcePivotX = static_cast<float>(vuNeedleImage.getWidth()) * 0.965f;
        const float sourcePivotY = static_cast<float>(vuNeedleImage.getHeight()) * 0.970f;
        const float sourceDx = -sourcePivotX;
        const float sourceDy = -sourcePivotY;
        const float sourceAngle = std::atan2(sourceDy, sourceDx);
        const float sourceLength = std::sqrt(sourceDx * sourceDx + sourceDy * sourceDy);
        const float needleScale = (radius - 20.0f) / juce::jmax(1.0f, sourceLength);
        const auto needleTransform = juce::AffineTransform::scale(needleScale)
            .followedBy(juce::AffineTransform::translation(-sourcePivotX * needleScale,
                                                            -sourcePivotY * needleScale))
            .followedBy(juce::AffineTransform::rotation(a - sourceAngle))
            .followedBy(juce::AffineTransform::translation(pivot.x, pivot.y));
        g.drawImageTransformed(vuNeedleImage, needleTransform, false);
    }
    // Draw the centre cap over the PNG so the needle appears mechanically mounted.
    g.setColour(juce::Colour(0xff174c34)); g.fillEllipse(pivot.x-7,pivot.y-7,14,14);
    g.setColour(juce::Colour(0xffb7ff42)); g.drawEllipse(pivot.x-5,pivot.y-5,10,10,1.4f);
    g.setColour(juce::Colour(0xff8ef7b7)); g.setFont(juce::Font(11.0f,juce::Font::bold));
    g.drawText("GAIN REDUCTION  /  dB",vu.getX()+8,vu.getBottom()-23,vu.getWidth()-16,16,juce::Justification::centred);
    g.setColour(juce::Colour(0xff65d99a)); g.setFont(10.0f); g.drawText("LIVE COMPRESSOR ACTIVITY",824,405,222,16,juce::Justification::centred);
}

void MM1AudioProcessorEditor::resized()
{
    const int w = getWidth();
    const int h = getHeight();

    // Lock the editor to the real chassis aspect ratio. All child components
    // use the same scale factor, so image knobs remain circular at every size.
    if (!correctingAspectRatio && std::abs(w * 672 - h * 2048) > 2)
    {
        const int dw = std::abs(w - lastWidth);
        const int dh = std::abs(h - lastHeight);
        const int targetWidth = juce::jlimit(1000, 1800,
            dw >= dh ? w : juce::roundToInt(h * (2048.0 / 672.0)));
        correctingAspectRatio = true;
        setSize(targetWidth, juce::roundToInt(targetWidth * (672.0 / 2048.0)));
        correctingAspectRatio = false;
        return;
    }

    lastWidth = getWidth();
    lastHeight = getHeight();
    if (!restoringStoredSize)
    {
        pendingSizeSave = true;
        lastResizeTime = juce::Time::getMillisecondCounter();
    }

    const float scale = static_cast<float>(getWidth()) / 2048.0f;
    const auto b = [scale](float x, float y, float width, float height)
    {
        return juce::Rectangle<int>(
            juce::roundToInt(x * scale), juce::roundToInt(y * scale),
            juce::jmax(1, juce::roundToInt(width * scale)),
            juce::jmax(1, juce::roundToInt(height * scale)));
    };

    // Numeric value boxes scale with the panel, but never become microscopic.
    const int valueWidth = juce::jmax(32, juce::roundToInt(68.0f * scale));
    const int eqValueWidth = juce::jmax(20, juce::roundToInt(45.0f * scale));
    const int valueHeight = juce::jmax(13, juce::roundToInt(18.0f * scale));
    const auto setValueBox = [valueWidth, valueHeight](juce::Slider& slider)
    {
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, valueWidth, valueHeight);
    };
    const auto setEQValueBox = [eqValueWidth, valueHeight](juce::Slider& slider)
    {
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, eqValueWidth, valueHeight);
    };
    setValueBox(eqMixSlider);
    setValueBox(mixingOutputGain);
    setValueBox(masteringOutputGain);
    for (auto& row : eqSliders)
        for (auto& slider : row) setEQValueBox(slider);
    for (auto& slider : compressorSliders) setValueBox(slider);
    for (auto& slider : limiterSliders) setValueBox(slider);
    for (auto& slider : dynamicsSliders) setValueBox(slider);

    titleLabel.setBounds(b(105, 18, 430, 42));
    titleLabel.setFont(juce::Font(juce::FontOptions(22.0f * scale).withStyle("Bold")));
    modeSelector.setBounds(b(1500, 20, 170, 34));
    moduleOrderSelector.setBounds(b(1680, 20, 285, 34));

    // EQ: graph across the upper half, six compact band strips underneath.
    eqEnabledButton.setBounds(b(96, 82, 118, 30));
    eqMixLabel.setBounds(b(225, 82, 76, 30));
    eqMixSlider.setBounds(b(300, 75, 92, 54));
    for (int band = 0; band < MM1AudioEngine::eqBandCount; ++band)
    {
        const auto i = static_cast<size_t>(band);
        const float x = 88.0f + static_cast<float>(band) * 151.0f;
        bandLabels[i].setBounds(b(x, 210, 145, 22));
        eqBandEnabledButtons[i].setBounds(b(x, 232, 48, 22));
        filterSelectors[i].setBounds(b(x + 51, 231, 94, 24));
        // Three square image knobs in one row; no tall rotary-slider bounds.
        eqSliders[i][0].setBounds(b(x, 258, 45, 58));
        eqSliders[i][1].setBounds(b(x + 48, 258, 45, 58));
        eqSliders[i][2].setBounds(b(x + 96, 258, 45, 58));
    }

    // Compressor: analog meter on the left, eight evenly spaced controls right.
    compressorEnabledButton.setBounds(b(1060, 82, 132, 30));
    const float compressorStart = 1350.0f;
    const float compressorStep = 75.0f;
    for (int i = 0; i < 8; ++i)
    {
        const auto k = static_cast<size_t>(i);
        const float x = compressorStart + static_cast<float>(i) * compressorStep;
        compressorLabels[k].setBounds(b(x, 120, 70, 24));
        compressorSliders[k].setBounds(b(x, 146, 70, 160));
    }

    // Limiter: three controls distributed evenly inside its own lower panel.
    limiterEnabledButton.setBounds(b(100, 385, 150, 28));
    for (int i = 0; i < 3; ++i)
    {
        const float x = 105.0f + static_cast<float>(i) * 180.0f;
        limiterLabels[static_cast<size_t>(i)].setBounds(b(x, 425, 150, 22));
        limiterSliders[static_cast<size_t>(i)].setBounds(b(x + 30, 450, 90, 130));
    }

    // Dynamics: four matching controls and compact sync selectors.
    dynamicsEnabledButton.setBounds(b(735, 385, 150, 28));
    dynamicsShapeSelector.setBounds(b(895, 385, 155, 28));
    const float dynamicsX[] = { 735.0f, 910.0f, 1085.0f, 1260.0f };
    for (int i = 0; i < 4; ++i)
    {
        const auto k = static_cast<size_t>(i);
        dynamicsLabels[k].setBounds(b(dynamicsX[i], 425, 150, 22));
        dynamicsSliders[k].setBounds(b(dynamicsX[i] + 30.0f, 450, 90, 112));
    }
    dynamicsSyncButton.setBounds(b(735, 565, 140, 25));
    dynamicsDivisionSelector.setBounds(b(885, 565, 185, 25));

    // Output: two large controls stay completely within the right-hand panel.
    mixingLabel.setBounds(b(1515, 405, 190, 22));
    mixingOutputGain.setBounds(b(1565, 432, 90, 145));
    masteringLabel.setBounds(b(1740, 405, 190, 22));
    masteringOutputGain.setBounds(b(1790, 432, 90, 145));
}
