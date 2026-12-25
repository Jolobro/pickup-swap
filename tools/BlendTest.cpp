// Offline experiment, not part of the plugin: can one zero-latency filter turn a
// single pickup into two blended ones, when it can't tell the strings apart?
//
//   cmake --build build --config Release --target BlendTest
//   BlendTest <output folder> [dry bridge-pickup recording, 32-bit float WAV]
//   (convert a recording with: afconvert -f WAVE -d LEF32@48000 in.aif out.wav)
//
// Truth, per string: a pickup at p hears sin(pi f p / f_open) of each partial, and
// a blend is the weighted sum of two of those. The candidate ("blend") is
//
//   w_n (1 - d M(Tn)) + w_b (a M((Tn - Tb)/2) - e M((Tn + Tb)/2))
//   -------------------------------------------------------------    T = p / f_open
//                        1 - d M(Ts)
//
// with M the mean of the delays over six strings, as in PositionShift.h. n is the
// pickup nearer the neck. It hears each wave first, so it is never delayed.

#include "PickupTable.h"
#include "PositionShift.h"

#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>

using namespace pickupswap;
using Cx = std::complex<double>;
using Audio = std::vector<double>;

namespace
{
constexpr double kRate = 48000.0;
constexpr int kStrings = (int) kOpenStringsHz.size();

struct Blend { const char* id; double neckward, bridgeward; const char* pickup; };
constexpr std::array kBlends {
    Blend { "neck+bridge",   kNeckPosition,   kBridgePosition, "gibson_hb_modern" },
    Blend { "neck+middle",   kNeckPosition,   kMiddlePosition, "strat_vintage" },
    Blend { "bridge+middle", kMiddlePosition, kBridgePosition, "strat_vintage" },
};

struct Depths { double arrival = 1.0, echo = kPositionDepth; };

double db (double power) { return 10.0 * std::log10 (std::max (power, 1.0e-12)); }

// ---------------------------------------------------------------- responses ---
double heard (double p, double f, int s) { return std::sin (kPi * f * p / kOpenStringsHz[(size_t) s]); }

double heardBlend (const Blend& b, double wn, double f, int s)
{
    return wn * heard (b.neckward, f, s) + (1.0 - wn) * heard (b.bridgeward, f, s);
}

Cx meanDelay (double p, double f)
{
    Cx sum = 0.0;
    for (double open : kOpenStringsHz)
        sum += std::polar (1.0 / kStrings, -2.0 * kPi * f * p / open);
    return sum;
}

Cx blendResponse (const Blend& b, double wn, double source, Depths d, double f)
{
    const double half = 0.5 * (b.neckward - b.bridgeward), mid = 0.5 * (b.neckward + b.bridgeward);
    return (wn * (1.0 - kPositionDepth * meanDelay (b.neckward, f))
            + (1.0 - wn) * (d.arrival * meanDelay (half, f) - d.echo * meanDelay (mid, f)))
           / (1.0 - kPositionDepth * meanDelay (source, f));
}

using Filter = std::function<Cx (double)>;

struct Candidate { const char* name; Filter response; };

std::vector<Candidate> candidates (const Blend& b, double wn, double source, Depths d)
{
    auto shift = [source] (double p, double f)
    { return (1.0 - kPositionDepth * meanDelay (p, f)) / (1.0 - kPositionDepth * meanDelay (source, f)); };

    return {
        { "do nothing",          [] (double) { return Cx (1.0); } },
        { "midpoint (today)",    [=] (double f) { return shift (0.5 * (b.neckward + b.bridgeward), f); } },
        { "two chains summed",   [=] (double f) { return wn * shift (b.neckward, f) + (1.0 - wn) * shift (b.bridgeward, f); } },
        { "blend (proposed)",    [=] (double f) { return blendResponse (b, wn, source, d, f); } },
    };
}

// ------------------------------------------------------------------ metrics ---
double rmsAboutMean (const std::vector<double>& v)
{
    double mean = 0.0, sq = 0.0;
    for (double x : v) mean += x / (double) v.size();
    for (double x : v) sq += (x - mean) * (x - mean) / (double) v.size();
    return std::sqrt (sq);
}

// Overall tone: filter against the true change in power, all strings together.
double averageError (const Filter& filter, const Blend& b, double wn, double source)
{
    std::vector<double> e;
    for (int i = 0; i < 300; ++i)
    {
        const double f = 80.0 * std::pow (6000.0 / 80.0, i / 299.0);
        double from = 0.0, to = 0.0;
        for (int s = 0; s < kStrings; ++s)
        {
            from += std::pow (heard (source, f, s), 2.0);
            to   += std::pow (heardBlend (b, wn, f, s), 2.0);
        }
        e.push_back (db (std::norm (filter (f))) - db (to / from));
    }
    return rmsAboutMean (e);
}

// Power in a 1/3-octave band around fc, on one string.
double bandPower (double fc, const std::function<double (double)>& amplitude)
{
    double sum = 0.0;
    constexpr int n = 41;
    for (int i = 0; i < n; ++i)
        sum += std::pow (amplitude (fc * std::exp2 ((i / double (n - 1) - 0.5) / 3.0)), 2.0) / n;
    return sum;
}

// One string on its own, in 1/3-octave bands: RMS error over strings and bands.
double stringError (const Filter& filter, const Blend& b, double wn, double source)
{
    double total = 0.0;
    for (int s = 0; s < kStrings; ++s)
    {
        std::vector<double> e;
        for (double f = kOpenStringsHz[(size_t) s]; f < 6000.0; f *= std::exp2 (1.0 / 6.0))
            e.push_back (db (bandPower (f, [&] (double x) { return std::abs (filter (x)) * heard (source, x, s); }))
                         - db (bandPower (f, [&] (double x) { return heardBlend (b, wn, x, s); })));
        total += std::pow (rmsAboutMean (e), 2.0) / kStrings;
    }
    return std::sqrt (total);
}

// The "quack": how far the band at the string's own first notch drops below the
// bands half an octave either side. Average over strings.
double notchDip (const Blend& b, const std::function<double (double, int)>& amplitude)
{
    double sum = 0.0;
    for (int s = 0; s < kStrings; ++s)
    {
        const double fn = kOpenStringsHz[(size_t) s] / (b.neckward - b.bridgeward);
        auto level = [&] (double f) { return db (bandPower (f, [&] (double x) { return amplitude (x, s); })); };
        sum += (level (fn) - 0.5 * (level (fn * std::sqrt (0.5)) + level (fn * std::sqrt (2.0)))) / kStrings;
    }
    return sum;
}

// --------------------------------------------------------------- time domain ---
// The proposed filter as the plugin would run it.
Audio applyBlend (const Audio& in, const Blend& b, double wn, double source, Depths d)
{
    Audio out (in.size());
    auto read = [] (const Audio& line, size_t n, double seconds)
    {
        const double delay = std::max (1.0, seconds * kRate);
        const auto whole = (size_t) delay;
        auto at = [&] (size_t back) { return back <= n ? line[n - back] : 0.0; };
        return at (whole) + (at (whole + 1) - at (whole)) * (delay - (double) whole);
    };
    const double half = 0.5 * (b.neckward - b.bridgeward), mid = 0.5 * (b.neckward + b.bridgeward);
    for (size_t n = 0; n < in.size(); ++n)
    {
        double y = wn * in[n];
        for (double open : kOpenStringsHz)
            y += (kPositionDepth * read (out, n, source / open)
                  - wn * kPositionDepth * read (in, n, b.neckward / open)
                  + (1.0 - wn) * (d.arrival * read (in, n, half / open) - d.echo * read (in, n, mid / open))) / kStrings;
        out[n] = y;
    }
    return out;
}

Audio applySwap (Audio x, Resonance from, Resonance to)
{
    Biquad f;
    f.setCoeffs (designSwap (from, to, kRate));
    for (auto& v : x) v = f.process (v);
    return x;
}

// Test riff: plucked strings from the same formula as the truth, so the exact
// answer is known. Strummed E, A and G chords, then single notes up the strings.
struct Note { int string, fret; double start, length; };

std::vector<Note> riff()
{
    std::vector<Note> notes;
    const std::array<std::array<int, 6>, 3> chords { { { 0, 2, 2, 1, 0, 0 }, { -1, 0, 2, 2, 2, 0 }, { 3, 2, 0, 0, 0, 3 } } };
    double t = 0.1;
    for (const auto& chord : chords)
    {
        for (int s = 0; s < kStrings; ++s)
            if (chord[(size_t) s] >= 0)
                notes.push_back ({ s, chord[(size_t) s], t + 0.012 * s, 1.5 });
        t += 1.6;
    }
    for (auto [s, fret] : { std::pair { 0, 3 }, { 1, 2 }, { 2, 2 }, { 2, 5 }, { 3, 4 }, { 4, 5 }, { 5, 3 }, { 5, 7 } })
    {
        notes.push_back ({ s, fret, t, 0.45 });
        t += 0.45;
    }
    return notes;
}

Audio playRiff (const std::function<double (double, int)>& pickup)
{
    Audio out ((size_t) (9.2 * kRate), 0.0);
    for (const Note& note : riff())
    {
        const double open = kOpenStringsHz[(size_t) note.string];
        const double f0 = open * std::exp2 (note.fret / 12.0);
        const auto first = (size_t) (note.start * kRate), count = (size_t) (note.length * kRate);
        for (int k = 1; k * f0 < 12000.0; ++k)
        {
            const double f = k * f0;
            // Plucked 22% along the string (pick softens the top), higher partials die faster.
            const double pluck = std::sin (kPi * k * 0.22 * f0 / open) / k / (1.0 + std::pow (f / 5000.0, 2.0));
            const double amp = pluck * pickup (f, note.string);
            const double decay = 0.8 + 0.0012 * f;
            for (size_t i = 0; i < count && first + i < out.size(); ++i)
            {
                const double t = (double) i / kRate, left = (double) (count - i) / kRate;
                out[first + i] += amp * std::exp (-decay * t) * std::min (1.0, left / 0.02) * std::sin (2.0 * kPi * f * t);
            }
        }
    }
    return out;
}

// --------------------------------------------------------------------- files ---
// Same loudness for every clip, so the comparison is about tone only.
void writeClip (const std::filesystem::path& path, Audio x)
{
    double power = 0.0, peak = 0.0;
    for (double v : x) { power += v * v / (double) x.size(); peak = std::max (peak, std::fabs (v)); }
    const double gain = power > 0.0 ? 0.06 / std::sqrt (power) : 0.0;
    if (peak * gain > 1.0)
        std::printf ("  note: %s peaks over full scale (float, not clipped)\n", path.filename().string().c_str());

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

Audio readRecording (const char* path)
{
    std::ifstream in (path, std::ios::binary);
    const std::vector<char> d ((std::istreambuf_iterator<char> (in)), {});
    auto u32 = [&d] (size_t i) { uint32_t v; std::memcpy (&v, &d[i], 4); return v; };
    auto u16 = [&d] (size_t i) { uint16_t v; std::memcpy (&v, &d[i], 2); return v; };
    size_t channels = 0, bits = 0;
    uint32_t rate = 0;
    if (d.size() > 12 && std::memcmp (&d[0], "RIFF", 4) == 0)
        for (size_t i = 12; i + 8 <= d.size(); i += 8 + u32 (i + 4) + (u32 (i + 4) & 1))
        {
            if (std::memcmp (&d[i], "fmt ", 4) == 0 && i + 24 <= d.size())
            { channels = u16 (i + 10); rate = u32 (i + 12); bits = u16 (i + 22); }
            if (std::memcmp (&d[i], "data", 4) == 0 && channels > 0 && bits == 32 && rate == (uint32_t) kRate)
            {
                const size_t frames = std::min<size_t> (u32 (i + 4), d.size() - i - 8) / (4 * channels);
                Audio x (frames);
                for (size_t n = 0; n < frames; ++n)
                { float v; std::memcpy (&v, &d[i + 8 + n * 4 * channels], 4); x[n] = v; }  // left channel
                return x;
            }
        }
    std::printf ("%s: need a 48 kHz, 32-bit float WAV (afconvert -f WAVE -d LEF32@48000)\n", path);
    std::exit (1);
}

// Two pickups in parallel on one cable: inductances combine, so f0^2 adds. Q is a guess.
Resonance loaded (Resonance a, Resonance b) { return { std::hypot (a.f0Hz, b.f0Hz), std::sqrt (a.q * b.q) }; }
} // namespace

int main (int argc, char** argv)
{
    if (argc < 2) { std::printf ("usage: BlendTest <output folder> [recording.wav]\n"); return 1; }
    const std::filesystem::path folder = argv[1];
    std::filesystem::create_directories (folder);
    constexpr double source = kBridgePosition, wn = 0.5;

    // Are the natural depths (1 and 0.8) good enough, or is a fit much better?
    auto worst = [&] (Depths d)
    {
        double w = 0.0;
        for (const auto& b : kBlends)
            w = std::max (w, averageError ([&] (double f) { return blendResponse (b, wn, source, d, f); }, b, wn, source));
        return w;
    };
    Depths best;
    for (double a = 0.0; a <= 2.0; a += 0.05)
        for (double e = 0.0; e <= 2.0; e += 0.05)
            if (worst ({ a, e }) < worst (best))
                best = { a, e };
    std::printf ("worst overall error: natural depths 1.00/0.80 %.2f dB, best fit %.2f/%.2f %.2f dB\n",
                 worst ({}), best.arrival, best.echo, worst (best));

    std::ofstream csv (folder / "responses.csv");
    csv << "blend,hz,true_db,blend_db,midpoint_db\n";

    for (const Depths d : { Depths {}, best })
    {
        std::printf ("\n=== arrival %.2f, echo %.2f ===\n", d.arrival, d.echo);
        std::printf ("%-14s %-19s %12s %12s %10s\n", "", "", "all strings", "one string", "notch dip");
        for (const auto& b : kBlends)
        {
            std::printf ("%-14s %-19s %12s %12s %7.1f dB\n", b.id, "truth", "", "",
                         notchDip (b, [&] (double f, int s) { return heardBlend (b, wn, f, s); }));
            for (const auto& c : candidates (b, wn, source, d))
                std::printf ("%-14s %-19s %9.2f dB %9.2f dB %7.1f dB\n", "", c.name,
                             averageError (c.response, b, wn, source), stringError (c.response, b, wn, source),
                             notchDip (b, [&] (double f, int s) { return std::abs (c.response (f)) * heard (source, f, s); }));
        }
    }

    // Settings the depths were not fitted to: other sources and uneven mixes.
    std::printf ("\nblend, other settings (overall error, natural / fitted depths)\n");
    for (const auto& b : kBlends)
        for (double from : { kBridgePosition, kMiddlePosition, kNeckPosition })
            for (double w : { 0.3, 0.5, 0.7 })
            {
                auto error = [&] (Depths d) { return averageError ([&] (double f) { return blendResponse (b, w, from, d, f); }, b, w, from); };
                std::printf ("  %-14s from %2.0f%%, neckward share %.1f: %.2f / %.2f dB\n", b.id, from * 100, w, error ({}), error (best));
            }

    // The running filter must match its formula, and not delay anything.
    double worstFormula = 0.0;
    for (const auto& b : kBlends)
    {
        Audio click (24000, 0.0);
        click[0] = 1.0;
        const auto h = applyBlend (click, b, wn, source, best);
        for (int i = 0; i < 60; ++i)
        {
            const double f = 40.0 * std::pow (125.0, i / 59.0);
            Cx sum = 0.0;
            for (size_t n = 0; n < h.size(); ++n) sum += h[n] * std::polar (1.0, -2.0 * kPi * f * (double) n / kRate);
            worstFormula = std::max (worstFormula, std::fabs (db (std::norm (sum)) - db (std::norm (blendResponse (b, wn, source, best, f)))));
        }
        size_t peak = 0;
        for (size_t n = 0; n < h.size(); ++n) if (std::fabs (h[n]) > std::fabs (h[peak])) peak = n;
        std::printf ("%s%-14s click: first sample %.2f, largest peak %.2f at sample %zu\n", b.id == kBlends[0].id ? "\n" : "", b.id, h[0], h[peak], peak);
    }
    std::printf ("running filter vs formula, 40 Hz - 5 kHz: worst %.2f dB\n", worstFormula);

    // Curves over all strings, each relative to its own average, for plotting.
    for (const auto& b : kBlends)
    {
        std::array<std::vector<double>, 3> curves;
        std::vector<double> hz;
        const auto all = candidates (b, wn, source, best);
        for (int i = 0; i < 49; ++i)
        {
            const double f = 80.0 * std::pow (6000.0 / 80.0, i / 48.0);
            double from = 0.0, to = 0.0;
            for (int s = 0; s < kStrings; ++s)
            { from += std::pow (heard (source, f, s), 2.0); to += std::pow (heardBlend (b, wn, f, s), 2.0); }
            hz.push_back (f);
            curves[0].push_back (db (to / from));
            curves[1].push_back (db (std::norm (all[3].response (f))));
            curves[2].push_back (db (std::norm (all[1].response (f))));
        }
        for (auto& c : curves)
        {
            double mean = 0.0;
            for (double v : c) mean += v / (double) c.size();
            for (double& v : c) v -= mean;
        }
        for (size_t i = 0; i < hz.size(); ++i)
            csv << b.id << ',' << hz[i] << ',' << curves[0][i] << ',' << curves[1][i] << ',' << curves[2][i] << '\n';
    }

    // Clips. Every one includes the electrical side, so only the position model differs.
    std::printf ("\nclips:\n");
    const auto& gibson = kPickups[(size_t) kDefaultSourceIndex];
    const Resonance from { gibson.f0Hz, gibson.q }, flat { 20000.0, 0.7 };
    const auto dry = applySwap (playRiff ([] (double f, int s) { return heard (kBridgePosition, f, s); }), flat, from);
    writeClip (folder / "riff 0 dry bridge humbucker.wav", dry);
    const Audio recording = argc > 2 ? readRecording (argv[2]) : Audio {};
    for (const auto& b : kBlends)
    {
        const auto& p = kPickups[(size_t) pickupIndex (b.pickup)];
        const Resonance one { p.f0Hz, p.q }, both = loaded (one, one);
        const std::string id = b.id;
        writeClip (folder / ("riff " + id + " A true.wav"),
                   applySwap (playRiff ([&] (double f, int s) { return heardBlend (b, wn, f, s); }), flat, both));
        writeClip (folder / ("riff " + id + " B simulated.wav"), applySwap (applyBlend (dry, b, wn, source, best), from, both));
        if (! recording.empty())
            writeClip (folder / ("recording " + id + ".wav"), applySwap (applyBlend (recording, b, wn, source, best), from, both));
    }
    if (! recording.empty())
        writeClip (folder / "recording dry.wav", recording);
    std::printf ("  written to %s\n", folder.string().c_str());
}
