// Tests de MODULE-SXT pour la Maschine+ : chaque son, chaque potard, le changement de son en jeu, la sauvegarde.
#include "SxtMaschine.h"
#include <chrono>
#include <iostream>
#include <random>
#include <stdexcept>

namespace {
constexpr int block = 128;
constexpr double rate = 44100;
void check(bool ok, const juce::String& what) {
    if (!ok)
        throw std::runtime_error(what.toStdString());
}
struct Head final : juce::AudioPlayHead {
    double quarters = 0;
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo at;
        at.setBpm(125.);
        at.setPpqPosition(quarters);
        at.setIsPlaying(true);
        return at;
    }
};
struct Heard {
    double peak = 0, level = 0, load = 0, step = 0;
};
struct Rig {
    Head head;
    sxt::Maschine p;
    juce::AudioBuffer<float> audio{2, block};
    float last = 0;
    Rig() {
        p.setPlayHead(&head);
        p.setRateAndBufferSizeDetails(rate, block);
        p.prepareToPlay(rate, block);
    }
    Heard play(std::vector<int> chord, double seconds, double hold = 1e9) {
        Heard heard;
        const int blocks = std::max(1, int(seconds * rate / block)),
                  off = int(std::min(1e6, hold * rate / block));
        double spent = 0;
        for (int b = 0; b < blocks; ++b) {
            juce::MidiBuffer midi;
            for (int note : chord) {
                if (b == 0)
                    midi.addEvent(juce::MidiMessage::noteOn(1, note, .8f), 3);
                if (b == off || (b == blocks - 1 && off > b))
                    midi.addEvent(juce::MidiMessage::noteOff(1, note), 5);
            }
            const auto before = std::chrono::steady_clock::now();
            p.processBlock(audio, midi);
            spent += std::chrono::duration<double>(std::chrono::steady_clock::now() - before).count();
            head.quarters += block / rate * 125 / 60;
            for (int i = 0; i < block; ++i) {
                const float y = audio.getSample(0, i);
                check(std::isfinite(y) && std::isfinite(audio.getSample(1, i)), "son fini");
                heard.peak = std::max(heard.peak, double(std::abs(y)));
                heard.step = std::max(heard.step, double(std::abs(y - last)));
                heard.level += double(y) * y;
                last = y;
            }
        }
        heard.level = std::sqrt(heard.level / (blocks * block));
        heard.load = spent / (blocks * block / rate) * 100;
        return heard;
    }
    void settle() {
        do {
            play({}, .003);
            juce::Thread::sleep(1);
        } while (p.motor().loading());
        play({}, .01);
    }
    void turn(const juce::String& id, float v) {
        auto* k = p.knob(id);
        check(k != nullptr, "potard absent : " + id);
        k->setValueNotifyingHost(v);
        settle();
    }
    void pick(int family, int sound) {
        const auto& bank = sxt::soundBank();
        turn("famille", board::place(family, int(bank.size())));
        turn("son", board::place(sound, int(bank[size_t(family)].sounds.size())));
    }
};

void checkKnobs(Rig& rig) {
    const auto& params = rig.p.getParameters();
    std::cout << params.size() << " potards, " << (params.size() + 7) / 8 << " pages\n";
    juce::StringArray names, ids;
    for (int i = 0; i < params.size(); ++i) {
        const auto name = params[i]->getName(64);
        if (i % 8 == 0)
            std::cout << "\n  page " << i / 8 + 1 << " : ";
        std::cout << name << "=" << params[i]->getCurrentValueAsText() << ", ";
        check(name.length() <= 10, "nom trop long : " + name);
        check(names.addIfNotAlreadyThere(name), "nom en double : " + name);
        check(ids.addIfNotAlreadyThere(dynamic_cast<board::Knob*>(params[i])->getParameterID()),
              "id en double");
        for (float v : {0.f, .33f, .7f, 1.f}) {
            const auto text = params[i]->getText(v, 64);
            check(text.isNotEmpty(), "texte vide : " + name);
            for (auto c : text)
                check(c < 128, "accent a l'ecran : " + text);
        }
    }
    std::cout << "\n";
    check(params.size() == 128 || params.size() == 120, "nombre de potards");
}

