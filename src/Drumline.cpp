// Drumline.cpp - the instrument: pads, loops, step sequencer, rolls, and everything the touch screen shows.
//
// Threads: the MPC sets parameters from its own thread; the audio thread plays; one worker thread loads WAVs and tells
// the MPC about values that Drumline changed itself. The pattern and the pads are atomics, so nobody waits.
#include "mpc_plugin.h"
#include "mpc_resources.h"
#include "dsp/mpe.h"
#include "dsp/wav.h"
#include "DrumEngine.h"
#include "Loops.h"
#include "mpce_pads.h"
#include <chrono>
#include <dirent.h>
#include <thread>

using namespace dl;

enum
{
    kVolume, kLoopSel, kMode, kKit, kIntensity, kPlayers, kDistance, kWires, kHumanize, kRandVel, kPunch,
    kSwing, kRate, kLength,
    kGroupFirst,                                                          // ten settings for each of the four drums
    gPitch = 0, gTone, gDecay, gLevel, gPan, gReverb, gDelay, gMix, gSample, gSamplePitch, kPerGroup,
    kArp = kGroupFirst + kPerGroup * kGroups, kArpRate, kRatchet, kRatchetHits, kDrag, kBlur, kFlam, kRollRate,
    kRevType, kRevSize, kRevGate, kRevTone, kRevMix, kDelTime, kDelFb, kDelTone, kDelMix, kDelPing, kSlap,
    kBaseNote, kCorners,
    // the screen: buttons that act once per tap, and values that only show something
    kPrev, kNext, kPreview, kNewBeat, kReset, kClear, kPadReset, kLearn,
    kStepPage, kDrumPage, kFxPage, kBrushTap, kBrush = kBrushTap + kLanes, kCellTap = kBrush + kLanes, kCell = kCellTap + 16 * 5, kPadTap = kCell + 16 * 5,
    kPadName = kPadTap + 16, kPadState = kPadName + 16, kPadSel = kPadState + 16, kSlot, kPreviewing = kSlot + 5, kPlayhead, kLearning, kCornerNow, kLoopInfo, kDirty,
    kNumParams
};
static constexpr int kActions = kLearn - kPrev + 1;
static const char* const kGroupName[kGroups] = { "Snare", "Tenor", "Bass", "Cymbal" };
static const char* const kGroupId[kGroups] = { "sn", "tn", "bs", "cy" };
static const float kDelayBeats[8] = { 0.125f, 1.0f / 6, 0.25f, 1.0f / 3, 0.5f, 0.75f, 1.0f, 1.5f };
enum { aOff, aRepeat, aUp, aDown, aUpDown, aRandom, aPara, aAround };

// Pads A01 to A16 as they come out of the box. A loop that needs another stroke swaps it in for a pad it does not use.
static const uint8_t kPads[16] = { sBass1, sBass2, sBass3, sBass4, sTap, sAccent, sGhost, sRimshot, sFlam, sDrag, sBuzz, sRimClick, sTenor1, sTenor2, sHat, sHatOpen };
static const uint8_t kBankB[16] = { sTenor1, sTenor2, sTenor3, sTenor4, sBassAll, sRoll, sBackstick, sHatChoke, sCrash, sNone, sNone, sNone, sNone, sNone, sNone, sNone };
// Corners in the order of MpcePads::Corner: top left, top right, low left, low right.
static void cornersFor (int stroke, uint8_t* c)
{
    static const uint8_t t[4][4] = { { sRimshot, sRimClick, sGhost, sBuzz }, { sTenor3, sTenor4, sTenor1, sTenor2 }, { sBass3, sBass4, sBass1, sBass2 }, { sHatOpen, sCrash, sHat, sHatChoke } };
    for (int i = 0; i < 4; ++i) c[i] = stroke == sNone ? (uint8_t) sNone : t[groupOf (stroke)][i];
    if (stroke == sGhost || stroke == sRimClick || stroke == sBuzz) { c[0] = sRimshot; c[1] = sFlam; c[2] = sTap; c[3] = sDrag; }
}

