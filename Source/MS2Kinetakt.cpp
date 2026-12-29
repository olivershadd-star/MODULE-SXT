/*
 * MODULE-SXT (ANKS Labs) : Kinétakt (le séquenceur de MODULAR) et les 8 macros de MODULAR, branchés sur le moteur.
 * Kinétakt fournit le temps et l'édition ; tous les sons sortent des 8 pistes de boucles et du synthé Surge.
 * Repris de MODULAR (plugin/KinetaktIO.h, plugin/PerformanceIO.h). GPL-3.0-or-later.
 */
#include "MS2Processor.h"
#include <limits>

namespace
{
constexpr int synthTrack = anks::kinetakt::synthTrack;      // 15
constexpr int loopTracks = MS2Loops::numTracks;             // 8
constexpr int rootNote = 48;
}

//==============================================================================
// Kinétakt : mise en place
//==============================================================================
void MS2Processor::initKinetakt()
{
    kinetaktMacros.fill (std::numeric_limits<double>::quiet_NaN());
    for (auto& h : kinetaktHeads) h.store (-1);
    kinetakt.changed = [this] { kinetaktExchange.publish (kinetakt.modularProject()); };
    kinetakt.command = [this] (int action, int track, double value) { kinetaktCommand (action, track, value); };
    kinetakt.file = [this] (int track, const std::string& path, std::string& error)
    {
        const juce::File f (juce::String::fromUTF8 (path.c_str()));
        if (track >= 0 && track < loopTracks)
        {
            if (loadTrackFile (track, f)) return true;
            error = "Fichier illisible.";
            return false;
        }
        if (track >= loopTracks && track < synthTrack)
        {
            error = "MODULE-SXT a 8 pistes de boucles : utiliser les pistes 1 a 8.";
            return false;
        }
        error = "La piste 16 joue le synthe de MODULE-SXT.";
        return false;
    };
    kinetakt.feedback = [this] (lab::Snapshot& s) { kinetaktFeedback (s); };
    auto& p = kinetakt.modularProject();
    p.enabled = true;
    for (int i = 0; i < loopTracks; ++i)
    {
        p.edits[(size_t) i].loopSync = true;
        p.edits[(size_t) i].samplePlay = lab::SamplePlayType::NoteOn;
    }
    convertOldSequence();
}

// Les motifs de l'ancien séquenceur deviennent la piste synthé du pattern A
void MS2Processor::convertOldSequence()
{
    auto& p = kinetakt.modularProject();
    auto& tr = p.patterns[(size_t) p.sequence].tracks[synthTrack];
    const int bars = juce::jlimit (1, 4, seq.bars.load());
    const int steps = bars * 16;
    tr.length = (uint8_t) steps;
    const int rate = seq.rate.load();
    tr.speed = (uint8_t) (rate == 0 ? 2 : rate == 2 ? 0 : 1);   // 1/8, 1/16, 1/32
    for (int i = 0; i < 64; ++i)
    {
        auto& st = tr.steps[(size_t) i];
        st = {};
        if (i >= steps) continue;
        st.trig = seq.data.on[(size_t) i].load();
        st.note = (int8_t) juce::jlimit (0, 127, seq.data.note[(size_t) i].load());
        st.velocity = (uint8_t) juce::jlimit (1, 127, seq.data.vel[(size_t) i].load());
        st.probability = (uint8_t) juce::jlimit (0, 100, seq.data.prob[(size_t) i].load());
        st.slide = seq.data.slide[(size_t) i].load() != 0;
        st.retrig = (uint8_t) juce::jlimit (1, 8, seq.data.retrig[(size_t) i].load());
        st.micro = (int8_t) juce::jlimit (-23, 23, juce::roundToInt (seq.data.shift[(size_t) i].load() * 0.46));
    }
    p.patterns[(size_t) p.sequence].swing = juce::jlimit (50, 80, juce::roundToInt (seq.swing.load()));
    ++p.selection;
    kinetakt.modularPublish();
}

