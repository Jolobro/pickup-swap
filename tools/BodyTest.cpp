// Listening test for the body effect in Source/BodyEffect.h: runs a recording through
// every body and writes the results as WAV files, for tuning the bodies by ear. The
// guitar in the recording is taken to be solid.
//
//   cmake --build build --config Release --target BodyTest
//   BodyTest <output folder> [recording.wav] [pickup id] [strength]
//   (convert a recording with: afconvert -f WAVE -d LEF32@48000 in.aif out.wav)
//
// The recording should be dry: magnetic pickup only, no piezo, amp or effects.
// `pickup id` is the pickup it was played on (default: the Hybrid 55's bridge pickup).
//
// Without a recording it uses a made-up riff, where every note can be given its own
// extra damping. That is the exact answer the effect's one shared fade is checked against.

#include "BodyEffect.h"
#include "PickupTable.h"
#include "PositionShift.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace pickupswap;
using Audio = std::vector<double>;

namespace
{
constexpr double kRate = 48000.0;
constexpr size_t kFrame = 2400;  // 50 ms

double db (double power) { return 10.0 * std::log10 (std::max (power, 1.0e-12)); }

// ----------------------------------------------------------------- the riff ---
struct Note { int string, fret; double start, length; };
struct Part { const char* name; double start, end; std::vector<Note> notes; };

std::vector<Part> riff()
{
    std::vector<Part> parts;
    double t = 0.1;

    Part chords { "strummed chords", t, 0, {} };
    const std::array<std::array<int, 6>, 3> shapes { { { 0, 2, 2, 1, 0, 0 }, { -1, 0, 2, 2, 2, 0 }, { 3, 2, 0, 0, 0, 3 } } };
    for (const auto& shape : shapes)
    {
        for (int s = 0; s < 6; ++s)
            if (shape[(size_t) s] >= 0)
                chords.notes.push_back ({ s, shape[(size_t) s], t + 0.012 * s, 2.0 });
        t += 2.1;
    }
    chords.end = t;
    parts.push_back (chords);

    Part single { "single notes", t, 0, {} };
    for (auto [s, fret] : { std::pair { 0, 3 }, { 1, 2 }, { 2, 2 }, { 2, 5 }, { 3, 4 }, { 4, 5 }, { 5, 3 }, { 5, 7 } })
    {
        single.notes.push_back ({ s, fret, t, 0.6 });
        t += 0.6;
    }
    single.end = t;
    parts.push_back (single);

    // The hard case: every new note arrives while the older ones are still fading.
    Part picked { "ringing arpeggio", t, 0, {} };
    const double stop = t + 4.0;
    const std::array<int, 6> shape { 0, 2, 2, 0, 0, 0 };
    for (int s = 0; s < 6; ++s, t += 0.3)
        picked.notes.push_back ({ s, shape[(size_t) s], t, stop - t });
    picked.end = t = stop;
    parts.push_back (picked);

    Part fast { "fast picking", t, 0, {} };
    for (int i = 0; i < 12; ++i, t += 0.125)
        fast.notes.push_back ({ 2, 2, t, 0.125 });
    fast.end = t;
    parts.push_back (fast);
    return parts;
}

// Plucked strings through a bridge pickup. With a body, each partial of each note
// gets that body's extra damping.
Audio play (const std::vector<Part>& parts, const BodyModel* body)
{
    Audio out ((size_t) ((parts.back().end + 0.3) * kRate), 0.0);
    for (const auto& part : parts)
        for (const Note& note : part.notes)
        {
            const double open = kOpenStringsHz[(size_t) note.string];
            const double f0 = open * std::exp2 (note.fret / 12.0);
            const auto first = (size_t) (note.start * kRate), count = (size_t) (note.length * kRate);
            for (int k = 1; k * f0 < 12000.0; ++k)
            {
                const double f = k * f0;
                const double pluck = std::sin (kPi * k * 0.22 * f0 / open) / k / (1.0 + std::pow (f / 5000.0, 2.0));
                const double amp = 0.1 * pluck * std::sin (kPi * f * kBridgePosition / open);
                double decay = 0.8 + 0.0012 * f;
                if (body != nullptr)
                {
                    const double lows = 1.0 / (1.0 + std::pow (f / kBodyCrossoverHz, 2.0));
                    decay += (lows * body->fade.low + (1.0 - lows) * body->fade.high) / 8.686;
                }
                for (size_t i = 0; i < count && first + i < out.size(); ++i)
                {
                    const double t = (double) i / kRate, left = (double) (count - i) / kRate;
                    out[first + i] += amp * std::exp (-decay * t) * std::min (1.0, left / 0.02) * std::sin (2.0 * kPi * f * t);
                }
            }
        }
    return out;
}

// --------------------------------------------------------------- processing ---
Audio applyBody (Audio x, const BodyChange& change)
{
    BodyEffect effect;
    effect.prepare (kRate);
    effect.setCoeffs (designBody (change, kRate));
    for (auto& v : x) v = effect.process (v);
    return x;
}

// When each pluck was found, in seconds.
std::vector<double> plucksIn (const Audio& x)
{
    PluckDetector detector;
    detector.prepare (kRate);
    std::vector<double> found;
    for (size_t n = 0; n < x.size(); ++n)
        if (detector.process (x[n])) found.push_back ((double) n / kRate);
    return found;
}

Audio applySwap (Audio x, Resonance from, Resonance to)
{
    Biquad f;
    f.setCoeffs (designSwap (from, to, kRate));
    for (auto& v : x) v = f.process (v);
    return x;
}

std::vector<double> frameLevels (const Audio& x)
{
    std::vector<double> levels;
    for (size_t start = 0; start + kFrame <= x.size(); start += kFrame)
    {
        double power = 0.0;
        for (size_t i = 0; i < kFrame; ++i) power += x[start + i] * x[start + i] / (double) kFrame;
        levels.push_back (db (power));
    }
    return levels;
}

// Level over time against the truth, in dB RMS, over the frames that can be heard.
double levelError (const Audio& x, const Audio& truth, double from, double to)
{
    const auto a = frameLevels (x), b = frameLevels (truth);
    const double loudest = *std::max_element (b.begin(), b.end());
    double sum = 0.0;
    int n = 0;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const double t = (double) (i * kFrame) / kRate;
        if (t < from || t >= to || b[i] < loudest - 45.0) continue;
        sum += (a[i] - b[i]) * (a[i] - b[i]);
        ++n;
    }
    return n > 0 ? std::sqrt (sum / n) : 0.0;
}

