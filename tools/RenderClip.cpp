// Runs a recording through the plugin and writes what comes out: demos without opening a DAW.
//
// Usage: overgrow_render_clip <in.wav> <out.wav> [name=value ...]
//   preset="Nature Walk"   start from a factory preset
//   overgrow=0.6 ...       any knob, by parameter id (Parameters.h), with its plain value
//   tail=6                 seconds to keep going after the recording ends (default 4)
//   warmup=2               seconds of the recording's start played first and not kept, so the clip opens in full bloom
//   sounds=/some/folder    a sound folder instead of the starter kit built into the plugin
//
// Playback is a little random, like in a DAW: two runs never give quite the same clip.

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>

#include "Parameters.h"
#include "PluginProcessor.h"

#include <algorithm>
#include <cstdio>

namespace
{
constexpr int kBlockSize = 512;

int fail (const juce::String& why)
{
    std::fprintf (stderr, "%s\n", why.toRawUTF8());
    return 1;
}

bool readClip (const juce::File& file, juce::AudioBuffer<float>& audio, double& rate)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples == 0)
        return false;

    rate = reader->sampleRate;
    audio.setSize (2, static_cast<int> (reader->lengthInSamples));
    return reader->read (&audio, 0, audio.getNumSamples(), 0, true, true); // a mono file fills both sides
}

bool writeClip (const juce::File& file, const juce::AudioBuffer<float>& audio, double rate)
{
    file.deleteFile();
    std::unique_ptr<juce::OutputStream> stream (file.createOutputStream());
    if (stream == nullptr)
        return false;

    juce::WavAudioFormat wav;
    auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions {}
                                                   .withSampleRate (rate)
                                                   .withNumChannels (audio.getNumChannels())
                                                   .withBitsPerSample (24));
    return writer != nullptr && writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
}

/** Plays `length` samples of `input` from `start` (silence past its end) and returns what comes out. */
juce::AudioBuffer<float> play (OvergrowAudioProcessor& plugin, const juce::AudioBuffer<float>& input, int start, int length)
{
    juce::AudioBuffer<float> out (2, length), block (2, kBlockSize);
    juce::MidiBuffer midi;
    for (int done = 0; done < length; done += kBlockSize)
    {
        const int n = juce::jmin (kBlockSize, length - done);
        juce::AudioBuffer<float> view (block.getArrayOfWritePointers(), 2, n);
        view.clear();
        const int available = juce::jlimit (0, n, input.getNumSamples() - (start + done));
        for (int ch = 0; ch < 2 && available > 0; ++ch)
            view.copyFrom (ch, 0, input, ch, start + done, available);

        plugin.processBlock (view, midi);
        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom (ch, done, view, ch, 0, n);

        juce::Thread::sleep (1); // the loader thread needs time to fetch the next sounds, as it has in real time
    }
    return out;
}

/** Runs silence until every sound of the kit is loaded. */
bool waitForSounds (OvergrowAudioProcessor& plugin)
{
    const juce::AudioBuffer<float> silence (2, 0);
    const auto& telemetry = plugin.getTelemetry();
    int before = -1, still = 0;
    for (int i = 0; i < 400; ++i)
    {
        play (plugin, silence, 0, kBlockSize * 40);
        int loaded = 0;
        for (auto& pool : telemetry.poolSize)
            loaded += static_cast<int> (pool.load());
        still = loaded > 0 && loaded == before ? still + 1 : 0;
        before = loaded;
        if (still >= 8)
            return true;
    }
    return false;
}
} // namespace

int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI juceIsRunning;

    if (argc < 3)
        return fail ("usage: overgrow_render_clip <in.wav> <out.wav> [preset=\"Nature Walk\"] [tail=6] [overgrow=0.6 ...]");

    const auto here = juce::File::getCurrentWorkingDirectory();
    juce::AudioBuffer<float> input;
    double rate = 0.0;
    if (! readClip (here.getChildFile (juce::String::fromUTF8 (argv[1])), input, rate))
        return fail ("can't read " + juce::String::fromUTF8 (argv[1]));

    juce::StringPairArray settings;
    for (int i = 3; i < argc; ++i)
    {
        const auto arg = juce::String::fromUTF8 (argv[i]);
        if (! arg.containsChar ('='))
            return fail ("not a name=value setting: " + arg);
        settings.set (arg.upToFirstOccurrenceOf ("=", false, false), arg.fromFirstOccurrenceOf ("=", false, false));
    }

    const auto take = [&settings] (const char* name, const juce::String& fallback)
    {
        const auto value = settings.getValue (name, fallback);
        settings.remove (name);
        return value;
    };
    const double tail = take ("tail", "4").getDoubleValue();
    const double warmup = take ("warmup", "0").getDoubleValue();
    const auto preset = take ("preset", {});
    const auto sounds = take ("sounds", {});

    OvergrowAudioProcessor plugin;
    plugin.setSoundFolder (sounds.isEmpty() ? juce::File() : here.getChildFile (sounds));

    if (preset.isNotEmpty())
    {
        const auto& list = overgrow::params::presets();
        const auto found = std::find_if (list.begin(), list.end(), [&] (const auto& p) { return preset.equalsIgnoreCase (p.name); });
        if (found == list.end())
            return fail ("no preset called " + preset);
        plugin.applyPreset (static_cast<int> (std::distance (list.begin(), found)));
    }

    // No AI generator and no surprises from it: the clip uses the sounds in the plugin.
    if (! settings.containsKey (overgrow::params::kAiSounds))
        settings.set (overgrow::params::kAiSounds, "0");
    for (const auto& id : settings.getAllKeys())
    {
        auto* knob = plugin.getParameters().getParameter (id);
        if (knob == nullptr)
            return fail ("no knob called " + id);
        knob->setValueNotifyingHost (knob->convertTo0to1 (settings[id].getFloatValue()));
    }

    plugin.enableAllBuses();
    plugin.setPlayConfigDetails (2, 2, rate, kBlockSize);
    plugin.prepareToPlay (rate, kBlockSize);
    if (! waitForSounds (plugin))
        return fail ("the plugin has no sounds to play (on Linux, build with OVERGROW_STARTER_DIR set to a .wav copy of the kit)");

    if (warmup > 0.0)
        play (plugin, input, 0, static_cast<int> (warmup * rate));
    const auto output = play (plugin, input, 0, input.getNumSamples() + static_cast<int> (tail * rate));
    plugin.releaseResources();

    if (! writeClip (here.getChildFile (juce::String::fromUTF8 (argv[2])), output, rate))
        return fail ("can't write " + juce::String::fromUTF8 (argv[2]));

    std::printf ("%s: %.1f s, peak %.1f dBFS (input %.1f dBFS)\n", argv[2], output.getNumSamples() / rate,
                 juce::Decibels::gainToDecibels (output.getMagnitude (0, output.getNumSamples())),
                 juce::Decibels::gainToDecibels (input.getMagnitude (0, input.getNumSamples())));
    return 0;
}
