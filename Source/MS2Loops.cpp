// MODULE-SXT (ANKS Labs) : pistes d'accompagnement et bounce. GPL-3.0-or-later.
#include "MS2Loops.h"
#include <cmath>

int MS2Loops::barsFor (double seconds, double bpm)
{
    const double barsF = seconds * bpm / 240.0;
    int best = 1;
    for (int b : { 1, 2, 4, 8, 16 })
        if (std::abs (std::log2 (barsF / b)) < std::abs (std::log2 (barsF / best))) best = b;
    return best;
}

void MS2Loops::configure (int t, bool managed, bool synced, bool gated)
{
    auto& l = tracks[(size_t) t];
    if (l.managed && ! managed)
    {
        l.trig = l.gate = false;
        l.start = l.pitch = l.notePitch = l.seqPan = 0.0;
        l.end = l.seqGain = 1.0;
    }
    l.managed = managed;
    l.synced = synced;
    l.gated = gated;
}

void MS2Loops::stopSequence()
{
    for (auto& l : tracks)
    {
        l.trig = l.gate = false;
        l.seqGain = 1.0;
        l.seqPan = 0.0;
    }
    evCount = 0;
}

static void applyEvent (LoopTrack& l, const MS2Loops::Ev& e, double beat)
{
    switch (e.kind)
    {
        case MS2Loops::evOn:
            l.trig = l.gate = true;
            l.velocity = juce::jlimit (1, 127, e.velocity) / 127.0;
            l.notePitch = e.note - 60;
            l.origin = e.origin;
            l.age = 0.0;
            l.envelope = l.attack > 0.0 ? 0.0 : 1.0;
            l.pos = l.start * (double) l.audio.getNumSamples();
            l.launchBeat = beat;
            break;
        case MS2Loops::evOff:
            if (l.origin == e.origin && l.gated) l.gate = false;
            break;
        default:
            switch (e.param)
            {
                case 0: l.pitch = e.value * 48.0 - 24.0; break;
                case 1: l.start = juce::jmin (e.value, 0.999); break;
                case 2: l.end = juce::jmax (e.value, l.start + 0.001); break;
                case 3: l.attack = e.value * e.value * 2.0; break;
                case 4: l.decay = e.value * e.value * 2.0; break;
                case 5: l.sustain = e.value; break;
                case 6: l.release = e.value * e.value * 4.0; break;
                case 7: l.seqGain = e.value * 2.0; break;
                case 8: l.seqPan = e.value * 2.0 - 1.0; break;
                default: break;
            }
            break;
    }
}