void MS2Processor::kinetaktCommand (int action, int track, double v)
{
    if (action == 0) { seq.on = v > 0.5; return; }                                   // PLAY / STOP
    if (action == 1) { seq.tempo = (float) juce::jlimit (40.0, 240.0, v); return; }   // tempo
    if (action == 4) return;                                                          // écoute d'un fichier : non
    if (action == 5 && track >= 0 && track < 8)                                       // valeur de base d'une macro
    {
        if (auto* m = macroParam (track)) m->setValueNotifyingHost ((float) v);
        return;
    }
    queueSequenceLive (action, track, v);
}

void MS2Processor::queueSequenceLive (int action, int track, double v)
{
    if ((action != 2 && action != 3) || track < 0 || track >= 16) return;
    const unsigned at = liveWrite.load();
    if (at - liveRead.load() >= kinetaktLive.size()) return;
    auto& e = kinetaktLive[at % kinetaktLive.size()].event;
    e = {};
    e.track = track;
    e.note = int (v) / 128;
    if (e.note == 128) e.note = track == synthTrack ? rootNote : 60;
    e.velocity = int (v) % 128;
    e.origin = 1000000100 + track * 128 + e.note;
    e.kind = action == 2 ? anks::kinetakt::Kind::On : anks::kinetakt::Kind::Off;
    liveWrite.store (at + 1);
}

void MS2Processor::kinetaktFeedback (lab::Snapshot& s)
{
    s.playing = seq.on.load();
    s.tempo = seq.tempo.load();
    auto& p = kinetakt.modularProject();
    if (s.playing && p.selection == kinetaktSelectionSeen.load())
    {
        const int live = kinetaktSequence.load();
        const bool changed = p.sequence != live || p.queued == live;
        s.sequence = p.sequence = live;
        if (p.queued == live) p.queued = s.queuedSequence = -1;
        if (changed) kinetakt.modularPublish();
    }
    s.songPosition = kinetaktSongPosition.load();
    for (int t = 0; t < 16; ++t)
    {
        if (t < loopTracks)
        {
            const auto& tr = loops.tracks[(size_t) t];
            s.names[(size_t) t] = tr.has() ? tr.name.toStdString() : "BOUCLE " + std::to_string (t + 1);
            s.paths[(size_t) t] = tr.has() ? s.names[(size_t) t] : "";
            s.durations[(size_t) t] = tr.has() ? tr.audio.getNumSamples() / juce::jmax (1.0, tr.srcRate) : 0.0;
            const float* src = tr.has() ? tr.audio.getReadPointer (0) : nullptr;
            if (waveformSource[(size_t) t] != src)
            {
                waveformSource[(size_t) t] = src;
                s.waveforms[(size_t) t].clear();
                if (src != nullptr)
                {
                    const int len = tr.audio.getNumSamples();
                    s.waveforms[(size_t) t].resize (512);
                    for (int pt = 0; pt < 512; ++pt)
                    {
                        const int first = pt * len / 512, last = juce::jmax (first + 1, (pt + 1) * len / 512);
                        float peak = 0.0f;
                        for (int f = first; f < juce::jmin (last, len); ++f) peak = juce::jmax (peak, std::abs (src[f]));
                        s.waveforms[(size_t) t][(size_t) pt] = peak;
                    }
                }
            }
        }
        else if (t < synthTrack)
            s.names[(size_t) t] = "-";
        else
            s.names[(size_t) t] = "SYNTHE";
        s.trigPlayStep[(size_t) t] = kinetaktHeads[(size_t) t].load();
        s.trigFlash[(size_t) t] = false;
        for (auto& sq : s.sequences)
        {
            sq.tracks[(size_t) t].mute = p.mute[(size_t) t];
            sq.tracks[(size_t) t].solo = p.solo[(size_t) t];
        }
    }
    for (int sq = 0; sq < 16; ++sq)
    {
        s.patternUsed[(size_t) sq] = false;
        for (const auto& track : p.patterns[(size_t) sq].tracks)
            for (const auto& step : track.steps)
                s.patternUsed[(size_t) sq] = s.patternUsed[(size_t) sq] || ! step.empty();
    }
}

