#include "VoxProcessorBase.h"

VoxProcessorBase::VoxProcessorBase (juce::AudioProcessorValueTreeState::ParameterLayout layout, const juce::String& productName)
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", std::move (layout)),
      name (productName)
{
    formatManager.registerBasicFormats();

    for (auto* p : getParameters())
        if (auto* wp = dynamic_cast<juce::AudioProcessorParameterWithID*> (p))
            apvts.addParameterListener (wp->paramID, this);

    status = "Drop a vocal here or press CAPTURE and play your DAW";
    startTimerHz (30);
}

VoxProcessorBase::~VoxProcessorBase()
{
    stopTimer();
    for (auto* p : getParameters())
        if (auto* wp = dynamic_cast<juce::AudioProcessorParameterWithID*> (p))
            apvts.removeParameterListener (wp->paramID, this);
}

//==============================================================================
void VoxProcessorBase::prepareToPlay (double sampleRate, int)
{
    const bool wasCapturing = capturing.exchange (false);
    currentSampleRate = sampleRate;
    captureBuffer.setSize (2, (int) (maxCaptureSeconds * sampleRate) + 1, false, true, false);
    captureWritePos = 0;
    if (wasCapturing)
        capturing = true;
}

bool VoxProcessorBase::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void VoxProcessorBase::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    // ---- transport / tempo ----
    bool hostPlaying = false, hasTransport = false;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            hasTransport = true;
            hostPlaying = pos->getIsPlaying();
            if (auto bpm = pos->getBpm())
            {
                hostBpm = *bpm;
                hostHasTempo = true;
            }
            if (auto ts = pos->getTimeSignature())
            {
                timeSigNum = juce::jmax (1, ts->numerator);
                timeSigDen = juce::jmax (1, ts->denominator);
            }
        }
    }

    // ---- capture ----
    const bool bypassed = isBypassed();

    if (capturing.load() && numIn > 0 && ! bypassed)
    {
        const bool record = hostPlaying || ! hasTransport;
        if (record)
        {
            const int pos = captureWritePos.load();
            const int room = captureBuffer.getNumSamples() - pos;
            const int n = juce::jmin (room, numSamples);
            if (n > 0)
            {
                captureBuffer.copyFrom (0, pos, buffer, 0, 0, n);
                captureBuffer.copyFrom (1, pos, buffer, juce::jmin (1, numIn - 1), 0, n);
                captureWritePos = pos + n;
            }
            if (n < numSamples)
                captureShouldFinish = true;   // buffer full
        }
        else if (wasHostPlaying.load() && captureWritePos.load() > 0)
        {
            captureShouldFinish = true;       // DAW stopped -> finish capture automatically
        }
    }
    wasHostPlaying = hostPlaying;

    // ---- preview playback (mixed on top of the track) ----
    const juce::SpinLock::ScopedTryLockType lock (clipLock);
    if (lock.isLocked() && playingClip != nullptr && ! clipFinished.load() && ! bypassed)
    {
        auto& clip = *playingClip;
        const int len = clip.buffer.getNumSamples();
        const double ratio = clip.rate / currentSampleRate;
        const auto* l = clip.buffer.getReadPointer (0);
        const auto* r = clip.buffer.getReadPointer (juce::jmin (1, clip.buffer.getNumChannels() - 1));

        for (int i = 0; i < numSamples; ++i)
        {
            const int i0 = (int) clipPos;
            if (i0 + 1 >= len)
            {
                clipFinished = true;
                break;
            }
            const float frac = (float) (clipPos - i0);
            const float sl = l[i0] + frac * (l[i0 + 1] - l[i0]);
            const float sr = r[i0] + frac * (r[i0 + 1] - r[i0]);

            if (numOut >= 2)
            {
                buffer.addSample (0, i, sl);
                buffer.addSample (1, i, sr);
            }
            else if (numOut == 1)
            {
                buffer.addSample (0, i, 0.5f * (sl + sr));
            }
            clipPos += ratio;
        }
        playPosSeconds = clipPos / clip.rate;
    }
}

