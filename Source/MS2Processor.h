#pragma once
/*
 * MODULE-SXT (ANKS Labs) : le plugin. Le son est produit par le moteur de Surge XT (2 scènes, 3 oscillateurs, filtres,
 * waveshaper, LFO / MSEG, effets), avec une page cockpit, un séquenceur et 250 presets Surge choisis.
 * GPL-3.0-or-later. Moteur : Surge XT (https://github.com/surge-synthesizer/surge), GPL-3.0.
 */
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "SurgeSynthesizer.h"
#include "MS2Sequencer.h"
#include "MS2Loops.h"
#include "MS2Macros.h"
#include "../third_party/kinetakt/KinetaktCodec.h"
#include <map>
#include <array>

class MS2Processor;

// Un réglage du moteur vu par l'hôte (Ableton) : automatisable, nom et valeur affichés par Surge
struct MS2HostParam : public juce::RangedAudioParameter
{
    MS2HostParam (MS2Processor& p, Parameter* sp);
    juce::String getName (int n) const override;
    float getValue() const override;
    void setValue (float v) override;
    float getDefaultValue() const override;
    juce::String getText (float v, int) const override;
    float getValueForText (const juce::String& t) const override;
    juce::String getCurrentValueAsText() const override;
    const juce::NormalisableRange<float>& getNormalisableRange() const override { return range; }
    bool isMetaParameter() const override { return true; }

    MS2Processor& proc;
    Parameter* p;
    juce::NormalisableRange<float> range { 0.0f, 1.0f };
};

struct MS2MacroParam : public juce::RangedAudioParameter
{
    MS2MacroParam (MS2Processor& p, int index);
    float getValue() const override;
    void setValue (float v) override;
    float getDefaultValue() const override { return 0.0f; }
    juce::String getText (float v, int) const override { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }
    float getValueForText (const juce::String& t) const override { return juce::jlimit (0.0f, 1.0f, t.getFloatValue() / 100.0f); }
    const juce::NormalisableRange<float>& getNormalisableRange() const override { return range; }
    MS2Processor& proc;
    int index;
    std::atomic<float> manual { 0.0f };          // position du potard ; la sortie de la macro (mode, min / max) va au moteur
    juce::NormalisableRange<float> range { 0.0f, 1.0f };
};

class MS2Processor : public juce::AudioProcessor, public SurgeSynthesizer::PluginLayer, private juce::Timer
{
public:
    MS2Processor();
    ~MS2Processor() override;

    // --- AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "MODULE-SXT"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return getPresetDisplayName(); }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- Surge -> hôte
    void surgeParameterUpdated (const SurgeSynthesizer::ID&, float) override;
    void surgeMacroUpdated (long, float) override;

    // --- Le moteur
    std::unique_ptr<SurgeSynthesizer> surge;
    SurgePatch& patch() { return surge->storage.getPatch(); }
    SurgeSceneStorage& scene (int s = 0) { return patch().scene[s]; }

    // Réglage par l'interface : valeur 0..1, l'hôte est prévenu (automation)
    void setParam01 (Parameter* p, float v01);
    float getParam01 (Parameter* p) const;
    void beginGesture (Parameter* p);
    void endGesture (Parameter* p);
    void setOscType (int scene, int osc, int type);            // change le type d'un oscillateur (appliqué au prochain bloc)
    void setFxType (int slot, int type);

    // --- Presets
    static int getNumFactoryPresets();
    static juce::String getFactoryPresetName (int i);
    static juce::String getFactoryPresetCategory (int i);
    void loadFactoryPreset (int i);
    int getFactoryIndex() const noexcept { return factoryIndex.load(); }
    juce::String getPresetDisplayName() const { const juce::ScopedLock sl (nameLock); return presetName; }
    static juce::File getPresetDirectory();
    juce::StringArray getPresetNames() const;
    bool savePreset (const juce::String& name);
    bool loadPreset (const juce::String& name);
    void mutate (float amount);                                   // VARIER

