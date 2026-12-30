#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>

// The sounds Insong shows its ideas with: a bell for the melody, a warm chord, an 808, a soft lead
// and a small drum kit. All of it is calculated, there are no samples in here.
class InsongSynth
{
public:
    enum Sound { melody, chords, bass, second, kick, snare, hat, open, perc, numSounds };

    InsongSynth() { levels.fill (1.0f); smooth.fill (1.0f); }
    void prepare (double sampleRate, int blockSize);
    // gate in samples; a negative one is held until noteOff
    void noteOn (Sound, int pitch, float velocity, int offset, int gate);
    void noteOff (Sound, int pitch, int offset);
    void releaseAll();
    void render (juce::AudioBuffer<float>&, int start, int count);   // adds to the buffer
    void setLevel (Sound s, float level) { levels[(size_t) s] = level; }

private:
    struct Voice
    {
        bool on = false, held = false;
        Sound sound = melody;
        int pitch = 0, wait = 0, gate = 0, age = 0, fadeOut = -1;
        float velocity = 0.0f, amp = 0.0f, env = 0.0f, tone = 0.0f, pan = 0.0f;
        double phase[3] = {}, step = 0.0;
        float low[4] = {};
        juce::uint32 noise = 1;
        bool released = false;
    };
    void renderDrum (Voice&, float* l, float* r, float* sendL, float* sendR, int from, int count);
    void renderVoice (Voice&, float* l, float* r, float* sendL, float* sendR, int count);

    std::array<Voice, 64> voices;
    std::array<float, numSounds> levels, smooth;
    double rate = 44100.0;
    int counter = 0;
    juce::AudioBuffer<float> send;
    juce::Reverb reverb;
};