//==============================================================================
// Kinétakt : thread audio
//==============================================================================
void MS2Processor::configureSequenceLoops (int pattern)
{
    if (kinetaktAudio == nullptr) return;
    const auto& pat = kinetaktAudio->patterns[(size_t) juce::jlimit (0, 15, pattern)];
    for (int t = 0; t < loopTracks; ++t)
    {
        bool managed = false;
        for (const auto& step : pat.tracks[(size_t) t].steps)
            managed = managed || ! step.empty();
        const auto& edit = kinetaktAudio->edits[(size_t) t];
        loops.configure (t, managed, edit.loopSync, edit.samplePlay != lab::SamplePlayType::OneShot);
    }
}

void MS2Processor::applySequenceEvent (const anks::kinetakt::Event& e, juce::MidiBuffer& out)
{
    using anks::kinetakt::Kind;
    if (e.kind == Kind::Stop)
    {
        for (int n = 0; n < 128; ++n)
            if (seqHeld[(size_t) n]) { out.addEvent (juce::MidiMessage::noteOff (1, n), e.offset); seqHeld[(size_t) n] = false; }
        loops.stopSequence();
        kinetaktMacros.fill (std::numeric_limits<double>::quiet_NaN());
        return;
    }
    if (e.kind == Kind::Parameter)
    {
        if (e.parameter < 0)
        {
            configureSequenceLoops (e.note);
            kinetaktMacros.fill (std::numeric_limits<double>::quiet_NaN());
        }
        else if (e.track < loopTracks)
        {
            MS2Loops::Ev ev;
            ev.offset = e.offset; ev.track = e.track; ev.kind = MS2Loops::evParam; ev.param = e.parameter; ev.value = e.value;
            loops.queue (ev);
        }
        else if (e.track == synthTrack && lab::trigIsCc (e.parameter))
            kinetaktMacros[(size_t) (e.parameter - lab::TrigCcFirst)] = e.value;
        return;
    }
    if (e.track < loopTracks)
    {
        MS2Loops::Ev ev;
        ev.offset = e.offset; ev.track = e.track; ev.kind = e.kind == Kind::On ? MS2Loops::evOn : MS2Loops::evOff;
        ev.velocity = e.velocity; ev.note = e.note; ev.origin = e.origin;
        loops.queue (ev);
    }
    else if (e.track == synthTrack)
    {
        const int note = juce::jlimit (0, 127, e.note);
        if (e.kind == Kind::On)
        {
            if (seqHeld[(size_t) note]) out.addEvent (juce::MidiMessage::noteOff (1, note), e.offset);
            out.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) juce::jlimit (1, 127, e.velocity)), e.offset);
            seqHeld[(size_t) note] = true;
        }
        else if (seqHeld[(size_t) note])
        {
            out.addEvent (juce::MidiMessage::noteOff (1, note), e.offset);
            seqHeld[(size_t) note] = false;
        }
    }
}

// Notes jouées au clavier : vers la piste choisie dans Kinétakt (boucle) ou vers le synthé
bool MS2Processor::routeSequenceMidi (const juce::MidiMessage& m, int offset)
{
    if (! m.isNoteOn() && ! m.isNoteOff()) return false;
    const bool pads = kinetaktPadMode.load() && m.getNoteNumber() >= 36 && m.getNoteNumber() < 52;
    const int t = pads ? m.getNoteNumber() - 36 : juce::jlimit (0, 15, kinetaktLiveTrack.load());
    if (t == synthTrack || t >= loopTracks) return false;
    MS2Loops::Ev ev;
    ev.offset = offset; ev.track = t;
    ev.kind = m.isNoteOn() ? MS2Loops::evOn : MS2Loops::evOff;
    ev.velocity = m.getVelocity(); ev.note = pads ? 60 : m.getNoteNumber();
    ev.origin = 1000000100 + t * 128 + ev.note;
    loops.queue (ev);
    return true;
}