// ------------------------------------------------------------------- checks ---
bool check (bool ok, const char* what)
{
    std::printf ("  %-4s %s\n", ok ? "ok" : "FAIL", what);
    return ok;
}

// Every pluck found within 10 ms, and nothing found where nobody plucked. The
// strings of a strum follow each other too closely to need finding one by one.
bool findsPlucks (const Audio& x, const std::vector<Part>& parts)
{
    auto found = plucksIn (x);
    std::erase_if (found, [] (double t) { return t < 0.05; });  // hiss starting up is not a mistake

    auto near = [] (double t, double start, double window) { return t > start - 0.001 && t < start + window; };
    std::vector<double> starts;
    for (const auto& part : parts)
        for (const Note& note : part.notes) starts.push_back (note.start);

    int missed = 0, wrong = 0;
    for (size_t i = 0; i < starts.size(); ++i)
        if (i == 0 || starts[i] - starts[i - 1] > 0.05)
            missed += std::none_of (found.begin(), found.end(), [&] (double t) { return near (t, starts[i], 0.01); });
    for (double t : found)
        wrong += std::none_of (starts.begin(), starts.end(), [&] (double start) { return near (t, start, 0.03); });
    if (missed + wrong > 0) std::printf ("       missed %d plucks, %d false\n", missed, wrong);
    return missed + wrong == 0;
}

