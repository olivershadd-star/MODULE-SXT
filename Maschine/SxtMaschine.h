#pragma once
// MODULE-SXT pour la Maschine+ : le moteur de la version Windows, joue par les pads et regle par 120 potards.
// Le sequenceur, les pistes et le bounce restent a la Maschine, qui les a deja.
#include "KnobBoard.h"
#include "SxtEngine.h"

namespace sxt {

class Maschine final : public board::Processor {
public:
    Maschine();
    void prepareToPlay(double rate, int block) override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    Engine& motor() { return engine; }

private:
    using Find = std::function<Parameter*()>;
    SurgeSceneStorage& scene() { return engine.patch().scene[part]; }
    float read(Parameter*) const;
    void write(Parameter*, float);
    juce::String show(Parameter*, float);
    void pot(const char* id, const char* name, Find, bool role = false);
    void choice(const char* id, const char* name, Find, std::vector<int> offered);
    void level(const char* id, const char* name, Find amount, Find mute);
    void addSounds();
    void addMacros();
    void addOscillators();
    void addMixer();
    void addFilters();
    void addEnvelopes();
    void addMovers();
    void addEffects();
    Parameter* target();
    float route();
    void setRoute(float depth);

    Engine engine;
    std::atomic<int> part{0}, mover{0}, aim{0}, slot{0};
    int seenLoads = -1;
};

} // namespace sxt
