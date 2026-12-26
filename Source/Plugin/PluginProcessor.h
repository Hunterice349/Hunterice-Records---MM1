#pragma once
#include <JuceHeader.h>
#include <cstdint>
#include <vector>
#include "../AudioEngine/AudioEngine.h"

class MM1AudioProcessor final : public juce::AudioProcessor
{
public:
    MM1AudioProcessor();
    ~MM1AudioProcessor() override = default;
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& destinationData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState parameters;
    float getCompressorGainReductionDb() const noexcept
    {
        const auto* mode = parameters.getRawParameterValue(modeParameterId);
        const auto selected = mode != nullptr && mode->load() >= 0.5f ? MM1AudioEngine::Mode::mastering : MM1AudioEngine::Mode::mixing;
        return audioEngine.getCompressorGainReductionDb(selected);
    }
    static constexpr const char* modeParameterId = "global.mode";
    static constexpr const char* mixingGainParameterId = "mix.output.gain";
    static constexpr const char* masteringGainParameterId = "master.output.gain";
    static constexpr const char* eqEnabledParameterId = "eq.enabled";
    static constexpr const char* eqMixParameterId = "eq.mix";
    static juce::String eqFrequencyId(int band) { return "eq.band." + juce::String(band + 1) + ".freq"; }
    static juce::String eqGainId(int band) { return "eq.band." + juce::String(band + 1) + ".gain"; }
    static juce::String eqQId(int band) { return "eq.band." + juce::String(band + 1) + ".q"; }
    static juce::String eqTypeId(int band) { return "eq.band." + juce::String(band + 1) + ".type"; }
    static juce::String eqBandEnabledId(int band) { return "eq.band." + juce::String(band + 1) + ".enabled"; }
    static juce::String chainEQId(int mode, const juce::String& base) { return (mode == 0 ? "mix." : "master.") + base; }
    static juce::String chainModuleId(int mode, const juce::String& base) { return (mode == 0 ? "mix." : "master.") + base; }
    static constexpr const char* compressorEnabledId = "comp.enabled";
    static constexpr const char* compressorThresholdId = "comp.threshold";
    static constexpr const char* compressorRatioId = "comp.ratio";
    static constexpr const char* compressorAttackId = "comp.attack";
    static constexpr const char* compressorReleaseId = "comp.release";
    static constexpr const char* compressorKneeId = "comp.knee";
    static constexpr const char* compressorMakeupId = "comp.makeup";
    static constexpr const char* compressorMixId = "comp.mix";
    static constexpr const char* compressorDetectorHpfId = "comp.detectorHpf";
    static constexpr const char* moduleOrderId = "global.moduleOrder";
    static constexpr const char* limiterEnabledId = "limiter.enabled";
    static constexpr const char* limiterCeilingId = "limiter.ceiling";
    static constexpr const char* limiterReleaseId = "limiter.release";
    static constexpr const char* limiterMixId = "limiter.mix";
    static constexpr const char* dynamicsEnabledId = "dynamics.enabled";
    static constexpr const char* dynamicsRateId = "dynamics.rate";
    static constexpr const char* dynamicsDepthId = "dynamics.depth";
    static constexpr const char* dynamicsPanId = "dynamics.pan";
    static constexpr const char* dynamicsShapeId = "dynamics.shape";
    static constexpr const char* dynamicsSyncId = "dynamics.sync";
    static constexpr const char* dynamicsDivisionId = "dynamics.division";
    static constexpr const char* dynamicsPhaseOffsetId = "dynamics.phaseOffset";
    double dynamicsPhase = 0.0;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> dynamicsDepthSmoother, dynamicsPanSmoother, dynamicsPhaseOffsetSmoother, dynamicsEnableSmoother;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    MM1AudioEngine audioEngine;
    int maximumBlockSize = 512;
    float limiterEnvelopeGain = 1.0f;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> limiterMixSmoother;
    juce::AudioBuffer<float> limiterDelayBuffer;
    std::vector<float> limiterPeakDequeValues;
    std::vector<std::uint64_t> limiterPeakDequeIndices;
    int limiterPeakDequeHead = 0;
    int limiterPeakDequeCount = 0;
    std::uint64_t limiterSamplesProcessed = 0;
    int limiterLookaheadSamples = 0;
    int limiterDelayWritePosition = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MM1AudioProcessor)
};
