#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>

class MM1AudioEngine final
{
public:
    enum class Mode { mixing, mastering };
    enum class EQFilterType { bell = 0, lowShelf, highShelf, lowCut, highCut, notch };
    static constexpr int eqBandCount = 6;

    struct EQBand
    {
        float frequency = 1000.0f;
        float gainDb = 0.0f;
        float q = 1.0f;
        EQFilterType type = EQFilterType::bell;
        bool enabled = true;
    };
    using EQSettings = std::array<EQBand, eqBandCount>;
    enum class ModuleOrder { eqThenCompressor = 0, compressorThenEq = 1 };

    struct CompressorSettings
    {
        float thresholdDb = -18.0f;
        float ratio = 3.0f;
        float attackMs = 10.0f;
        float releaseMs = 100.0f;
        float kneeDb = 6.0f;
        float makeupDb = 0.0f;
        float mix = 100.0f;
        float detectorHighPassHz = 20.0f;
        bool enabled = false;
    };

    static float getBandMagnitudeDb(double sampleRate, float frequency, const EQBand& band) noexcept;

    void prepare(double sampleRate, int maximumBlockSize, int channels);
    void release() noexcept;
    void reset() noexcept;
    void process(juce::AudioBuffer<float>& buffer, Mode mode,
                 float mixingOutputDb, float masteringOutputDb,
                 bool eqEnabled, float eqMix, const EQSettings& eqSettings,
                 const CompressorSettings& compressor, ModuleOrder order) noexcept;
    void processEQ(juce::AudioBuffer<float>& buffer, Mode mode, bool enabled,
                   float mix, const EQSettings& settings) noexcept;
    void processCompressor(juce::AudioBuffer<float>& buffer, Mode mode,
                           const CompressorSettings& compressor) noexcept;
    void applyOutputGain(juce::AudioBuffer<float>& buffer, Mode mode,
                         float mixingOutputDb, float masteringOutputDb) noexcept;
    float getCompressorGainReductionDb(Mode mode) const noexcept;

private:
    struct Biquad
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;
        void setFilter(float sampleRate, float frequency, float gainDb, float q, EQFilterType type) noexcept;
        float magnitudeDb(float sampleRate, float frequency) const noexcept;
        float process(float input) noexcept;
        void reset() noexcept { z1 = z2 = 0.0f; }
    };

    struct Chain
    {
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outputGain;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> eqMix;
        std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, eqBandCount> frequency;
        std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, eqBandCount> gainDb;
        std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, eqBandCount> q;
        std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, eqBandCount> bandEnabled;
        std::array<std::array<Biquad, 2>, eqBandCount> filters {};
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> compThreshold, compRatio;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> compAttack, compRelease;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> compKnee, compMakeup, compMix, compDetectorHpf;
        juce::AudioBuffer<float> dryBuffer, compressorDryBuffer;
        float compressorEnvelopeDb = -120.0f;
        std::array<float, 2> detectorPreviousInput {};
        std::array<float, 2> detectorPreviousOutput {};
        std::atomic<float> gainReductionMeterDb { 0.0f };
        int maximumBlockSize = 0;
        int channels = 0;

        void prepare(double sampleRate, int maxBlock, int numChannels, const EQSettings& defaults);
        void process(juce::AudioBuffer<float>& buffer, float outputDb, bool enabled,
                     float mix, const EQSettings& settings, const CompressorSettings& compressor,
                     ModuleOrder order, double sampleRate) noexcept;
        void processEq(juce::AudioBuffer<float>& buffer, bool enabled, float mix,
                       const EQSettings& settings, double sampleRate) noexcept;
        void processCompressor(juce::AudioBuffer<float>& buffer, const CompressorSettings& settings,
                               double sampleRate) noexcept;
        void reset() noexcept;
    };

    Chain mixingChain, masteringChain;
    double currentSampleRate = 44100.0;
    int preparedChannels = 0;
    bool isPrepared = false;
};