void MS2Processor::recordSequenceMidi (const juce::MidiMessage& m)
{
    if (m.isController())
    {
        const unsigned at = controllerWrite.load();
        if (at - controllerRead.load() < kinetaktControllers.size())
        {
            kinetaktControllers[at % kinetaktControllers.size()] = unsigned (0xB0 | (m.getChannel() - 1))
                | (unsigned (m.getControllerNumber()) << 8) | (unsigned (m.getControllerValue()) << 16);
            controllerWrite.store (at + 1);
        }
    }
    if (! kinetaktLiveRecord.load() || ! m.isNoteOn() || ! seq.on.load() || kinetaktAudio == nullptr) return;
    const unsigned at = recordWrite.load();
    if (at - recordRead.load() >= kinetaktRecorded.size()) return;
    const int t = kinetaktPadMode.load() && m.getNoteNumber() >= 36 && m.getNoteNumber() < 52
                    ? m.getNoteNumber() - 36 : juce::jlimit (0, 15, kinetaktLiveTrack.load());
    auto& hit = kinetaktRecorded[at % kinetaktRecorded.size()];
    hit.sequence = kinetaktPlayer.currentSequence();
    hit.step = kinetaktPlayer.recordStep (*kinetaktAudio, t, kinetaktMidiBeat);
    hit.event.track = t;
    hit.event.note = kinetaktPadMode.load() ? -1 : m.getNoteNumber();
    hit.event.velocity = m.getVelocity();
    recordWrite.store (at + 1);
}

bool MS2Processor::sequenceController (unsigned& packed)
{
    const unsigned at = controllerRead.load();
    if (at == controllerWrite.load()) return false;
    packed = kinetaktControllers[at % kinetaktControllers.size()];
    controllerRead.store (at + 1);
    return true;
}

// thread de l'interface : notes enregistrées (LIVE REC), fin du SONG, valeurs MIDI des macros
void MS2Processor::serviceSequence()
{
    if (kinetaktFinished.exchange (false)) seq.on = false;
    auto& p = kinetakt.modularProject();
    bool changed = false;
    while (recordRead.load() != recordWrite.load())
    {
        const unsigned at = recordRead.load();
        const auto hit = kinetaktRecorded[at % kinetaktRecorded.size()];
        auto& step = p.patterns[(size_t) hit.sequence].tracks[(size_t) hit.event.track].steps[(size_t) hit.step];
        step.trig = true;
        step.note = (int8_t) hit.event.note;
        step.velocity = (uint8_t) juce::jlimit (1, 127, hit.event.velocity);
        changed = true;
        recordRead.store (at + 1);
    }
    if (changed)
    {
        kinetakt.modularPublish();
        kinetaktRecordChanged.store (true);
    }
    for (int i = 0; i < 8; ++i)
        if (auto v = midiVersion[(size_t) i].load(); v != midiApplied[(size_t) i].load())
        {
            if (auto* m = macroParam (i)) m->setValueNotifyingHost (midiValues[(size_t) i].load());
            midiApplied[(size_t) i].store (v);
        }
}

void MS2Processor::timerCallback() { serviceSequence(); }

std::array<bool, 64> MS2Processor::synthStepsOn() const
{
    std::array<bool, 64> r {};
    const auto& p = kinetakt.modularProject();
    const auto& tr = p.patterns[(size_t) juce::jlimit (0, 15, p.sequence)].tracks[synthTrack];
    for (int i = 0; i < 64; ++i) r[(size_t) i] = tr.steps[(size_t) i].trig;
    return r;
}

void MS2Processor::synthStripToggle (int step) { kinetakt.trigToggle (synthTrack, juce::jlimit (0, 63, step)); }

