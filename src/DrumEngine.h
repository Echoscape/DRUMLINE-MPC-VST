// DrumEngine.h - the sound of Drumline: modelled snares, tuned tenors, tuned basses and cymbals, plus the effects.
// No allocation and no locks once prepare() has run.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace dl {

enum Group { gSnare, gTenor, gBass, gCymbal, kGroups };

// Every way a drum can be hit. The numbers are saved in projects: only add at the end.
enum Stroke : uint8_t
{
    sNone, sTap, sAccent, sGhost, sRimshot, sRimClick, sFlam, sDrag, sBuzz, sRoll, sBackstick,
    sTenor1, sTenor2, sTenor3, sTenor4, sBass1, sBass2, sBass3, sBass4, sBassAll, sHat, sHatOpen, sHatChoke, sCrash, kStrokes
};
inline const char* strokeName (int s)
{
    static const char* const n[kStrokes] = { "Off", "Tap", "Accent", "Ghost", "Rimshot", "Rim Click", "Flam", "Drag", "Buzz", "Roll", "Backstick",
        "Tenor 1", "Tenor 2", "Tenor 3", "Tenor 4", "Bass 1", "Bass 2", "Bass 3", "Bass 4", "All Basses", "Hat", "Open Hat", "Hat Choke", "Crash" };
    return s >= 0 && s < kStrokes ? n[s] : "Off";
}
inline int groupOf (int s) { return s <= sBackstick ? gSnare : s <= sTenor4 ? gTenor : s <= sBassAll ? gBass : gCymbal; }

struct Kit
{
    const char* name;
    float snareHz, snareDecay, wireDecay, wireHz, crack, buzz;       // seconds, Hz
    float tenorHz, tenorDecay;
    float bassHz, bassDecay, bassDrop, bassDropTime, mallet;         // drop: extra pitch at the hit, as a ratio
    float metalHz, hatDecay, openDecay, crashDecay;
    float drive;
};
// Basses and tenors share a root note, and the four drums of each sit at root, fourth, fifth and octave: no third, so
// a line stays in tune with a major or a minor song alike.
static constexpr float kSteps4[4] = { 0, 5, 7, 12 };
static constexpr int kKits = 5;
inline const Kit& kit (int i)
{
    static const Kit k[kKits] = {
        { "Field", 392.0f, 0.03825f, 0.0425f, 3744.0f, 1.0f, 0.75f, 146.8f, 0.12f, 73.42f, 0.1764f, 0.35f, 0.018f, 1.425f, 420.0f, 0.045f, 0.34f, 1.5f, 0.2f },
        { "Indoor", 440.0f, 0.027f, 0.0325f, 4608.0f, 0.85f, 0.6f, 164.8f, 0.085f, 82.41f, 0.1092f, 0.3f, 0.014f, 1.9f, 480.0f, 0.0315f, 0.24f, 1.1f, 0.1f },
        { "Vintage", 196.0f, 0.0675f, 0.0935f, 2232.0f, 0.55f, 1.0f, 130.8f, 0.16f, 65.41f, 0.252f, 0.22f, 0.03f, 0.855f, 350.0f, 0.063f, 0.45f, 1.8f, 0.35f },
        { "Show Style", 293.7f, 0.0495f, 0.075f, 3096.0f, 1.0f, 0.95f, 196.0f, 0.14f, 49.0f, 0.315f, 0.6f, 0.022f, 1.52f, 400.0f, 0.0495f, 0.42f, 1.7f, 0.45f },
        { "Trap", 233.1f, 0.0405f, 0.105f, 4032.0f, 0.8f, 1.0f, 174.6f, 0.1f, 43.65f, 0.806f, 1.6f, 0.028f, 0.95f, 540.0f, 0.0342f, 0.3f, 1.3f, 0.6f } };
    return k[i < 0 ? 0 : i >= kKits ? kKits - 1 : i];
}

struct Rng { uint32_t s = 0x1234567; float uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); } float bi() { return uni() * 2 - 1; } };
struct Sample { std::vector<float> data; double rate = 44100; };

struct GroupSettings { float pitch = 0, tone = 0, decay = 1, level = 1, pan = 0, sampleMix = 0, samplePitch = 0; bool on = true; };
struct LineSettings { int kit = 0, players = 1; float intensity = 0.6f, wires = 0.8f, humanize = 0.3f; };

