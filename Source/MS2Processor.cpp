/*
 * MS2 (ANKS Labs) : le plugin (moteur Surge XT + oscillateur, séquenceur, presets et page cockpit MS2).
 * GPL-3.0-or-later. Le traitement audio suit celui du plugin Surge XT (SurgeSynthProcessor).
 */
#include "MS2Processor.h"
#include "MS2Editor.h"
#include "MS2Presets.h"
#include "sst/plugininfra/cpufeatures.h"

namespace
{
struct SilentLayer : public SurgeSynthesizer::PluginLayer
{
    void surgeParameterUpdated (const SurgeSynthesizer::ID&, float) override {}
    void surgeMacroUpdated (long, float) override {}
};

juce::MemoryBlock saveRaw (SurgeSynthesizer& s)
{
    void* data = nullptr;
    const auto n = s.saveRaw (&data);
    return juce::MemoryBlock (data, n);
}
} // namespace

//==============================================================================
// Réglages vus par l'hôte
//==============================================================================
MS2HostParam::MS2HostParam (MS2Processor& pr, Parameter* sp)
    : juce::RangedAudioParameter (juce::ParameterID (sp->get_storage_name(), 1), sp->get_full_name()),
      proc (pr), p (sp)
{
}

juce::String MS2HostParam::getName (int n) const { return juce::String (p->get_full_name()).substring (0, n); }
float MS2HostParam::getValue() const { return proc.surge->getParameter01 (proc.surge->idForParameter (p)); }
void MS2HostParam::setValue (float v)
{
    if (v != getValue())
        proc.surge->setParameter01 (proc.surge->idForParameter (p), v, true);
}
float MS2HostParam::getDefaultValue() const { return p->get_default_value_f01(); }
juce::String MS2HostParam::getText (float v, int) const { return p->get_display (true, v); }
juce::String MS2HostParam::getCurrentValueAsText() const { return p->get_display(); }
float MS2HostParam::getValueForText (const juce::String& t) const
{
    pdata onto;
    std::string err;
    if (p->set_value_from_string_onto (t.toStdString(), onto, err))
    {
        if (p->valtype == vt_float) return p->value_to_normalized (onto.f);
        if (p->valtype == vt_int) return p->value_to_normalized ((float) onto.i);
        return onto.b ? 1.0f : 0.0f;
    }
    return getValue();
}

MS2MacroParam::MS2MacroParam (MS2Processor& pr, int i)
    : juce::RangedAudioParameter (juce::ParameterID ("macro_" + juce::String (i), 1), "Macro " + juce::String (i + 1)),
      proc (pr), index (i)
{
}
float MS2MacroParam::getValue() const { return manual.load(); }
void MS2MacroParam::setValue (float v) { manual.store (juce::jlimit (0.0f, 1.0f, v)); }

//==============================================================================
MS2Processor::MS2Processor()
    : juce::AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    formats.registerBasicFormats();
    surge = std::make_unique<SurgeSynthesizer> (this, SurgeStorage::skipPatchLoadDataPathSentinel);
    surge->setSamplerate (48000.0f);
    surge->time_data.tempo = 120.0;

    initRaw = saveRaw (*surge);

    // réglages pour l'hôte : 8 macros puis tous les réglages du moteur
    auto root = std::make_unique<juce::AudioProcessorParameterGroup> ("ms2", "MODULE-SXT", "|");
    auto mg = std::make_unique<juce::AudioProcessorParameterGroup> ("macros", "Macros", "|");
    for (int m = 0; m < n_customcontrollers; ++m)
    {
        auto mp = std::make_unique<MS2MacroParam> (*this, m);
        macros.push_back (mp.get());
        mg->addChild (std::move (mp));
    }
    root->addChild (std::move (mg));
    auto eg = std::make_unique<juce::AudioProcessorParameterGroup> ("engine", "Moteur", "|");
    for (auto* par : surge->storage.getPatch().param_ptr)
        if (par != nullptr)
        {
            auto hp = std::make_unique<MS2HostParam> (*this, par);
            paramsById[surge->idForParameter (par).getSynthSideId()] = hp.get();
            eg->addChild (std::move (hp));
        }
    root->addChild (std::move (eg));
    addParameterGroup (std::move (root));

    factoryCache.resize ((size_t) getNumFactoryPresets());
    loadFactoryPreset (0);

    seqMidi.ensureSize (32768);
    workMidi.ensureSize (32768);
    initKinetakt();
    startTimerHz (30);
}