// The rest of the effect is checked in tests/DspTests.cpp.
bool runChecks (const Audio& dry, const std::vector<Part>& parts)
{
    double loudest = 0.0;
    for (double v : dry) loudest = std::max (loudest, std::fabs (v));
    Audio noisy = dry;
    unsigned seed = 7;
    for (auto& v : noisy)  // hiss 60 dB below the loudest pluck
    {
        seed = seed * 1664525u + 1013904223u;
        v += 0.001 * loudest * ((seed >> 8) / 8388608.0 - 1.0);
    }

    std::printf ("checks\n");
    bool ok = check (findsPlucks (dry, parts), "finds every pluck in the riff and no false ones");
    ok &= check (findsPlucks (noisy, parts), "the same with hiss 60 dB below the plucks");
    return ok;
}

// -------------------------------------------------------------------- files ---
struct Clip { std::string name; Audio audio; };

// Loudness of the plucks (the loudest tenth), so that a faster fade stays audible
// instead of being turned back up.
double pluckLevel (const Audio& x)
{
    auto levels = frameLevels (x);
    std::sort (levels.rbegin(), levels.rend());
    const size_t n = std::max<size_t> (1, levels.size() / 10);
    double power = 0.0;
    for (size_t i = 0; i < n && i < levels.size(); ++i) power += std::pow (10.0, levels[i] / 10.0) / (double) n;
    return std::sqrt (std::max (power, 1.0e-12));
}

void writeWav (const std::filesystem::path& path, const Audio& x, double gain)
{
    std::ofstream out (path, std::ios::binary);
    auto put = [&out] (auto v) { out.write (reinterpret_cast<const char*> (&v), sizeof v); };
    const auto bytes = (uint32_t) (x.size() * 4);
    out.write ("RIFF", 4); put (uint32_t (36 + bytes)); out.write ("WAVEfmt ", 8);
    put (uint32_t (16)); put (uint16_t (3)); put (uint16_t (1));
    put (uint32_t (kRate)); put (uint32_t (kRate * 4)); put (uint16_t (4)); put (uint16_t (32));
    out.write ("data", 4); put (bytes);
    for (double v : x) put ((float) (v * gain));
    if (! out) { std::printf ("could not write %s\n", path.string().c_str()); std::exit (1); }
}

void writeClips (const std::filesystem::path& folder, const std::string& prefix, const std::vector<Clip>& clips)
{
    // One scale for the whole set: equal plucks, and no clip above 0.9.
    std::vector<double> levels;
    double loudest = 0.0;
    for (const auto& c : clips)
    {
        levels.push_back (pluckLevel (c.audio));
        for (double v : c.audio) loudest = std::max (loudest, std::fabs (v) / levels.back());
    }
    for (size_t i = 0; i < clips.size(); ++i)
        writeWav (folder / (prefix + clips[i].name + ".wav"), clips[i].audio, 0.9 / (loudest * levels[i]));
}

Audio readRecording (const char* path)
{
    std::ifstream in (path, std::ios::binary);
    const std::vector<char> d ((std::istreambuf_iterator<char> (in)), {});
    auto u32 = [&d] (size_t i) { uint32_t v; std::memcpy (&v, &d[i], 4); return v; };
    auto u16 = [&d] (size_t i) { uint16_t v; std::memcpy (&v, &d[i], 2); return v; };
    size_t channels = 0, bits = 0;
    uint32_t rate = 0;
    if (d.size() > 12 && std::memcmp (&d[0], "RIFF", 4) == 0)
        for (size_t i = 12; i + 8 <= d.size(); i += 8 + (size_t) u32 (i + 4) + (u32 (i + 4) & 1))
        {
            if (std::memcmp (&d[i], "fmt ", 4) == 0 && i + 24 <= d.size())
            { channels = u16 (i + 10); rate = u32 (i + 12); bits = u16 (i + 22); }
            if (std::memcmp (&d[i], "data", 4) == 0 && channels > 0 && bits == 32 && rate == (uint32_t) kRate)
            {
                const size_t frames = std::min<size_t> (u32 (i + 4), d.size() - i - 8) / (4 * channels);
                Audio x (frames);
                for (size_t n = 0; n < frames; ++n)
                { float v; std::memcpy (&v, &d[i + 8 + n * 4 * channels], 4); x[n] = v; }  // left channel
                if (frames >= kFrame) return x;
            }
        }
    std::printf ("%s: need a 48 kHz, 32-bit float WAV (afconvert -f WAVE -d LEF32@48000)\n", path);
    std::exit (1);
}