struct Voice
{
    static constexpr int kModes = 6;
    bool active = false; int group = 0, stroke = 0, id = 0;
    float re[kModes], im[kModes], cr[kModes], ci[kModes], hz[kModes], dec[kModes]; int modes = 0;
    float drop = 0, dropMul = 1; int tick = 0;                                      // pitch fall at the hit
    float noise = 0, noiseMul = 0, nlo = 0, nbp = 0, nf = 0.3f, nq = 0.7f, nLow = 0, nHigh = 0.12f;   // wires, stick crack, cymbal wash
    float click = 0, clickMul = 0, clickLp = 0, clickK = 0.4f;
    float sq[6], sqInc[6]; bool metal = false; float mHp = 0, mHp2 = 0, mK = 0.2f, metalAmp = 0, metalMul = 0;
    const Sample* smp = nullptr; double pos = 0, inc = 1; float sGain = 0, sMul = 1;
    float gL = 1, gR = 1, fade = 1, fadeMul = 1; int wait = 0; Rng rng;
};

class Voices
{
public:
    static constexpr int kMax = 40;
    void prepare (double sr) { sr_ = (float) sr; reset(); }
    void reset() { for (auto& v : v_) v.active = false; hand_ = 0; }

    // One stick on one drum. `hand` 0 right, 1 left. Unison players are extra voices, a little late and a little off.
    void hit (int stroke, float vel, const LineSettings& L, const GroupSettings* G, const Sample* const* samples)
    {
        if (stroke <= sNone || stroke >= kStrokes) return;
        const int g = groupOf (stroke); if (! G[g].on) return;
        const int hand = hand_; hand_ ^= 1;
        if (g == gCymbal && stroke != sCrash) choke();
        if (stroke == sBassAll) { for (int b = 0; b < 4; ++b) one (sBass1 + b, vel * 0.62f, L, G[g], samples[g], hand, 0, b); return; }
        const int players = g == gCymbal ? std::min (2, L.players) : L.players;
        const float share = 1.0f / std::sqrt ((float) players);
        for (int p = 0; p < players; ++p) one (stroke, vel * (p ? share * (0.8f + 0.2f * rng_.uni()) : share), L, G[g], samples[g], hand, p, 0);
    }
    void choke() { for (auto& v : v_) if (v.active && v.group == gCymbal && v.stroke != sCrash) v.fadeMul = std::exp (-1.0f / (0.012f * sr_)); }
    void dropSample (const Sample* s) { for (auto& v : v_) if (v.smp == s) { v.smp = nullptr; } }
    int count() const { int n = 0; for (auto& v : v_) n += v.active; return n; }