    // Bibliothèque de presets Surge XT (dossier « Presets Surge » livré avec MS2) : famille > auteur > nom
    struct LibraryEntry { juce::String family, author, name, path; };
    static const std::vector<LibraryEntry>& library();
    static juce::String librarySource();                         // d'où viennent les sons (pour l'outil de test)
    void loadLibraryPreset (int i);
    int getNumAllPresets() const { return getNumFactoryPresets() + (int) library().size(); }
    void loadAnyPreset (int globalIndex);                         // 0..usine-1 : sons MS2 ; ensuite : bibliothèque Surge

    // --- Séquenceur MS2, clavier à l'écran, contrôleur
    MS2Sequencer seq;              // transport (PLAY / tempo) et anciens motifs (repris par Kinétakt)

    // --- Kinétakt (séquenceur repris de MODULAR) : pistes 1 à 8 = boucles, piste 16 = synthé
    lab::Engine kinetakt;                                        // l'édition (thread de l'interface)
    std::atomic<int> kinetaktLiveTrack { 15 }, kinetaktSummaryPage { 0 };
    std::atomic<bool> kinetaktLiveRecord { false }, kinetaktPadMode { false }, kinetaktRecordChanged { false };
    std::array<std::atomic<int>, 16> kinetaktHeads {};
    std::atomic<int> kinetaktSequence { 0 }, kinetaktSongPosition { -1 };
    std::atomic<float> transportBeat { -1.0f };                  // position de lecture en temps (-1 à l'arrêt)
    bool sequenceController (unsigned& packed);
    void serviceSequence();
    std::array<bool, 64> synthStepsOn() const;
    void synthStripToggle (int step);                            // le bandeau du bas : piste synthé
    void synthStripNote (int step, int note, int velocity);

    // --- les 8 macros (MODULAR) : manuel / geste REC / LFO / dessin, Min / Max, MIDI appris
    struct MacroInfo { anks::performance::Macro settings; float manual = 0, output = 0; };
    MacroInfo macroInfo (int i) const;
    void setMacro (int i, const anks::performance::Macro& m);
    void recordMacro (int i);
    void clearMacro (int i);
    void learnMacro (int i) { midiLearn.store (midiLearn.load() == i ? -1 : i); }
    int learningMacro() const { return midiLearn.load(); }
    void setMacroDrawing (int i, const anks::performance::Drawing& d, bool activate);
    void activateDrawing (int i, bool on);
    juce::String macroTargetsText (int i) const;                // réglages modulés par la macro
    juce::String macroName (int i) const;
    void resetMacroDrivers();
    juce::MidiKeyboardState keyboardState;
    std::atomic<int> navAction { 0 };                            // 1 preset -, 2 preset +, 3 variation douce, 4 forte
    std::atomic<int> uiRevision { 0 };                           // incrémenté quand le son change (l'interface se relit)

    double getHostBpm() const noexcept { return hostBpm.load(); }
    juce::RangedAudioParameter* macroParam (int i) const { return juce::isPositiveAndBelow (i, (int) macros.size()) ? macros[(size_t) i] : nullptr; }

    // Verrou du moteur : pris par l'audio à chaque bloc (sans attendre) et par l'interface pour un changement de son
    juce::CriticalSection engineLock;

    // 8 pistes d'accompagnement + bounce du synthé (comme MODULAR)
    MS2Loops loops;
    std::atomic<bool> synthCut { false };                         // COUPER SYNTHÉ : on n'entend que les pistes
    std::atomic<int> tracksRevision { 0 };
    juce::AudioFormatManager formats;
    bool loadTrackFile (int i, const juce::File& f, bool estimateBars = true);
    void clearTrack (int i);
    juce::String armBounce (int bars);                            // second appel = annuler
    juce::String pollBounce();                                    // à appeler par l'interface : finit un bounce prêt
    static juce::File getBounceDirectory();

