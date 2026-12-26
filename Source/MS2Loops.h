#pragma once
/*
 * MODULE-SXT (ANKS Labs) : 8 pistes d'accompagnement (boucles WAV calées sur le tempo) et le bounce du synthé
 * vers une piste vide, sur le modèle de MODULAR. GPL-3.0-or-later.
 *
 * Les pistes ne sont modifiées que sous le verrou du moteur (MS2Processor::engineLock) : le thread audio
 * ne voit jamais une piste à moitié chargée.
 */
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <atomic>

struct LoopTrack
{
    juce::AudioBuffer<float> audio;     // stéréo
    juce::String name;
    juce::File file;
    int bars = 1;                       // longueur musicale : 1, 2, 4, 8 ou 16 mesures
    double offsetBeats = 0.0;           // décalage musical (bounce commencé en cours de séquence)
    bool mute = false, solo = false;
    float level = 0.8f;                 // 0..1 (gain = level^2 * 2)
    float env = 0.0f;                   // fondu (thread audio)
    bool has() const { return audio.getNumSamples() > 1; }
};

class MS2Loops
{
public:
    static constexpr int numTracks = 8;
    std::array<LoopTrack, numTracks> tracks;
    std::atomic<float> masterLevel { 0.8f };

    // thread audio : ajoute les boucles dans la sortie
    void render (float* L, float* R, int n, double ppqStart, double bpm, double sr, bool playing);

    // --- bounce : le synthé (avec ses effets) est capturé vers une piste vide, à partir de la mesure suivante
    enum BounceState { idle = 0, armed, recording, ready, aborted };
    std::atomic<int> bState { idle };
    std::atomic<int> bTarget { -1 }, bBars { 1 };
    std::atomic<float> bProgress { 0.0f };
    juce::AudioBuffer<float> bBuf;
    int bWritten = 0;
    double bStartBeat = -1.0, bTempo = 120.0;
    juce::String abortReason;

    void capture (const float* L, const float* R, int n, double ppqStart, double bpm, double sr, bool playing);

    static int barsFor (double seconds, double bpm);      // longueur estimée d'une boucle importée
};
