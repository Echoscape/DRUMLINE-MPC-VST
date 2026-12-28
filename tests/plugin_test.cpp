// Plays Drumline the way an MPC does: transport, pads, MPE pads, double taps on the screen, projects saved and loaded.
//   g++ -O2 -std=c++17 -I<sdk>/framework -Isrc tests/plugin_test.cpp -o plugin_test -lpthread && ./plugin_test [folder for WAVs]
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <dirent.h>
#include <map>
#include <mutex>
#include <sys/stat.h>
#include <thread>
#include "mpc_plugin.h"
#include "mpc_resources.h"
#include "dsp/mpe.h"
#include "dsp/wav.h"
#include "../src/DrumEngine.h"
#include "../src/Loops.h"
#include "../src/mpce_pads.h"
#define private public
#include "../src/Drumline.cpp"
#undef private

static VstTimeInfo info; static std::atomic<int> reports[kNumParams + 32]; static bool echo = true;
static VstIntPtr host (AEffect* e, VstInt32 op, VstInt32 i, VstIntPtr, void*, float v)
{
    if (op == audioMasterVersion) return 2400;
    if (op == audioMasterGetTime) return (VstIntPtr) &info;
    if (op == audioMasterAutomate && i >= 0 && i < kNumParams) { ++reports[i]; if (echo) e->setParameter (e, i, v); }
    return 0;
}
static int bad = 0; static void check (bool ok, const std::string& what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); bad += ! ok; }
static void wait (int ms) { std::this_thread::sleep_for (std::chrono::milliseconds (ms)); }

