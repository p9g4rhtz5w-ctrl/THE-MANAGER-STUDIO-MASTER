#pragma once
#include "PluginProcessor.h"

class View : public juce::Component, private juce::Timer {
public:
    explicit View(Processor&);
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void choose(bool save);
    void write(const juce::File&);
    void refreshList();
    static juce::File folder();
    Processor& proc;
    juce::ComboBox list;
    juce::TextButton prev{"<"}, next{">"}, save{"Guardar"}, saveAs{"Guardar como"}, del{"Eliminar"},
        restore{"Restaurar"}, reset{"Reiniciar"}, ms{"L/R"};
    juce::Array<juce::File> user;
    std::unique_ptr<juce::FileChooser> chooser;
    static constexpr int N=4096;
    juce::dsp::FFT fft{12};
    juce::dsp::WindowingFunction<float> window{N,juce::dsp::WindowingFunction<float>::hann,false};
    std::array<float,N> a{}, b{};
    std::array<float,2*N> fa{}, fb{};
    std::array<float,N/2> specA{}, specB{};
    std::array<float,4> bands{-60,-60,-60,-60};
    std::array<float,300> history{};
    int write_=0;
};

class Editor : public juce::AudioProcessorEditor {
public:
    explicit Editor(Processor&);
    void resized() override;
private:
    View view;
};