//==============================================================================
void VoxProcessorBase::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets.size()))
        return;
    currentPreset = index;
    for (auto& [id, value] : presets[(size_t) index].values)
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    requestRender();
    sendChangeMessage();
}

//==============================================================================
void VoxProcessorBase::timerCallback()
{
    if (captureShouldFinish.exchange (false) && capturing.load())
        stopCapture();

    if (clipFinished.load())
    {
        Clip::Ptr old;
        {
            const juce::SpinLock::ScopedLockType sl (clipLock);
            old = playingClip;
            playingClip = nullptr;
            clipFinished = false;
        }
        playKind = PlayKind::none;
        sendChangeMessage();
    }

    if (renderPending.load())
        renderNow();
}

//==============================================================================
void VoxProcessorBase::startCapture()
{
    stopPlayback();
    captureWritePos = 0;
    captureShouldFinish = false;
    wasHostPlaying = false;
    capturing = true;
    setStatus ("Capturing... press play in your DAW (stops automatically when the DAW stops)");
}

void VoxProcessorBase::stopCapture()
{
    capturing = false;
    captureShouldFinish = false;
    const int n = captureWritePos.load();

    if (n < (int) (0.1 * currentSampleRate))
    {
        setStatus ("Nothing captured - press CAPTURE, then play your DAW");
        return;
    }

    juce::AudioBuffer<float> captured (2, n);
    captured.copyFrom (0, 0, captureBuffer, 0, 0, n);
    captured.copyFrom (1, 0, captureBuffer, 1, 0, n);

    const auto range = VoxDSP::findNonSilentRange (captured, currentSampleRate);
    if (range.isEmpty())
    {
        setStatus ("Captured audio was silent - is the plugin on the vocal track?");
        return;
    }

    juce::AudioBuffer<float> trimmed (2, range.getLength());
    trimmed.copyFrom (0, 0, captured, 0, range.getStart(), range.getLength());
    trimmed.copyFrom (1, 0, captured, 1, range.getStart(), range.getLength());
    setSource (std::move (trimmed), currentSampleRate, "Captured");
}

double VoxProcessorBase::getCapturedSeconds() const
{
    return captureWritePos.load() / juce::jmax (1.0, currentSampleRate);
}

//==============================================================================
void VoxProcessorBase::setSource (juce::AudioBuffer<float> buffer, double rate, const juce::String& description)
{
    stopPlayback();
    source = VoxDSP::toStereo (buffer);
    sourceRate = rate;
    words = VoxDSP::detectWords (source, sourceRate);
    selection = words.empty() ? juce::Range<int> (0, source.getNumSamples()) : words.front();

    status = description + juce::String::formatted (" - %.2f s, ", source.getNumSamples() / sourceRate)
             + juce::String ((int) words.size()) + " word(s) detected";
    renderNow();
}

void VoxProcessorBase::clearSource()
{
    stopPlayback();
    source.setSize (0, 0);
    result.setSize (0, 0);
    preview.setSize (0, 0);
    words.clear();
    selection = {};
    setStatus ("Drop a vocal here or press CAPTURE and play your DAW");
}

bool VoxProcessorBase::loadFile (const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr)
    {
        setStatus ("Can't read " + file.getFileName());
        return false;
    }

    const auto maxLen = (juce::int64) (maxCaptureSeconds * reader->sampleRate);
    const int len = (int) juce::jmin (reader->lengthInSamples, maxLen);
    juce::AudioBuffer<float> buf ((int) juce::jmax (1u, reader->numChannels), len);
    reader->read (&buf, 0, len, 0, true, true);
    setSource (std::move (buf), reader->sampleRate, file.getFileName());
    return true;
}

void VoxProcessorBase::setSelection (juce::Range<int> r)
{
    r = r.getIntersectionWith ({ 0, source.getNumSamples() });
    if (r.getLength() < (int) (0.01 * sourceRate))
        return;
    selection = r;
    renderNow();
}