void MS2Loops::render (float* L, float* R, int n, double ppqStart, double bpm, double sr, bool playing)
{
    bool anySolo = false;
    for (auto& t : tracks) anySolo = anySolo || (t.has() && t.solo);
    const double spb = 60.0 / juce::jmax (1.0, bpm) * sr;
    const float fade = (float) (1.0 - std::exp (-1.0 / (0.005 * sr)));    // fondu de 5 ms
    const float master = masterLevel.load();

    for (int ti = 0; ti < numTracks; ++ti)
    {
        auto& t = tracks[(size_t) ti];
        if (! t.has()) { t.env = 0.0f; t.trig = false; continue; }
        const bool audible = playing && ! t.mute && (! anySolo || t.solo);
        const float target = audible ? 1.0f : 0.0f;
        const int len = t.audio.getNumSamples();
        const float* a = t.audio.getReadPointer (0);
        const float* b = t.audio.getReadPointer (t.audio.getNumChannels() > 1 ? 1 : 0);
        const double loopBeats = 4.0 * t.bars;
        const float gain = (t.level / 0.8f) * (t.level / 0.8f) * (master / 0.8f) * (master / 0.8f);
        int next = 0;
        bool hasEvents = false;
        for (int e = 0; e < evCount; ++e) hasEvents = hasEvents || evs[(size_t) e].track == ti;
        if (! t.managed && ! hasEvents && ! audible && t.env < 1.0e-4f) { t.env = 0.0f; continue; }

        for (int i = 0; i < n; ++i)
        {
            const double beatNow = ppqStart + (double) i / spb;
            if (hasEvents)
                for (; next < evCount; ++next)
                {
                    const auto& e = evs[(size_t) next];
                    if (e.offset > i) break;
                    if (e.track == ti) applyEvent (t, e, beatNow);
                }
            t.env += (target - t.env) * fade;

            if (! t.managed)
            {
                // boucle libre, calée sur la mesure
                double beat = std::fmod (beatNow - t.offsetBeats, loopBeats);
                if (beat < 0.0) beat += loopBeats;
                const double pos = beat / loopBeats * (double) len;
                const int i0 = juce::jlimit (0, len - 1, (int) pos);
                const int i1 = (i0 + 1) % len;
                const float fr = (float) (pos - (double) i0);
                const float g = gain * t.env;
                L[i] += g * (a[i0] + (a[i1] - a[i0]) * fr);
                if (R != nullptr) R[i] += g * (b[i0] + (b[i1] - b[i0]) * fr);
                continue;
            }

            // jouée par Kinétakt : chaque pas relance le son (avec enveloppe, hauteur, début / fin)
            if (! t.trig) continue;
            t.age += 1.0 / sr;
            if (t.gate)
            {
                if (t.age < t.attack) t.envelope = t.age / juce::jmax (1.0 / sr, t.attack);
                else if (t.decay > 0.0) t.envelope = 1.0 + (t.sustain - 1.0) * juce::jlimit (0.0, 1.0, (t.age - t.attack) / t.decay);
                else t.envelope = 1.0;
            }
            else
                t.envelope = juce::jmax (0.0, t.envelope - 1.0 / juce::jmax (32.0, t.release * sr));
            if (t.envelope <= 0.0 && ! t.gate) { t.trig = false; continue; }

            const double startS = t.start * len, endS = juce::jlimit (startS + 1.0, (double) len, t.end * len);
            const double ratio = std::exp2 ((t.pitch + t.notePitch) / 12.0);
            const double speed = t.synced ? (double) len / (loopBeats * spb) * ratio : t.srcRate / sr * ratio;
            const int i0 = juce::jlimit (0, len - 1, (int) t.pos);
            const int i1 = juce::jmin (len - 1, i0 + 1);
            const float fr = (float) (t.pos - (double) i0);
            const float g = gain * t.env * (float) (t.envelope * t.velocity * t.seqGain);
            const float pl = t.seqPan > 0.0 ? (float) (1.0 - t.seqPan) : 1.0f, pr = t.seqPan < 0.0 ? (float) (1.0 + t.seqPan) : 1.0f;
            L[i] += g * pl * (a[i0] + (a[i1] - a[i0]) * fr);
            if (R != nullptr) R[i] += g * pr * (b[i0] + (b[i1] - b[i0]) * fr);
            t.pos += speed;
            if (t.pos >= endS)
            {
                if (t.synced && t.gate) t.pos = startS + std::fmod (t.pos - startS, juce::jmax (1.0, endS - startS));   // tenue : la boucle repart
                else t.trig = false;
            }
        }
        // événements après la fin du bloc (sécurité)
        if (hasEvents)
            for (; next < evCount; ++next)
                if (evs[(size_t) next].track == ti) applyEvent (t, evs[(size_t) next], ppqStart + (double) n / spb);
    }
    evCount = 0;
}

void MS2Loops::capture (const float* L, const float* R, int n, double ppqStart, double bpm, double sr, bool playing)
{
    const int st = bState.load();
    if (st != armed && st != recording) return;
    auto abortWith = [this] (const char* why) { abortReason = why; bState = aborted; };

    if (st == armed)
    {
        if (! playing) return;                                  // attend PLAY
        if (std::abs (bpm - bTempo) > 0.01) { abortWith ("le tempo a change"); return; }
        if (bStartBeat < 0.0) bStartBeat = std::ceil (ppqStart / 4.0 - 1.0e-9) * 4.0;   // début de la mesure suivante
    }
    else
    {
        if (! playing) { abortWith ("la lecture s'est arretee"); return; }
        if (std::abs (bpm - bTempo) > 0.01) { abortWith ("le tempo a change"); return; }
    }

    const double spb = 60.0 / juce::jmax (1.0, bpm) * sr;
    const int total = bBuf.getNumSamples();
    float* dl = bBuf.getWritePointer (0);
    float* dr = bBuf.getWritePointer (1);
    for (int i = 0; i < n && bWritten < total; ++i)
    {
        const double beat = ppqStart + (double) i / spb;
        if (bState.load() == armed)
        {
            if (beat + 0.5 / spb < bStartBeat) continue;
            bState = recording;
        }
        dl[bWritten] = L[i];
        dr[bWritten] = R != nullptr ? R[i] : L[i];
        ++bWritten;
    }
    bProgress = (float) bWritten / (float) juce::jmax (1, total);
    if (bWritten >= total) bState = ready;
}