class Drumline : public mpc::Plugin
{
public:
    Drumline() : Plugin (makeInfo())
    {
        for (int g = 0; g < kGroups; ++g) findSamples (g);
        auto pct = [&] (const char* id, const char* name, float def) { addParam (mpc::floatParam (id, name, 0, 100, def, "%", 0)); };
        auto tilt = [&] (const std::string& id, const std::string& name) { addParam (mpc::floatParam (id.c_str(), name.c_str(), -100, 100, 0, "", 0)); };
        std::vector<std::string> loops; for (auto& l : kLoop) loops.push_back (l.name);
        pct ("d2_volume", "Volume", 80);
        addParam (mpc::choiceParam ("d2_loop", "Loop", loops, 0));
        addParam (mpc::choiceParam ("d2_mode", "Play Mode", { "Pads", "Loop" }, 1));
        addParam (mpc::choiceParam ("d2_kit", "Kit", { "Field", "Indoor", "Vintage", "Show Style", "Trap" }, 0));
        pct ("d2_intensity", "Intensity", 60);
        addParam (mpc::intParam ("d2_players", "Line Size", 1, 4, 3));
        pct ("d2_distance", "Distance", 25); pct ("d2_wires", "Snare Wires", 80); pct ("d2_humanize", "Humanize", 25); pct ("d2_randvel", "Random Velocity", 10); pct ("d2_punch", "Punch", 25);
        pct ("d2_swing", "Swing", 0);
        addParam (mpc::choiceParam ("d2_rate", "Step Rate", { "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T" }, r16));
        addParam (mpc::intParam ("d2_steps", "Steps", 1, 32, 32));
        for (int g = 0; g < kGroups; ++g)
        {
            const std::string i = std::string ("d2_") + kGroupId[g] + "_", n = std::string (kGroupName[g]) + " ";
            addParam (mpc::floatParam ((i + "pitch").c_str(), (n + "Pitch").c_str(), -24, 24, 0, g == gTenor || g == gBass ? "" : "st", 1));
            tilt (i + "tone", n + "Tone");
            pct ((i + "decay").c_str(), (n + "Decay").c_str(), 50); pct ((i + "level").c_str(), (n + "Level").c_str(), 75);
            tilt (i + "pan", n + "Pan");
            pct ((i + "reverb").c_str(), (n + "Reverb").c_str(), g == gBass ? 25 : g == gCymbal ? 30 : 70); pct ((i + "delay").c_str(), (n + "Delay").c_str(), g == gBass ? 0 : g == gCymbal ? 20 : 60);
            pct ((i + "mix").c_str(), (n + "WAV Mix").c_str(), 0);
            addParam (mpc::intParam ((i + "wav").c_str(), (n + "WAV").c_str(), 0, std::max (1, (int) files[g].size()), 0));
            addParam (mpc::floatParam ((i + "wavpitch").c_str(), (n + "WAV Pitch").c_str(), -24, 24, 0, "st", 0));
        }
        addParam (mpc::choiceParam ("d2_arp", "Arp", { "Off", "Repeat", "Up", "Down", "Up & Down", "Random", "Paradiddle", "Around" }, aOff));
        addParam (mpc::choiceParam ("d2_arprate", "Arp Rate", { "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T" }, r16));
        pct ("d2_ratchet", "Ratchet", 0);
        addParam (mpc::choiceParam ("d2_ratchethits", "Ratchet Hits", { "2", "3", "4", "Mix" }, 3));
        pct ("d2_drag", "Drag", 0); pct ("d2_blur", "Blur", 0);
        addParam (mpc::floatParam ("d2_flam", "Flam Width", 8, 45, 24, "ms", 0));
        addParam (mpc::choiceParam ("d2_rollrate", "Roll Speed", { "1/16", "1/16T", "1/32", "1/32T" }, 2));
        addParam (mpc::choiceParam ("d2_revtype", "Reverb Type", { "Room", "Plate", "Stadium", "Gated", "Reverse", "Tunnel" }, 0));
        pct ("d2_revsize", "Reverb Size", 45);
        addParam (mpc::floatParam ("d2_revgate", "Gate Time", 40, 600, 190, "ms", 0));
        tilt ("d2_revtone", "Reverb Tone"); pct ("d2_revmix", "Reverb Mix", 22);
        addParam (mpc::choiceParam ("d2_deltime", "Delay Time", { "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/8D", "1/4", "1/4D" }, 5));
        pct ("d2_delfb", "Delay Feedback", 35); tilt ("d2_deltone", "Delay Tone"); pct ("d2_delmix", "Delay Mix", 0);
        addParam (mpc::boolParam ("d2_delping", "Ping Pong", true)); pct ("d2_slap", "Slapback", 0);
        addParam (mpc::intParam ("d2_base", "First Pad", 0, 111, 36)); addParam (mpc::boolParam ("d2_corners", "Pad Corners", true));

        auto hidden = [&] (mpc::Param p) { p.automatable = false; addParam (p); };
        auto button = [&] (const std::string& id, const std::string& name) { hidden (mpc::boolParam (id.c_str(), name.c_str(), false)); };
        auto number = [&] (const std::string& id, const std::string& name, int lo, int hi, int def) { hidden (mpc::intParam (id.c_str(), name.c_str(), lo, hi, def)); };
        auto n = [] (int v) { return std::to_string (v); };
        button ("d2_prev", "Loop Back"); button ("d2_next", "Loop Next"); button ("d2_preview", "Listen"); button ("d2_new", "New Beat"); button ("d2_reset", "Reset Loop"); button ("d2_clear", "Clear Steps");
        button ("d2_padreset", "Reset Pads"); button ("d2_learn", "Learn First Pad");
        hidden (mpc::choiceParam ("d2_steppage", "Step Page", { "1-16", "17-32" }, 0));
        hidden (mpc::choiceParam ("d2_drumpage", "Drum Page", { "Sound", "Mix", "Your WAVs" }, 0)); hidden (mpc::choiceParam ("d2_fxpage", "FX Page", { "Rolls", "Space" }, 0));
        for (int l = 0; l < kLanes; ++l) button ("d2_brushtap" + n (l), std::string (kGroupName[l]) + " Brush Next");
        for (int l = 0; l < kLanes; ++l) { int c; laneStrokes (l, c); number ("d2_brush" + n (l), std::string (kGroupName[l]) + " Brush", 0, c - 1, 0); }
        for (int l = 0; l < 5; ++l) for (int s = 0; s < 16; ++s) button ("d2_tap" + n (l) + "_" + n (s), "Tap " + n (l + 1) + "." + n (s + 1));
        for (int l = 0; l < 5; ++l) for (int s = 0; s < 16; ++s) { int c = 3; if (l < kLanes) laneStrokes (l, c); number ("d2_cell" + n (l) + "_" + n (s), "Cell " + n (l + 1) + "." + n (s + 1), 0, c, 0); }
        for (int p = 0; p < 16; ++p) button ("d2_padtap" + n (p), "Pad " + n (p + 1) + " Tap");
        std::vector<std::string> strokes; for (int s = 0; s < kStrokes; ++s) strokes.push_back (strokeName (s));
        for (int p = 0; p < 16; ++p) hidden (mpc::choiceParam (("d2_padname" + n (p)).c_str(), ("Pad " + n (p + 1)).c_str(), strokes, kPads[p]));
        for (int p = 0; p < 16; ++p) number ("d2_padstate" + n (p), "Pad " + n (p + 1) + " Light", 0, 3, 0);
        number ("d2_padsel", "Pad", 0, 15, 4);
        static const char* const slot[5] = { "Pad Middle", "Pad Top Left", "Pad Top Right", "Pad Low Left", "Pad Low Right" };
        for (int s = 0; s < 5; ++s) hidden (mpc::choiceParam (("d2_slot" + n (s)).c_str(), slot[s], strokes, 0));
        button ("d2_previewing", "Listening"); number ("d2_playhead", "Playhead", 0, 16, 0); button ("d2_learning", "Learning"); number ("d2_cornernow", "Corner", 0, 5, 0); number ("d2_info", "Loop Info", 0, kLoops - 1, 0); button ("d2_dirty", "Changed");

        std::vector<float> base; for (int i = 0; i < kPrev; ++i) base.push_back (param (i).def);       // programs leave the screen's own values alone
        applyLoop (0);
        for (int i = 0; i < kLoops; ++i) { auto v = base; settings (i, [&] (int p, float x) { v[(size_t) p] = x; }); v[kLoopSel] = (float) i; addProgram (kLoop[i].name, v); }

        mpc::MpeOptions mpe; mpe.pressOn = true; enableMpe (mpe);             // last, after everything else
        for (auto& m : moved) m.store (false);
        worker = std::thread ([this] { work(); });
    }
    ~Drumline() override
    {
        quit.store (true); if (worker.joinable()) worker.join();
        for (int g = 0; g < kGroups; ++g) { delete incoming[g].exchange (nullptr); delete outgoing[g].exchange (nullptr); delete playing[g]; }
    }