Resonance resonance (std::string_view id)
{
    const auto& p = kPickups[(size_t) pickupIndex (id)];
    return { p.f0Hz, p.q };
}

// Each body alone, then two real guitars: the pickup swap alone and with its body,
// to hear what the body adds.
std::vector<Clip> makeClips (const Audio& dry, Resonance from, double strength)
{
    std::vector<Clip> clips { { "0 as played", dry } };
    int n = 1;
    for (int body = 1; body < kNumBodies; ++body)
        clips.push_back ({ std::to_string (n++) + " " + std::string (kBodies[(size_t) body].name), applyBody (dry, changeBody (0, body, strength)) });

    struct Guitar { const char* name; const char* pickup; int body; };
    for (const Guitar& g : { Guitar { "ES-335 style", "paf", 1 }, Guitar { "Casino style", "p90", 2 } })
    {
        const auto to = resonance (g.pickup);
        clips.push_back ({ std::to_string (n++) + " " + g.name + ", pickup only", applySwap (dry, from, to) });
        clips.push_back ({ std::to_string (n++) + " " + g.name + ", pickup and body",
                           applySwap (applyBody (dry, changeBody (0, g.body, strength)), from, to) });
    }
    return clips;
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 2) { std::printf ("usage: BodyTest <output folder> [recording.wav] [pickup id] [strength]\n"); return 1; }
    const std::filesystem::path folder = argv[1];
    const std::string pickup = argc > 3 ? argv[3] : "lace_red_dually";
    const double strength = argc > 4 ? std::atof (argv[4]) : 1.0;
    if (pickupIndex (pickup) < 0) { std::printf ("no pickup called %s in PickupTable.h\n", pickup.c_str()); return 1; }
    const Resonance from = resonance (pickup), flat { 20000.0, 0.7 };
    std::filesystem::create_directories (folder);

    const auto parts = riff();
    const Audio dry = applySwap (play (parts, nullptr), flat, from);
    const bool ok = runChecks (dry, parts);

    std::printf ("\nlevel over time, error against damping every note on its own (resonances off)\n");
    std::printf ("  %-12s %-18s %10s %10s\n", "", "", "untouched", "effect");
    for (int i = 1; i < kNumBodies; ++i)
    {
        const auto& body = kBodies[(size_t) i];
        const Audio truth = applySwap (play (parts, &body), flat, from);
        auto change = changeBody (0, i, 1.0);
        for (auto& m : change.add.modes) m.boostDb = 0.0;
        const Audio out = applyBody (dry, change);
        for (const auto& part : parts)
            std::printf ("  %-12s %-18s %7.1f dB %7.1f dB\n", std::string (body.name).c_str(), part.name,
                         levelError (dry, truth, part.start, part.end), levelError (out, truth, part.start, part.end));
    }

    writeClips (folder, "riff ", makeClips (dry, from, strength));
    if (argc > 2)
    {
        const Audio recording = readRecording (argv[2]);
        std::printf ("\nrecording: %zu plucks found in %.1f s\n", plucksIn (recording).size(), (double) recording.size() / kRate);
        writeClips (folder, "recording ", makeClips (recording, from, strength));
    }
    std::printf ("\nclips written to %s\n", folder.string().c_str());
    return ok ? 0 : 1;
}
