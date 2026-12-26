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

void MS2Loops::render (float* L, float* R, int n, double ppqStart, double bpm, double sr, bool playing)
{
    bool anySolo = false;
    for (auto& t : tracks) anySolo = anySolo || (t.has() && t.solo);
    const double spb = 60.0 / juce::jmax (1.0, bpm) * sr;
    const float fade = (float) (1.0 - std::exp (-1.0 / (0.005 * sr)));    // fondu de 5 ms
    const float master = masterLevel.load();

    for (auto& t : tracks)
    {
        if (! t.has()) { t.env = 0.0f; continue; }
        const bool audible = playing && ! t.mute && (! anySolo || t.solo);
        const float target = audible ? 1.0f : 0.0f;
        if (! audible && t.env < 1.0e-4f) { t.env = 0.0f; continue; }

        const int len = t.audio.getNumSamples();
        const float* a = t.audio.getReadPointer (0);
        const float* b = t.audio.getReadPointer (t.audio.getNumChannels() > 1 ? 1 : 0);
        const double loopBeats = 4.0 * t.bars;
        const float gain = (t.level / 0.8f) * (t.level / 0.8f) * (master / 0.8f) * (master / 0.8f);
        for (int i = 0; i < n; ++i)
        {
            t.env += (target - t.env) * fade;
            double beat = std::fmod (ppqStart + (double) i / spb - t.offsetBeats, loopBeats);
            if (beat < 0.0) beat += loopBeats;
            const double pos = beat / loopBeats * (double) len;
            const int i0 = juce::jlimit (0, len - 1, (int) pos);
            const int i1 = (i0 + 1) % len;
            const float fr = (float) (pos - (double) i0);
            const float g = gain * t.env;
            L[i] += g * (a[i0] + (a[i1] - a[i0]) * fr);
            if (R != nullptr) R[i] += g * (b[i0] + (b[i1] - b[i0]) * fr);
        }
    }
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