    static mpc::PluginInfo makeInfo()
    { mpc::PluginInfo i; i.name = "Drumline"; i.vendor = "ECHOSCAPE"; i.uniqueId = MPC_FOURCC ('E', '7', 'A', 'O'); i.version = 2000; i.isInstrument = true; i.numInputs = 0; i.numOutputs = 2; return i; }

    void prepare (double sr, int) override { voices.prepare (sr); mixer.prepare (sr); reset(); }
    void reset() override { voices.reset(); mixer.reset(); mpeIn.reset(); corners.reset(); queued = 0; numHeld = 0; wasRunning = false; lastStep = -1; playPos = 0; arpPhase = 0; for (float& p : poly) p = 0; chanPressure = 0; }

    // ------------------------------------------------------------------------------------------------ settings

    void parameterChanged (int i, float value) override
    {
        const int v = (int) std::lround (value); if (i >= kNumParams) return;
        const bool same = seen[i].exchange (v) == v, on = v != 0;            // the MPC repeats values we already have
        if (i == kLoopSel) { if (v != loaded.load()) applyLoop (v); }
        else if (i >= kPrev && i <= kLearn)
        {
            if (! tapped (i - kPrev, on)) return;
            if (i == kPrev || i == kNext) { const int l = (getInt (kLoopSel) + (i == kNext ? 1 : kLoops - 1)) % kLoops; quiet (kLoopSel, l); applyLoop (l); }
            else if (i == kPreview) quiet (kPreviewing, getBool (kPreviewing) ? 0 : 1);
            else if (i == kNewBeat) newBeat();
            else if (i == kReset) applyLoop (getInt (kLoopSel));
            else if (i == kClear) { for (auto& c : cells) c.store (0); quiet (kDirty, 1); lightPads(); }
            else if (i == kPadReset) { customPads.store (false); padsForLoop(); }
            else if (i == kLearn) quiet (kLearning, getBool (kLearning) ? 0 : 1);
        }
        else if (i >= kBrushTap && i < kBrushTap + kLanes) { if (tapped (kActions + i - kBrushTap, on)) { const int l = i - kBrushTap; int n; laneStrokes (l, n); quiet (kBrush + l, (getInt (kBrush + l) + 1) % n); } }
        else if (i >= kCellTap && i < kCellTap + 80) { if (tapped (kActions + kLanes + i - kCellTap, on)) tapCell ((i - kCellTap) / 16, (i - kCellTap) % 16); }
        else if (i >= kPadTap && i < kPadTap + 16) { if (tapped (kActions + kLanes + 80 + i - kPadTap, on)) { quiet (kPadSel, i - kPadTap); showSlots(); audition.store (pads[(i - kPadTap) * 5].load() + 1); } }
        else if (i == kPadSel) { if (! same) showSlots(); }
        else if (i >= kSlot && i < kSlot + 5)
        {
            auto& p = pads[getInt (kPadSel) * 5 + i - kSlot];
            if (! same && p.load() != v) { p.store ((uint8_t) v); customPads.store (true); if (i == kSlot) lightPads(); }
        }
    }

    // What a loop sets besides its notes.
    template <typename F> static void settings (int i, F put)
    {
        const Loop& l = kLoop[i];
        put (kKit, (float) l.kit); put (kRate, (float) l.rate); put (kSwing, l.swing); put (kLength, (float) std::strlen (l.snare)); put (kPlayers, (float) l.players); put (kDistance, l.distance);
        put (kRevType, (float) l.reverb); put (kRevSize, l.size); put (kRevMix, l.mix); put (kDelTime, (float) l.delay); put (kDelMix, l.delayMix); put (kBlur, l.blur); put (kPunch, l.punch);
    }
    void applyLoop (int i)
    {
        i = std::max (0, std::min (kLoops - 1, i)); const Loop& l = kLoop[i]; const char* const row[4] = { l.snare, l.tenor, l.bass, l.cymbal }; const int n = (int) std::strlen (l.snare);
        loaded.store (i); quiet (kLoopInfo, i); settings (i, [this] (int p, float x) { quiet (p, x); });
        for (int s = 0; s < kSteps; ++s) { for (int k = 0; k < kLanes; ++k) cells[k * kSteps + s].store (s < n ? strokeFor (k, row[k][s]) : (uint8_t) sNone); const char r = *l.ratchet && s < n ? l.ratchet[s] : '.'; cells[kLanes * kSteps + s].store (r >= '2' && r <= '4' ? (uint8_t) (r - '1') : (uint8_t) 0); }
        quiet (kDirty, 0); padsForLoop();
    }

    // In Pads mode the pads hold every stroke of the loop, so it can be played by hand.
    void padsForLoop()
    {
        if (customPads.load()) { lightPads(); return; }
        uint8_t p[16]; std::memcpy (p, kPads, 16); bool used[kStrokes] = {}; uses (used);
        for (int s = 1; s < kStrokes; ++s) if (used[s] && std::find (p, p + 16, s) == p + 16)
        {
            int at = -1; for (int k = 15; k >= 0; --k) if (! used[p[k]] && (at < 0 || (groupOf (p[k]) == groupOf (s) && groupOf (p[at]) != groupOf (s)))) at = k;
            if (at >= 0) p[at] = (uint8_t) s;
        }
        for (int k = 0; k < 16; ++k) { uint8_t c[4]; cornersFor (p[k], c); pads[k * 5].store (p[k]); for (int j = 0; j < 4; ++j) pads[k * 5 + 1 + j].store (c[j]); }
        showSlots(); lightPads();
    }
    void uses (bool* used) const { const int n = getInt (kLength); for (int k = 0; k < kLanes; ++k) for (int s = 0; s < n; ++s) used[cells[k * kSteps + s].load()] = true; }
    void lightPads()
    {
        bool used[kStrokes] = {}; uses (used); used[0] = false;
        for (int k = 0; k < 16; ++k) { const int s = pads[k * 5].load(); quiet (kPadName + k, s); inLoop[k].store (used[s]); }
    }
    void showSlots() { const int p = getInt (kPadSel); for (int s = 0; s < 5; ++s) quiet (kSlot + s, pads[p * 5 + s].load()); }