MS2Processor::~MS2Processor() { stopTimer(); }

bool MS2Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void MS2Processor::prepareToPlay (double sampleRate, int)
{
    surge->setSamplerate ((float) sampleRate);
    seq.reset();
    kinetaktPlayer.reset();
    seqHeld.fill (false);
    loops.stopSequence();
}

juce::AudioProcessorEditor* MS2Processor::createEditor() { return new MS2Editor (*this); }

//==============================================================================
void MS2Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    auto fpuguard = sst::plugininfra::cpufeatures::FPUStateGuard();
    juce::ScopedNoDenormals noDenormals;

    if (! surge->audio_processing_active)
        surge->stopSound();
    surge->audio_processing_active = true;

    // tempo et position de l'hôte
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) surge->time_data.tempo = *bpm;
            if (pos->getIsPlaying())
                if (auto ppq = pos->getPpqPosition()) surge->time_data.ppqPos = *ppq;
            if (auto ts = pos->getTimeSignature())
            {
                surge->time_data.timeSigNumerator = ts->numerator;
                surge->time_data.timeSigDenominator = ts->denominator;
            }
        }
    hostBpm = surge->time_data.tempo;
    surge->resetStateFromTimeData();

    // clavier à l'écran + séquenceur (la voie MOD pilote la macro 8)
    const int n = buffer.getNumSamples();
    keyboardState.processNextMidiBuffer (midi, 0, n, true);

    // pendant un changement de son, le moteur attend : silence, les notes sont gardées pour le bloc suivant
    const juce::ScopedTryLock engineGuard (engineLock);
    if (! engineGuard.isLocked())
    {
        for (const auto m : midi) pendingMidi.addEvent (m.getMessage(), 0);
        midi.clear();
        buffer.clear();
        return;
    }
    // --- Kinétakt : pistes 1 à 8 (boucles) et piste 16 (synthé) ; transport PLAY / tempo de MODULE-SXT
    const double sr = getSampleRate();
    const bool play = seq.on.load();
    const double bpm = juce::jlimit (20.0, 400.0, (double) seq.tempo.load());
    kinetaktAudio = &kinetaktExchange.read();
    const double beatStart = play ? kinetaktPlayer.playPosition() : 0.0;
    {
        // notes et contrôleurs entrants : LIVE REC, CC des macros, notes vers une piste de boucle
        workMidi.clear();
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            kinetaktMidiBeat = beatStart + meta.samplePosition * bpm / (60.0 * sr);
            recordSequenceMidi (m);
            if (routeSequenceMidi (m, meta.samplePosition)) continue;
            bool learned = false;
            if (m.isController())
                for (const auto& d : macroDrivers)
                    learned = learned || (d.cc == m.getControllerNumber() && (d.channel == 0 || d.channel == m.getChannel()));
            if (! learned || midiLearn.load() >= 0) workMidi.addEvent (m, meta.samplePosition);
        }
        processMacros (midi, play, beatStart, n);

        seqMidi.clear();
        configureSequenceLoops (kinetaktPlayer.currentSequence());
        for (int base = 0; base < n; base += 1024)
        {
            const int count = juce::jmin (1024, n - base);
            int used = 0;
            auto sink = [&] (anks::kinetakt::Event e) { if (used < (int) kinetaktEvents.size()) kinetaktEvents[(size_t) used++] = e; };
            kinetaktPlayer.process (*kinetaktAudio, count, sr, bpm, play, 48, sink);
            while (liveRead.load() != liveWrite.load() && used < (int) kinetaktEvents.size())
            {
                const unsigned at = liveRead.load();
                kinetaktEvents[(size_t) used++] = kinetaktLive[at % kinetaktLive.size()].event;
                liveRead.store (at + 1);
            }
            std::sort (kinetaktEvents.begin(), kinetaktEvents.begin() + used, [] (const auto& a, const auto& b)
            {
                if (a.offset != b.offset) return a.offset < b.offset;
                return a.kind == b.kind ? a.serial < b.serial : a.kind < b.kind;
            });
            for (int e = 0; e < used; ++e)
            {
                auto ev = kinetaktEvents[(size_t) e];
                ev.offset = juce::jlimit (0, n - 1, base + ev.offset);
                applySequenceEvent (ev, seqMidi);
            }
        }
        kinetaktSelectionSeen.store (kinetaktAudio->selection);
        kinetaktSequence.store (kinetaktPlayer.currentSequence());
        kinetaktSongPosition.store (kinetaktPlayer.currentSongPosition());
        kinetaktFinished.store (kinetaktPlayer.songFinished);
        for (int t = 0; t < 16; ++t)
            kinetaktHeads[(size_t) t].store (play ? kinetaktPlayer.playhead (*kinetaktAudio, t) : -1);
        transportBeat.store (play ? (float) beatStart : -1.0f);
        workMidi.addEvents (seqMidi, 0, -1, 0);
        midi.swapWith (workMidi);
    }

    auto it = midi.cbegin();
    auto applyMidi = [this] (const juce::MidiMessage& m)
    {
        const int ch = juce::jmax (0, m.getChannel() - 1);
        if (m.isNoteOn())
            surge->playNote ((char) ch, (char) m.getNoteNumber(), (char) m.getVelocity(), 0, -1);
        else if (m.isNoteOff())
            surge->releaseNote ((char) ch, (char) m.getNoteNumber(), (char) m.getVelocity(), -1);
        else if (m.isPitchWheel())
            surge->pitchBend ((char) ch, m.getPitchWheelValue() - 8192);
        else if (m.isController())
            surge->channelController ((char) ch, m.getControllerNumber(), m.getControllerValue());
        else if (m.isChannelPressure())
            surge->channelAftertouch ((char) ch, m.getChannelPressureValue());
        else if (m.isAftertouch())
            surge->polyAftertouch ((char) ch, m.getNoteNumber(), m.getAfterTouchValue());
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            surge->allNotesOff();
    };

    for (const auto m : pendingMidi) applyMidi (m.getMessage());
    pendingMidi.clear();

    float* outL = buffer.getWritePointer (0);
    float* outR = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    for (int i = 0; i < n; ++i)
    {
        while (it != midi.cend() && (*it).samplePosition <= i)
        {
            applyMidi ((*it).getMessage());
            ++it;
        }
        if (blockPos == 0)
        {
            surge->process_input = false;
            surge->process();
            surge->time_data.ppqPos += (double) BLOCK_SIZE * surge->time_data.tempo / (60.0 * surge->storage.samplerate);
        }
        outL[i] = surge->output[0][blockPos];
        if (outR != nullptr) outR[i] = surge->output[1][blockPos];
        blockPos = (blockPos + 1) & (BLOCK_SIZE - 1);
    }
    for (; it != midi.cend(); ++it)
        applyMidi ((*it).getMessage());

    // bounce (le synthé seul, avec ses effets), COUPER SYNTHÉ, puis les pistes d'accompagnement
    {
        if (synthCut.load() && loops.bState.load() != MS2Loops::idle && loops.bState.load() != MS2Loops::ready)
        {
            loops.abortReason = "le synthe est coupe";
            loops.bState = MS2Loops::aborted;
        }
        loops.capture (outL, outR, n, beatStart, bpm, sr, play);
        const float target = synthCut.load() ? 0.0f : 1.0f;
        const float fade = (float) (1.0 - std::exp (-1.0 / (0.005 * sr)));
        for (int i = 0; i < n; ++i)
        {
            synthGain += (target - synthGain) * fade;
            outL[i] *= synthGain;
            if (outR != nullptr) outR[i] *= synthGain;
        }
        loops.render (outL, outR, n, beatStart, bpm, sr, play);
    }

    // oscilloscope et niveau de sortie pour l'interface
    {
        int w = scopePos.load();
        float pk = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float v = outR != nullptr ? 0.5f * (outL[i] + outR[i]) : outL[i];
            scope[(size_t) w] = v;
            w = (w + 1) & (scopeSize - 1);
            pk = juce::jmax (pk, std::abs (outL[i]), outR != nullptr ? std::abs (outR[i]) : 0.0f);
        }
        scopePos = w;
        if (pk > outPeak.load()) outPeak = pk;
    }

    midi.clear();
}