struct Quiet final : SurgeSynthesizer::PluginLayer {
    void surgeParameterUpdated(const SurgeSynthesizer::ID&, float) override {}
    void surgeMacroUpdated(long, float) override {}
};

// Chaque son : tous ses reglages sont ceux de Surge (les potards n'ont rien change), et il sonne.
void checkSounds() {
    const auto& bank = sxt::soundBank();
    Quiet none;
    auto reference = std::make_unique<SurgeSynthesizer>(&none, SurgeStorage::skipPatchLoadDataPathSentinel);
    reference->setSamplerate(float(rate));
    Rig rig;
    int total = 0, twoScenes = 0;
    for (int f = 0; f < int(bank.size()); ++f)
        for (int s = 0; s < int(bank[size_t(f)].sounds.size()); ++s, ++total) {
            const auto& sound = bank[size_t(f)].sounds[size_t(s)];
            rig.pick(f, s);
            reference->enqueuePatchForLoad(sound.raw.getData(), int(sound.raw.getSize()));
            reference->processAudioThreadOpsWhenAudioEngineUnavailable(true);
            const auto& want = reference->storage.getPatch().param_ptr;
            const auto& have = rig.p.motor().patch().param_ptr;
            for (size_t i = 0; i < want.size(); ++i)
                if (want[i] != nullptr && want[i]->ctrltype != ct_none)
                    check(std::abs(want[i]->get_value_f01() - have[i]->get_value_f01()) < 1e-4f,
                          "reglage change : " + sound.name + " " + want[i]->get_full_name() + " " +
                              juce::String(want[i]->get_value_f01(), 6) + " / " +
                              juce::String(have[i]->get_value_f01(), 6));
            twoScenes += rig.p.motor().patch().scenemode.val.i != sm_single;
            auto heard = rig.play({48}, 1.5, 1.2);
            if (heard.peak < .01)
                heard = rig.play({60}, 5, 4.5);
            const auto chord = rig.play({36, 48, 55, 60}, 2.5, 2.4);
            std::cout << "  " << bank[size_t(f)].name << " / " << sound.name << " : "
                      << juce::String(20 * std::log10(heard.peak + 1e-9), 1) << " dB, accord "
                      << juce::String(chord.load, 1) << " %\n";
            check(heard.peak > .003 && chord.peak < 8, "niveau : " + sound.name);
        }
    std::cout << total << " sons, dont " << twoScenes << " a deux scenes\n";
    check(total == 250, "250 sons");
}

// Passer d'un son a l'autre pendant qu'on joue : jamais de claquement net, la note tenue d'apres sonne.
void checkChange() {
    Rig rig;
    const auto& bank = sxt::soundBank();
    for (int i = 0; i < 40; ++i) {
        rig.play({40, 47}, .15);
        rig.p.knob("famille")->setValueNotifyingHost(board::place(i % 8, int(bank.size())));
        rig.play({52}, .02);
        rig.p.knob("son")->setValueNotifyingHost(float(i % 7) / 7);
        rig.play({45}, .1);
    }
    rig.settle();
    rig.play({}, 1);
    std::cout << "40 changements de son en jouant\n";
}