    void tapCell (int lane, int column)
    {
        const int s = getInt (kStepPage) * 16 + column; auto& c = cells[lane * kSteps + s];
        if (lane == kLanes) c.store ((uint8_t) ((c.load() + 1) & 3));
        else { int n; const uint8_t b = laneStrokes (lane, n)[getInt (kBrush + lane)]; c.store (c.load() == b ? (uint8_t) sNone : b); }
        quiet (kDirty, 1); lightPads();
    }

    // A variation that keeps the loop's backbone: the basses on the beat and the loud snares stay where they are.
    void newBeat()
    {
        Rng r; r.s = (uint32_t) std::chrono::steady_clock::now().time_since_epoch().count() | 1u; const Loop& l = kLoop[getInt (kLoopSel)]; const char* const row[4] = { l.snare, l.tenor, l.bass, l.cymbal };
        const int n = (int) std::strlen (l.snare), beat = l.rate == r8T ? 3 : 4, bar = n / 2; const bool corps = l.style <= 1;
        // a loop of the same style lends some of its tenors and basses
        int o = getInt (kLoopSel); do o = (o / 6) * 6 + (int) (r.uni() * 6) % 6; while (std::strlen (kLoop[o].snare) != std::strlen (l.snare) && o != getInt (kLoopSel)); const Loop& other = kLoop[o]; const bool borrow = std::strlen (other.snare) == (size_t) n && r.uni() < 0.6f;
        for (int s = 0; s < kSteps; ++s) for (int k = 0; k < kLanes; ++k) cells[k * kSteps + s].store (s < n ? strokeFor (k, row[k][s]) : (uint8_t) sNone);
        auto at = [&] (int k, int s) -> std::atomic<uint8_t>& { return cells[k * kSteps + s]; };
        for (int s = 0; s < n; ++s)
        {
            const bool strong = s % beat == 0, last = s >= n - beat; const uint8_t a = at (0, s).load(); const float u = r.uni();
            if (a == sTap && u < 0.22f) at (0, s).store (corps ? (u < 0.08f ? sDrag : u < 0.15f ? sGhost : sAccent) : (u < 0.15f ? sGhost : sNone));
            else if (a == sGhost && u < 0.3f) at (0, s).store (u < 0.12f ? sDrag : u < 0.2f ? sTap : sNone);
            else if (a == sAccent && corps && ! strong && u < 0.3f) at (0, s).store (u < 0.14f ? sFlam : u < 0.22f ? sRimshot : sTap);
            else if (a == sNone && ! strong && u < (corps ? 0.10f : 0.09f)) at (0, s).store (u < 0.07f ? sGhost : sTap);
            if (borrow && s >= bar) at (gTenor, s).store (strokeFor (gTenor, other.tenor[s]));
            const uint8_t t = at (gTenor, s).load(); if (t && r.uni() < 0.35f) at (gTenor, s).store ((uint8_t) (sTenor1 + std::max (0, std::min (3, t - sTenor1 + (r.uni() < 0.5f ? -1 : 1)))));
            if (! t && last && r.uni() < 0.3f) at (gTenor, s).store ((uint8_t) (sTenor4 - (s - (n - beat)) % 4));
            const uint8_t b = at (gBass, s).load(); if (b && ! strong && r.uni() < 0.28f) { at (gBass, s).store (sNone); const int m = s + (r.uni() < 0.5f ? -1 : 1); if (m > 0 && m < n && ! at (gBass, m).load()) at (gBass, m).store (b); }
            cells[kLanes * kSteps + s].store ((a || at (gTenor, s).load()) && ! strong && r.uni() < 0.07f ? (uint8_t) (r.uni() < 0.6f ? 1 : 2) : (uint8_t) 0);
        }
        quiet (kDirty, 1); padsForLoop();
    }