//==============================================================================
// Réglages depuis l'interface
//==============================================================================
void MS2Processor::setParam01 (Parameter* p, float v01)
{
    if (p == nullptr) return;
    if (p->ctrltype == ct_osctype || p->ctrltype == ct_fxtype)
    {
        // changer de type d'oscillateur ou d'effet réorganise le moteur : on le fait pendant qu'il attend
        const juce::ScopedLock sl (engineLock);
        setParam01Raw (p, v01);
        if (p->ctrltype == ct_osctype) surge->loadOscalgos();
        else surge->loadFx (false, false);
        surge->refresh_editor = false;
        ++uiRevision;
        return;
    }
    setParam01Raw (p, v01);
}

void MS2Processor::setParam01Raw (Parameter* p, float v01)
{
    auto id = surge->idForParameter (p);
    auto found = paramsById.find (id.getSynthSideId());
    if (found != paramsById.end())
        found->second->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v01));
    else
        surge->setParameter01 (id, v01, false);
}

float MS2Processor::getParam01 (Parameter* p) const
{
    return p != nullptr ? surge->getParameter01 (surge->idForParameter (p)) : 0.0f;
}

void MS2Processor::beginGesture (Parameter* p)
{
    auto found = paramsById.find (surge->idForParameter (p).getSynthSideId());
    if (found != paramsById.end()) found->second->beginChangeGesture();
}