    // Oscilloscope et niveau de sortie (lus par l'interface)
    static constexpr int scopeSize = 4096;
    std::array<float, scopeSize> scope {};
    std::atomic<int> scopePos { 0 };
    std::atomic<float> outPeak { 0.0f };

private:
    void timerCallback() override;
    void initKinetakt();
    void convertOldSequence();
    void kinetaktCommand (int action, int track, double v);
    void kinetaktFeedback (lab::Snapshot& s);
    void queueSequenceLive (int action, int track, double v);
    void configureSequenceLoops (int pattern);
    void applySequenceEvent (const anks::kinetakt::Event& e, juce::MidiBuffer& out);
    bool routeSequenceMidi (const juce::MidiMessage& m, int offset);
    void recordSequenceMidi (const juce::MidiMessage& m);
    void processMacros (const juce::MidiBuffer& midi, bool play, double beat, int frames);
    juce::ValueTree saveKinetakt();
    bool readKinetakt (const juce::ValueTree& tree, anks::kinetakt::Project& p);
    juce::ValueTree saveMacros() const;
    void loadMacros (const juce::ValueTree& t);

    anks::kinetakt::Exchange kinetaktExchange;
    anks::kinetakt::Player kinetaktPlayer;
    const anks::kinetakt::Project* kinetaktAudio = nullptr;
    std::atomic<bool> kinetaktFinished { false };
    std::atomic<juce::uint64> kinetaktSelectionSeen { 0 };
    std::array<double, 8> kinetaktMacros {};
    struct LiveEvent { int sequence = 0, step = 0; anks::kinetakt::Event event; };
    std::array<LiveEvent, 256> kinetaktLive {}, kinetaktRecorded {};
    std::array<unsigned, 256> kinetaktControllers {};
    std::atomic<unsigned> liveWrite { 0 }, liveRead { 0 }, recordWrite { 0 }, recordRead { 0 }, controllerWrite { 0 }, controllerRead { 0 };
    std::array<anks::kinetakt::Event, 4096> kinetaktEvents {};
    std::array<bool, 128> seqHeld {};
    double kinetaktMidiBeat = 0.0;
    std::array<const float*, 8> waveformSource {};
    juce::MidiBuffer seqMidi, workMidi;

    std::array<anks::performance::Macro, 8> macroDrivers {};
    mutable juce::SpinLock macroLock;
    std::array<std::atomic<float>, 8> macroOut {}, midiValues {};
    std::array<std::atomic<int>, 8> midiVersion {}, midiApplied {};
    std::atomic<int> midiLearn { -1 };
    double controlSeconds = 0.0;
    friend struct MS2HostParam;
    friend struct MS2MacroParam;

    juce::MemoryBlock buildFactoryPreset (int index);
    void loadRawAsync (const juce::MemoryBlock& raw);
    void setParam01Raw (Parameter* p, float v01);
    juce::MidiBuffer pendingMidi;            // chargement d'un état Surge, sûr pendant la lecture
    juce::MemoryBlock makeState (bool full);                    // full : avec le motif du séquenceur et les pistes (projet)
    bool applyState (const void* data, int size, bool keepName, bool full);
    float synthGain = 1.0f;
    void setPresetName (const juce::String& n, int idx)
    {
        { const juce::ScopedLock sl (nameLock); presetName = n; }
        factoryIndex = idx;
        ++uiRevision;
    }

    std::map<long, MS2HostParam*> paramsById;                     // id côté moteur -> réglage hôte
    std::vector<MS2MacroParam*> macros;
    juce::MemoryBlock initRaw;                                     // état « vierge » du moteur (base de tous les presets)
    std::vector<juce::MemoryBlock> factoryCache;
    std::atomic<int> factoryIndex { 0 };
    juce::String presetName { "Init" };
    juce::CriticalSection nameLock;
    int blockPos = 0;
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<bool> inUiGesture { false };
};
