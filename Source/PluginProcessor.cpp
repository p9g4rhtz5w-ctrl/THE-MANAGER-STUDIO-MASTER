#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout Processor::layout() {
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    const float lo[]={-30,0.5f,-6,-30,-30,-30,-30}, hi[]={-5,3,0,0,0,0,0};
    const float def[]={-14,1,-1,-4,-4,-11,-15};
    const char* names[]={"Meta LUFS","Tolerancia","Límite TP","Ref Graves","Ref Medios","Ref Medios altos","Ref Brillo"};
    for (int i=0;i<7;++i)
        l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ids[i],1},
              juce::String::fromUTF8(names[i]), juce::NormalisableRange<float>(lo[i],hi[i],0.1f), def[i]));
    return l;
}
Processor::Processor()
  : AudioProcessor(BusesProperties().withInput("In",juce::AudioChannelSet::stereo(),true)
                                    .withOutput("Out",juce::AudioChannelSet::stereo(),true)),
    params(*this,nullptr,"STATE",layout()) {}
void Processor::prepareToPlay(double fs, int block) { rate=fs; meter.prepare(fs,block); }
bool Processor::isBusesLayoutSupported(const BusesLayout& b) const {
    auto s=b.getMainOutputChannelSet();
    return s==b.getMainInputChannelSet() && (s==juce::AudioChannelSet::mono()||s==juce::AudioChannelSet::stereo());
}
// El audio pasa sin modificarse: es un monitor.
void Processor::processBlock(juce::AudioBuffer<float>& buf, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    if (resetRequest.exchange(false)) meter.reset();
    meter.process(buf);
    const int ch=buf.getNumChannels();
    if (ch==0) return;
    auto w=fifo.write(juce::jmin(buf.getNumSamples(),fifo.getFreeSpace()));
    int i=0;
    w.forEach([&](int k) { left[k]=buf.getSample(0,i); right[k]=buf.getSample(ch>1?1:0,i); ++i; });
}
void Processor::applyFactory(int index) {
    const auto& p=factory[index];
    const float v[]={p.target,p.tol,p.tp,p.low,p.mid,p.high,p.air};
    for (int i=0;i<7;++i)
        if (auto* q=params.getParameter(ids[i])) {
            q->beginChangeGesture(); q->setValueNotifyingHost(q->convertTo0to1(v[i])); q->endChangeGesture();
        }
}
void Processor::getStateInformation(juce::MemoryBlock& d) {
    if (auto xml=params.copyState().createXml()) copyXmlToBinary(*xml,d);
}
void Processor::setStateInformation(const void* d, int n) {
    if (auto xml=getXmlFromBinary(d,n))
        if (xml->hasTagName(params.state.getType())) params.replaceState(juce::ValueTree::fromXml(*xml));
}
juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