    // Adds n samples of every voice to its drum's stereo bus.
    void render (float (*bus)[2][64], int n)
    {
        for (auto& v : v_) if (v.active)
        {
            int i = 0; if (v.wait > 0) { const int w = std::min (n, v.wait); v.wait -= w; i = w; if (i >= n) continue; }
            float* l = bus[v.group][0]; float* r = bus[v.group][1]; float peak = 0;
            if (v.drop > 0.002f)
            {
                const float m = 1 + v.drop; for (int k = 0; k < v.modes; ++k) setMode (v, k, v.hz[k] * (k ? 1 + v.drop * 0.5f : m));
                v.drop *= std::pow (v.dropMul, (float) n);
                if (v.drop <= 0.002f) for (int k = 0; k < v.modes; ++k) setMode (v, k, v.hz[k]);
            }
            for (; i < n; ++i)
            {
                float s = 0;
                for (int k = 0; k < v.modes; ++k)
                {
                    const float a = v.re[k] * v.cr[k] - v.im[k] * v.ci[k], b = v.re[k] * v.ci[k] + v.im[k] * v.cr[k];
                    v.re[k] = a; v.im[k] = b; s += b;
                }
                if (v.noise > 1e-5f)
                {
                    const float x = v.rng.bi() * v.noise; v.noise *= v.noiseMul;
                    const float hp = x - v.nlo - v.nq * v.nbp; v.nbp += v.nf * hp; v.nlo += v.nf * v.nbp;
                    s += v.nbp + hp * v.nHigh + v.nlo * v.nLow;
                }
                if (v.click > 1e-5f) { const float x = v.rng.bi() * v.click; v.click *= v.clickMul; v.clickLp += v.clickK * (x - v.clickLp); s += v.clickLp; }
                if (v.metal)
                {
                    float m = 0; for (int k = 0; k < 6; ++k) { v.sq[k] += v.sqInc[k]; if (v.sq[k] >= 1) v.sq[k] -= 1; m += v.sq[k] < 0.5f ? 1.0f : -1.0f; }
                    m *= v.metalAmp; v.metalAmp *= v.metalMul;
                    v.mHp += v.mK * (m - v.mHp); m -= v.mHp; v.mHp2 += v.mK * (m - v.mHp2); s += m - v.mHp2;
                }
                if (v.smp)
                {
                    const size_t p = (size_t) v.pos; const auto& d = v.smp->data;
                    if (p + 1 < d.size()) { const float f = (float) (v.pos - (double) p); s += (d[p] + (d[p + 1] - d[p]) * f) * v.sGain; v.pos += v.inc; v.sGain *= v.sMul; }
                    else v.smp = nullptr;
                }
                s *= v.fade; v.fade *= v.fadeMul;
                l[i] += s * v.gL; r[i] += s * v.gR; peak = std::max (peak, std::fabs (s));
            }
            float ring = v.noise + v.click + v.metalAmp + (v.smp ? v.sGain : 0); for (int k = 0; k < v.modes; ++k) ring += std::fabs (v.re[k]) + std::fabs (v.im[k]);
            if (ring * v.fade < 2e-4f) v.active = false;
        }
    }

private:
    void setMode (Voice& v, int k, float hz) { hz = std::min (hz, sr_ * 0.45f); const float w = 6.2831853f * hz / sr_; v.cr[k] = std::cos (w) * v.dec[k]; v.ci[k] = std::sin (w) * v.dec[k]; }
    void mode (Voice& v, float hz, float amp, float seconds)
    {
        if (v.modes >= Voice::kModes || hz > sr_ * 0.42f) return;
        const int k = v.modes++; v.hz[k] = hz; v.dec[k] = std::exp (-1.0f / (std::max (0.004f, seconds) * sr_)); v.re[k] = amp; v.im[k] = 0; setMode (v, k, hz);
    }
    void noise (Voice& v, float amp, float seconds, float hz, float low = 0)
    { v.noise = amp; v.noiseMul = std::exp (-1.0f / (std::max (0.003f, seconds) * sr_)); v.nf = 2 * std::sin (3.14159f * std::min (hz, sr_ * 0.16f) / sr_); v.nlo = v.nbp = 0; v.nLow = low; }
    void click (Voice& v, float amp, float seconds, float hz) { v.click = amp; v.clickMul = std::exp (-1.0f / (seconds * sr_)); v.clickK = 1 - std::exp (-6.2831853f * hz / sr_); v.clickLp = 0; }