void MS2Processor::endGesture (Parameter* p)
{
    auto found = paramsById.find (surge->idForParameter (p).getSynthSideId());
    if (found != paramsById.end()) found->second->endChangeGesture();
}

void MS2Processor::setOscType (int sc, int o, int type)
{
    auto& t = patch().scene[sc].osc[o].type;
    setParam01 (&t, t.value_to_normalized ((float) type));
}

void MS2Processor::setFxType (int slot, int type)
{
    auto& t = patch().fx[slot].type;
    setParam01 (&t, t.value_to_normalized ((float) type));
}

void MS2Processor::surgeParameterUpdated (const SurgeSynthesizer::ID& id, float f)
{
    auto found = paramsById.find (id.getSynthSideId());
    if (found != paramsById.end())
        found->second->setValueNotifyingHost (f);
}

void MS2Processor::surgeMacroUpdated (long m, float f)
{
    if (juce::isPositiveAndBelow ((int) m, (int) macros.size()))
        macros[(size_t) m]->setValueNotifyingHost (f);
}

//==============================================================================
// Presets
//==============================================================================
int MS2Processor::getNumFactoryPresets() { return (int) MS2Presets::factory().size(); }
juce::String MS2Processor::getFactoryPresetName (int i) { return MS2Presets::factory()[(size_t) i].name; }
juce::String MS2Processor::getFactoryPresetCategory (int i) { return MS2Presets::factory()[(size_t) i].category; }

juce::MemoryBlock MS2Processor::buildFactoryPreset (int index)
{
    // Le son est fabriqué dans un moteur qui ne joue pas : le moteur principal s'il est à l'arrêt,
    // sinon un moteur de travail créé pour l'occasion (le son en cours n'est jamais touché pendant la lecture).
    auto build = [&] (SurgeSynthesizer& s)
    {
        s.loadRaw (initRaw.getData(), (int) initRaw.getSize(), false);
        MS2Builder b (s);
        MS2Presets::factory()[(size_t) index].build (b);
        return saveRaw (s);
    };
    if (! surge->audio_processing_active)
        return build (*surge);
    static SilentLayer silent;
    auto work = std::make_unique<SurgeSynthesizer> (&silent, SurgeStorage::skipPatchLoadDataPathSentinel);     // très gros : sur le tas
    work->setSamplerate (surge->storage.samplerate);
    return build (*work);
}

void MS2Processor::loadRawAsync (const juce::MemoryBlock& raw)
{
    // Le son est chargé ici même, pendant que le moteur audio attend (verrou) : l'interface ne lit
    // jamais un son à moitié chargé, et le séquenceur continue de jouer avec le nouveau son.
    {
        const juce::ScopedLock sl (engineLock);
        surge->enqueuePatchForLoad (raw.getData(), (int) raw.getSize());
        surge->processAudioThreadOpsWhenAudioEngineUnavailable (true);
        surge->refresh_editor = false;
        ++uiRevision;
    }
    // les potards des macros reprennent la position enregistrée dans le son
    for (int i = 0; i < (int) macros.size(); ++i)
        macros[(size_t) i]->setValueNotifyingHost (surge->getMacroParameterTarget01 (i));
    updateHostDisplay();
}

void MS2Processor::loadFactoryPreset (int i)
{
    if (! juce::isPositiveAndBelow (i, getNumFactoryPresets()))
        return;
    auto& cached = factoryCache[(size_t) i];
    if (cached.isEmpty())
        cached = buildFactoryPreset (i);
    resetMacroDrivers();
    loadRawAsync (cached);
    setPresetName (getFactoryPresetName (i), i);
}

