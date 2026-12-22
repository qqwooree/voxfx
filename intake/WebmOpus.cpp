#include "WebmOpus.h"
#include <opus.h>

namespace
{
// Matroska element ids
enum : juce::uint32
{
    idEbml = 0x1A45DFA3, idSegment = 0x18538067, idCluster = 0x1F43B675, idTracks = 0x1654AE6B, idTrackEntry = 0xAE,
    idTrackNumber = 0xD7, idCodec = 0x86, idCodecPrivate = 0x63A2, idSimpleBlock = 0xA3, idBlockGroup = 0xA0, idBlock = 0xA1,
    idDiscardPadding = 0x75A2, idCues = 0x1C53BB6B, idInfo = 0x1549A966, idTags = 0x1254C367, idSeekHead = 0x114D9B74
};

constexpr juce::int64 unknownSize = -1;

struct Reader
{
    juce::InputStream& in;
    juce::int64 end;

    juce::int64 pos() const { return const_cast<juce::InputStream&> (in).getPosition(); }

    bool id (juce::uint32& v)
    {
        juce::uint8 first = 0;
        if (in.read (&first, 1) != 1 || first == 0) return false;
        int extra = 0;
        while (((first << extra) & 0x80) == 0) ++extra;
        if (extra > 3) return false;
        v = first;
        return rest (extra, v);
    }

    bool size (juce::int64& v)
    {
        juce::uint8 first = 0;
        if (in.read (&first, 1) != 1 || first == 0) return false;
        int extra = 0;
        while (((first << extra) & 0x80) == 0) ++extra;
        juce::uint64 x = (juce::uint64) (first & (0x7f >> extra));
        bool ones = x == (juce::uint64) (0x7f >> extra);
        for (int i = 0; i < extra; ++i)
        {
            juce::uint8 b = 0;
            if (in.read (&b, 1) != 1) return false;
            ones = ones && b == 0xff;
            x = (x << 8) | b;
        }
        v = ones ? unknownSize : (juce::int64) x;
        return true;
    }

private:
    bool rest (int n, juce::uint32& v)
    {
        for (; n > 0; --n)
        {
            juce::uint8 b = 0;
            if (in.read (&b, 1) != 1) return false;
            v = (v << 8) | b;
        }
        return true;
    }
};

struct OpusTrack
{
    juce::int64 number = -1;
    int channels = 2, preSkip = 0;
    float gain = 1.0f;
};

struct Decoder
{
    std::unique_ptr<OpusDecoder, void (*) (OpusDecoder*)> opus { nullptr, opus_decoder_destroy };
    OpusTrack track;
    std::vector<float> pcm;              // interleaved
    juce::int64 discard = 0;             // samples to drop from the end
    int damaged = 0;

    bool start()
    {
        int error = 0;
        opus.reset (opus_decoder_create (48000, juce::jlimit (1, 2, track.channels), &error));
        return error == OPUS_OK && opus != nullptr;
    }

    void packet (const juce::uint8* data, int size)
    {
        const int ch = juce::jlimit (1, 2, track.channels), most = 5760;
        const auto at = pcm.size();
        pcm.resize (at + (size_t) (most * ch));
        const int n = opus_decode_float (opus.get(), data, size, pcm.data() + at, most, 0);
        if (n < 0) ++damaged;
        pcm.resize (at + (size_t) (juce::jmax (0, n) * ch));
    }

    // track number, 2 bytes time, flags, then one packet or several "laced" ones
    void block (const juce::uint8* d, int size)
    {
        int p = 0;
        if (size < 4 || d[0] == 0) return;
        int extra = 0;
        while (((d[0] << extra) & 0x80) == 0) ++extra;
        juce::int64 number = d[0] & (0x7f >> extra);
        for (p = 1; p <= extra && p < size; ++p) number = (number << 8) | d[p];
        if (number != track.number || p + 3 > size) return;
        const int lacing = (d[p + 2] >> 1) & 3;
        p += 3;
        if (lacing == 0) { packet (d + p, size - p); return; }

        if (p >= size) return;
        const int frames = d[p++] + 1;
        std::vector<int> sizes;
        if (lacing == 2)                                // equal parts
            sizes.assign ((size_t) frames, (size - p) / frames);
        else if (lacing == 1)                           // Xiph: runs of 255
        {
            int sum = 0;
            for (int i = 0; i < frames - 1; ++i)
            {
                int n = 0, b = 255;
                while (b == 255 && p < size) n += b = d[p++];
                sizes.push_back (n);
                sum += n;
            }
            sizes.push_back (size - p - sum);
        }
        else                                            // EBML: first size, then differences
        {
            const auto number_ = [&] (bool isSigned)
            {
                if (p >= size || d[p] == 0) return 0;
                int e = 0;
                while (((d[p] << e) & 0x80) == 0) ++e;
                juce::int64 v = d[p++] & (0x7f >> e);
                for (int i = 0; i < e && p < size; ++i) v = (v << 8) | d[p++];
                return (int) (isSigned ? v - ((juce::int64 (1) << (7 * (e + 1) - 1)) - 1) : v);
            };
            int n = number_ (false), sum = n;
            sizes.push_back (n);
            for (int i = 1; i < frames - 1; ++i)
            {
                n += number_ (true);
                sizes.push_back (n);
                sum += n;
            }
            if (frames > 1) sizes.push_back (size - p - sum);
        }
        for (int n : sizes)
        {
            if (n <= 0 || p + n > size) return;
            packet (d + p, n);
            p += n;
        }
    }
};
}