    void one (int stroke, float vel, const LineSettings& L, const GroupSettings& G, const Sample* smp, int hand, int player, int late)
    {
        Voice* v = nullptr; float quiet = 1e9f;
        for (auto& c : v_)
        {
            if (! c.active) { v = &c; break; }
            float e = c.noise + c.click + c.metalAmp; for (int k = 0; k < c.modes; ++k) e += std::fabs (c.re[k]) + std::fabs (c.im[k]);
            e *= c.fade; if (e < quiet) { quiet = e; v = &c; }
        }
        const uint32_t seed = v->rng.s; *v = Voice(); v->rng.s = (seed ^ (uint32_t) (rng_.uni() * 4e9f)) | 1u;
        v->active = true; v->group = groupOf (stroke); v->stroke = stroke;
        const Kit& K = kit (L.kit); const float hum = 0.25f + L.humanize;
        const float cents = (hand ? -0.10f : 0.06f) + rng_.bi() * 0.16f * hum + (player ? rng_.bi() * 0.35f : 0);
        const float pr = std::exp2 ((G.pitch + cents) / 12), D = G.decay;
        const float bright = std::exp2 (G.tone * 1.1f), hard = std::min (1.0f, vel) * (0.6f + 0.6f * L.intensity);
        const float a = std::pow (std::min (1.0f, vel), 1.5f - 0.3f * L.intensity) * (0.7f + 0.5f * L.intensity);
        const float strike = rng_.bi() * 0.25f * hum;                                 // where the stick lands moves the overtones
        const float hi = bright * (0.35f + hard * 0.9f);
        const float synth = 1 - G.sampleMix;
        switch (v->group)
        {
            case gSnare:
            {
                const float f = K.snareHz * pr; const bool click_ = stroke == sRimClick || stroke == sBackstick, shot = stroke == sRimshot, ghost = stroke == sGhost;
                if (click_)
                {
                    const float w = stroke == sBackstick ? 1.35f : 1.0f;
                    mode (*v, 860 * w * pr, 0.42f * a, 0.016f * D); mode (*v, 1730 * w * pr, 0.40f * a * bright, 0.014f * D); mode (*v, 2670 * w * pr, 0.26f * a * bright, 0.010f * D); mode (*v, f, 0.10f * a, 0.05f * D);
                    click (*v, 0.8f * a, 0.0015f, 9000 * bright); noise (*v, 0.10f * a * L.wires, 0.03f * D, K.wireHz * bright);
                    break;
                }
                const float body = ghost ? 0.55f : 1;
                mode (*v, f, 0.40f * a * body, K.snareDecay * D); mode (*v, f * 1.593f * (1 + 0.01f * strike), 0.40f * a * hi * (1 + strike), K.snareDecay * 0.8f * D);
                mode (*v, f * 2.135f, 0.32f * a * hi * (1 - strike), K.snareDecay * 0.6f * D); mode (*v, f * 0.52f, 0.22f * a * body, K.snareDecay * 1.1f * D);
                if (shot) { mode (*v, f * 2.93f, 0.34f * a * bright, K.snareDecay * 1.5f * D); mode (*v, f * 4.15f, 0.22f * a * bright, K.snareDecay * 1.1f * D); }
                v->drop = 0.10f * hard; v->dropMul = std::exp (-1.0f / (0.008f * sr_));
                noise (*v, (0.28f + 0.55f * L.wires) * K.buzz * a * (ghost ? 0.8f : 1) * (shot ? 1.15f : 1), K.wireDecay * D * (0.6f + 0.6f * L.wires) * (ghost ? 0.7f : 1), K.wireHz * std::sqrt (bright) * (0.75f + 0.3f * hard), 0.15f);
                click (*v, K.crack * a * (0.55f + (shot ? 0.8f : 0.45f * hard)), shot ? 0.0045f : 0.0028f, (3500 + 6500 * hard) * bright);
                break;
            }
            case gTenor:
            {
                const int d = stroke - sTenor1; const float f = K.tenorHz * std::exp2 (kSteps4[d] / 12) * pr, t = K.tenorDecay * D * (1 - 0.10f * (float) d);
                mode (*v, f, 0.62f * a, t); mode (*v, f * 1.593f, 0.26f * a * hi * (1 + strike), t * 0.55f); mode (*v, f * 2.135f, 0.24f * a * hi, t * 0.42f); mode (*v, f * 2.92f, 0.20f * a * hi, t * 0.3f); mode (*v, f * 4.3f, 0.16f * a * hi, 0.014f);
                v->drop = 0.22f * hard; v->dropMul = std::exp (-1.0f / (0.014f * sr_));
                click (*v, 1.9f * a * (0.4f + hard * 0.6f), 0.0024f, (3000 + 5000 * hard) * bright); noise (*v, 0.22f * a, 0.022f, 1900 * bright, 0.2f);
                break;
            }
            case gBass:
            {
                const int d = stroke - sBass1; const float f = K.bassHz * std::exp2 (kSteps4[d] / 12) * pr, t = K.bassDecay * D * (1 - 0.12f * (float) d);
                mode (*v, f, 0.95f * a, t); mode (*v, f * 1.51f, 0.20f * a * bright, t * 0.35f); mode (*v, f * 2.0f, 0.22f * a * bright, t * 0.45f); mode (*v, f * 3.02f, 0.22f * a * hi, t * 0.2f); mode (*v, f * 5.1f, 0.24f * K.mallet * a * hi, 0.012f);
                v->drop = K.bassDrop * (0.6f + 0.4f * hard); v->dropMul = std::exp (-1.0f / (K.bassDropTime * sr_));
                click (*v, K.mallet * a * (0.35f + 0.45f * hard), 0.0032f, (1200 + 2600 * hard) * bright); noise (*v, 0.16f * a * K.mallet, 0.018f, 1100 * bright, 0.3f);
                break;
            }
            default:
            {
                static const float ratio[6] = { 1.0f, 1.342f, 1.2312f, 1.6532f, 1.9523f, 2.1523f }; const bool crash = stroke == sCrash;
                const float t = (stroke == sHat ? K.hatDecay : stroke == sHatOpen ? K.openDecay : stroke == sHatChoke ? K.hatDecay * 0.45f : K.crashDecay) * D;
                v->metal = true; for (int k = 0; k < 6; ++k) { v->sq[k] = rng_.uni(); v->sqInc[k] = K.metalHz * ratio[k] * (crash ? 0.83f : 1) * pr / sr_; }
                v->mK = 1 - std::exp (-6.2831853f * (crash ? 3400.0f : 4800.0f) * std::sqrt (bright) / sr_);
                v->metalAmp = (crash ? 0.11f : 0.13f) * a; v->metalMul = std::exp (-1.0f / (t * sr_));
                noise (*v, (crash ? 0.60f : 0.30f) * a, t * (crash ? 0.8f : 0.7f), (crash ? 5200.0f : 7000.0f) * bright, 0); v->nHigh = 0.2f;
                click (*v, 0.25f * a, 0.0012f, 12000);
            }
        }
        for (int k = 0; k < v->modes; ++k) v->re[k] *= synth;
        v->noise *= synth; v->click *= synth; v->metalAmp *= synth;
        if (smp && ! smp->data.empty() && G.sampleMix > 0.001f)
        {
            const int d = v->group == gTenor ? stroke - sTenor1 : v->group == gBass ? stroke - sBass1 : 0;
            v->smp = smp; v->inc = smp->rate / sr_ * std::exp2 ((G.samplePitch + G.pitch + cents + kSteps4[d] - (v->group == gTenor || v->group == gBass ? 5 : 0)) / 12);
            v->sGain = a * G.sampleMix * 0.9f; v->sMul = D >= 1 ? 1 : std::exp (-1.0f / (sr_ * 0.6f * D * D + 200));
        }
        // stereo: each drum has a place on the field, hands and players spread around it
        const float place = v->group == gTenor ? (stroke - sTenor2 + 0.0f) * 0.16f - 0.08f : v->group == gBass ? (stroke - sBass2) * 0.10f - 0.05f : v->group == gCymbal ? 0.18f : 0;
        const float pan = std::max (-1.0f, std::min (1.0f, G.pan + place + (hand ? 0.05f : -0.05f) + (player ? (player & 1 ? -0.45f : 0.45f) * (0.7f + 0.3f * rng_.uni()) : 0)));
        const float th = (pan + 1) * 0.785398f, lv = G.level * 0.62f; v->gL = std::cos (th) * lv; v->gR = std::sin (th) * lv;
        v->wait = (int) (sr_ * (player * 0.0035f + (player ? rng_.uni() * 0.007f : 0) + late * 0.0012f));
    }