//==============================================================================
// Bibliothèque de presets Surge XT
//==============================================================================
// Les presets Surge sont rangés DANS le programme (application autonome et VST3) : une archive zip
// mise dans les ressources Windows du fichier .exe / .vst3 au moment de la compilation.
// Secours : une archive « surge-presets.zip » ou un dossier « Presets Surge » à côté du programme.
bool ms2EmbeddedPresets (const void*& data, size_t& size);   // MS2Resource.cpp

namespace
{
struct LibrarySource
{
    std::unique_ptr<juce::ZipFile> zip;
    juce::File folder;
    juce::String where;

    LibrarySource()
    {
        const void* data = nullptr; size_t size = 0;
        if (ms2EmbeddedPresets (data, size))
        {
            zip = std::make_unique<juce::ZipFile> (new juce::MemoryInputStream (data, size, false), true);
            where = "dans le programme";
            if (zip->getEntry ("liste.tsv") != nullptr) return;
            zip.reset();
        }
        const auto exeDir = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
        for (auto z : { exeDir.getChildFile ("surge-presets.zip"), exeDir.getParentDirectory().getChildFile ("Resources").getChildFile ("surge-presets.zip") })
            if (z.existsAsFile())
            {
                zip = std::make_unique<juce::ZipFile> (z);
                where = z.getFullPathName();
                if (zip->getEntry ("liste.tsv") != nullptr) return;
                zip.reset();
            }
        for (auto d : { exeDir.getChildFile ("Presets Surge"), exeDir.getParentDirectory().getChildFile ("Resources").getChildFile ("Presets Surge") })
            if (d.getChildFile ("liste.tsv").existsAsFile()) { folder = d; where = d.getFullPathName(); return; }
        where = "introuvable";
    }

    bool read (const juce::String& path, juce::MemoryBlock& out) const
    {
        if (zip != nullptr)
        {
            auto* e = zip->getEntry (path);
            if (e == nullptr) return false;
            std::unique_ptr<juce::InputStream> in (zip->createStreamForEntry (*e));
            if (in == nullptr) return false;
            out.reset();
            in->readIntoMemoryBlock (out);
            return out.getSize() > 0;
        }
        if (folder != juce::File())
            return folder.getChildFile (path).loadFileAsData (out);
        return false;
    }
};

const LibrarySource& librarySourceObject()
{
    static const LibrarySource src;
    return src;
}
} // namespace

juce::String MS2Processor::librarySource() { return librarySourceObject().where; }

const std::vector<MS2Processor::LibraryEntry>& MS2Processor::library()
{
    static const std::vector<LibraryEntry> lib = []
    {
        std::vector<LibraryEntry> v;
        juce::MemoryBlock mb;
        if (! librarySourceObject().read ("liste.tsv", mb)) return v;
        auto lines = juce::StringArray::fromLines (mb.toString());
        for (auto& l : lines)
        {
            if (l.startsWith ("#") || l.trim().isEmpty()) continue;
            auto f = juce::StringArray::fromTokens (l, "\t", "");
            if (f.size() < 4) continue;
            v.push_back ({ f[0], f[1], f[2], f[3] });
        }
        return v;
    }();
    return lib;
}

void MS2Processor::loadLibraryPreset (int i)
{
    const auto& lib = library();
    if (! juce::isPositiveAndBelow (i, (int) lib.size()))
        return;
    juce::MemoryBlock mb;
    if (! librarySourceObject().read (lib[(size_t) i].path, mb) || mb.getSize() < 60)
        return;
    // en-tête « fxp » de Surge (60 octets) : CcnK ... FPCh ... cjs3, puis la taille du son
    auto* d = static_cast<const unsigned char*> (mb.getData());
    auto be32 = [d] (int o) { return (juce::uint32) ((d[o] << 24) | (d[o + 1] << 16) | (d[o + 2] << 8) | d[o + 3]); };
    if (memcmp (d, "CcnK", 4) != 0 || memcmp (d + 8, "FPCh", 4) != 0 || memcmp (d + 16, "cjs3", 4) != 0)
        return;
    const auto size = (size_t) be32 (56);
    if (size == 0 || 60 + size > mb.getSize())
        return;
    resetMacroDrivers();
    loadRawAsync (juce::MemoryBlock (d + 60, size));
    setPresetName (lib[(size_t) i].name, getNumFactoryPresets() + i);
}

void MS2Processor::loadAnyPreset (int g)
{
    const int n = getNumFactoryPresets();
    if (g < n) loadFactoryPreset (g);
    else loadLibraryPreset (g - n);
}