void MS2Processor::synthStripNote (int step, int note, int velocity)
{
    const auto& p = kinetakt.modularProject();
    auto st = p.patterns[(size_t) juce::jlimit (0, 15, p.sequence)].tracks[synthTrack].steps[(size_t) juce::jlimit (0, 63, step)];
    st.note = (int8_t) juce::jlimit (0, 127, note);
    st.velocity = (uint8_t) juce::jlimit (1, 127, velocity);
    kinetakt.trigSetStep (synthTrack, juce::jlimit (0, 63, step), st);
}

//==============================================================================
// Sauvegarde de Kinétakt (format de MODULAR)
//==============================================================================
juce::ValueTree MS2Processor::saveKinetakt()
{
    juce::ValueTree tree ("KINETAKT");
    tree.setProperty ("version", 1, nullptr);
    tree.setProperty ("enabled", true, nullptr);
    auto bytes = anks::kinetakt::encode (kinetakt.modularProject());
    tree.setProperty ("data", juce::MemoryBlock (bytes.data(), bytes.size()).toBase64Encoding(), nullptr);
    return tree;
}

bool MS2Processor::readKinetakt (const juce::ValueTree& tree, anks::kinetakt::Project& p)
{
    juce::MemoryBlock data;
    if ((int) tree.getProperty ("version", 0) != 1 || ! data.fromBase64Encoding (tree.getProperty ("data").toString()))
        return false;
    return anks::kinetakt::decode (data.getData(), data.getSize(), p);
}

//==============================================================================
// Les 8 macros
//==============================================================================
MS2Processor::MacroInfo MS2Processor::macroInfo (int i) const
{
    i = juce::jlimit (0, 7, i);
    const juce::SpinLock::ScopedLockType guard (macroLock);
    MacroInfo info;
    info.settings = macroDrivers[(size_t) i];
    if (auto* m = macroParam (i)) info.manual = m->getValue();
    info.output = macroOut[(size_t) i].load();
    return info;
}

void MS2Processor::setMacro (int i, const anks::performance::Macro& m)
{
    if (i < 0 || i > 7) return;
    const juce::SpinLock::ScopedLockType guard (macroLock);
    macroDrivers[(size_t) i] = m;
}

void MS2Processor::recordMacro (int i)
{
    if (i < 0 || i > 7) return;
    const juce::SpinLock::ScopedLockType guard (macroLock);
    auto& m = macroDrivers[(size_t) i];
    if (m.record || m.recording) { m.record = m.recording = false; return; }
    m.mode = 0;
    m.record = true;
    m.recording = false;
}

void MS2Processor::clearMacro (int i)
{
    if (i < 0 || i > 7) return;
    const juce::SpinLock::ScopedLockType guard (macroLock);
    macroDrivers[(size_t) i].clear();
    if (macroDrivers[(size_t) i].mode == 2) macroDrivers[(size_t) i].mode = 0;
}

void MS2Processor::setMacroDrawing (int i, const anks::performance::Drawing& d, bool activate)
{
    if (i < 0 || i > 7) return;
    const juce::SpinLock::ScopedLockType guard (macroLock);
    macroDrivers[(size_t) i].drawing = d;
    if (activate) macroDrivers[(size_t) i].mode = 2;
}

void MS2Processor::activateDrawing (int i, bool on)
{
    if (i < 0 || i > 7) return;
    const juce::SpinLock::ScopedLockType guard (macroLock);
    auto& m = macroDrivers[(size_t) i];
    m.mode = on ? 2 : (m.mode == 2 ? 0 : m.mode);
}

// un nouveau son repart de macros manuelles (les CC appris restent)
void MS2Processor::resetMacroDrivers()
{
    const juce::SpinLock::ScopedLockType guard (macroLock);
    for (auto& m : macroDrivers)
    {
        const int cc = m.cc, ch = m.channel;
        m = anks::performance::Macro {};
        m.cc = cc;
        m.channel = ch;
    }
}