    Voice v_[kMax]; Rng rng_; float sr_ = 44100; int hand_ = 0;
};

// ---------------------------------------------------------------------------------------------------- effects

struct Allpass { std::vector<float> b; int p = 0, n = 1; float g = 0.6f; void size (int s) { n = std::max (1, s); b.assign ((size_t) n, 0.0f); p = 0; } float run (float x) { const float d = b[(size_t) p], y = d - g * x; b[(size_t) p] = x + g * y; if (++p >= n) p = 0; return y; } void clear() { std::fill (b.begin(), b.end(), 0.0f); } };

enum ReverbType { rRoom, rPlate, rStadium, rGated, rReverse, rTunnel, kReverbs };

class Reverb
{
public:
    void prepare (double sr)
    {
        sr_ = (float) sr; static const float ms[8] = { 23.3f, 27.1f, 31.7f, 35.9f, 40.1f, 44.9f, 49.3f, 53.9f };
        for (int i = 0; i < 8; ++i) { base_[i] = ms[i] * 0.001f * sr_; line_[i].assign ((size_t) (base_[i] * 2.6f) + 8, 0.0f); }
        static const float dm[4] = { 4.7f, 7.3f, 11.9f, 17.7f }; for (int c = 0; c < 2; ++c) for (int i = 0; i < 4; ++i) ap_[c][i].size ((int) (dm[i] * (c ? 1.07f : 1.0f) * 0.001f * sr_));
        pre_.assign ((size_t) (sr_ * 0.12f) + 8, 0.0f); rev_.assign ((size_t) (sr_ * 1.3f) + 8, 0.0f); reset();
    }
    void reset()
    { for (auto& l : line_) std::fill (l.begin(), l.end(), 0.0f); for (auto& c : ap_) for (auto& a : c) a.clear(); std::fill (pre_.begin(), pre_.end(), 0.0f); std::fill (rev_.begin(), rev_.end(), 0.0f); std::memset (lp_, 0, sizeof lp_); std::memset (dc_, 0, sizeof dc_); gate_ = 0; hold_ = 0; tL_ = tR_ = 0; pw_ = rw_ = 0; }
    // size 0..1, gate in seconds, tone -1..1
    void set (int type, float size, float gate, float tone)
    {
        if (type != type_) { type_ = type; reset(); }
        static const float scale[kReverbs] = { 0.55f, 0.85f, 2.4f, 1.0f, 0.7f, 1.7f }, lo[kReverbs] = { 0.15f, 0.4f, 1.2f, 1.6f, 0.2f, 0.5f }, hi[kReverbs] = { 1.1f, 3.5f, 6.0f, 3.5f, 0.8f, 2.6f }, damp[kReverbs] = { 6500, 11000, 4200, 9500, 8000, 2300 }, pre[kReverbs] = { 4, 8, 55, 2, 0, 18 };
        const float rt = lo[type] * std::pow (hi[type] / lo[type], size);
        for (int i = 0; i < 8; ++i) { len_[i] = std::min ((int) line_[i].size() - 2, std::max (8, (int) (base_[i] * scale[type] * (0.85f + 0.2f * size)))); fb_[i] = std::pow (10.0f, -3.0f * (float) len_[i] / (rt * sr_)); }
        k_ = 1 - std::exp (-6.2831853f * std::min (sr_ * 0.45f, damp[type] * std::exp2 (tone * 1.6f)) / sr_); preN_ = std::max (1, (int) (pre[type] * 0.001f * sr_));
        gateN_ = (int) (gate * sr_); gateUp_ = 1 - std::exp (-1 / (0.002f * sr_)); gateDown_ = std::exp (-1 / (0.012f * sr_));
        // reverse: thirty reflections that grow until they stop
        const float span = (0.18f + 0.95f * size) * sr_; for (int i = 0; i < kTaps; ++i) { const float u = (i + 1.0f) / kTaps; tap_[i] = (int) (span * (u - 0.4f / kTaps * ((i * 7) % 5) / 4.0f)); tapG_[i] = 0.42f * u * u * (i & 1 ? -1 : 1); }
    }
    void trigger() { hold_ = gateN_; }                        // a hit opens the gate
    void run (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        const int preSize = (int) pre_.size(), revSize = (int) rev_.size();
        for (int s = 0; s < n; ++s)
        {
            float x = (inL[s] + inR[s]) * 0.5f, side = (inL[s] - inR[s]) * 0.25f;
            pre_[(size_t) pw_] = x; x = pre_[(size_t) (pw_ >= preN_ ? pw_ - preN_ : pw_ - preN_ + preSize)]; if (++pw_ >= preSize) pw_ = 0;
            float a, b;
            if (type_ == rReverse)
            {
                rev_[(size_t) rw_] = x; a = b = 0;
                for (int i = 0; i < kTaps; ++i) { const float t = rev_[(size_t) (rw_ >= tap_[i] ? rw_ - tap_[i] : rw_ - tap_[i] + revSize)] * tapG_[i]; if (i % 3) a += t; if ((i + 1) % 3) b += t; }
                if (++rw_ >= revSize) rw_ = 0;
                for (int i = 0; i < 4; ++i) { a = ap_[0][i].run (a); b = ap_[1][i].run (b); }
                tL_ += k_ * (a - tL_); tR_ += k_ * (b - tR_); outL[s] = tL_ * 1.3f; outR[s] = tR_ * 1.3f; continue;
            }
            a = x + side; b = x - side; for (int i = 0; i < 4; ++i) { a = ap_[0][i].run (a); b = ap_[1][i].run (b); }
            float d[8], sum = 0; for (int i = 0; i < 8; ++i) { auto& l = line_[i]; const int L = (int) l.size(); int p = pos_[i] - len_[i]; if (p < 0) p += L; float v = l[(size_t) p]; lp_[i] += k_ * (v - lp_[i]); d[i] = lp_[i] * fb_[i]; sum += d[i]; }
            sum *= 0.25f; for (int i = 0; i < 8; ++i) { auto& l = line_[i]; l[(size_t) pos_[i]] = d[i] - sum + (i & 1 ? b : a) * 0.5f; if (++pos_[i] >= (int) l.size()) pos_[i] = 0; }
            float oL = d[0] - d[2] + d[4] - d[6] + d[1] * 0.4f, oR = d[1] - d[3] + d[5] - d[7] + d[2] * 0.4f;
            dc_[0] += 0.004f * (oL - dc_[0]); dc_[1] += 0.004f * (oR - dc_[1]); oL -= dc_[0]; oR -= dc_[1];
            if (type_ == rGated)
            {
                if (hold_ > 0) { --hold_; gate_ += gateUp_ * (1 - gate_); } else gate_ *= gateDown_;
                oL = std::tanh (oL * 2.2f) * 0.8f * gate_; oR = std::tanh (oR * 2.2f) * 0.8f * gate_;        // squashed, then slammed shut
            }
            outL[s] = oL * 0.8f; outR[s] = oR * 0.8f;
        }
    }
private:
    static constexpr int kTaps = 30;
    std::vector<float> line_[8], pre_, rev_; Allpass ap_[2][4]; float base_[8], fb_[8] = {}, lp_[8] = {}, dc_[2] = {}; int len_[8] = {}, pos_[8] = {}, tap_[kTaps] = {}; float tapG_[kTaps] = {};
    float sr_ = 44100, k_ = 0.5f, gate_ = 0, gateUp_ = 0.1f, gateDown_ = 0.99f, tL_ = 0, tR_ = 0; int type_ = -1, preN_ = 1, gateN_ = 1, hold_ = 0, pw_ = 0, rw_ = 0;
};

