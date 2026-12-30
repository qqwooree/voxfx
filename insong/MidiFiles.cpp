#include "MidiFiles.h"

namespace midifiles
{
static double polyphony (const music::Notes& notes)     // how many notes sound at once, on average, while something sounds
{
    double sum = 0.0, end = 0.0, covered = 0.0;
    for (auto& n : notes)
    {
        sum += n.length;
        covered += juce::jmax (0.0, n.end() - juce::jmax (end, n.start));
        end = juce::jmax (end, n.end());
    }
    return covered > 0.0 ? sum / covered : 1.0;
}

Loaded read (const juce::File& file)
{
    Loaded result;
    if (file.getSize() <= 0 || file.getSize() > 8 * 1024 * 1024) { result.error = "size"; return result; }
    juce::FileInputStream in (file);
    juce::MidiFile midi;
    if (! in.openedOk() || ! midi.readFrom (in, true)) { result.error = "not a MIDI file"; return result; }
    const int format = midi.getTimeFormat();
    if (format < 0) midi.convertTimestampTicksToSeconds();
    const double perBeat = format > 0 ? (double) format : 0.5;      // frames per second instead of beats: count two beats a second

    juce::MidiMessageSequence tempo, metre;
    midi.findAllTempoEvents (tempo);
    midi.findAllTimeSigEvents (metre);
    if (tempo.getNumEvents() > 0 && tempo.getEventPointer (0)->message.getTempoSecondsPerQuarterNote() > 0.0)
        result.bpm = juce::jlimit (20.0, 400.0, 60.0 / tempo.getEventPointer (0)->message.getTempoSecondsPerQuarterNote());
    if (metre.getNumEvents() > 0)
    {
        int top = 4, bottom = 4;
        metre.getEventPointer (0)->message.getTimeSignatureInfo (top, bottom);
        const int beats = bottom > 0 ? top * 4 / bottom : 4;
        if (beats >= 2 && beats <= 7 && top * 4 % bottom == 0) result.beatsPerBar = beats;
    }

    // one voice per track and channel: files of type 0 keep everything in one track
    struct Voice { music::Notes notes; juce::String name; };
    std::vector<Voice> voices;
    for (int t = 0; t < midi.getNumTracks(); ++t)
    {
        const auto& track = *midi.getTrack (t);
        juce::String name;
        std::array<Voice, 17> byChannel;
        for (auto* e : track)
        {
            if (e->message.isTrackNameEvent()) name = e->message.getTextFromTextMetaEvent();
            if (! e->message.isNoteOn() || e->message.getChannel() == 10) continue;
            const double start = e->message.getTimeStamp() / perBeat;
            const double end = e->noteOffObject != nullptr ? e->noteOffObject->message.getTimeStamp() / perBeat : start + 0.25;
            byChannel[(size_t) e->message.getChannel()].notes.push_back ({ start, juce::jmax (0.05, end - start), e->message.getNoteNumber(), e->message.getFloatVelocity() });
        }
        for (auto& v : byChannel)
            if (! v.notes.empty()) { v.name = name; voices.push_back (std::move (v)); }
    }
    if (voices.empty()) { result.error = "no notes"; return result; }
    size_t best = 0;
    double top = -1.0e9;
    for (size_t i = 0; i < voices.size(); ++i)
    {
        const auto& v = voices[i];
        double mean = 0.0;
        for (auto& n : v.notes) mean += (double) n.pitch / (double) v.notes.size();
        double s = juce::jmin (84.0, mean) - 14.0 * juce::jmin (3.0, polyphony (v.notes) - 1.0) - (v.notes.size() < 4 ? 25.0 : 0.0);
        if (v.name.containsIgnoreCase ("melod") || v.name.containsIgnoreCase ("lead") || v.name.containsIgnoreCase (juce::String::fromUTF8 ("мелод"))) s += 40.0;
        if (v.name.startsWithIgnoreCase ("melod")) s += 20.0;          // not the "Second melody" of our own files
        if (s > top) { top = s; best = i; }
    }
    result.notes = std::move (voices[best].notes);
    return result;
}

bool write (const juce::File& file, const std::vector<Track>& tracks, double beats, double bpm, int beatsPerBar)
{
    constexpr int ticks = 960;
    juce::MidiFile midi;
    midi.setTicksPerQuarterNote (ticks);
    for (size_t i = 0; i < tracks.size(); ++i)
    {
        juce::MidiMessageSequence s;
        s.addEvent (juce::MidiMessage::textMetaEvent (3, tracks[i].name), 0.0);
        if (i == 0)
        {
            s.addEvent (juce::MidiMessage::timeSignatureMetaEvent (beatsPerBar, 4), 0.0);
            s.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / juce::jmax (20.0, bpm))), 0.0);
        }
        const int channel = tracks[i].channel > 0 ? tracks[i].channel : juce::jmin (9, (int) i + 1);
        for (auto& n : *tracks[i].notes)
        {
            s.addEvent (juce::MidiMessage::noteOn (channel, n.pitch, juce::jlimit (0.01f, 1.0f, n.velocity)), std::round (n.start * ticks));
            s.addEvent (juce::MidiMessage::noteOff (channel, n.pitch), std::round (n.end() * ticks));
        }
        s.sort();
        s.updateMatchedPairs();
        s.addEvent (juce::MidiMessage::endOfTrack(), std::round (beats * ticks));
        midi.addTrack (s);
    }
    if (! file.getParentDirectory().createDirectory()) return false;
    juce::TemporaryFile temp (file);
    {
        juce::FileOutputStream out (temp.getFile());
        if (! out.openedOk() || ! midi.writeTo (out, tracks.size() > 1 ? 1 : 0)) return false;
    }
    return temp.overwriteTargetFileWithTemporary();
}
}