juce::MemoryBlock MS2Processor::makeState (bool full)
{
    juce::XmlElement xml ("MS2");
    xml.setAttribute ("version", 1);
    xml.setAttribute ("name", getPresetDisplayName());
    xml.setAttribute ("factory", factoryIndex.load());
    {
        surge->populateDawExtraState();
        auto raw = saveRaw (*surge);
        xml.createNewChildElement ("SURGE")->addTextElement (raw.toBase64Encoding());
    }
    if (auto mx = saveMacros().createXml())                     // les 8 macros font partie du son
        xml.addChildElement (mx.release());
    if (full)
    {
        if (auto k = saveKinetakt().createXml())
            xml.addChildElement (k.release());
        if (auto s = seq.toValueTree().createXml())
            xml.addChildElement (s.release());
        auto* tr = xml.createNewChildElement ("TRACKS");
        tr->setAttribute ("master", (double) loops.masterLevel.load());
        tr->setAttribute ("cut", synthCut.load());
        for (int i = 0; i < MS2Loops::numTracks; ++i)
        {
            const auto& t = loops.tracks[(size_t) i];
            auto* e = tr->createNewChildElement ("T");
            e->setAttribute ("i", i);
            e->setAttribute ("file", t.has() ? t.file.getFullPathName() : juce::String());
            e->setAttribute ("name", t.name);
            e->setAttribute ("bars", t.bars);
            e->setAttribute ("offset", t.offsetBeats);
            e->setAttribute ("mute", t.mute);
            e->setAttribute ("solo", t.solo);
            e->setAttribute ("level", (double) t.level);
        }
    }
    juce::MemoryBlock out;
    copyXmlToBinary (xml, out);
    return out;
}

bool MS2Processor::applyState (const void* data, int size, bool keepName, bool full)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr)
        return false;

    if (xml->hasTagName ("MS2"))
    {
        if (auto* s = xml->getChildByName ("SURGE"))
        {
            juce::MemoryBlock raw;
            if (raw.fromBase64Encoding (s->getAllSubText()))
                loadRawAsync (raw);
        }
        resetMacroDrivers();
        if (auto* mx = xml->getChildByName ("MACROS"))
            loadMacros (juce::ValueTree::fromXml (*mx));
        if (full)
        {
            auto* kt = xml->getChildByName ("KINETAKT");
            anks::kinetakt::Project project;
            if (kt != nullptr && readKinetakt (juce::ValueTree::fromXml (*kt), project))
            {
                project.enabled = true;
                kinetakt.modularRestore (project);
            }
            else if (auto* sq = xml->getChildByName ("SEQ"))       // projet fait avec l'ancien séquenceur
            {
                {
                    const juce::ScopedLock sl (engineLock);
                    seq.fromValueTree (juce::ValueTree::fromXml (*sq));
                }
                convertOldSequence();
            }
        }
        if (auto* tr = full ? xml->getChildByName ("TRACKS") : nullptr)
        {
            loops.masterLevel = (float) tr->getDoubleAttribute ("master", 0.8);
            synthCut = tr->getBoolAttribute ("cut", false);
            for (auto* e : tr->getChildIterator())
            {
                const int i = e->getIntAttribute ("i", -1);
                if (! juce::isPositiveAndBelow (i, MS2Loops::numTracks)) continue;
                const juce::File f (e->getStringAttribute ("file"));
                if (f.existsAsFile()) loadTrackFile (i, f, false);
                else clearTrack (i);
                const juce::ScopedLock sl (engineLock);
                auto& t = loops.tracks[(size_t) i];
                if (e->getStringAttribute ("name").isNotEmpty()) t.name = e->getStringAttribute ("name");
                t.bars = juce::jlimit (1, 16, e->getIntAttribute ("bars", t.bars));
                t.offsetBeats = e->getDoubleAttribute ("offset", 0.0);
                t.mute = e->getBoolAttribute ("mute");
                t.solo = e->getBoolAttribute ("solo");
                t.level = (float) e->getDoubleAttribute ("level", 0.8);
            }
            ++tracksRevision;
        }
        if (! keepName)
            setPresetName (xml->getStringAttribute ("name", "Projet"), xml->getIntAttribute ("factory", -1));
        return true;
    }

    return false;
}

void MS2Processor::getStateInformation (juce::MemoryBlock& dest) { dest = makeState (true); }

void MS2Processor::setStateInformation (const void* data, int size) { applyState (data, size, false, true); }

