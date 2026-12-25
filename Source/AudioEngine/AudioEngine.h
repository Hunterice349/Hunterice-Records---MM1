#pragma once

#include <JuceHeader.h>

// The engine owns two independent processing paths. DSP modules can be
// inserted into either path without coupling the processor to their internals.
class MM1AudioEngine final
{
public:
    enum class Mode { mixing, mastering };

    void prepare(double sampleRate, int maximumBlockSize, int channels);
    void release() noexcept;
    void reset() noexcept;

    void process(juce::AudioBuffer<float>& buffer,
                 Mode mode,
                 float mixingOutputDb,
                 float masteringOutputDb) noexcept;

private:
    struct Chain
    {
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outputGain;

        void prepare(double sampleRate) noexcept;
        void process(juce::AudioBuffer<float>& buffer, float outputDb) noexcept;
        void reset() noexcept;
    };

    Chain mixingChain;
    Chain masteringChain;
    double currentSampleRate = 44100.0;
    int preparedChannels = 0;
    bool isPrepared = false;
};
