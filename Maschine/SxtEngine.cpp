// Voir SxtEngine.h.
#include "SxtEngine.h"
#include <cstdlib>
#include "sst/plugininfra/cpufeatures.h"

extern "C" const char sxt_sounds[], sxt_sounds_end[];

namespace sxt {
namespace {

juce::String tidyFamily(const juce::String& name) {
    const auto low = name.toLowerCase().replace(" / ", "/");
    return low.startsWith("idm") ? "IDM" + low.substring(3)
                                 : low.substring(0, 1).toUpperCase() + low.substring(1);
}
// En-tete fxp de Surge : 60 octets, la taille du son dans les quatre derniers.
bool unwrap(const juce::MemoryBlock& file, juce::MemoryBlock& raw) {
    const auto* d = static_cast<const char*>(file.getData());
    if (file.getSize() < 64 || memcmp(d, "CcnK", 4) != 0 || memcmp(d + 16, "cjs3", 4) != 0)
        return false;
    const size_t size = juce::ByteOrder::bigEndianInt(d + 56);
    if (size == 0 || 60 + size > file.getSize())
        return false;
    raw.replaceAll(d + 60, size);
    return true;
}
} // namespace

const std::vector<Family>& soundBank() {
    static const std::vector<Family> bank = [] {
        std::vector<Family> made;
        juce::ZipFile zip(new juce::MemoryInputStream(sxt_sounds, size_t(sxt_sounds_end - sxt_sounds), false),
                          true);
        const auto read = [&zip](const juce::String& path) {
            juce::MemoryBlock data;
            if (const auto* entry = zip.getEntry(path))
                if (const std::unique_ptr<juce::InputStream> in{zip.createStreamForEntry(*entry)})
                    in->readIntoMemoryBlock(data);
            return data;
        };
        for (const auto& line : juce::StringArray::fromLines(read("liste.tsv").toString())) {
            const auto parts = juce::StringArray::fromTokens(line, "\t", "");
            Sound sound;
            if (line.startsWith("#") || parts.size() < 4 || !unwrap(read(parts[3].trim()), sound.raw))
                continue;
            sound.name = parts[2].trim();
            const auto family = tidyFamily(parts[0]);
            if (made.empty() || made.back().name != family)
                made.push_back({family, {}});
            made.back().sounds.push_back(std::move(sound));
        }
        return made;
    }();
    return bank;
}

Engine::Engine() : juce::Thread("MODULE-SXT sons") {
    // Surge refuse de demarrer sans dossier personnel : lui en donner un si la machine n'en annonce pas.
    const char* home = std::getenv("HOME");
    if (home == nullptr || *home == 0)
        setenv("HOME", "/tmp", 1);
    surge = std::make_unique<SurgeSynthesizer>(this, SurgeStorage::skipPatchLoadDataPathSentinel);
    surge->setSamplerate(48000);
    surge->time_data.tempo = 120;
    kept.ensureSize(8192);
    install(soundBank()[0].sounds[0].raw);
    loaded = 0;
    startThread();
}

Engine::~Engine() {
    signalThreadShouldExit();
    wake.signal();
    stopThread(5000);
}

void Engine::prepare(double newRate) {
    const juce::ScopedLock reader(loadLock);
    const juce::ScopedLock guard(engineLock);
    rate = newRate;
    surge->setSamplerate(float(rate));
    silent = 0;
    asleep = false;
}

void Engine::request(int family, int sound) {
    const auto& bank = soundBank();
    family = juce::jlimit(0, int(bank.size()) - 1, family);
    sound = juce::jlimit(0, int(bank[size_t(family)].sounds.size()) - 1, sound);
    wanted = family * 1000 + sound;
}

// A faire pendant que le moteur attend : meme chargement que la version Windows.
void Engine::install(const juce::MemoryBlock& raw) {
    surge->enqueuePatchForLoad(raw.getData(), int(raw.getSize()));
    surge->processAudioThreadOpsWhenAudioEngineUnavailable(true);
    surge->refresh_editor = false;
    ++loadCount;
}

void Engine::load(const juce::MemoryBlock& raw, int family, int sound) {
    const juce::ScopedLock reader(loadLock);
    const juce::ScopedLock guard(engineLock);
    install(raw);
    request(family, sound);
    loaded = wanted.load();
    waiting = false;
    asleep = false;
}

juce::MemoryBlock Engine::save() {
    const juce::ScopedLock reader(loadLock);
    surge->populateDawExtraState();
    void* data = nullptr;
    const auto size = surge->saveRaw(&data);
    return {data, size};
}

void Engine::run() {
    while (!threadShouldExit()) {
        wake.wait(-1);
        if (threadShouldExit() || !waiting)
            continue;
        const juce::ScopedLock reader(loadLock);
        const juce::ScopedLock guard(engineLock);
        if (!waiting)
            continue;
        const int now = wanted;
        install(soundBank()[size_t(now / 1000)].sounds[size_t(now % 1000)].raw);
        loaded = now;
        waiting = false;
    }
}

void Engine::play(const juce::MidiMessage& m) {
    const char channel = char(juce::jmax(0, m.getChannel() - 1));
    if (m.isNoteOn())
        surge->playNote(channel, char(m.getNoteNumber()), char(m.getVelocity()), 0, -1);
    else if (m.isNoteOff())
        surge->releaseNote(channel, char(m.getNoteNumber()), char(m.getVelocity()), -1);
    else if (m.isPitchWheel())
        surge->pitchBend(channel, m.getPitchWheelValue() - 8192);
    else if (m.isAllNotesOff() || m.isAllSoundOff())
        surge->allNotesOff();
    else if (m.isController())
        surge->channelController(channel, m.getControllerNumber(), m.getControllerValue());
    else if (m.isChannelPressure())
        surge->channelAftertouch(channel, m.getChannelPressureValue());
    else if (m.isAftertouch())
        surge->polyAftertouch(channel, m.getNoteNumber(), m.getAfterTouchValue());
}

void Engine::render(float* left, float* right, int count, const juce::MidiBuffer& midi) {
    auto next = midi.cbegin();
    for (int i = 0; i < count; ++i) {
        for (; next != midi.cend() && (*next).samplePosition <= i; ++next)
            play((*next).getMessage());
        if (place == 0) {
            surge->process_input = false;
            surge->process();
            surge->time_data.ppqPos += double(BLOCK_SIZE) * surge->time_data.tempo / (60 * rate);
        }
        left[i] = surge->output[0][place];
        right[i] = surge->output[1][place];
        place = (place + 1) & (BLOCK_SIZE - 1);
    }
    for (; next != midi.cend(); ++next)
        play((*next).getMessage());
}

// Pendant un changement de son : silence, et les notes attendent.
void Engine::keep(juce::MidiBuffer& midi, juce::AudioBuffer<float>& audio) {
    for (const auto each : midi)
        if (kept.getNumEvents() < 256)
            kept.addEvent(each.getMessage(), 0);
    midi.clear();
    audio.clear();
}

void Engine::process(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi, const Transport& transport,
                     std::function<void()> turnKnobs) {
    const auto state = sst::plugininfra::cpufeatures::FPUStateGuard();
    const juce::ScopedTryLock guard(engineLock);
    if (!guard.isLocked() || waiting) {
        keep(midi, audio);
        return;
    }
    if (!surge->audio_processing_active)
        surge->stopSound();
    surge->audio_processing_active = true;
    turnKnobs();
    surge->time_data.tempo = transport.tempo;
    if (transport.playing)
        surge->time_data.ppqPos = transport.quarters;
    surge->resetStateFromTimeData();

    const int count = audio.getNumSamples();
    const bool change = wanted != loaded;
    if (asleep && midi.isEmpty() && kept.isEmpty() && !change) {
        surge->time_data.ppqPos += count * transport.tempo / (60 * rate);
        audio.clear();
        return;
    }
    asleep = false;
    if (change) { // le son en cours s'efface sur un bloc, puis le chargement commence
        static const juce::MidiBuffer none;
        render(audio.getWritePointer(0), audio.getWritePointer(1), count, none);
        audio.applyGainRamp(0, count, 1, 0);
        for (const auto each : midi)
            kept.addEvent(each.getMessage(), 0);
        midi.clear();
        waiting = true;
        wake.signal();
        return;
    }
    for (const auto each : kept)
        play(each.getMessage());
    kept.clear();
    render(audio.getWritePointer(0), audio.getWritePointer(1), count, midi);
    midi.clear();
    const bool quiet = surge->polydisplay == 0 && audio.getMagnitude(0, count) < 1e-6f;
    silent = quiet ? silent + count : 0;
    asleep = silent > int(rate * 5);
}

} // namespace sxt