    bool formatValue (int i, float value, std::string& out) override
    {
        const int v = (int) std::lround (value);
        if (i == kLoopInfo) { const Loop& l = kLoop[std::max (0, std::min (kLoops - 1, v))]; out = std::string (kStyles[l.style]) + ", best near " + std::to_string (l.bpm) + " BPM"; return true; }
        if (i >= kGroupFirst && i < kArp)
        {
            const int g = (i - kGroupFirst) / kPerGroup, w = (i - kGroupFirst) % kPerGroup;
            if (w == gSample) { out = files[g].empty() ? "No WAVs" : v < 1 ? "None" : files[g][(size_t) std::min ((int) files[g].size(), v) - 1].name; return true; }
            if (w == gPitch && (g == gTenor || g == gBass))              // the lowest drum's note
            {
                static const char* const nn[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; const Kit& k = kit (getInt (kKit));
                const float m = 69 + 12 * std::log2 ((g == gTenor ? k.tenorHz : k.bassHz) / 440) + value; const int r = (int) std::lround (m), c = (int) std::lround ((m - (float) r) * 100); out = nn[(r + 120) % 12] + std::to_string (r / 12 - 1);
                if (std::abs (c) > 4) out += (c > 0 ? " +" : " ") + std::to_string (c); return true;
            }
        }
        if (i == kBaseNote) { static const char* const nn[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; out = std::string (nn[v % 12]) + std::to_string (v / 12 - 2) + " (" + std::to_string (v) + ")"; return true; }
        if (i == kPadSel) { char b[8]; std::snprintf (b, sizeof b, "A%02d", v + 1); out = b; return true; }
        if (i == kPlayers) { static const char* const n[5] = { "", "Solo", "Duo", "Trio", "Full Line" }; out = n[std::max (1, std::min (4, v))]; return true; }
        return false;
    }

    void saveExtraState (std::vector<uint8_t>& out) override
    { out.push_back (1); out.push_back (customPads.load()); for (auto& c : cells) out.push_back (c.load()); for (auto& p : pads) out.push_back (p.load()); for (int g = 0; g < kGroups; ++g) { const int s = getInt (kGroupFirst + g * kPerGroup + gSample); const std::string n = s > 0 && s <= (int) files[g].size() ? files[g][(size_t) s - 1].name : ""; out.push_back ((uint8_t) std::min<size_t> (255, n.size())); out.insert (out.end(), n.begin(), n.begin() + (long) std::min<size_t> (255, n.size())); } }
    void loadExtraState (const uint8_t* d, size_t size) override
    {
        if (size < 2 + sizeof cells + sizeof pads || d[0] != 1) return;
        customPads.store (d[1] != 0); size_t at = 2;
        for (size_t k = 0; k < kCellCount; ++k) { const int lane = (int) k / kSteps; const uint8_t v = d[at++]; cells[k].store (lane == kLanes ? (uint8_t) (v & 3) : v < kStrokes && (v == 0 || groupOf (v) == lane) ? v : (uint8_t) 0); }
        for (auto& p : pads) { const uint8_t v = d[at++]; p.store (v < kStrokes ? v : (uint8_t) 0); }
        for (int g = 0; g < kGroups && at < size; ++g)                    // WAVs are found again by name, the list may have changed
        { const size_t n = d[at++]; if (at + n > size) break; const std::string name ((const char*) d + at, n); at += n; int f = 0; for (size_t k = 0; k < files[g].size(); ++k) if (files[g][k].name == name) f = (int) k + 1; quiet (kGroupFirst + g * kPerGroup + gSample, n ? f : 0); }
        loaded.store (getInt (kLoopSel)); showSlots(); lightPads();
        quiet (kPreviewing, 0); quiet (kLearning, 0);
    }

    // ------------------------------------------------------------------------------------------------ playing

    void process (mpc::ProcessContext& ctx) override
    {
        running.store (true, std::memory_order_relaxed); sr = ctx.sampleRate; bpm = ctx.transport.bpm > 20 ? ctx.transport.bpm : 120; perSample = bpm / 60 / sr;
        readSettings();
        const bool host = ctx.transport.playing, loopOn = getInt (kMode) == 1, preview = getBool (kPreviewing), run = (host && loopOn) || preview;
        const double pos = host ? ctx.transport.ppqPos : playPos;
        if (run) { const bool jump = ! wasRunning || std::fabs (pos - expect) > perSample * 64 + 1e-4; if (jump) startAt (pos, ! wasRunning); schedule (pos, ctx.numFrames); expect = pos + ctx.numFrames * perSample; playPos = expect; }
        else { if (wasRunning) dropQueued (true); if (! host) playPos = 0; lastStep = -1; }
        wasRunning = run; hostPos = pos;

        if (const int a = audition.exchange (0)) stroke (a - 1, 0.85f, 0, false, 0);
        int done = 0, e = 0;
        while (done < ctx.numFrames)
        {
            while (e < ctx.numMidiEvents && ctx.midi[e].sampleOffset <= done) { const int at = ctx.midi[e].sampleOffset; for (; e < ctx.numMidiEvents && ctx.midi[e].sampleOffset <= std::max (at, done); ++e) midi (ctx.midi[e]); struckPads(); }
            int n = std::min (32, ctx.numFrames - done); if (e < ctx.numMidiEvents) n = std::min (n, std::max (1, ctx.midi[e].sampleOffset - done));
            holdRolls (n); arpTick (hostPos + done * perSample, n, host);
            for (int q = 0; q < queued;) { Hit& h = queue[q]; if (h.wait < n) { fire (h); queue[q] = queue[--queued]; } else { h.wait -= n; ++q; } }
            float bus[kGroups][2][64] = {}; voices.render (bus, n); mixer.run (bus, ctx.outputs[0] + done, ctx.outputs[1] + done, n);
            done += n;
        }
        for (int k = 0; k < 16; ++k) flash[k].store (std::max (0, flash[k].load (std::memory_order_relaxed) - ctx.numFrames), std::memory_order_relaxed);
        const int c = corners.on() ? corners.shownCorner() : MpcePads::kNone; cornerNow.store (numHeld == 0 ? 0 : c == MpcePads::kNone ? 1 : c + 2, std::memory_order_relaxed);
        if (run) { const int n = std::max (1, getInt (kLength)); shownStep.store ((int) (((int64_t) std::floor (expect / stepBeats + 1e-6)) % n + n) % n + 1, std::memory_order_relaxed); } else shownStep.store (0, std::memory_order_relaxed);
    }

private:
    struct Hit { int wait; uint8_t stroke; float vel; bool fromLoop; };
    struct Held { int note, channel; uint8_t stroke; float vel; double next; int bounce; };
    struct File { std::string name, path; };

    void readSettings()
    {
        auto u = [this] (int i) { return get (i) * 0.01f; };
        line.kit = getInt (kKit); line.players = getInt (kPlayers); line.intensity = u (kIntensity); line.wires = u (kWires); line.humanize = u (kHumanize);
        FxSettings f; f.reverb = getInt (kRevType); f.size = u (kRevSize); f.gate = get (kRevGate) * 0.001f; f.rTone = u (kRevTone); f.rMix = u (kRevMix); f.dTime = (float) (kDelayBeats[getInt (kDelTime)] * 60 / bpm); f.dFb = u (kDelFb) * 0.92f; f.dTone = u (kDelTone); f.dMix = u (kDelMix); f.ping = getBool (kDelPing);
        f.slap = u (kSlap) * 0.8f; f.blur = u (kBlur); f.distance = u (kDistance); f.punch = u (kPunch); f.volume = u (kVolume) * u (kVolume) * 2.0f;
        for (int g = 0; g < kGroups; ++g)
        {
            const int b = kGroupFirst + g * kPerGroup; GroupSettings& s = group[g];
            s.pitch = get (b + gPitch); s.tone = u (b + gTone); s.decay = std::exp2 ((u (b + gDecay) - 0.5f) * 4); s.level = u (b + gLevel) * u (b + gLevel) * 1.78f; s.pan = u (b + gPan); s.sampleMix = u (b + gMix); s.samplePitch = get (b + gSamplePitch); s.on = s.level > 1e-4f;
            f.rSend[g] = u (b + gReverb); f.dSend[g] = u (b + gDelay); f.tone[g] = s.tone;
            if (! outgoing[g].load (std::memory_order_acquire)) if (Sample* n = incoming[g].exchange (nullptr)) { voices.dropSample (playing[g]); outgoing[g].store (playing[g], std::memory_order_release); playing[g] = n; }
        }
        mixer.set (f);
        randVel = u (kRandVel); drag = u (kDrag); ratchet = u (kRatchet); graceGap = get (kFlam) * 0.001f; stepBeats = kStepBeats[getInt (kRate)]; swing = u (kSwing) * 0.5f;
        static const float roll[4] = { 0.25f, 1.0f / 6, 0.125f, 1.0f / 12 }; rollBeats = roll[getInt (kRollRate)];
        mpc::MpeSettings m = mpe(); const bool c = getBool (kCorners); if (c) m.enabled = true; mpeIn.setSettings (m); corners.set (c, false);
    }

    void push (double wait, int s, float vel, bool fromLoop) { if (queued < kQueue) queue[queued++] = { std::max (0, (int) wait), (uint8_t) s, std::max (0.02f, std::min (1.0f, vel)), fromLoop }; }
    void dropQueued (bool loopOnly) { for (int q = 0; q < queued;) if (! loopOnly || queue[q].fromLoop) queue[q] = queue[--queued]; else ++q; }

    void fire (const Hit& h)
    {
        float v = h.vel; if (randVel > 0) v *= 1 + rng.bi() * randVel * 0.65f; if (line.humanize > 0) v *= 1 + rng.bi() * line.humanize * 0.10f;
        v = std::max (0.03f, std::min (1.0f, v)); const Sample* s[kGroups]; for (int g = 0; g < kGroups; ++g) s[g] = playing[g];
        voices.hit (h.stroke, v, line, group, s); if (v > 0.3f) mixer.trigger (groupOf (h.stroke));
        for (int k = 0; k < 16; ++k) if (pads[k * 5].load (std::memory_order_relaxed) == h.stroke) flash[k].store ((int) (sr * 0.09), std::memory_order_relaxed);
    }

    // One written stroke becomes its real hits. `lead` is how far ahead the loop looks, so graces land before the beat;
    // a pad has no lead: its grace sounds at once and the main hit follows. `length` is how long a roll lasts.
    void stroke (int s, float vel, double lead, bool loop, double length)
    {
        if (s <= sNone || s >= kStrokes) return;
        const double gap = graceGap * sr; double main = lead; int graces = 0; uint8_t hit = (uint8_t) s; float gv = 0.34f;
        switch (s)
        {
            case sTap: vel *= 0.62f; break;
            case sGhost: vel *= 0.27f; break;
            case sAccent: vel = std::max (vel, 0.55f + 0.45f * vel); break;
            case sFlam: graces = 1; hit = sAccent; break;
            case sDrag: graces = 2; hit = sAccent; vel *= 0.9f; gv = 0.30f; break;
            case sBuzz: case sRoll: rollHits (s, vel, lead, length, loop); return;
            default: break;
        }
        if (drag > 0 && ! graces && (groupOf (s) == gSnare || groupOf (s) == gTenor) && s != sGhost && rng.uni() < drag) { graces = rng.uni() < 0.35f ? 1 : drag > 0.6f && rng.uni() < 0.4f ? 3 : 2; gv = 0.18f + 0.2f * drag; }
        if (graces && ! loop) main += graces * gap;
        const uint8_t soft = groupOf (s) == gSnare ? (uint8_t) sTap : hit;
        for (int g = 0; g < graces; ++g) { const double w = main - (graces - g) * gap; if (w >= 0) push (w, soft, vel * gv * (0.85f + 0.15f * (float) g), loop); }
        push (main, hit, vel, loop);
    }
    void rollHits (int s, float vel, double lead, double length, bool loop)
    {
        const double gap = s == sBuzz ? sr / 34 : rollBeats / perSample; const int n = std::max (s == sBuzz ? 4 : 2, (int) std::lround (length / gap)); const double g = s == sBuzz ? std::max (length, gap * 4) / n : gap;
        for (int k = 0; k < n && k < 48; ++k) push (lead + k * g, k == 0 ? sAccent : sTap, vel * (s == sBuzz ? (k ? 0.42f * (1 - 0.35f * (float) k / (float) n) : 0.7f) : k ? ((k & 1) ? 0.42f : 0.52f) : 0.8f), loop);
    }

    // -------------------------------------------------------------------------------------- loop

    void startAt (double pos, bool fresh) { dropQueued (true); scanned = pos - 1e-7; justFired = ! fresh; }
    void schedule (double pos, int frames)
    {
        const double ahead = kLead * sr * perSample, to = pos + frames * perSample + ahead; const int n = std::max (1, getInt (kLength));
        for (int64_t k = (int64_t) std::floor (scanned / stepBeats) - 1; ; ++k)
        {
            const double t = ((double) k + ((k & 1) ? swing : 0)) * stepBeats; if (t >= to) break; if (t < scanned || k < 0) continue;
            const int s = (int) (k % n); const double wait = (t - pos) / perSample;
            if (justFired && s == lastStep && wait < 0.03 * sr) { justFired = false; continue; }          // the MPC's own loop point fell just after this step
            justFired = false; playStep (s, wait); lastStep = s;
        }
        scanned = to;
    }
    void playStep (int s, double wait)
    {
        int hits = cells[kLanes * kSteps + s].load (std::memory_order_relaxed) + 1; const double len = stepBeats / perSample;
        for (int k = 0; k < kLanes; ++k)
        {
            const int c = cells[k * kSteps + s].load (std::memory_order_relaxed); if (! c) continue;
            const double late = line.humanize * rng.uni() * 0.011 * sr; int h = k == gBass ? 1 : hits; if (h == 1 && k != gBass && ratchet > 0 && rng.uni() < ratchet * 0.7f) h = ratchetHits();
            const bool strong = std::fabs (std::fmod (s * stepBeats, 1.0)) < 1e-4; const float v = c >= sHat && c <= sHatChoke ? (strong ? 0.72f : 0.5f) : c >= sTenor1 && c <= sTenor4 ? 0.8f : 0.88f;
            for (int r = 0; r < h; ++r) stroke (r && c >= sFlam && c <= sRoll ? (int) sTap : c, v * (h > 1 ? 0.72f + 0.28f * (float) (r + 1) / (float) h : 1), wait + late + r * len / h, true, len);
        }
    }
    int ratchetHits() { const int r = getInt (kRatchetHits); return r < 3 ? r + 2 : 2 + (int) (rng.uni() * 3) % 3; }

    // -------------------------------------------------------------------------------------- pads

    void midi (const mpc::MidiEvent& ev)
    {
        if (mpeIn.handle (ev)) { const int ch = ev.channel(); corners.move (ch, mpeIn.settings().isNoteChannel (ch) ? mpeIn.bend (ch) : 0, mpeIn.slide (ch)); if (ev.status() == 0xD0 && ch == mpeIn.settings().masterChannel()) chanPressure = ev.data[1] / 127.0f; return; }
        if (ev.isNoteOn()) { poly[ev.note() & 127] = 0; if (numStruck < 16) struck[numStruck++] = { ev.note(), ev.channel(), 0, (float) ev.velocity() / 127.0f, 0, 0 }; }
        else if (ev.isNoteOff()) { struckPads(); corners.noteOff (ev.channel()); for (int k = 0; k < numHeld;) if (held[k].note == ev.note()) { for (int j = k; j + 1 < numHeld; ++j) held[j] = held[j + 1]; --numHeld; } else ++k; }
        else if (ev.status() == 0xA0) poly[ev.data[1] & 127] = ev.data[2] / 127.0f;
        else if (ev.status() == 0xD0) chanPressure = ev.data[1] / 127.0f;
        else if (ev.status() == 0xB0 && (ev.data[1] == 120 || ev.data[1] == 123)) { numHeld = 0; dropQueued (false); }
    }
    // Pads are played after all MIDI of the same moment is in: the finger's place may arrive just after the note.
    void struckPads()
    {
        for (int k = 0; k < numStruck; ++k)
        {
            Held h = struck[k]; if (getBool (kLearning)) { quiet (kBaseNote, std::min (111, h.note)); quiet (kLearning, 0); }
            const int p = h.note - getInt (kBaseNote); if (p < 0 || p > 31) continue;
            corners.noteOn (h.channel); int c = MpcePads::kNone; if (corners.on() && mpeIn.settings().isNoteChannel (h.channel)) for (int j = 0; j < 4; ++j) if (corners.weight (h.channel, j) > 0.5f) c = j;
            h.stroke = p < 16 ? pads[p * 5 + 1 + c].load (std::memory_order_relaxed) : kBankB[p - 16]; if (p < 16 && c != MpcePads::kNone && ! h.stroke) h.stroke = pads[p * 5].load (std::memory_order_relaxed);
            if (p < 16) lastPad.store (p); if (! h.stroke) continue;
            const int arp = getInt (kArp); h.next = h.stroke == sBuzz ? sr / 34 : rollBeats / perSample;
            if (numHeld < 16) held[numHeld++] = h;
            if (arp == aOff) { if (h.stroke == sBuzz || h.stroke == sRoll) push (0, sAccent, h.vel * 0.75f, false); else live (h.stroke, h.vel); }
            else if (numHeld == 1) { arpStep = 0; arpNow = true; }
        }
        numStruck = 0;
    }
    void live (int s, float vel)
    {
        const int h = ratchet > 0 && s != sBuzz && s != sRoll && rng.uni() < ratchet ? ratchetHits() : 1; const double len = 0.25 / perSample;
        for (int r = 0; r < h; ++r) stroke (r && s >= sFlam && s <= sRoll ? (int) sTap : s, vel * (h > 1 ? 0.72f + 0.28f * (float) (r + 1) / (float) h : 1), r * len / h, false, len);
    }
    float pressure (const Held& h) const { return std::max (chanPressure, std::max (poly[h.note & 127], mpeIn.settings().isNoteChannel (h.channel) ? mpeIn.pressure (h.channel) : 0.0f)); }
    void holdRolls (int n)                                                   // a held buzz or roll keeps going, press harder to swell
    {
        if (getInt (kArp) != aOff) return;
        for (int k = 0; k < numHeld; ++k)
        {
            Held& h = held[k]; if (h.stroke != sBuzz && h.stroke != sRoll) continue;
            while (h.next < n) { ++h.bounce; const float p = pressure (h), v = p > 0.01f ? 0.15f + 0.75f * p : 0.45f * h.vel; push (h.next, sTap, h.stroke == sBuzz ? v * 0.8f : v * ((h.bounce & 1) ? 0.85f : 1.05f), false); h.next += h.stroke == sBuzz ? sr / 34 : rollBeats / perSample; }
            h.next -= n;
        }
    }
    void arpTick (double pos, int n, bool host)
    {
        const int a = getInt (kArp); if (a == aOff || numHeld == 0) { arpPhase = 0; arpNow = false; return; }
        const double beats = kStepBeats[getInt (kArpRate)], len = beats / perSample; double at;
        if (arpNow) { arpNow = false; arpHit (a, 0, len); arpPhase = len; if (host) { const double r = (std::floor (pos / beats) + 1) * beats - pos; arpPhase = r / perSample; if (arpPhase < len * 0.35) arpPhase += len; } }
        at = arpPhase; while (at < n) { arpHit (a, at, len); at += len; } arpPhase = at - n;
    }
    void arpHit (int a, double wait, double len)
    {
        int order[16]; for (int k = 0; k < numHeld; ++k) order[k] = k; std::sort (order, order + numHeld, [this] (int x, int y) { return held[x].note < held[y].note; });
        const int n = numHeld, i = arpStep++; int k = 0; float acc = i % 4 == 0 ? 1.0f : 0.78f;
        if (a == aUp) k = i % n; else if (a == aDown) k = n - 1 - i % n; else if (a == aUpDown) { const int c = std::max (1, 2 * n - 2), m = i % c; k = m < n ? m : c - m; } else if (a == aRandom) k = (int) (rng.uni() * (float) n) % n;
        else if (a == aPara) { static const int para[8] = { 0, 1, 0, 0, 1, 0, 1, 1 }; k = std::min (n - 1, para[i % 8]); acc = i % 4 == 0 ? 1.0f : 0.55f; }
        auto one = [&] (const Held& h, int s, float g) { const float p = pressure (h), v = (p > 0.01f ? 0.25f + 0.75f * p : h.vel) * g; const int r = ratchet > 0 && rng.uni() < ratchet ? ratchetHits() : 1; for (int q = 0; q < r; ++q) stroke (q && s >= sFlam && s <= sRoll ? (int) sTap : s, v, wait + q * len / r, false, len); };
        if (a == aRepeat) { for (int q = 0; q < n; ++q) one (held[q], held[q].stroke, acc); return; }
        const Held& h = held[order[k]];
        if (a == aAround) { const int g = groupOf (h.stroke); int c; const uint8_t* s = laneStrokes (g, c); if (g == gSnare) one (h, i % 4 == 0 ? h.stroke : sTap, acc); else one (h, s[i % std::min (4, c)], acc); return; }
        one (h, h.stroke, acc);
    }

    // ------------------------------------------------------------------------------------------------ screen and worker

    void quiet (int i, float plain)
    { const float v = param (i).toNormalised (plain); seen[i].store ((int) std::lround (param (i).toPlain (v))); if (values_[(size_t) i]->exchange (v) != v) moved[i].store (true); }
    // The MPC sends one tap as two presses, 30-140 ms apart: a press counts only when the button has been quiet for a moment.
    bool tapped (int button, bool on)
    {
        const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds> (std::chrono::steady_clock::now().time_since_epoch()).count(); if (! on) return false;
        return now - lastTouch[button].exchange (now) >= tapGapMs;
    }

    void findSamples (int g)
    {
        static const char* const dirs[kGroups] = { "Samples/Snares", "Samples/Tenors", "Samples/Bass", "Samples/Hats" }; const std::string dir = mpc::contentPath (dirs[g]);
        if (DIR* d = opendir (dir.c_str())) { while (dirent* e = readdir (d)) { std::string n = e->d_name; if (n.size() > 4 && n[0] != '.') { std::string x = n.substr (n.size() - 4); for (char& c : x) c = (char) std::tolower ((unsigned char) c); if (x == ".wav") files[g].push_back ({ n.substr (0, n.size() - 4), dir + "/" + n }); } } closedir (d); }
        std::sort (files[g].begin(), files[g].end(), [] (const File& a, const File& b) { return a.name < b.name; });
    }
    void work()
    {
        int have[kGroups] = { 0, 0, 0, 0 };
        while (! quit.load())
        {
            std::this_thread::sleep_for (std::chrono::milliseconds (25));
            for (int g = 0; g < kGroups; ++g)
            {
                delete outgoing[g].exchange (nullptr); const int want = getInt (kGroupFirst + g * kPerGroup + gSample); if (want == have[g]) continue; have[g] = want;
                Sample* s = new Sample; ::dsp::WavData w;
                if (want > 0 && want <= (int) files[g].size() && ::dsp::loadWav (files[g][(size_t) want - 1].path, w) && w.numChannels() > 0)
                { const size_t n = std::min (w.numFrames(), (size_t) (w.sampleRate * 6)); s->rate = w.sampleRate; s->data.resize (n); const float q = 1.0f / (float) w.numChannels(); for (auto& c : w.channels) for (size_t i = 0; i < n; ++i) s->data[i] += c[i] * q; }
                delete incoming[g].exchange (s);
            }
            if (! running.load()) continue;                                 // the MPC is still loading us
            const int page = getInt (kStepPage), step = shownStep.load(), len = getInt (kLength);
            for (int l = 0; l < 5; ++l) { int n = 0; const uint8_t* st = l < kLanes ? laneStrokes (l, n) : nullptr; for (int s = 0; s < 16; ++s) { const uint8_t c = page * 16 + s < len ? cells[l * kSteps + page * 16 + s].load() : 0; int f = l == kLanes ? c : 0; for (int k = 0; k < n; ++k) if (c && st[k] == c) f = k + 1; quiet (kCell + l * 16 + s, f); } }
            quiet (kPlayhead, step > 0 && (step - 1) / 16 == page ? (step - 1) % 16 + 1 : 0);
            for (int p = 0; p < 16; ++p) quiet (kPadState + p, (inLoop[p].load() ? 1 : 0) + (flash[p].load() > 0 ? 2 : 0));
            if (cornerNow.load() && lastPad.load() != getInt (kPadSel)) { quiet (kPadSel, lastPad.load()); showSlots(); }
            quiet (kCornerNow, cornerNow.load());
            if (const int l = getInt (kLength); l != shownLength) { shownLength = l; lightPads(); }
            for (int i = 0; i < kNumParams && ! quit.load(); ++i) if (moved[i].exchange (false)) notifyHostParameterChanged (i);
        }
    }

    static constexpr int kQueue = 512; static constexpr size_t kCellCount = 5 * kSteps; static constexpr double kLead = 0.10;
    std::vector<File> files[kGroups];
    std::atomic<uint8_t> cells[kCellCount] = {}, pads[16 * 5] = {}; std::atomic<bool> customPads { false }, inLoop[16] = {}, quit { false }, running { false }, moved[kNumParams];
    std::atomic<int> seen[kNumParams] = {}, loaded { -1 }, audition { 0 }, flash[16] = {}, shownStep { 0 }, cornerNow { 0 }, lastPad { 4 }; std::atomic<int64_t> lastTouch[kActions + kLanes + 80 + 16] = {}; int64_t tapGapMs = 250;
    std::atomic<Sample*> incoming[kGroups] = {}, outgoing[kGroups] = {}; Sample* playing[kGroups] = {}; int shownLength = 0;

    Voices voices; Mixer mixer; LineSettings line; GroupSettings group[kGroups]; mpc::dsp::MpeInput mpeIn; MpcePads corners; Rng rng;
    Hit queue[kQueue]; int queued = 0; Held held[16] = {}, struck[16] = {}; int numHeld = 0, numStruck = 0; float poly[128] = {}, chanPressure = 0;
    double sr = 44100, bpm = 120, perSample = 1, playPos = 0, expect = 0, scanned = 0, hostPos = 0, arpPhase = 0; bool wasRunning = false, justFired = false, arpNow = false; int lastStep = -1, arpStep = 0;
    float randVel = 0, drag = 0, ratchet = 0, graceGap = 0.024f, stepBeats = 0.25f, swing = 0, rollBeats = 0.125f;
    std::thread worker;
};

MPC_PLUGIN_ENTRY (Drumline)