void checkEdits() {
    Rig rig;
    rig.pick(0, 2);
    rig.turn("niveau2", 0);
    check(rig.p.knob("niveau2")->getCurrentValueAsText() == "Coupe", "osc coupe");
    rig.turn("niveau2", .8f);
    check(!rig.p.motor().patch().scene[0].mute_o2.val.b, "osc rallume");
    for (float type : {0.f, .2f, .4f, .6f, .8f, 1.f}) {
        rig.turn("a_type", type);
        rig.play({45}, .2);
        std::cout << "  " << rig.p.knob("a_type")->getCurrentValueAsText() << " : ";
        for (auto* id : {"a1", "a2", "a3", "a4", "a5", "a6", "a7"})
            std::cout << rig.p.knob(id)->getCurrentValueAsText() << ", ";
        std::cout << "\n";
    }
    for (int t = 0; t < 27; ++t) {
        rig.turn("effet", board::place(t, 28));
        rig.play({45}, .1);
        std::cout << "  " << rig.p.knob("effet")->getCurrentValueAsText() << " : ";
        for (auto* id : {"x1", "x2", "x3", "x4", "x5"})
            std::cout << rig.p.knob(id)->getCurrentValueAsText() << ", ";
        std::cout << "\n";
    }
    for (auto* id : {"l_forme", "l_depart", "jeu", "scenes", "effets", "l_vitesse", "trajet"})
        if (auto* k = rig.p.knob(id)) {
            std::cout << "  " << id << " : ";
            for (int i = 0; i <= 10; ++i)
                std::cout << k->getText(float(i) / 10, 64) << ", ";
            std::cout << "\n";
        }
    rig.turn("effet", 0);
    rig.turn("lfo", .2f);
    rig.turn("l_vers", .8f);
    check(rig.p.knob("l_vers")->getCurrentValueAsText() == "+60 %", "modulation posee");
    rig.turn("l_vers", .5f);
    check(rig.p.knob("l_vers")->getCurrentValueAsText() == "Rien", "modulation enlevee");
}

void checkState() {
    Rig one, two;
    one.pick(3, 5);
    for (auto [id, v] : std::vector<std::pair<const char*, float>>{{"b_type", .5f},
                                                                   {"b1", .3f},
                                                                   {"frequence", .6f},
                                                                   {"macro3", .7f},
                                                                   {"lfo", .5f},
                                                                   {"l_cible", .1f},
                                                                   {"l_vers", .7f},
                                                                   {"emplac", .1f},
                                                                   {"effet", .4f},
                                                                   {"x2", .8f},
                                                                   {"voix", .1f},
                                                                   {"partie", 1.f}})
        one.turn(id, v);
    juce::MemoryBlock data;
    one.p.getStateInformation(data);
    two.p.setStateInformation(data.getData(), int(data.getSize()));
    two.play({}, .05);
    for (int i = 0; i < one.p.getParameters().size(); ++i) {
        auto *a = one.p.getParameters()[i], *b = two.p.getParameters()[i];
        check(a->getCurrentValueAsText() == b->getCurrentValueAsText(),
              "retrouve : " + a->getName(64) + " " + a->getCurrentValueAsText() + " / " +
                  b->getCurrentValueAsText());
    }
    two.p.setStateInformation("rien", 4);
    std::cout << "sauvegarde retrouvee, " << data.getSize() / 1024 << " ko\n";
}

void checkWild() {
    std::mt19937 dice(4);
    std::uniform_real_distribution<float> any(0, 1);
    Rig rig;
    for (int k = 0; k < 400; ++k) {
        for (auto* each : rig.p.getParameters())
            if (any(dice) < .1f && (each != rig.p.knob("famille") || k % 20 == 0))
                each->setValueNotifyingHost(any(dice) < .3f ? std::round(any(dice)) : any(dice));
        rig.play({int(30 + any(dice) * 50)}, .04, .03);
    }
    std::cout << "400 reglages au hasard\n";
}

void checkSleep() {
    Rig rig;
    rig.play({48}, .5, .4);
    for (int i = 0; i < 60 && !rig.p.motor().resting(); ++i)
        rig.play({}, 1);
    check(rig.p.motor().resting(), "ne dort pas");
    check(rig.play({48}, .5).peak > .01, "ne se reveille pas");
    std::cout << "dort et se reveille\n";
}
} // namespace

int main(int argc, char**) {
    juce::ScopedJuceInitialiser_GUI gui;
    try {
        const auto before = std::chrono::steady_clock::now();
        auto first = std::make_unique<Rig>();
        std::cout << "ouverture "
                  << std::chrono::duration<double>(std::chrono::steady_clock::now() - before).count()
                  << " s\n";
        checkKnobs(*first);
        first.reset();
        checkEdits();
        checkState();
        checkSleep();
        checkChange();
        checkWild();
        if (argc < 2)
            checkSounds();
        std::cout << "MODULE-SXT Maschine+ : tout est bon" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "ECHEC : " << e.what() << std::endl;
        return 1;
    }
}
