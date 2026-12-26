// MODULE-SXT (ANKS Labs) : séquenceur par pas. GPL-3.0-or-later.
#include "MS2Sequencer.h"
#include <algorithm>

// Séquenceur : données
//==============================================================================
StepSequencerData::StepSequencerData()
{
    for (size_t i = 0; i < (size_t) maxSteps; ++i)
    {
        on[i] = false;
        note[i] = 48;
        vel[i] = laneDefault (laneVel);
        len[i] = laneDefault (laneLen);
        prob[i] = laneDefault (laneProb);
        slide[i] = 0;
        mod[i] = 0;
        shift[i] = 0;
        retrig[i] = 1;
        cond[i] = 0;
    }

    // Petit motif de départ sur la première ligne
    for (int s : { 0, 4, 8, 12 })
        on[(size_t) s] = true;
    note[8] = 55;
    note[12] = 53;
    for (auto& p : stored)
        p = snapshot();
}

int StepSequencerData::laneDefault (int lane) noexcept
{
    switch (lane) { case laneVel: return 100; case laneLen: return 100; case laneProb: return 100; case laneNote: return 48; case laneRetrig: return 1; default: return 0; }
}

void StepSequencerData::laneRange (int lane, int& lo, int& hi) noexcept
{
    switch (lane)
    {
        case laneNote:  lo = 24; hi = 96; break;
        case laneVel:   lo = 1;  hi = 127; break;
        case laneLen:   lo = 5;  hi = 100; break;
        case laneProb:  lo = 0;  hi = 100; break;
        case laneSlide: lo = 0;  hi = 1; break;
        case laneShift: lo = -50; hi = 50; break;
        case laneRetrig: lo = 1; hi = 8; break;
        case laneCond:  lo = 0;  hi = numConds - 1; break;
        default:        lo = 0;  hi = 100; break;
    }
}

juce::String StepSequencerData::condName (int c)
{
    static const char* n[numConds] = { "TOUJOURS", "1:2", "2:2", "1:3", "2:3", "3:3", "1:4", "2:4", "3:4", "4:4", "1ER", "PAS 1ER" };
    return n[juce::jlimit (0, numConds - 1, c)];
}

int StepSequencerData::get (int lane, int step) const noexcept
{
    const size_t i = (size_t) juce::jlimit (0, maxSteps - 1, step);
    switch (lane)
    {
        case laneNote:  return note[i].load();
        case laneVel:   return vel[i].load();
        case laneLen:   return len[i].load();
        case laneProb:  return prob[i].load();
        case laneSlide: return slide[i].load();
        case laneShift: return shift[i].load();
        case laneRetrig: return retrig[i].load();
        case laneCond:  return cond[i].load();
        default:        return mod[i].load();
    }
}

void StepSequencerData::set (int lane, int step, int value) noexcept
{
    int lo = 0, hi = 1;
    laneRange (lane, lo, hi);
    const size_t i = (size_t) juce::jlimit (0, maxSteps - 1, step);
    const int v = juce::jlimit (lo, hi, value);
    switch (lane)
    {
        case laneNote:  note[i] = v; break;
        case laneVel:   vel[i] = v; break;
        case laneLen:   len[i] = v; break;
        case laneProb:  prob[i] = v; break;
        case laneSlide: slide[i] = v; break;
        case laneShift: shift[i] = v; break;
        case laneRetrig: retrig[i] = v; break;
        case laneCond:  cond[i] = v; break;
        default:        mod[i] = v; break;
    }
    ++revision;
}

StepSequencerData::PatData StepSequencerData::snapshot() const
{
    PatData d;
    for (size_t i = 0; i < (size_t) maxSteps; ++i)
    {
        d.on[i] = on[i].load() ? 1 : 0;
        d.note[i] = note[i].load();  d.vel[i] = vel[i].load();  d.len[i] = len[i].load();
        d.prob[i] = prob[i].load();  d.slide[i] = slide[i].load();  d.mod[i] = mod[i].load();
        d.shift[i] = shift[i].load(); d.retrig[i] = retrig[i].load(); d.cond[i] = cond[i].load();
    }
    return d;
}

void StepSequencerData::load (const PatData& d)
{
    for (size_t i = 0; i < (size_t) maxSteps; ++i)
    {
        on[i] = d.on[i] != 0;
        note[i] = juce::jlimit (24, 96, d.note[i]);  vel[i] = juce::jlimit (1, 127, d.vel[i]);
        len[i] = juce::jlimit (5, 100, d.len[i]);    prob[i] = juce::jlimit (0, 100, d.prob[i]);
        slide[i] = d.slide[i] != 0 ? 1 : 0;          mod[i] = juce::jlimit (0, 100, d.mod[i]);
        shift[i] = juce::jlimit (-50, 50, d.shift[i]); retrig[i] = juce::jlimit (1, 8, d.retrig[i]);
        cond[i] = juce::jlimit (0, numConds - 1, d.cond[i]);
    }
    ++revision;
}

