#pragma once
// Le moteur Surge XT, les 250 sons choisis, et le changement de son sans coupure brutale.
// GPL-3.0-or-later, comme MODULE-SXT et Surge XT.
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>
#include "SurgeSynthesizer.h"

namespace sxt {

struct Sound {
    juce::String name;
    juce::MemoryBlock raw; // le son, tel que Surge le lit
};
struct Family {
    juce::String name;
    std::vector<Sound> sounds;
};
// Lus une seule fois, puis partages par tous les MODULE-SXT d'un projet.
const std::vector<Family>& soundBank();

struct Transport {
    double tempo = 120, quarters = 0;
    bool playing = false;
};

class Engine final : public SurgeSynthesizer::PluginLayer, private juce::Thread {
public:
    Engine();
    ~Engine() override;
    void prepare(double rate);
    // Le son demande est charge a part, pendant que l'audio rend du silence ; les notes sont gardees.
    void request(int family, int sound);
    void load(const juce::MemoryBlock& raw, int family, int sound); // rechargement d'un projet, tout de suite
    juce::MemoryBlock save();
    // turnKnobs tourne quand le moteur est libre : c'est le seul moment ou les potards le touchent.
    void process(juce::AudioBuffer<float>&, juce::MidiBuffer&, const Transport&,
                 std::function<void()> turnKnobs);

    SurgeSynthesizer& synth() { return *surge; }
    SurgePatch& patch() { return surge->storage.getPatch(); }
    int family() const { return wanted.load() / 1000; }
    int sound() const { return wanted.load() % 1000; }
    bool loading() const { return waiting || wanted != loaded; }
    bool resting() const { return asleep; }
    int loads() const { return loadCount; }
    juce::CriticalSection& reading() { return loadLock; }

    void surgeParameterUpdated(const SurgeSynthesizer::ID&, float) override {}
    void surgeMacroUpdated(long, float) override {}

private:
    void run() override;
    void install(const juce::MemoryBlock& raw);
    void play(const juce::MidiMessage&);
    void render(float* left, float* right, int count, const juce::MidiBuffer&);
    void keep(juce::MidiBuffer&, juce::AudioBuffer<float>&);

    std::unique_ptr<SurgeSynthesizer> surge;
    juce::CriticalSection engineLock,
        loadLock; // l'audio n'attend jamais : il essaie le premier, ignore le second
    juce::WaitableEvent wake;
    std::atomic<int> wanted{0}, loaded{-1}, loadCount{0};
    std::atomic<bool> waiting{false};
    juce::MidiBuffer kept;
    double rate = 48000;
    int place = 0, silent = 0;
    bool asleep = false;
};

} // namespace sxt