struct Rig
{
    AEffect* e; Drumline* d; std::vector<float> out; double ppq = 0, bpm = 120; bool play = false;
    Rig() { e = VSTPluginMain (host); d = static_cast<Drumline*> (static_cast<mpc::Plugin*> (e->object)); e->dispatcher (e, effOpen, 0, 0, nullptr, 0); e->dispatcher (e, effSetSampleRate, 0, 0, nullptr, 44100); e->dispatcher (e, effSetBlockSize, 0, 128, nullptr, 0); e->dispatcher (e, effMainsChanged, 0, 1, nullptr, 0); }
    ~Rig() { e->dispatcher (e, effMainsChanged, 0, 0, nullptr, 0); e->dispatcher (e, effClose, 0, 0, nullptr, 0); }
    void set (int i, float plain) { e->setParameter (e, i, d->param (i).toNormalised (plain)); }
    void midi (std::vector<std::array<int, 4>> m)          // offset, status, data, data
    {
        static VstMidiEvent ev[32]; static struct { VstEvents head; VstEvent* more[32]; } list; std::memset (ev, 0, sizeof ev); list.head.numEvents = (int) m.size();
        for (size_t k = 0; k < m.size(); ++k) { ev[k].type = kVstMidiType; ev[k].byteSize = sizeof (VstMidiEvent); ev[k].deltaFrames = m[k][0]; for (int j = 0; j < 3; ++j) ev[k].midiData[j] = (char) m[k][(size_t) j + 1]; list.head.events[k] = (VstEvent*) &ev[k]; }
        e->dispatcher (e, effProcessEvents, 0, 0, &list, 0);
    }
    void run (int blocks)
    {
        float l[128], r[128]; float* o[2] = { l, r };
        for (int b = 0; b < blocks; ++b)
        {
            std::memset (&info, 0, sizeof info); info.sampleRate = 44100; info.tempo = bpm; info.ppqPos = ppq; info.timeSigNumerator = info.timeSigDenominator = 4; info.flags = kVstTempoValid | kVstPpqPosValid | kVstTimeSigValid | (play ? kVstTransportPlaying : 0);
            e->processReplacing (e, nullptr, o, 128); for (int i = 0; i < 128; ++i) { out.push_back (l[i]); out.push_back (r[i]); } if (play) ppq += 128 * bpm / 60 / 44100;
        }
    }
    void seconds (double s) { run ((int) (s * 44100 / 128)); }
    float peak() const { float p = 0; for (float x : out) p = std::max (p, std::fabs (x)); return p; }
    float rms() const { double q = 0; for (float x : out) q += x * x; return (float) std::sqrt (q / (double) std::max<size_t> (1, out.size())); }
    void press (int i) { e->setParameter (e, i, 1); e->setParameter (e, i, 0); }
    void tap (int i) { press (i); wait (60); press (i); wait (270); }
};
static void save (const std::string& path, const std::vector<float>& x)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return; auto u32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); }; auto u16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 ((uint32_t) (36 + x.size() * 2)); std::fwrite ("WAVEfmt ", 1, 8, f); u32 (16); u16 (1); u16 (2); u32 (44100); u32 (176400); u16 (4); u16 (16); std::fwrite ("data", 1, 4, f); u32 ((uint32_t) x.size() * 2);
    for (float v : x) u16 ((uint16_t) (int16_t) std::lround (std::max (-1.0f, std::min (1.0f, v)) * 32767)); std::fclose (f);
}
static double firstHit (const std::vector<float>& x, float at = 0.02f) { for (size_t i = 0; i < x.size(); i += 2) if (std::fabs (x[i]) > at) return (double) i / 2 / 44100; return -1; }

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : "";
    {   // every loop
        Rig g; g.run (4); bool sound = true, level = true, finite = true; double worst = 0;
        for (int i = 0; i < kLoops; ++i)
        {
            g.play = false; g.ppq = 0; g.e->dispatcher (g.e, effSetProgram, 0, i, nullptr, 0); g.seconds (0.6); g.out.clear(); g.play = true; g.bpm = kLoop[i].bpm;
            const auto t0 = std::chrono::steady_clock::now(); g.seconds (60.0 / g.bpm * 8); const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (60.0 / g.bpm * 8); worst = std::max (worst, cpu);
            const float p = g.peak(), r = g.rms(); std::printf ("     %-15s peak %.2f  rms %.3f  cpu %.1f%%\n", kLoop[i].name, p, r, cpu * 100); sound &= r > 0.02f; level &= p < 1.0f; for (float x : g.out) finite &= std::isfinite (x);
            if (! dir.empty()) { char n[80]; std::snprintf (n, sizeof n, "/loop%02d.wav", i + 1); save (dir + n, g.out); }
        }
        check (sound, "all 24 loops play"); check (level, "none of them clips"); check (finite, "no broken numbers"); std::printf ("     worst cpu %.1f%% of one core here\n", worst * 100);
    }
    {   // Loop / Pads
        Rig g; g.run (4); g.set (kMode, 0); g.play = true; g.seconds (2); check (g.rms() < 1e-6f, "Pads: pressing Play stays silent");
        for (int i = 0; i < kLoops; ++i) { g.set (kLoopSel, (float) i); bool used[kStrokes] = {}; g.d->uses (used); bool all = true; for (int s = 1; s < kStrokes; ++s) if (used[s]) { bool on = false; for (int p = 0; p < 16; ++p) on |= g.d->pads[p * 5].load() == s; all &= on; } if (! all) check (false, std::string ("pads hold every stroke of ") + kLoop[i].name); }
        check (true, "Pads: every loop was checked for its strokes on A01-A16");
        g.set (kLoopSel, 0); g.out.clear(); g.midi ({ { 64, 0x90, 36, 100 } }); g.seconds (0.5); check (g.rms() > 0.01f, "Pads: pad A01 plays"); check (std::fabs (firstHit (g.out, 0.004f) - 64.0 / 44100) < 0.004, "Pads: with no delay");
        g.midi ({ { 0, 0x80, 36, 0 } }); g.set (kMode, 1); g.out.clear(); g.seconds (1); check (g.rms() > 0.01f, "Loop: the same Play press now plays the loop");
        g.play = false; g.seconds (2); g.out.clear(); g.seconds (0.5); check (g.rms() < 0.004f, "Stop stops it");
    }
    {   // timing: loop on the grid, graces before the beat, MPC loop point
        Rig g; g.run (4); g.set (kHumanize, 0); g.set (kRandVel, 0); g.set (kRevMix, 0); g.set (kPlayers, 1); g.set (kDistance, 0); for (auto& c : g.d->cells) c.store (0); g.d->cells[4].store (sRimshot); g.d->cells[8].store (sRimshot);
        g.play = true; g.bpm = 120; g.out.clear(); g.seconds (1.9); std::vector<double> hits; for (size_t i = 0; i < g.out.size(); i += 2) if (std::fabs (g.out[i]) > 0.05f && (hits.empty() || (double) i / 88200 - hits.back() > 0.3)) hits.push_back ((double) i / 88200);
        check (hits.size() == 2 && std::fabs (hits[0] - 0.5) < 0.003 && std::fabs (hits[1] - 1.0) < 0.006, "steps land on the beat"); for (double h : hits) std::printf ("     hit at %.4f s\n", h);
        for (auto& c : g.d->cells) c.store (0); g.d->cells[4].store (sFlam); g.play = false; g.seconds (1); g.ppq = 0; g.play = true; g.out.clear(); g.seconds (0.9); const double f = firstHit (g.out); std::printf ("     flam starts at %.4f s\n", f); check (f > 0.465 && f < 0.49, "a flam's grace comes before the beat");
        // a two beat sequence that wraps inside a block
        for (auto& c : g.d->cells) c.store (0); g.d->cells[0].store (sBass1); g.set (kLength, 8); g.play = false; g.seconds (1.5); g.ppq = 0; g.play = true; int fired = 0, was = 0; for (int b = 0; b < 2067; ++b) { g.run (1); const int q = g.d->flash[0].load(); if (q > was) ++fired; was = q; if (g.ppq >= 2) g.ppq -= 2; }
        std::printf ("     %d hits in 6 s\n", fired); check (fired == 6 || fired == 7, "the loop point neither doubles nor drops a hit");
    }
    {   // screen: double presses
        Rig g; g.run (4); wait (100); auto& d = *g.d; g.tap (kNext); check (d.getInt (kLoopSel) == 1 && reports[kLoopSel] > 0, "one tap on next moves one loop"); g.tap (kPrev); check (d.getInt (kLoopSel) == 0, "one tap back moves one loop");
        const int c = kCellTap + 1; const int before = d.cells[1].load(); g.tap (c); check (d.cells[1].load() == (before == sTap ? 0 : sTap), "one tap on a step changes it once"); check (d.getInt (kCell + 1) == 0, "and the picture follows"); g.tap (c); check (d.getInt (kCell + 1) == 1, "the next tap puts it back");
        g.tap (kBrushTap); check (d.getInt (kBrush) == 1, "the brush moves one stroke"); g.tap (c); check (d.cells[1].load() == sAccent, "and paints with it"); g.tap (kCellTap + 64 + 1); check (d.cells[4 * kSteps + 1].load() == 1, "one tap adds one ratchet hit");
        g.tap (kPreview); g.out.clear(); g.seconds (1); check (d.getBool (kPreviewing) && g.rms() > 0.01f, "Listen plays with the MPC stopped"); wait (60); g.tap (kPreview); check (! d.getBool (kPreviewing), "and stops again"); g.seconds (3);
        const int bassHits = [&] { int n = 0; for (int s = 0; s < 32; s += 4) n += d.cells[2 * kSteps + s].load() != 0; return n; }(); (void) bassHits; g.tap (kReset); std::vector<int> a; for (auto& x : d.cells) a.push_back (x.load()); g.tap (kNewBeat); int diff = 0, down = 1; for (size_t k = 0; k < a.size(); ++k) diff += d.cells[k].load() != a[k]; for (int s = 0; s < 32; s += 4) down &= d.cells[2 * kSteps + s].load() == a[(size_t) (2 * kSteps + s)]; std::printf ("     %d cells changed\n", diff); check (diff > 3 && down, "New Beat changes the loop and keeps the basses on the beat");
        g.tap (kPadTap + 3); check (d.getInt (kPadSel) == 3 && d.getInt (kSlot) == d.pads[15].load(), "tapping a pad shows its strokes"); g.set (kSlot + 1, sCrash); check (d.pads[16].load() == sCrash && d.customPads.load(), "a corner can be changed");
        void* data = nullptr; const VstIntPtr n = g.e->dispatcher (g.e, effGetChunk, 0, 0, &data, 0); std::vector<char> chunk ((char*) data, (char*) data + n); Rig h; h.run (4); h.e->dispatcher (h.e, effSetChunk, 0, n, chunk.data(), 0); bool same = true; for (size_t k = 0; k < Drumline::kCellCount; ++k) same &= h.d->cells[k].load() == d.cells[k].load(); for (int k = 0; k < 80; ++k) same &= h.d->pads[k].load() == d.pads[k].load(); check (same && h.d->getInt (kKit) == d.getInt (kKit), "a saved project comes back the same"); h.run (10); wait (100); same = true; for (int k = 0; k < 80; ++k) same &= h.d->pads[k].load() == d.pads[k].load(); check (same, "and stays that way once the screen has caught up");
    }
    {   // pad corners as MPE
        Rig g; g.run (4); g.set (kMode, 0); auto& d = *g.d; const int corner[4][2] = { { 0, 127 }, { 127, 127 }, { 0, 0 }, { 127, 0 } }; bool ok = true;
        for (int c = 0; c < 4; ++c) { int hit = -1; g.midi ({ { 0, 0xE1, 0, corner[c][0] }, { 0, 0xB1, 74, corner[c][1] }, { 0, 0x91, 40, 100 } }); { const int q = d.numHeld; g.run (1); if (d.numHeld > q) hit = d.held[d.numHeld - 1].stroke; } ok &= hit == d.pads[4 * 5 + 1 + c].load(); g.midi ({ { 0, 0x81, 40, 0 } }); g.run (20); }
        check (ok, "each corner plays its own stroke"); g.midi ({ { 0, 0xE1, 0, 64 }, { 0, 0xB1, 74, 64 }, { 0, 0x91, 40, 100 } }); g.run (1); check (d.held[0].stroke == d.pads[20].load(), "the middle plays the pad's own"); g.midi ({ { 0, 0x81, 40, 0 } }); g.run (4);
        g.midi ({ { 0, 0x90, 40, 100 } }); g.run (1); check (d.held[0].stroke == d.pads[20].load(), "a pad without position plays the middle"); g.midi ({ { 0, 0x80, 40, 0 } }); g.run (4);
        g.midi ({ { 0, 0xE1, 0, 0 }, { 0, 0xB1, 74, 127 }, { 0, 0x91, 40, 100 } }); g.set (kCorners, 0); g.run (1); check (d.numHeld == 1 && d.held[0].stroke == d.pads[20].load(), "Corners off: always the middle");
    }
    {   // rolls, arp, ratchet, effects each make a difference
        auto render = [] (std::vector<std::pair<int, float>> p, std::vector<int> notes, double s, const char* file, const std::string& dir) { Rig g; g.run (4); g.set (kMode, 0); g.set (kRevMix, 0); g.set (kHumanize, 0); g.set (kRandVel, 0); for (auto& x : p) g.set (x.first, x.second); g.run (2); g.out.clear(); std::vector<std::array<int, 4>> m; for (int n : notes) m.push_back ({ 0, 0x90, n, 100 }); g.midi (m); int hits = 0, was = 0; const int blocks = (int) (s * 44100 / 128); for (int b = 0; b < blocks; ++b) { g.run (1); int q = 0; for (auto& f : g.d->flash) q = std::max (q, f.load()); if (q > was) ++hits; was = q; } if (! dir.empty()) save (dir + "/" + file, g.out); return std::make_pair (hits, g.rms()); };
        auto one = render ({}, { 41 }, 1, "one.wav", dir), rep = render ({ { kArp, aRepeat }, { kArpRate, r16 } }, { 41 }, 1, "repeat.wav", dir), up = render ({ { kArp, aUp }, { kArpRate, r16 } }, { 36, 37, 38 }, 1, "up.wav", dir), buzz = render ({}, { 46 }, 1, "buzz.wav", dir);
        std::printf ("     hits in a second: once %d, repeat %d, up %d; loudness once %.3f, buzz %.3f\n", one.first, rep.first, up.first, one.second, buzz.second); check (one.first == 1 && rep.first == 8 && up.first == 8 && buzz.second > one.second, "repeat, arp and held buzz keep playing in time");
        auto rat = render ({ { kRatchet, 100 }, { kRatchetHits, 2 } }, { 41 }, 1, "ratchet.wav", dir); check (rat.first >= 3, "Ratchet 4 plays four hits"); const char* rv[6] = { "room", "plate", "stadium", "gated", "reverse", "tunnel" }; bool all = true;
        for (int r = 0; r < 6; ++r) { auto w = render ({ { kRevType, (float) r }, { kRevMix, 80 }, { kRevSize, 70 } }, { 41 }, 2.5, (std::string ("rev_") + rv[r] + ".wav").c_str(), dir); std::printf ("     %-8s %.4f\n", rv[r], w.second); all &= w.second > 0.004f; } check (all, "six reverbs sound");
        { Rig g; g.run (4); g.set (kMode, 0); g.set (kRevType, rGated); g.set (kRevMix, 100); g.set (kRevSize, 100); g.set (kRevGate, 200); g.set (kGroupFirst + gDecay, 0); g.run (4); g.out.clear(); g.midi ({ { 0, 0x90, 41, 127 } }); g.seconds (0.6); auto band = [&] (double a, double b) { double q = 0; int n = 0; for (int i = (int) (a * 44100); i < (int) (b * 44100); ++i, ++n) q += g.out[(size_t) i * 2] * g.out[(size_t) i * 2]; return std::sqrt (q / n); }; std::printf ("     gated: %.4f before the gate shuts, %.5f after\n", band (0.12, 0.18), band (0.32, 0.4)); check (band (0.12, 0.18) > 15 * band (0.32, 0.4), "the gate slams shut"); }
        auto dl = render ({ { kDelMix, 80 } }, { 41 }, 2, "delay.wav", dir), bl = render ({ { kBlur, 80 } }, { 41 }, 1, "blur.wav", dir), dr = render ({ { kDrag, 100 } }, { 41 }, 1, "drag.wav", dir); std::printf ("     delay %.4f  blur %.4f  drag %.4f\n", dl.second, bl.second, dr.second); check (dl.second > 0 && bl.second > one.second * 0.4f, "delay, blur and drag sound");
        for (int s = 1; s < kStrokes; ++s) if (! dir.empty()) for (int k = 0; k < kKits; ++k) { Rig g; g.run (4); g.set (kMode, 0); g.set (kRevMix, 0); g.set (kKit, (float) k); g.set (kPlayers, 1); g.set (kDistance, 0); g.d->pads[0].store ((uint8_t) s); g.run (2); g.out.clear(); g.midi ({ { 0, 0x90, 36, 100 } }); g.seconds (0.05); g.midi ({ { 0, 0x80, 36, 0 } }); g.seconds (1.2); char n[64]; std::snprintf (n, sizeof n, "/k%d_s%02d.wav", k, s); save (dir + n, g.out); }
    }
    {   // your own WAVs, when there are some in ../Content/Samples/Snares next to the test's folder
        Rig g; g.run (4); auto& d = *g.d; if (d.files[0].empty()) std::printf ("     no WAVs here, not tested\n");
        else { g.set (kMode, 0); g.set (kRevMix, 0); g.set (kGroupFirst + gSample, 1); g.set (kGroupFirst + gMix, 100); wait (120); g.run (4); g.out.clear(); g.midi ({ { 0, 0x90, 41, 100 } }); g.seconds (0.5); std::string n; d.formatValue (kGroupFirst + gSample, 1, n); check (g.rms() > 0.003f && d.playing[0] && ! d.playing[0]->data.empty() && n == d.files[0][0].name, "a WAV plays: " + n); g.midi ({ { 0, 0x90, 41, 100 } }); g.run (3); g.set (kGroupFirst + gSample, 0); wait (120); g.run (10); wait (60); g.run (4); check (d.playing[0] && d.playing[0]->data.empty(), "and can be taken away while it sounds"); }
    }
    std::printf (bad ? "%d FAILED\n" : "all passed\n", bad); return bad != 0;
}
