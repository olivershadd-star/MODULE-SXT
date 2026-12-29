#pragma once
/*
 * MODULE-SXT (ANKS Labs) : les 8 macros, reprises de MODULAR.
 * Chaque macro a quatre façons de bouger : le potard (manuel), un geste enregistré qui se rejoue (REC),
 * un LFO (sinus, triangle, scie, carré ; calé sur les mesures ou libre en Hz) ou un dessin (1 à 4 mesures).
 * Sa sortie, bornée par Minimum / Maximum, pilote la macro du moteur Surge, qui module les réglages
 * qu'on lui a assignés. GPL-3.0-or-later.
 */
#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include "DrawingCurve.h"

namespace anks::performance
{
constexpr int points = 512;

struct Macro
{
    int mode = 0, shape = 0, cc = -1, channel = 0;          // mode : 0 manuel / geste, 1 LFO, 2 dessin
    Drawing drawing;
    double low = 0, high = 1, cycles = 1, hz = 1, depth = 1;
    bool sync = true, record = false, recording = false, hasCurve = false;
    std::array<float, points> curve {};
    double started = 0, lastPosition = 0;
    int lastBin = 0;
    float lastValue = 0;

    void clear() { hasCurve = false; record = recording = false; }

    // repris tel quel de MODULAR (PerformanceCore.h)
    double evaluate (double manual, double beat, double seconds, bool play)
    {
        double pos = std::fmod (std::max (0., beat) / 4., 1.);
        if (record && play && ! recording)
        {
            curve.fill (float (manual));
            started = beat;
            lastPosition = pos;
            lastBin = int (pos * points) % points;
            lastValue = float (manual);
            recording = true;
            hasCurve = true;
            record = false;
        }
        if (recording)
        {
            if (! play)
                recording = false;
            else
            {
                int bin = int (pos * points) % points;
                int distance = (bin - lastBin + points) % points;
                for (int n = 1; n <= distance; ++n)
                    curve[size_t ((lastBin + n) % points)] = lastValue + (float (manual) - lastValue) * float (n) / std::max (1, distance);
                curve[size_t (bin)] = float (manual);
                lastBin = bin;
                lastValue = float (manual);
                if (beat - started >= 4 - 1e-8)
                    recording = false;
                return low + (high - low) * manual;
            }
        }
        double value = manual;
        if (mode == 2 && play)
        {
            const double length = 4. * std::clamp (drawing.bars, 1, drawMaxBars);
            value = drawing.at (std::fmod (std::max (0., beat), length) / length);
        }
        else if (mode == 1)
        {
            double phase = sync ? beat / (4 * std::max (.0625, cycles)) : seconds * hz;
            phase -= std::floor (phase);
            double wave = shape == 1 ? 1 - std::abs (phase * 2 - 1)
                        : shape == 2 ? phase
                        : shape == 3 ? (phase < .5 ? 1 : 0)
                                     : .5 - .5 * std::cos (6.283185307179586 * phase);
            value = .5 + (wave - .5) * depth * manual;
        }
        else if (hasCurve && play)
        {
            double x = pos * points;
            int i = int (x) % points;
            value = curve[size_t (i)] + (curve[size_t ((i + 1) % points)] - curve[size_t (i)]) * (x - std::floor (x));
        }
        return std::clamp (low + (high - low) * value, 0., 1.);
    }
};

// Sauvegarde (le dessin détaillé reprend le format de MODULAR)
inline juce::ValueTree saveMacro (const Macro& m, int index)
{
    juce::ValueTree t ("MACRO");
    t.setProperty ("i", index, nullptr);
    t.setProperty ("mode", m.mode, nullptr);
    t.setProperty ("shape", m.shape, nullptr);
    t.setProperty ("cc", m.cc, nullptr);
    t.setProperty ("channel", m.channel, nullptr);
    t.setProperty ("low", m.low, nullptr);
    t.setProperty ("high", m.high, nullptr);
    t.setProperty ("cycles", m.cycles, nullptr);
    t.setProperty ("hz", m.hz, nullptr);
    t.setProperty ("depth", m.depth, nullptr);
    t.setProperty ("sync", m.sync, nullptr);
    if (m.hasCurve)
        t.setProperty ("curve", juce::MemoryBlock (m.curve.data(), m.curve.size() * sizeof (float)).toBase64Encoding(), nullptr);
    const auto& d = m.drawing;
    t.setProperty ("drawBars", d.bars, nullptr);
    t.setProperty ("drawShape", d.shape, nullptr);
    t.setProperty ("drawValues", juce::MemoryBlock (d.value.data(), d.value.size() * sizeof (float)).toBase64Encoding(), nullptr);
    juce::String pts;
    for (bool b : d.point) pts << (b ? "1" : "0");
    t.setProperty ("drawPoints", pts, nullptr);
    t.setProperty ("drawLocked", d.locked, nullptr);
    if (d.detailed)
    {
        t.setProperty ("drawDetail", 1, nullptr);
        t.setProperty ("drawSmoothPass", d.smoothPass, nullptr);
        t.setProperty ("drawTable", juce::MemoryBlock (d.table.data(), d.table.size() * sizeof (float)).toBase64Encoding(), nullptr);
        for (int i = 0; i < d.nodeCount; ++i)
        {
            const auto& p = d.nodes[size_t (i)];
            juce::ValueTree node ("DRAW_NODE");
            node.setProperty ("x", p.x, nullptr);
            node.setProperty ("y", p.y, nullptr);
            node.setProperty ("tension", p.tension, nullptr);
            node.setProperty ("form", p.form, nullptr);
            t.addChild (node, -1, nullptr);
        }
    }
    return t;
}

inline void loadMacro (const juce::ValueTree& t, Macro& m)
{
    m = Macro {};
    m.mode = juce::jlimit (0, 2, (int) t.getProperty ("mode", 0));
    m.shape = juce::jlimit (0, 3, (int) t.getProperty ("shape", 0));
    m.cc = (int) t.getProperty ("cc", -1);
    m.channel = (int) t.getProperty ("channel", 0);
    m.low = juce::jlimit (0.0, 1.0, (double) t.getProperty ("low", 0.0));
    m.high = juce::jlimit (0.0, 1.0, (double) t.getProperty ("high", 1.0));
    m.cycles = juce::jlimit (0.0625, 16.0, (double) t.getProperty ("cycles", 1.0));
    m.hz = juce::jlimit (0.01, 20.0, (double) t.getProperty ("hz", 1.0));
    m.depth = juce::jlimit (0.0, 1.0, (double) t.getProperty ("depth", 1.0));
    m.sync = (bool) t.getProperty ("sync", true);
    juce::MemoryBlock mb;
    if (t.hasProperty ("curve") && mb.fromBase64Encoding (t["curve"].toString()) && mb.getSize() == m.curve.size() * sizeof (float))
    {
        std::memcpy (m.curve.data(), mb.getData(), mb.getSize());
        m.hasCurve = true;
    }
    auto& d = m.drawing;
    d.bars = juce::jlimit (1, drawMaxBars, (int) t.getProperty ("drawBars", 1));
    d.shape = juce::jlimit (0, 2, (int) t.getProperty ("drawShape", 0));
    if (mb.fromBase64Encoding (t["drawValues"].toString()) && mb.getSize() == d.value.size() * sizeof (float))
        std::memcpy (d.value.data(), mb.getData(), mb.getSize());
    const auto pts = t["drawPoints"].toString();
    for (int i = 0; i < (int) d.point.size() && i < pts.length(); ++i) d.point[size_t (i)] = pts[i] == '1';
    d.locked = (bool) t.getProperty ("drawLocked", false);
    if ((bool) t.getProperty ("drawDetail", false) && mb.fromBase64Encoding (t["drawTable"].toString())
        && mb.getSize() == d.table.size() * sizeof (float))
    {
        std::memcpy (d.table.data(), mb.getData(), mb.getSize());
        d.detailed = true;
        d.smoothPass = juce::jlimit (0, 1000, (int) t.getProperty ("drawSmoothPass", 0));
        for (const auto& c : t)
            if (c.hasType ("DRAW_NODE") && d.nodeCount < drawNodeLimit)
            {
                auto& p = d.nodes[size_t (d.nodeCount++)];
                p.x = juce::jlimit (0.0f, 1.0f, (float) c["x"]);
                p.y = juce::jlimit (0.0f, 1.0f, (float) c["y"]);
                p.tension = juce::jlimit (-1.0f, 1.0f, (float) c["tension"]);
                p.form = juce::jlimit (0, 6, (int) c["form"]);
            }
        if (d.nodeCount == 1) d.nodeCount = 0;
    }
}
} // namespace anks::performance