class Delay
{
public:
    void prepare (double sr) { sr_ = (float) sr; size_ = (int) (sr * 2.1); l_.assign ((size_t) size_, 0.0f); r_ = l_; cur_ = 0; reset(); }
    void reset() { std::fill (l_.begin(), l_.end(), 0.0f); std::fill (r_.begin(), r_.end(), 0.0f); a_ = b_ = ha_ = hb_ = 0; }
    void set (float seconds, float fb, float tone, bool ping) { want_ = std::max (8.0f, std::min (seconds * sr_, size_ - 4.0f)); if (cur_ < 1) cur_ = want_; fb_ = fb; ping_ = ping; k_ = 1 - std::exp (-6.2831853f * std::min (sr_ * 0.45f, 6000 * std::exp2 (tone * 2.2f)) / sr_); }
    void run (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        for (int s = 0; s < n; ++s)
        {
            cur_ += (want_ - cur_) * 0.0004f; float p = (float) w_ - cur_; if (p < 0) p += (float) size_; const int i = (int) p, j = i + 1 >= size_ ? 0 : i + 1; const float f = p - (float) i;
            float x = l_[(size_t) i] + (l_[(size_t) j] - l_[(size_t) i]) * f, y = r_[(size_t) i] + (r_[(size_t) j] - r_[(size_t) i]) * f;
            a_ += k_ * (x - a_); b_ += k_ * (y - b_); ha_ += 0.015f * (a_ - ha_); hb_ += 0.015f * (b_ - hb_); x = a_ - ha_; y = b_ - hb_;
            if (ping_) { l_[(size_t) w_] = (inL[s] + inR[s]) * 0.6f + y * fb_; r_[(size_t) w_] = x * fb_; } else { l_[(size_t) w_] = inL[s] + x * fb_; r_[(size_t) w_] = inR[s] + y * fb_; }
            if (++w_ >= size_) w_ = 0; outL[s] = x; outR[s] = y;
        }
    }
private:
    std::vector<float> l_, r_; int size_ = 1, w_ = 0; float sr_ = 44100, cur_ = 0, want_ = 100, fb_ = 0, k_ = 0.5f, a_ = 0, b_ = 0, ha_ = 0, hb_ = 0; bool ping_ = false;
};