int VoxProcessorBase::getCurrentWordIndex() const
{
    for (int i = 0; i < (int) words.size(); ++i)
        if (words[(size_t) i] == selection)
            return i;
    return -1;
}

void VoxProcessorBase::selectWord (int index)
{
    if (juce::isPositiveAndBelow (index, (int) words.size()))
        setSelection (words[(size_t) index]);
}

void VoxProcessorBase::selectNextWord (int delta)
{
    if (words.empty()) return;

    int idx = getCurrentWordIndex();
    if (idx < 0)
    {
        // pick the word nearest to the current selection start
        idx = 0;
        for (int i = 0; i < (int) words.size(); ++i)
            if (words[(size_t) i].getStart() <= selection.getStart())
                idx = i;
        if (delta > 0 && words[(size_t) idx].getStart() > selection.getStart())
            delta = 0;
    }
    selectWord (juce::jlimit (0, (int) words.size() - 1, idx + delta));
}

//==============================================================================
double VoxProcessorBase::getBpm() const
{
    const double m = manualBpm.load();
    return m > 0.0 ? m : hostBpm.load();
}

void VoxProcessorBase::setManualBpm (double bpm)
{
    manualBpm = juce::jlimit (30.0, 300.0, bpm);
    requestRender();
}

void VoxProcessorBase::clearManualBpm()
{
    manualBpm = 0.0;
    requestRender();
}

//==============================================================================
void VoxProcessorBase::renderNow()
{
    renderPending = false;

    if (! hasSource() || selection.isEmpty())
    {
        result.setSize (0, 0);
        preview.setSize (0, 0);
        sendChangeMessage();
        return;
    }

    juce::AudioBuffer<float> word (2, selection.getLength());
    word.copyFrom (0, 0, source, 0, selection.getStart(), selection.getLength());
    word.copyFrom (1, 0, source, 1, selection.getStart(), selection.getLength());

    int preRoll = 0;
    juce::AudioBuffer<float> newPreview;
    result = renderEffect (word, sourceRate, preRoll, newPreview);
    preview = newPreview.getNumSamples() > 0 ? std::move (newPreview) : result;
    resultPreRoll = preRoll;
    sendChangeMessage();
}

//==============================================================================
void VoxProcessorBase::startClip (juce::AudioBuffer<float> buffer, PlayKind kind)
{
    if (buffer.getNumSamples() < 2)
        return;

    Clip::Ptr clip (new Clip());
    clip->buffer = std::move (buffer);
    clip->rate = sourceRate;

    Clip::Ptr old;
    {
        const juce::SpinLock::ScopedLockType sl (clipLock);
        old = playingClip;
        playingClip = clip;
        clipPos = 0.0;
        clipFinished = false;
    }
    playPosSeconds = 0.0;
    playKind = kind;
    sendChangeMessage();
}

void VoxProcessorBase::playSelection()
{
    if (! hasSource() || selection.isEmpty()) return;
    juce::AudioBuffer<float> word (2, selection.getLength());
    word.copyFrom (0, 0, source, 0, selection.getStart(), selection.getLength());
    word.copyFrom (1, 0, source, 1, selection.getStart(), selection.getLength());
    startClip (std::move (word), PlayKind::selection);
}

void VoxProcessorBase::playPreview()
{
    if (renderPending.load() || preview.getNumSamples() == 0)
        renderNow();
    if (preview.getNumSamples() > 0)
        startClip (preview, PlayKind::preview);
}

void VoxProcessorBase::stopPlayback()
{
    Clip::Ptr old;
    {
        const juce::SpinLock::ScopedLockType sl (clipLock);
        old = playingClip;
        playingClip = nullptr;
        clipFinished = false;
    }
    playKind = PlayKind::none;
    playPosSeconds = 0.0;
}

//==============================================================================
juce::File VoxProcessorBase::getRendersFolder() const
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Aeth Renders");
}