juce::Result WebmOpus::decode (juce::InputStream& in, juce::AudioBuffer<float>& out, const std::function<bool (float)>& progress)
{
    const auto broken = juce::Result::fail ("The downloaded file is damaged");
    const auto total = in.getTotalLength();
    Reader r { in, total };
    Decoder dec;
    juce::MemoryBlock data;

    const auto load = [&] (juce::int64 size)
    {
        if (size < 0 || size > 16 * 1024 * 1024 || r.pos() + size > total) return false;
        data.setSize ((size_t) size, false);
        return in.read (data.getData(), (int) size) == (int) size;
    };
    const auto number = [&]
    {
        juce::int64 v = 0;
        for (auto b : data) v = (v << 8) | (juce::uint8) b;
        return v;
    };

    OpusTrack entry;
    bool isOpus = false, started = false;
    const auto finishEntry = [&]
    {
        if (isOpus && entry.number >= 0 && dec.track.number < 0) dec.track = entry;
        entry = {};
        isOpus = false;
    };

    // Containers are simply entered, so the tree can be read as one flat list of elements.
    juce::uint32 id = 0;
    juce::int64 size = 0;
    bool first = true;
    while (r.pos() < total && r.id (id) && r.size (size))
    {
        if (first && id != idEbml) return juce::Result::fail ("Not a WebM file");
        first = false;
        switch (id)
        {
            case idSegment: case idTracks: case idBlockGroup: break;
            case idTrackEntry: finishEntry(); break;
            case idCluster:
                finishEntry();
                if (progress != nullptr && ! progress ((float) r.pos() / (float) total)) return juce::Result::fail ("Cancelled");
                break;
            case idTrackNumber: if (! load (size)) return broken; entry.number = number(); break;
            case idCodec:       if (! load (size)) return broken; isOpus = data.toString().startsWith ("A_OPUS"); break;
            case idCodecPrivate:
                if (! load (size)) return broken;
                if (size >= 19 && std::memcmp (data.getData(), "OpusHead", 8) == 0)
                {
                    const auto* h = static_cast<const juce::uint8*> (data.getData());
                    entry.channels = h[9];
                    entry.preSkip = h[10] | (h[11] << 8);
                    entry.gain = std::pow (10.0f, (float) (juce::int16) (h[16] | (h[17] << 8)) / 256.0f / 20.0f);
                    if (h[18] != 0) return juce::Result::fail ("Surround sound is not supported");
                }
                break;
            case idSimpleBlock: case idBlock:
                if (! load (size)) return dec.pcm.empty() ? broken : juce::Result::fail ("The download is incomplete");
                if (! started)
                {
                    if (dec.track.number < 0 || ! dec.start()) return juce::Result::fail ("No Opus sound in this file");
                    started = true;
                }
                dec.block (static_cast<const juce::uint8*> (data.getData()), (int) size);
                break;
            case idDiscardPadding:
            {
                if (! load (size)) return broken;
                const auto ns = size == 0 ? 0 : (number() << (64 - 8 * juce::jmin ((juce::int64) 8, size))) >> (64 - 8 * juce::jmin ((juce::int64) 8, size));
                dec.discard = ns > 0 ? (ns * 48 + 500000) / 1000000 : 0;
                break;
            }
            default:
                if (size == unknownSize || r.pos() + size > total) return broken;
                in.setPosition (r.pos() + size);
        }
    }

    const int ch = juce::jlimit (1, 2, dec.track.channels);
    const auto frames = (juce::int64) (dec.pcm.size() / (size_t) ch);
    const auto skip = juce::jmin ((juce::int64) dec.track.preSkip, frames), length = frames - skip - juce::jmin (dec.discard, frames - skip);
    if (length <= 0) return juce::Result::fail ("No sound in this file");
    if (dec.damaged > 50) return broken;
    out.setSize (2, (int) length);
    for (int c = 0; c < 2; ++c)
    {
        auto* d = out.getWritePointer (c);
        const auto* s = dec.pcm.data() + skip * ch + (ch == 2 ? c : 0);
        for (juce::int64 i = 0; i < length; ++i) d[i] = s[i * ch] * dec.track.gain;
    }
    return juce::Result::ok();
}
