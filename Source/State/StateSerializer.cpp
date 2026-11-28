#include "StateSerializer.h"
#include "Core/ProgressionGenerator.h"
#include <algorithm>
#include <cstring>
#include <limits>

namespace chordlab
{
namespace
{
constexpr char magic[] = "CHLABST1";
constexpr std::size_t headerSize = 20;
std::uint32_t crc (const std::uint8_t* data, std::size_t size)
{
    std::uint32_t value = 0xffffffff;
    for (std::size_t i = 0; i < size; ++i)
    {
        value ^= data[i];
        for (int bit = 0; bit < 8; ++bit) value = (value >> 1) ^ ((value & 1) ? 0xedb88320u : 0u);
    }
    return ~value;
}
struct Writer
{
    std::vector<std::uint8_t> bytes;
    void number (std::uint64_t n, unsigned size = 4)
    {
        for (unsigned i = 0; i < size; ++i) bytes.push_back (static_cast<std::uint8_t> (n >> (i * 8)));
    }
    void text (const std::string& s) { number (s.size()); bytes.insert (bytes.end(), s.begin(), s.end()); }
    void settings (const GenerationSettings& s)
    {
        number (s.key); number (static_cast<unsigned> (s.scale)); number (s.bars);
        number (static_cast<unsigned> (s.mode)); text (s.rhythm); number (s.seed, 8);
        number (s.gatePermille); number (s.velocity);
        number (s.customMask); number (s.registerShift);
    }
};
struct Reader
{
    const std::uint8_t* data;
    std::size_t size, cursor = 0;
    bool ok = true;
    std::uint64_t number (unsigned bytes = 4)
    {
        if (!ok || bytes > size - cursor) { ok = false; return 0; }
        std::uint64_t result = 0;
        for (unsigned i = 0; i < bytes; ++i) result |= static_cast<std::uint64_t> (data[cursor++]) << (i * 8);
        return result;
    }
    int integer()
    {
        const auto value = number();
        if (value > static_cast<std::uint64_t> (std::numeric_limits<int>::max())) { ok = false; return 0; }
        return static_cast<int> (value);
    }
    Tick tick()
    {
        const auto value = number (8);
        if (value > 32 * ticksPerQuarter) { ok = false; return 0; }
        return static_cast<Tick> (value);
    }
    std::string text()
    {
        const auto length = number();
        if (!ok || length > maxRhythmCharacters || length > size - cursor) { ok = false; return {}; }
        std::string result (reinterpret_cast<const char*> (data + cursor), static_cast<std::size_t> (length));
        cursor += static_cast<std::size_t> (length);
        return result;
    }
    GenerationSettings settings (std::uint64_t version)
    {
        GenerationSettings s;
        s.key = integer();
        const auto scale = integer(); if (scale > (version == 1 ? 1 : static_cast<int> (Scale::custom))) ok = false;
        s.scale = static_cast<Scale> (scale); s.bars = integer();
        const auto mode = integer(); if (mode > 2) ok = false;
        s.mode = static_cast<GenerationMode> (mode); s.rhythm = text(); s.seed = number (8);
        s.gatePermille = integer(); s.velocity = integer();
        if (version >= 2) { s.customMask = integer(); s.registerShift = integer(); }
        return s;
    }
};
bool legacySummary (const std::uint8_t* p, std::size_t size)
{
    if (size < 2 || size > 4096 || p[size - 1] != 0) return false;
    std::string token;
    bool any = false;
    const auto validToken = [&]
    {
        if (token.empty()) return true;
        if (token[0] < 'A' || token[0] > 'G') return false;
        std::size_t index = 1;
        if (index < token.size() && (token[index] == '#' || token[index] == 'b')) ++index;
        const auto suffix = token.substr (index);
        return suffix.empty() || suffix == "m" || suffix == "dim";
    };
    for (std::size_t i = 0; i + 1 < size; ++i)
    {
        if (p[i] == 0) return false;
        bool separator = p[i] == ' ' || p[i] == '|';
        if (i + 3 < size && p[i] == 0xe2 && p[i + 1] == 0x80 && p[i + 2] == 0xa2)
        { separator = true; i += 2; }
        if (separator)
        {
            if (!validToken()) return false;
            any = any || !token.empty(); token.clear();
        }
        else token += static_cast<char> (p[i]);
    }
    return validToken() && (any || !token.empty());
}
}
std::vector<std::uint8_t> encodeState (const ProgressionDocument& d)
{
    if (!validateDocument (d).empty()) return {};
    Writer payload;
    // Publication IDs are local to an instance, not persistent musical content.
    // Canonicalise this field so host save -> restore -> save stays byte-identical.
    payload.number (d.formatVersion); payload.number (1, 8); payload.number (d.totalTicks, 8);
    payload.number (d.previewEnabled ? 1 : 0);
    payload.settings (d.generatedSettings); payload.settings (d.draftSettings);
    payload.number (d.chords.size());
    for (const auto& e : d.chords)
    {
        payload.number (e.startTick, 8); payload.number (e.slotTicks, 8); payload.number (e.soundingTicks, 8);
        payload.number (e.chord.degree); payload.number (e.chord.rootPitchClass);
        payload.number (static_cast<unsigned> (e.chord.quality)); payload.number (e.chord.inversion);
        for (auto note : e.notes) payload.number (note);
        payload.number (e.velocity); payload.number (e.locked ? 1 : 0);
    }
    Writer out;
    out.bytes.insert (out.bytes.end(), magic, magic + 8);
    out.number (documentFormatVersion); out.number (payload.bytes.size()); out.number (crc (payload.bytes.data(), payload.bytes.size()));
    out.bytes.insert (out.bytes.end(), payload.bytes.begin(), payload.bytes.end());
    return out.bytes;
}
StateDecodeResult decodeState (const void* data, std::size_t size)
{
    const auto fail = [] (const char* reason) { return StateDecodeResult {std::nullopt, reason, false}; };
    if (data == nullptr || size == 0 || size > maxStateBytes) return fail ("Invalid state size.");
    const auto* p = static_cast<const std::uint8_t*> (data);
    if (size < 8 || std::memcmp (p, magic, 8) != 0)
    {
        if (size >= 7 && std::memcmp (p, magic, 7) == 0) return fail ("Unsupported state header.");
        if (!legacySummary (p, size)) return fail ("Unrecognised state.");
        auto fallback = generateProgression (GenerationSettings {}, 1);
        return {std::move (fallback.document), "Legacy project had no note data; the default progression was restored.", true};
    }
    if (size < headerSize) return fail ("Truncated state header.");
    Reader header {p + 8, size - 8};
    const auto version = header.number(), payloadSize = header.number(), checksum = header.number();
    if (version != 1 && version != documentFormatVersion) return fail ("Unsupported state version.");
    if (payloadSize != size - headerSize || crc (p + headerSize, size - headerSize) != checksum)
        return fail ("State size or checksum is invalid.");
    Reader r {p + headerSize, size - headerSize};
    ProgressionDocument d;
    if (r.number() != version) return fail ("State document version does not match header.");
    d.revision = r.number (8); d.totalTicks = r.tick();
    const auto preview = r.integer(); if (preview > 1) r.ok = false;
    d.previewEnabled = preview != 0;
    d.generatedSettings = r.settings (version); d.draftSettings = r.settings (version);
    const auto count = r.number();
    if (!r.ok || count == 0 || count > maxChordEvents) return fail ("Invalid state chord count.");
    d.chords.reserve (static_cast<std::size_t> (count));
    for (std::size_t i = 0; i < count; ++i)
    {
        ChordEvent e;
        e.startTick = r.tick(); e.slotTicks = r.tick(); e.soundingTicks = r.tick();
        e.chord.degree = r.integer(); e.chord.rootPitchClass = r.integer();
        const auto quality = r.integer(); if (quality > (version == 1 ? 2 : 3)) r.ok = false;
        e.chord.quality = static_cast<ChordQuality> (quality); e.chord.inversion = r.integer();
        for (auto& note : e.notes) note = r.integer();
        e.velocity = r.integer();
        if (version >= 2)
        {
            const auto locked = r.integer();
            if (locked > 1) r.ok = false;
            e.locked = locked == 1;
        }
        d.chords.push_back (e);
    }
    if (!r.ok || r.cursor != r.size) return fail ("Malformed state payload.");
    if (auto error = validateDocument (d); !error.empty()) return {std::nullopt, error, false};
    return {std::move (d), {}, false};
}
}
