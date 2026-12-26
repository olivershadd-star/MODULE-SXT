/*
 * MS2 (ANKS Labs) : fabrication des sons dans le moteur Surge. GPL-3.0-or-later.
 */
#include "MS2Presets.h"
#include "MSEGModulationHelper.h"
#include <cmath>

//==============================================================================
// Réglages de bas niveau
//==============================================================================
void MS2Builder::setPlain (Parameter& p, float v)
{
    if (p.valtype == vt_float)
        p.val.f = juce::jlimit (p.val_min.f, p.val_max.f, v);
    else if (p.valtype == vt_int)
        p.val.i = juce::jlimit (p.val_min.i, p.val_max.i, (int) std::round (v));
    else
        p.val.b = v > 0.5f;
}

void MS2Builder::setInt (Parameter& p, int v) { setPlain (p, (float) v); }
void MS2Builder::setBool (Parameter& p, bool v) { p.val.b = v; }

static float amp (float linear) { return std::cbrt (juce::jmax (0.0f, linear)); }          // niveaux Surge : gain = valeur^3
static float log2s (float seconds) { return std::log2 (juce::jmax (0.0001f, seconds)); }

//==============================================================================
void MS2Builder::oscType (int o, int type)
{
    auto& osc = sc().osc[o];
    osc.type.val.i = type;
    patch().update_controls (false, &osc);
}

void MS2Builder::unison (int o, int voices, float detuneCents)
{
    // les oscillateurs de Surge qui ont un unisson le gardent en p5 (désaccord) / p6 (voix)
    const int t = sc().osc[o].type.val.i;
    if (t == ot_classic || t == ot_modern || t == ot_alias || t == ot_sine)
    {
        setPlain (oscP (o, 5), detuneCents / 100.0f);
        setInt (oscP (o, 6), voices);
    }
}

void MS2Builder::oscPitch (int o, int octave, float semitones)
{
    setInt (sc().osc[o].octave, octave);
    setPlain (sc().osc[o].pitch, semitones);
}

void MS2Builder::level (int o, float v)
{
    Parameter* ps[] = { &sc().level_o1, &sc().level_o2, &sc().level_o3 };
    Parameter* mutes[] = { &sc().mute_o1, &sc().mute_o2, &sc().mute_o3 };
    setPlain (*ps[o], amp (v));
    setBool (*mutes[o], v <= 0.0f);
}

void MS2Builder::noise (float v)
{
    setPlain (sc().level_noise, amp (v));
    setBool (sc().mute_noise, v <= 0.0f);
}

void MS2Builder::ring12 (float v)
{
    setPlain (sc().level_ring_12, amp (v));
    setBool (sc().mute_ring_12, v <= 0.0f);
}

void MS2Builder::fm (int routing, float depth)
{
    setInt (sc().fm_switch, routing);
    sc().fm_depth.set_value_f01 (juce::jlimit (0.0f, 1.0f, depth));
}

void MS2Builder::filter (int f, int type, float hz, float reso, float envSemis, int subtype)
{
    auto& fu = sc().filterunit[f];
    setInt (fu.type, type);
    setInt (fu.subtype, subtype);
    setPlain (fu.cutoff, 12.0f * std::log2 (juce::jmax (14.0f, hz) / 440.0f));
    setPlain (fu.resonance, reso);
    setPlain (fu.envmod, envSemis);
}

void MS2Builder::filterConfig (int cfg) { setInt (sc().filterblock_configuration, cfg); }

void MS2Builder::shaper (int type, float driveDb)
{
    setInt (sc().wsunit.type, type);
    setPlain (sc().wsunit.drive, driveDb);
}

void MS2Builder::keytrack (int f, float amount) { setPlain (sc().filterunit[f].keytrack, amount); }

void MS2Builder::env (int e, float a, float d, float s, float r)
{
    auto& en = sc().adsr[e];
    setPlain (en.a, log2s (a));
    setPlain (en.d, log2s (d));
    setPlain (en.s, s);
    setPlain (en.r, log2s (r));
}

void MS2Builder::lfo (int l, int shape, float hz, float amount)
{
    auto& lf = sc().lfo[l];
    setInt (lf.shape, shape);
    lf.rate.temposync = false;
    setPlain (lf.rate, std::log2 (juce::jmax (0.01f, hz)));
    setPlain (lf.magnitude, amount);
}

void MS2Builder::lfoSync (int l, float beats)
{
    // vitesse synchronisée de Surge : fréquence = 2^valeur * tempo / 120  ->  valeur = log2(2 / temps par cycle)
    auto& lf = sc().lfo[l];
    lf.rate.temposync = true;
    setPlain (lf.rate, std::log2 (2.0f / juce::jmax (0.03125f, beats)));
}

void MS2Builder::lfoUnipolar (int l, bool u) { setBool (sc().lfo[l].unipolar, u); }

