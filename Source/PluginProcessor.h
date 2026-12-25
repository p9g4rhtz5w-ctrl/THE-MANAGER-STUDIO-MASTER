#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Dsp.h"

struct Preset { const char* name; float target, tol, tp, low, mid, high, air; };
// Puntos de partida orientativos (no son normas): ajustar de oído.
inline const Preset factory[] = {
    {"Mastering / Streaming Standard",-14,1,-1,-4,-4,-11,-15}, {"Mastering / Streaming Loud",-9,1,-1,-4,-4,-11,-15},
    {"Mastering / Suave",-16,1.5f,-1.5f,-4,-4,-12,-17}, {"Mastering / Dinámico",-14,2,-1,-4,-4,-11,-15},
    {"Mastering / Comercial",-8,1,-0.8f,-3.5f,-4,-11,-14}, {"Género / Champeta",-9,1,-1,-3.5f,-4,-10,-15},
    {"Género / Afrobeat",-9,1,-1,-3,-4.5f,-11,-15}, {"Género / Dancehall",-9,1,-1,-2.5f,-5,-11,-16},
    {"Género / Reggaetón",-8,1,-1,-2.5f,-5,-11,-15}, {"Género / R&B",-11,1,-1,-3,-4,-12,-17},
    {"Género / Pop",-10,1,-1,-4.5f,-3.5f,-10,-14}, {"Género / Hip Hop",-9,1,-1,-2.5f,-5,-12,-16},
    {"Género / Electrónica",-8,1,-1,-3,-5,-10,-13}, {"Monitoreo / Minimal",-14,2,-1,-4,-4,-11,-15},
    {"Monitoreo / Estándar",-14,1,-1,-4,-4,-11,-15}, {"Monitoreo / Precisión",-14,0.5f,-1,-4,-4,-11,-15}};
inline const char* const ids[] = {"target","tol","tp","low","mid","high","air"};

class Processor : public juce::AudioProcessor {
public:
    Processor();
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "THE MANAGER STUDIO MASTER"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    void applyFactory(int index);
    float value(int i) const { return params.getRawParameterValue(ids[i])->load(); }
    juce::AudioProcessorValueTreeState params;
    Meter meter;
    std::atomic<bool> resetRequest{false};
    std::atomic<double> rate{48000};
    static constexpr int fifoSize=1<<15;
    juce::AbstractFifo fifo{fifoSize};
    float left[fifoSize]{}, right[fifoSize]{};
private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
};