//==============================================================================
// Pistes d'accompagnement et bounce
//==============================================================================
juce::File MS2Processor::getBounceDirectory()
{
    return getPresetDirectory().getParentDirectory().getChildFile ("Bounces");
}

bool MS2Processor::loadTrackFile (int i, const juce::File& f, bool estimateBars)
{
    if (! juce::isPositiveAndBelow (i, MS2Loops::numTracks)) return false;
    std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (f));
    if (r == nullptr || r->lengthInSamples < 16 || r->sampleRate < 8000.0) return false;
    const auto len = (int) juce::jmin<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * 60.0));
    juce::AudioBuffer<float> buf (2, len);
    r->read (&buf, 0, len, 0, true, true);
    if (r->numChannels == 1) buf.copyFrom (1, 0, buf, 0, 0, len);
    const int bars = MS2Loops::barsFor ((double) len / r->sampleRate, (double) seq.tempo.load());
    {
        const juce::ScopedLock sl (engineLock);
        auto& t = loops.tracks[(size_t) i];
        std::swap (t.audio, buf);
        t.srcRate = r->sampleRate;
        t.trig = false;
        t.file = f;
        t.name = f.getFileNameWithoutExtension();
        if (estimateBars) { t.bars = bars; t.offsetBeats = 0.0; }
    }
    ++tracksRevision;
    return true;
}

void MS2Processor::clearTrack (int i)
{
    if (! juce::isPositiveAndBelow (i, MS2Loops::numTracks)) return;
    juce::AudioBuffer<float> old;
    {
        const juce::ScopedLock sl (engineLock);
        auto& t = loops.tracks[(size_t) i];
        std::swap (t.audio, old);
        t.audio.setSize (2, 0);
        t.trig = false;
        t.name.clear();
        t.file = juce::File();
        t.offsetBeats = 0.0;
        t.mute = t.solo = false;
    }
    ++tracksRevision;
}

juce::String MS2Processor::armBounce (int bars)
{
    if (loops.bState.load() == MS2Loops::armed || loops.bState.load() == MS2Loops::recording)
    {
        loops.bState = MS2Loops::idle;
        loops.bTarget = -1;
        return "Bounce annule";
    }
    if (synthCut.load()) return "Rallume le synthe avant le bounce";
    int target = -1;
    for (int i = 0; i < MS2Loops::numTracks && target < 0; ++i)
        if (! loops.tracks[(size_t) i].has()) target = i;
    if (target < 0) return "Les 8 pistes sont occupees : vide une piste avant le bounce";
    bars = juce::jlimit (1, 16, bars);
    const double bpm = (double) seq.tempo.load();
    const int frames = (int) std::round (getSampleRate() * 240.0 * bars / juce::jmax (20.0, bpm));
    juce::AudioBuffer<float> buf (2, frames);
    buf.clear();
    {
        const juce::ScopedLock sl (engineLock);
        std::swap (loops.bBuf, buf);
        loops.bWritten = 0;
        loops.bStartBeat = -1.0;
        loops.bTempo = bpm;
        loops.bBars = bars;
        loops.bTarget = target;
        loops.bProgress = 0.0f;
        loops.bState = MS2Loops::armed;
    }
    return "Bounce arme -> piste " + juce::String (target + 1) + (seq.on.load() ? " (mesure suivante)" : " : appuie sur PLAY");
}