void StepSequencerData::selectPattern (int index)
{
    index = juce::jlimit (0, numPatterns - 1, index);
    stored[(size_t) cur.load()] = snapshot();
    cur = index;
    load (stored[(size_t) index]);
}

void StepSequencerData::rotate (int amount, int length)
{
    length = juce::jlimit (1, maxSteps, length);
    auto d = snapshot();
    auto rot = [&] (std::array<int, maxSteps>& a)
    {
        auto copy = a;
        for (int i = 0; i < length; ++i)
            a[(size_t) (((i + amount) % length + length) % length)] = copy[(size_t) i];
    };
    rot (d.on); rot (d.note); rot (d.vel); rot (d.len); rot (d.prob); rot (d.slide); rot (d.mod);
    rot (d.shift); rot (d.retrig); rot (d.cond);
    load (d);
}

static juce::String packInts (const std::array<int, StepSequencerData::maxSteps>& a)
{
    juce::StringArray s;
    for (int v : a) s.add (juce::String (v));
    return s.joinIntoString (",");
}

static void unpackInts (const juce::String& txt, std::array<int, StepSequencerData::maxSteps>& a, int fallback)
{
    const auto t = juce::StringArray::fromTokens (txt, ",", "");
    for (int i = 0; i < StepSequencerData::maxSteps; ++i)
        a[(size_t) i] = i < t.size() ? t[i].getIntValue() : fallback;
}

juce::ValueTree StepSequencerData::toValueTree() const
{
    stored[(size_t) cur.load()] = snapshot();
    juce::ValueTree t ("SEQ");
    t.setProperty ("cur", cur.load(), nullptr);
    for (int p = 0; p < numPatterns; ++p)
    {
        const auto& d = stored[(size_t) p];
        juce::ValueTree v ("PAT");
        v.setProperty ("idx", p, nullptr);
        v.setProperty ("on", packInts (d.on), nullptr);
        v.setProperty ("note", packInts (d.note), nullptr);
        v.setProperty ("vel", packInts (d.vel), nullptr);
        v.setProperty ("len", packInts (d.len), nullptr);
        v.setProperty ("prob", packInts (d.prob), nullptr);
        v.setProperty ("slide", packInts (d.slide), nullptr);
        v.setProperty ("mod", packInts (d.mod), nullptr);
        v.setProperty ("shift", packInts (d.shift), nullptr);
        v.setProperty ("retrig", packInts (d.retrig), nullptr);
        v.setProperty ("cond", packInts (d.cond), nullptr);
        t.appendChild (v, nullptr);
    }
    return t;
}

void StepSequencerData::fromValueTree (const juce::ValueTree& t)
{
    if (t.getNumChildren() == 0)                  // ancien format (une seule ligne on / notes)
    {
        const auto bits = t["on"].toString();
        const auto notes = juce::StringArray::fromTokens (t["notes"].toString(), ",", "");
        PatData d = snapshot();
        for (int i = 0; i < maxSteps; ++i)
        {
            d.on[(size_t) i] = (i < bits.length() && bits[i] == '1') ? 1 : 0;
            d.note[(size_t) i] = i < notes.size() ? juce::jlimit (24, 96, notes[i].getIntValue()) : 48;
        }
        load (d);
        return;
    }

    for (auto v : t)
    {
        const int p = juce::jlimit (0, numPatterns - 1, (int) v["idx"]);
        auto& d = stored[(size_t) p];
        unpackInts (v["on"].toString(), d.on, 0);
        unpackInts (v["note"].toString(), d.note, 48);
        unpackInts (v["vel"].toString(), d.vel, 100);
        unpackInts (v["len"].toString(), d.len, 100);
        unpackInts (v["prob"].toString(), d.prob, 100);
        unpackInts (v["slide"].toString(), d.slide, 0);
        unpackInts (v["mod"].toString(), d.mod, 0);
        unpackInts (v["shift"].toString(), d.shift, 0);
        unpackInts (v["retrig"].toString(), d.retrig, 1);
        unpackInts (v["cond"].toString(), d.cond, 0);
    }
    cur = juce::jlimit (0, numPatterns - 1, (int) t["cur"]);
    load (stored[(size_t) cur.load()]);
}

