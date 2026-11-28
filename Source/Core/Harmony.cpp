#include "Harmony.h"

namespace chordlab
{
std::optional<Triad> makeDiatonicTriad (int key, Scale scale, int degree, int octaveBase)
{
    if (key < 0 || key > 11 || degree < 0 || degree > 6
        || (scale != Scale::major && scale != Scale::naturalMinor)
        || octaveBase < 0 || octaveBase > 108 || octaveBase % 12 != 0)
        return std::nullopt;
    constexpr std::array<int, 7> major { 0, 2, 4, 5, 7, 9, 11 };
    constexpr std::array<int, 7> minor { 0, 2, 3, 5, 7, 8, 10 };
    const auto& pitches = scale == Scale::major ? major : minor;
    const auto scalePitch = [&pitches] (int step)
    {
        return pitches[static_cast<std::size_t> (step % 7)] + 12 * (step / 7);
    };
    const int root = (key + scalePitch (degree)) % 12;
    const int third = scalePitch (degree + 2) - scalePitch (degree);
    const int fifth = scalePitch (degree + 4) - scalePitch (degree);
    Triad triad;
    triad.chord = { degree, root, fifth == 6 ? ChordQuality::diminished
                                           : (third == 3 ? ChordQuality::minor : ChordQuality::major), 0 };
    triad.notes = { octaveBase + root, octaveBase + root + third, octaveBase + root + fifth };
    if (triad.notes.back() > 127) return std::nullopt;
    return triad;
}

namespace
{
constexpr int mask (std::initializer_list<int> intervals)
{
    int result = 0;
    for (int i : intervals) result |= 1 << i;
    return result;
}
constexpr int modeMask (int notes, int tonic)
{
    return ((notes >> tonic) | (notes << (12 - tonic))) & 4095;
}
constexpr auto harmonic = mask ({0, 2, 3, 5, 7, 8, 11});
constexpr auto melodic = mask ({0, 2, 3, 5, 7, 9, 11});
constexpr struct { const char* name; int notes; } scales[] = {
    {"Major", mask ({0,2,4,5,7,9,11})}, {"Natural Minor", mask ({0,2,3,5,7,8,10})},
    {"Dorian", mask ({0,2,3,5,7,9,10})}, {"Phrygian", mask ({0,1,3,5,7,8,10})},
    {"Lydian", mask ({0,2,4,6,7,9,11})}, {"Mixolydian", mask ({0,2,4,5,7,9,10})},
    {"Locrian", mask ({0,1,3,5,6,8,10})},
    {"Major Pentatonic", mask ({0,2,4,7,9})}, {"Minor Pentatonic", mask ({0,3,5,7,10})},
    {"Harmonic Minor", harmonic}, {"Melodic Minor", melodic},
    {"Minor Blues", mask ({0,3,5,6,7,10})}, {"Major Blues", mask ({0,2,3,4,7,9})},
    {"Whole Tone", mask ({0,2,4,6,8,10})}, {"Whole-Half Diminished", mask ({0,2,3,5,6,8,9,11})},
    {"Half-Whole Diminished", mask ({0,1,3,4,6,7,9,10})}, {"Chromatic", 4095},
    {"Locrian Natural 6", modeMask (harmonic, 2)}, {"Ionian Augmented", modeMask (harmonic, 3)},
    {"Dorian Sharp 4", modeMask (harmonic, 5)}, {"Phrygian Dominant", modeMask (harmonic, 7)},
    {"Lydian Sharp 2", modeMask (harmonic, 8)}, {"Ultralocrian", modeMask (harmonic, 11)},
    {"Dorian Flat 2", modeMask (melodic, 2)}, {"Lydian Augmented", modeMask (melodic, 3)},
    {"Lydian Dominant", modeMask (melodic, 5)}, {"Mixolydian Flat 6", modeMask (melodic, 7)},
    {"Locrian Natural 2", modeMask (melodic, 9)}, {"Altered", modeMask (melodic, 11)},
    {"Custom", 0}
};
static_assert (sizeof (scales) / sizeof (scales[0]) == static_cast<int> (Scale::custom) + 1);
}

const char* scaleName (Scale scale)
{
    const auto index = static_cast<int> (scale);
    return index >= 0 && index <= static_cast<int> (Scale::custom) ? scales[index].name : "";
}
int scaleMask (const GenerationSettings& settings)
{
    const auto index = static_cast<int> (settings.scale);
    if (index < 0 || index > static_cast<int> (Scale::custom)) return 0;
    if (settings.scale != Scale::custom) return scales[index].notes;
    return settings.customMask >= 1 && settings.customMask <= 4095 && (settings.customMask & 1)
        ? settings.customMask : 0;
}
std::vector<Triad> availableTriads (const GenerationSettings& settings)
{
    std::vector<Triad> result;
    if (settings.key < 0 || settings.key > 11) return result;
    if (settings.scale == Scale::major || settings.scale == Scale::naturalMinor)
    {
        for (int degree = 0; degree < 7; ++degree)
            result.push_back (*makeDiatonicTriad (settings.key, settings.scale, degree));
        return result;
    }
    const auto notes = scaleMask (settings);
    constexpr struct { ChordQuality quality; int third, fifth; } shapes[] = {
        {ChordQuality::major, 4, 7}, {ChordQuality::minor, 3, 7},
        {ChordQuality::diminished, 3, 6}, {ChordQuality::augmented, 4, 8}
    };
    int degree = 0;
    for (int interval = 0; interval < 12; ++interval)
    {
        if (!(notes & (1 << interval))) continue;
        const int pitch = (settings.key + interval) % 12;
        const int root = 48 + pitch;
        for (const auto& shape : shapes)
            if ((notes & (1 << ((interval + shape.third) % 12)))
                && (notes & (1 << ((interval + shape.fifth) % 12))))
                result.push_back ({{degree, pitch, shape.quality, 0}, {root, root + shape.third, root + shape.fifth}});
        ++degree;
    }
    return result;
}

std::string chordName (const ChordSpec& chord)
{
    constexpr const char* names[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    if (chord.rootPitchClass < 0 || chord.rootPitchClass > 11) return "?";
    auto name = std::string (names[chord.rootPitchClass]);
    switch (chord.quality)
    {
        case ChordQuality::major: return name;
        case ChordQuality::minor: return name + "m";
        case ChordQuality::diminished: return name + "dim";
        case ChordQuality::augmented: return name + "aug";
    }
    return "?";
}
}