juce::String MS2Processor::macroName (int i) const
{
    juce::String n (surge->storage.getPatch().CustomControllerLabel[juce::jlimit (0, 7, i)]);
    if (n.isEmpty() || n == "-") n = "MACRO " + juce::String (i + 1);
    return n.toUpperCase();
}

juce::String MS2Processor::macroTargetsText (int i) const
{
    juce::StringArray names;
    const auto src = (modsources) (ms_ctrl1 + juce::jlimit (0, 7, i));
    for (auto* p : surge->storage.getPatch().param_ptr)
        if (p != nullptr && surge->isActiveModulation (p->id, src, 0, 0))
            names.add (juce::String (p->get_full_name()));
    if (names.isEmpty()) return "Non assignee";
    if (names.size() > 4) return names[0] + ", " + names[1] + ", " + names[2] + " ... (" + juce::String (names.size()) + " reglages)";
    return names.joinIntoString (", ");
}

// thread audio : MIDI appris, verrous de Kinétakt, modes ; la sortie pilote la macro du moteur
void MS2Processor::processMacros (const juce::MidiBuffer& midi, bool play, double beat, int frames)
{
    for (const auto meta : midi)
    {
        const auto& m = meta.getMessage();
        if (! m.isController()) continue;
        const int learn = midiLearn.exchange (-1);
        {
            const juce::SpinLock::ScopedTryLockType guard (macroLock);
            if (learn >= 0 && guard.isLocked())
            {
                macroDrivers[(size_t) learn].cc = m.getControllerNumber();
                macroDrivers[(size_t) learn].channel = m.getChannel();
            }
        }
        for (int i = 0; i < 8; ++i)
            if (macroDrivers[(size_t) i].cc == m.getControllerNumber()
                && (macroDrivers[(size_t) i].channel == 0 || macroDrivers[(size_t) i].channel == m.getChannel()))
            {
                midiValues[(size_t) i].store (m.getControllerValue() / 127.0f);
                midiVersion[(size_t) i].fetch_add (1);
            }
    }
    const juce::SpinLock::ScopedTryLockType guard (macroLock);
    for (int i = 0; i < 8; ++i)
    {
        double value = midiVersion[(size_t) i].load() != midiApplied[(size_t) i].load() ? midiValues[(size_t) i].load()
                                                                                         : (macroParam (i) ? macroParam (i)->getValue() : 0.0f);
        if (std::isfinite (kinetaktMacros[(size_t) i])) value = kinetaktMacros[(size_t) i];
        const double output = guard.isLocked() ? macroDrivers[(size_t) i].evaluate (value, beat, controlSeconds, play) : macroOut[(size_t) i].load();
        macroOut[(size_t) i].store ((float) output);
        surge->setMacroParameter01 (i, (float) output);
    }
    controlSeconds += frames / juce::jmax (1.0, getSampleRate());
}

juce::ValueTree MS2Processor::saveMacros() const
{
    juce::ValueTree t ("MACROS");
    const juce::SpinLock::ScopedLockType guard (macroLock);
    for (int i = 0; i < 8; ++i)
    {
        auto m = anks::performance::saveMacro (macroDrivers[(size_t) i], i);
        if (auto* p = macroParam (i)) m.setProperty ("manual", p->getValue(), nullptr);
        t.addChild (m, -1, nullptr);
    }
    return t;
}

void MS2Processor::loadMacros (const juce::ValueTree& t)
{
    for (const auto& c : t)
    {
        if (! c.hasType ("MACRO")) continue;
        const int i = (int) c.getProperty ("i", -1);
        if (i < 0 || i > 7) continue;
        anks::performance::Macro m;
        anks::performance::loadMacro (c, m);
        setMacro (i, m);
        if (c.hasProperty ("manual"))
            if (auto* p = macroParam (i)) p->setValueNotifyingHost ((float) c["manual"]);
    }
}