// Blur: every hit is smeared into a soft burst by a chain of long allpasses.
class Blur
{
public:
    void prepare (double sr) { static const float ms[6] = { 5.3f, 9.7f, 15.1f, 22.3f, 31.9f, 43.7f }; for (int c = 0; c < 2; ++c) for (int i = 0; i < 6; ++i) ap_[c][i].size ((int) (ms[i] * (c ? 1.05f : 1) * 0.001f * sr)); }
    void reset() { for (auto& c : ap_) for (auto& a : c) a.clear(); amt_ = 0; }
    void run (float* l, float* r, int n, float amount)
    {
        if (amount < 0.001f && amt_ < 0.001f) return;
        for (int s = 0; s < n; ++s)
        {
            amt_ += 0.002f * (amount - amt_); const float g = 0.35f + 0.35f * amt_, wet = std::sin (std::min (1.0f, amt_) * 1.5708f), dry = std::cos (std::min (1.0f, amt_) * 1.5708f) * 0.94f + 0.06f;
            float a = l[s], b = r[s]; for (int i = 0; i < 6; ++i) { ap_[0][i].g = ap_[1][i].g = g; a = ap_[0][i].run (a); b = ap_[1][i].run (b); }
            l[s] = l[s] * dry + a * wet * 1.25f; r[s] = r[s] * dry + b * wet * 1.25f;
        }
    }
private:
    Allpass ap_[2][6]; float amt_ = 0;
};