juce::String MS2Processor::pollBounce()
{
    const int st = loops.bState.load();
    if (st == MS2Loops::aborted)
    {
        loops.bState = MS2Loops::idle;
        loops.bTarget = -1;
        return "Bounce abandonne : " + loops.abortReason;
    }
    if (st != MS2Loops::ready) return {};
    const int target = loops.bTarget.load();
    const int bars = loops.bBars.load();
    juce::AudioBuffer<float> captured;
    double start = 0.0;
    {
        const juce::ScopedLock sl (engineLock);
        std::swap (captured, loops.bBuf);
        start = loops.bStartBeat;
        loops.bState = MS2Loops::idle;
        loops.bTarget = -1;
    }
    if (! juce::isPositiveAndBelow (target, MS2Loops::numTracks)) return {};

    // le bounce est aussi enregistré en WAV (Documents\ANKS Labs\MODULE-SXT\Bounces) : il rejoint ta banque de sons
    auto dir = getBounceDirectory();
    dir.createDirectory();
    const auto base = juce::File::createLegalFileName (getPresetDisplayName().upToFirstOccurrenceOf (" *", false, false).trim()
                                                       + " - " + juce::String (bars) + " mes - " + juce::String (juce::roundToInt (loops.bTempo)) + " bpm");
    auto f = dir.getNonexistentChildFile (base, ".wav", false);
    {
        juce::WavAudioFormat wav;
        if (auto os = f.createOutputStream())
            if (auto* w = wav.createWriterFor (os.get(), getSampleRate(), 2, 24, {}, 0))
            {
                os.release();
                std::unique_ptr<juce::AudioFormatWriter> writer (w);
                writer->writeFromAudioSampleBuffer (captured, 0, captured.getNumSamples());
            }
    }
    {
        const juce::ScopedLock sl (engineLock);
        auto& t = loops.tracks[(size_t) target];
        std::swap (t.audio, captured);
        t.srcRate = getSampleRate();
        t.trig = false;
        t.bars = bars;
        t.offsetBeats = std::fmod (start, 4.0 * bars);
        t.name = "BOUNCE  " + getPresetDisplayName().upToFirstOccurrenceOf (" *", false, false);
        t.file = f;
        t.mute = t.solo = false;
        t.level = 0.8f;
    }
    ++tracksRevision;
    return "Bounce termine -> piste " + juce::String (target + 1) + " (WAV dans Bounces)";
}

juce::File MS2Processor::getPresetDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("ANKS Labs").getChildFile ("MODULE-SXT").getChildFile ("Presets");
}

juce::StringArray MS2Processor::getPresetNames() const
{
    juce::StringArray names;
    for (const auto& f : getPresetDirectory().findChildFiles (juce::File::findFiles, false, "*.ms2preset"))
        names.addIfNotAlreadyThere (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

bool MS2Processor::savePreset (const juce::String& name)
{
    const auto legal = juce::File::createLegalFileName (name.trim());
    if (legal.isEmpty())
        return false;
    auto dir = getPresetDirectory();
    dir.createDirectory();
    setPresetName (legal, -1);
    const auto state = makeState (false);
    return dir.getChildFile (legal + ".ms2preset").replaceWithData (state.getData(), state.getSize());
}

bool MS2Processor::loadPreset (const juce::String& name)
{
    auto f = getPresetDirectory().getChildFile (name + ".ms2preset");
    if (! f.existsAsFile())
        return false;
    juce::MemoryBlock mb;
    if (! f.loadFileAsData (mb) || ! applyState (mb.getData(), (int) mb.getSize(), true, false))
        return false;
    setPresetName (name, -1);
    return true;
}

//==============================================================================
// VARIER : fait bouger le son de façon musicale (oscillateurs, filtres, enveloppes, LFO, quantités de modulation)
//==============================================================================
void MS2Processor::mutate (float amount)
{
    const juce::ScopedLock sl (engineLock);
    juce::Random rnd;
    auto gauss = [&rnd] { return (rnd.nextFloat() + rnd.nextFloat() + rnd.nextFloat() - 1.5f) * 0.8f; };
    auto& sc = scene (0);
    auto nudge = [&] (Parameter& p, float scale)
    {
        if (p.ctrltype == ct_none || p.valtype != vt_float) return;
        if (rnd.nextFloat() > 0.35f + amount) return;
        setParam01 (&p, juce::jlimit (0.0f, 1.0f, getParam01 (&p) + gauss() * amount * scale));
    };
    for (int o = 0; o < n_oscs; ++o)
    {
        for (int k = 0; k < n_osc_params; ++k)
            nudge (sc.osc[o].p[k], 0.6f);
    }
    for (auto& f : sc.filterunit)
    {
        nudge (f.cutoff, 0.35f);
        nudge (f.resonance, 0.4f);
        nudge (f.envmod, 0.3f);
    }
    nudge (sc.wsunit.drive, 0.3f);
    for (auto& e : sc.adsr)
    {
        nudge (e.a, 0.2f); nudge (e.d, 0.3f); nudge (e.s, 0.3f); nudge (e.r, 0.2f);
    }
    for (int l = 0; l < n_lfos; ++l)
        nudge (sc.lfo[l].rate, 0.25f);

    // quantités de modulation déjà branchées
    for (auto& r : sc.modulation_voice)
        if (rnd.nextFloat() < 0.4f + amount)
            r.depth *= juce::jlimit (-1.0f, 2.0f, 1.0f + gauss() * amount);
    setPresetName (getPresetDisplayName().upToFirstOccurrenceOf (" *", false, false) + " *", -1);
}

// point d'entrée du plugin
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MS2Processor(); }