void MS2Builder::mseg (int l, const std::vector<std::array<float, 3>>& ptsIn, int mode)
{
    auto* ms = &patch().msegs[0][l];
    std::vector<std::array<float, 3>> pts (ptsIn);
    if (pts.size() < 2)
        pts = { { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } };
    if (mode == 2)                       // aller-retour : la courbe, puis la même à l'envers, sur une période
    {
        std::vector<std::array<float, 3>> pp;
        for (auto p : pts) pp.push_back ({ p[0] * 0.5f, p[1], p[2] });
        for (int i = (int) pts.size() - 2; i >= 0; --i)
            pp.push_back ({ 1.0f - pts[(size_t) i][0] * 0.5f, pts[(size_t) i][1], -pts[(size_t) i][2] });
        pts = pp;
    }

    // segments linéaires ; un segment courbé est découpé en 4 morceaux qui suivent la même tension que MS2
    auto shapeT = [] (float u, float t)
    {
        if (std::abs (t) < 0.001f) return u;
        const float k = t * 7.0f;
        return (std::exp (k * u) - 1.0f) / (std::exp (k) - 1.0f);
    };
    std::vector<std::pair<float, float>> nodes;          // (durée, valeur de départ)
    for (size_t i = 0; i + 1 < pts.size(); ++i)
    {
        const auto& a = pts[i];
        const auto& b = pts[i + 1];
        const float w = juce::jmax (0.0f, b[0] - a[0]);
        const int pieces = std::abs (a[2]) > 0.001f ? 4 : 1;
        for (int k = 0; k < pieces; ++k)
        {
            const float u = (float) k / (float) pieces;
            nodes.push_back ({ w / (float) pieces, a[1] + (b[1] - a[1]) * shapeT (u, a[2]) });
        }
    }
    const float lastV = pts.back()[1];

    Surge::MSEG::clearMSEG (ms);
    ms->editMode = MSEGStorage::LFO;
    ms->endpointMode = MSEGStorage::FREE;
    ms->loopMode = mode == 1 ? MSEGStorage::ONESHOT : MSEGStorage::LOOP;
    int n = 0;
    for (auto& nd : nodes)
    {
        if (nd.first <= 1.0e-5f || n >= max_msegs) continue;
        auto& sg = ms->segments[(size_t) n++];
        sg.type = MSEGStorage::segment::LINEAR;
        sg.duration = nd.first;
        sg.v0 = nd.second;
        sg.cpduration = 0.5f;
        sg.cpv = 0.0f;
    }
    if (n == 0)
    {
        auto& sg = ms->segments[0];
        sg.type = MSEGStorage::segment::LINEAR;
        sg.duration = 1.0f;
        sg.v0 = lastV;
        n = 1;
    }
    ms->n_activeSegments = n;
    // la valeur d'arrivée du dernier segment = départ du suivant (bouclé) ; en mode libre, nv1 du dernier = valeur finale
    for (int i = 0; i < n; ++i)
        ms->segments[(size_t) i].nv1 = i + 1 < n ? ms->segments[(size_t) i + 1].v0 : lastV;
    Surge::MSEG::rebuildCache (ms);
    setInt (sc().lfo[l].shape, lt_mseg);
}

void MS2Builder::mod (Parameter& dest, modsources src, float depth01, int index)
{
    if (std::abs (depth01) < 1.0e-5f)
        return;
    synth.setModDepth01 (dest.id, src, 0, index, juce::jlimit (-1.0f, 1.0f, depth01));
}

void MS2Builder::mono (bool m, float glideSeconds)
{
    setInt (sc().polymode, m ? pm_mono_st : pm_poly);
    setPlain (sc().portamento, glideSeconds > 0.001f ? log2s (glideSeconds) : sc().portamento.val_min.f);
}

void MS2Builder::volume (float linear) { setPlain (sc().volume, amp (linear)); }

void MS2Builder::bend (int semis)
{
    setPlain (sc().pbrange_up, (float) semis);
    setPlain (sc().pbrange_dn, (float) semis);
}

void MS2Builder::fx (int slot, int type)
{
    auto& t = patch().fx[slot].type;
    synth.setParameter01 (synth.idForParameter (&t), t.value_to_normalized ((float) type), false, true);
    synth.loadFx (false, false);
}

void MS2Builder::fxParam (int slot, const char* nameContains, float value01)
{
    for (auto& p : patch().fx[slot].p)
        if (p.ctrltype != ct_none && juce::String (p.get_name()).containsIgnoreCase (nameContains))
        {
            p.set_value_f01 (juce::jlimit (0.0f, 1.0f, value01));
            return;
        }
}

void MS2Builder::macroName (int m, const char* name)
{
    strncpy (patch().CustomControllerLabel[m], name, CUSTOM_CONTROLLER_LABEL_SIZE - 1);
    patch().CustomControllerLabel[m][CUSTOM_CONTROLLER_LABEL_SIZE - 1] = 0;
}

//==============================================================================
// Presets d'usine : seulement l'Init du moteur Surge (les sons viennent de la bibliothèque Surge)
//==============================================================================
const std::vector<MS2Presets::Def>& MS2Presets::factory()
{
    static const std::vector<Def> defs = {
        { "Init", "INIT", [] (MS2Builder& b) { b.oscType (0, ot_classic); b.level (1, 0.001f); b.level (2, 0.001f); } },
    };
    return defs;
}