void MS2Sequencer::generate (juce::MidiBuffer& midi, int numSamples, double sampleRate, juce::AudioPlayHead* playHead)
{
    const bool enabled = on.load();
    blockPlaying = false;

    if (! enabled)
    {
        if (seqNote >= 0)
        {
            midi.addEvent (juce::MidiMessage::noteOff (1, seqNote), 0);
            seqNote = -1;
        }
        currentStep = -1;
        mod = 0.0f;
        seqWasOn = false;
        blockBpm = (double) tempo.load();
        return;
    }

    // Tempo et position : ceux de l'hôte s'il joue, sinon horloge interne
    double bpm = (double) tempo.load();
    const bool starting = ! seqWasOn;
    if (starting)                            // PLAY vient d'etre active : on repart du premier pas
    {
        freeBeat = 0.0;
        seqWasOn = true;
        seed = (juce::uint32) juce::Time::getMillisecondCounter() | 1u;
    }
    double ppqStart = freeBeat;

    if (auto* ph = playHead)
        if (auto pos = ph->getPosition())
            if (pos->getIsPlaying())
                if (auto ppq = pos->getPpqPosition())
                {
                    ppqStart = *ppq;
                    if (auto hostBpm = pos->getBpm())
                        bpm = *hostBpm;
                }

    static const double rates[] = { 0.5, 0.25, 0.125 };      // 1/8, 1/16, 1/32 (en temps)
    const double stepBeats = rates[juce::jlimit (0, 2, rate.load())];
    const int numBars = juce::jlimit (1, StepSequencerData::maxBars, bars.load());
    const int totalSteps = numBars * StepSequencerData::stepsPerBar;
    if (starting)
        startCycle = (juce::int64) std::floor (ppqStart / (stepBeats * totalSteps) + 1.0e-9);

    const double samplesPerBeat = 60.0 / juce::jmax (1.0, bpm) * sampleRate;
    const double gateAmt = (double) gate.load();
    const double swingAmt = juce::jlimit (0.0, 0.5, ((double) swing.load() - 50.0) / 50.0);   // retard des pas pairs (en pas)

    blockPpq = ppqStart;
    blockBpm = bpm;
    blockPlaying = true;

    // REC : les notes jouees (clavier a l'ecran ou MIDI) sont quantifiees sur le pas le plus proche
    if (rec.load())
    {
        bool changed = false;
        for (const auto meta : midi)
        {
            const auto msg = meta.getMessage();
            if (! msg.isNoteOn())
                continue;

            const double ppq = ppqStart + (double) meta.samplePosition / samplesPerBeat;
            const juce::int64 k = (juce::int64) std::llround (ppq / stepBeats);
            const int recStep = (int) (((k % totalSteps) + totalSteps) % totalSteps);
            data.on[(size_t) recStep] = true;
            data.note[(size_t) recStep] = msg.getNoteNumber();
            changed = true;
        }
        if (changed)
            ++data.revision;
    }

    const double ppqEnd = ppqStart + (double) numSamples / samplesPerBeat;
    constexpr double eps = 1.0e-6;
    const juce::int64 base = sampleClock;

    // tirage stable par pas (le même pas donne le même résultat, quel que soit le découpage en blocs)
    auto chance = [this] (juce::int64 k)
    {
        juce::uint32 h = (juce::uint32) (k * 2654435761u) ^ seed;
        h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16;
        return (int) (h % 100u);
    };
    auto condOk = [this, totalSteps] (int c, juce::int64 k)
    {
        const juce::int64 cyc = (juce::int64) std::floor ((double) k / (double) totalSteps) - startCycle;
        static const int A[] = { 0, 1, 2, 1, 2, 3, 1, 2, 3, 4 }, B[] = { 1, 2, 2, 3, 3, 3, 4, 4, 4, 4 };
        if (c <= 0) return true;
        if (c < 10) return (int) (((cyc % B[c]) + B[c]) % B[c]) == A[c] - 1;
        return c == 10 ? cyc == 0 : cyc != 0;
    };

    // les événements du bloc : chaque pas (avec son swing, son décalage et ses répétitions) tombe dans un seul bloc
    struct Ev { double t; juce::int64 k; int step; int sub, subs; };
    std::array<Ev, 256> evs;
    int nev = 0;
    const juce::int64 k0 = (juce::int64) std::floor ((ppqStart - stepBeats) / stepBeats) - 1;
    const juce::int64 k1 = (juce::int64) std::ceil ((ppqEnd + stepBeats) / stepBeats) + 1;
    for (juce::int64 k = k0; k <= k1; ++k)
    {
        const int step = (int) (((k % totalSteps) + totalSteps) % totalSteps);
        const double grid = (double) k * stepBeats;
        if (grid >= ppqStart - eps && grid < ppqEnd - eps)
        {
            currentStep = step;
            mod = (float) data.mod[(size_t) step].load() * 0.01f;      // voie MOD : source de modulation SEQ
        }
        if (! data.on[(size_t) step].load()) continue;
        const int pr = data.prob[(size_t) step].load();
        if (pr < 100 && chance (k) >= pr) continue;
        if (! condOk (data.cond[(size_t) step].load(), k)) continue;
        const double t0 = grid + ((k & 1) != 0 ? swingAmt * stepBeats : 0.0) + (double) data.shift[(size_t) step].load() * 0.01 * stepBeats;
        const int subs = juce::jlimit (1, 8, data.retrig[(size_t) step].load());
        for (int j = 0; j < subs; ++j)
        {
            const double t = t0 + (double) j * stepBeats / (double) subs;
            if (t >= ppqStart - eps && t < ppqEnd - eps && nev < (int) evs.size())
                evs[(size_t) nev++] = { t, k, step, j, subs };
        }
    }
    std::sort (evs.begin(), evs.begin() + nev, [] (const Ev& a, const Ev& b) { return a.t < b.t; });

    auto flushOff = [&] (juce::int64 upTo)
    {
        if (seqNote < 0)
            return;

        const juce::int64 rel = seqNoteOffAbs - base;
        if (rel <= upTo)
        {
            midi.addEvent (juce::MidiMessage::noteOff (1, seqNote), (int) std::max<juce::int64> (0, rel));
            seqNote = -1;
        }
    };

    for (int e = 0; e < nev; ++e)
    {
        const auto& ev = evs[(size_t) e];
        const int offset = juce::jlimit (0, numSamples - 1, (int) std::round ((ev.t - ppqStart) * samplesPerBeat));
        const int step = ev.step;
        flushOff (offset);

        const int newNote = data.note[(size_t) step].load();
        const float vel = (float) data.vel[(size_t) step].load() / 127.0f;
        const bool slideIn = ev.sub == 0 && data.slide[(size_t) step].load() != 0 && seqNote >= 0 && seqNote != newNote;

        if (slideIn)                         // glisse : la nouvelle note part avant la fin de l'ancienne (legato en mode mono)
        {
            midi.addEvent (juce::MidiMessage::noteOn (1, newNote, vel), offset);
            midi.addEvent (juce::MidiMessage::noteOff (1, seqNote), offset);
        }
        else
        {
            if (seqNote >= 0)
                midi.addEvent (juce::MidiMessage::noteOff (1, seqNote), offset);
            midi.addEvent (juce::MidiMessage::noteOn (1, newNote, vel), offset);
        }
        seqNote = newNote;
        const double slot = stepBeats / (double) ev.subs;
        const double lenFrac = (double) data.len[(size_t) step].load() * 0.01;
        const auto stepGate = (juce::int64) juce::jmax (1.0, gateAmt * lenFrac * slot * samplesPerBeat);
        const bool tiedNext = ev.subs == 1 && data.slide[(size_t) ((step + 1) % totalSteps)].load() != 0
                              && data.on[(size_t) ((step + 1) % totalSteps)].load();
        seqNoteOffAbs = base + offset + (tiedNext ? (juce::int64) (stepBeats * samplesPerBeat) + 4      // le pas suivant est lie : on tient jusqu'a lui
                                                  : stepGate);
    }

    flushOff ((juce::int64) numSamples - 1);
    freeBeat = ppqEnd;
    sampleClock += numSamples;
}

juce::ValueTree MS2Sequencer::toValueTree() const
{
    auto t = data.toValueTree();
    t.setProperty ("on", on.load(), nullptr);
    t.setProperty ("bars", bars.load(), nullptr);
    t.setProperty ("rate", rate.load(), nullptr);
    t.setProperty ("gate", gate.load(), nullptr);
    t.setProperty ("tempo", tempo.load(), nullptr);
    t.setProperty ("swing", swing.load(), nullptr);
    return t;
}

void MS2Sequencer::fromValueTree (const juce::ValueTree& t)
{
    data.fromValueTree (t);
    on = (bool) t.getProperty ("on", false);
    bars = juce::jlimit (1, StepSequencerData::maxBars, (int) t.getProperty ("bars", 1));
    rate = juce::jlimit (0, 2, (int) t.getProperty ("rate", 1));
    gate = juce::jlimit (0.05f, 1.0f, (float) t.getProperty ("gate", 0.5f));
    tempo = juce::jlimit (40.0f, 240.0f, (float) t.getProperty ("tempo", 120.0f));
    swing = juce::jlimit (50.0f, 75.0f, (float) t.getProperty ("swing", 50.0f));
}