juce::File VoxProcessorBase::exportResult (const juce::File& destination)
{
    if (renderPending.load())
        renderNow();
    if (result.getNumSamples() == 0)
    {
        setStatus ("Nothing to export yet - load or capture a vocal first");
        return {};
    }

    juce::File file = destination;
    if (file == juce::File())
    {
        auto folder = getRendersFolder();
        folder.createDirectory();
        const auto stamp = juce::Time::getCurrentTime().formatted ("%H%M%S");
        file = folder.getNonexistentChildFile (getExportPrefix() + "_" + juce::String (juce::roundToInt (getBpm())) + "bpm_" + stamp, ".wav");
    }
    file.deleteFile();

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> stream (file.createOutputStream());
    if (stream == nullptr)
    {
        setStatus ("Can't write " + file.getFullPathName());
        return {};
    }

    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream.get(), sourceRate, 2, 24, {}, 0));
    if (writer == nullptr)
        return {};
    stream.release();   // writer owns the stream now

    writer->writeFromAudioSampleBuffer (result, 0, result.getNumSamples());
    writer.reset();

    status = "Saved " + file.getFileName();
    if (resultPreRoll > 0)
        status += juce::String::formatted ("  (word starts at %.2f beats)", resultPreRoll / sourceRate * getBpm() / 60.0);
    sendChangeMessage();
    return file;
}

//==============================================================================
void VoxProcessorBase::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    juce::ValueTree extra ("VOXFX");
    extra.setProperty ("manualBpm", manualBpm.load(), nullptr);
    extra.setProperty ("includeWord", includeWordInExport, nullptr);
    extra.setProperty ("preset", currentPreset, nullptr);
    extra.setProperty ("selStart", selection.getStart(), nullptr);
    extra.setProperty ("selEnd", selection.getEnd(), nullptr);

    if (hasSource())
    {
        juce::MemoryBlock flacData;
        {
            juce::FlacAudioFormat flac;
            std::unique_ptr<juce::AudioFormatWriter> writer (
                flac.createWriterFor (new juce::MemoryOutputStream (flacData, false), sourceRate, 2, 24, {}, 0));
            if (writer != nullptr)
                writer->writeFromAudioSampleBuffer (source, 0, source.getNumSamples());
        }
        extra.setProperty ("rate", sourceRate, nullptr);
        extra.setProperty ("audio", flacData.toBase64Encoding(), nullptr);
    }

    state.appendChild (extra, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VoxProcessorBase::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr) return;

    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.isValid()) return;

    auto extra = state.getChildWithName ("VOXFX");
    if (extra.isValid())
        state.removeChild (extra, nullptr);

    if (state.hasType (apvts.state.getType()))
        apvts.replaceState (state);

    if (! extra.isValid()) return;

    manualBpm = (double) extra.getProperty ("manualBpm", 0.0);
    includeWordInExport = (bool) extra.getProperty ("includeWord", false);
    currentPreset = (int) extra.getProperty ("preset", 0);

    const auto audio = extra.getProperty ("audio").toString();
    if (audio.isEmpty()) return;

    juce::MemoryBlock flacData;
    if (! flacData.fromBase64Encoding (audio)) return;

    const double rate = extra.getProperty ("rate", 44100.0);
    const juce::Range<int> sel ((int) extra.getProperty ("selStart", 0), (int) extra.getProperty ("selEnd", 0));

    juce::WeakReference<VoxProcessorBase> weak (this);
    auto restore = [weak, flacData, rate, sel]
    {
        auto* self = weak.get();
        if (self == nullptr) return;
        juce::FlacAudioFormat flac;
        std::unique_ptr<juce::AudioFormatReader> reader (flac.createReaderFor (new juce::MemoryInputStream (flacData, false), true));
        if (reader == nullptr) return;
        juce::AudioBuffer<float> buf ((int) reader->numChannels, (int) reader->lengthInSamples);
        reader->read (&buf, 0, buf.getNumSamples(), 0, true, true);
        self->setSource (std::move (buf), rate, "Restored session audio");
        if (! sel.isEmpty())
            self->setSelection (sel);
    };

    if (juce::MessageManager::existsAndIsCurrentThread())
        restore();
    else
        juce::MessageManager::callAsync (restore);
}