struct Tilt   // tone of a whole drum: -1 dark, 0 untouched, 1 bright
{
    float a[2] = {}, b[2] = {};
    void run (float* l, float* r, int n, float tone, float sr)
    {
        if (std::fabs (tone) < 0.01f) return;
        float* x[2] = { l, r };
        if (tone < 0) { const float k = 1 - std::exp (-6.2831853f * 14000 * std::exp2 (tone * 5.2f) / sr); for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) { a[c] += k * (x[c][i] - a[c]); b[c] += k * (a[c] - b[c]); x[c][i] = b[c]; } }
        else { const float k = 1 - std::exp (-6.2831853f * 1800 / sr), g = tone * 1.3f; for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) { a[c] += k * (x[c][i] - a[c]); x[c][i] += g * (x[c][i] - a[c]) - tone * 0.35f * a[c]; } }
    }
};

struct FxSettings
{
    int reverb = 0; float size = 0.5f, gate = 0.2f, rTone = 0, rMix = 0.2f, dTime = 0.25f, dFb = 0.3f, dTone = 0, dMix = 0; bool ping = true;
    float slap = 0, blur = 0, distance = 0, punch = 0.2f, volume = 0.8f; float rSend[kGroups] = {}, dSend[kGroups] = {}, tone[kGroups] = {};
};

class Mixer
{
public:
    void prepare (double sr) { sr_ = (float) sr; reverb_.prepare (sr); delay_.prepare (sr); blur_.prepare (sr); slap_.assign ((size_t) (sr * 0.2), 0.0f); reset(); }
    void reset() { reverb_.reset(); delay_.reset(); blur_.reset(); std::fill (slap_.begin(), slap_.end(), 0.0f); for (auto& t : tilt_) t = Tilt(); far_[0] = far_[1] = far2_[0] = far2_[1] = 0; }
    void set (const FxSettings& f) { f_ = f; reverb_.set (f.reverb, f.size, f.gate, f.rTone); delay_.set (f.dTime, f.dFb, f.dTone, f.ping); }
    void trigger (int group) { if (f_.rSend[group] > 0.01f) reverb_.trigger(); }
    void run (float (*bus)[2][64], float* outL, float* outR, int n)
    {
        float dry[2][64] = {}, rs[2][64] = {}, ds[2][64] = {}, a[2][64], b[2][64];
        for (int g = 0; g < kGroups; ++g)
        {
            tilt_[g].run (bus[g][0], bus[g][1], n, f_.tone[g], sr_);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) { const float x = bus[g][c][i]; dry[c][i] += x; rs[c][i] += x * f_.rSend[g]; ds[c][i] += x * f_.dSend[g]; }
        }
        blur_.run (dry[0], dry[1], n, f_.blur);
        reverb_.run (rs[0], rs[1], a[0], a[1], n); delay_.run (ds[0], ds[1], b[0], b[1], n);
        const int S = (int) slap_.size(), sd = (int) (0.115f * sr_);
        const float kFar = 1 - std::exp (-6.2831853f * 19000 * std::exp2 (-f_.distance * 3.0f) / sr_), wet = f_.rMix * (1 + f_.distance * 0.9f) * 1.5f, drv = 1 + f_.punch * 2.2f, norm = 0.92f / std::pow (drv, 0.55f);
        for (int i = 0; i < n; ++i)
        {
            const float m = (dry[0][i] + dry[1][i]) * 0.5f; slap_[(size_t) sp_] = m; int p = sp_ - sd; if (p < 0) p += S; const float sl = slap_[(size_t) p] * f_.slap; if (++sp_ >= S) sp_ = 0;
            vol_ += 0.002f * (f_.volume - vol_); wet_ += 0.002f * (wet - wet_); dm_ += 0.002f * (f_.dMix - dm_);
            for (int c = 0; c < 2; ++c)
            {
                float x = dry[c][i] + (m - dry[c][i]) * f_.distance * 0.5f;
                far_[c] += kFar * (x - far_[c]); far2_[c] += kFar * (far_[c] - far2_[c]); x = f_.distance > 0.01f ? far2_[c] * (1 - 0.45f * f_.distance) : x;
                x += a[c][i] * wet_ + b[c][i] * dm_ + sl * (c ? 0.8f : 0.5f);
                x = std::tanh (x * 0.9f * drv) * norm;                                     // gentle at Punch 0, a pushed console at 100
                (c ? outR : outL)[i] = x * vol_;
            }
        }
    }
private:
    Reverb reverb_; Delay delay_; Blur blur_; Tilt tilt_[kGroups]; std::vector<float> slap_; int sp_ = 0; float far_[2] = {}, far2_[2] = {}, vol_ = 0, wet_ = 0, dm_ = 0, sr_ = 44100; FxSettings f_;
};
} // namespace dl
