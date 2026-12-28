// Loops.h - the 24 loops Drumline comes with. One letter per step:
//   snare   t tap  A accent  g ghost  R rimshot  c rim click  F flam  D drag  Z buzz  O roll  K backstick
//   tenors  1 2 3 4 from low to high          basses  1 2 3 4 from low to high, U all of them
//   cymbals h hat  o open hat  x hat choke  C crash          ratchet  2 3 4 hits in that step
#pragma once
#include "DrumEngine.h"

namespace dl {
static constexpr int kSteps = 32, kLanes = 4, kLoops = 24, kRates = 6;
static const float kStepBeats[kRates] = { 0.5f, 1.0f / 3, 0.25f, 1.0f / 6, 0.125f, 1.0f / 12 };
enum { r8, r8T, r16, r16T, r32, r32T };

struct Loop
{
    const char* name; int style, bpm, kit, rate; float swing;           // swing 0..100
    const char* snare; const char* tenor; const char* bass; const char* cymbal; const char* ratchet;
    int players; float distance; int reverb; float size, mix; int delay; float delayMix, blur, punch;
};
static const char* const kStyles[4] = { "Corps", "Show", "Street", "Club" };

static const Loop kLoop[kLoops] = {
 { "Street Beat", 0, 120, 0, r16, 0,
   "AttAttAtAttAF.A.AttAttAtD.A.F...", "............2.3.........1.2.3.4.", "1.....1.2...1...1.....1.2.3.4...", "C...h...h...h...h...h...h...h...", "", 3, 25, rRoom, 45, 22, 2, 0, 0, 25 },
 { "Corps Cadence", 0, 132, 0, r16, 0,
   "AgtAgtAgtAgtF.F.AgAgDgAgtAgtR..R", "1.2.3.4.4.3.2.1.1.2.3.4.....4..4", "1...2...1234....4321....12344..4", "C...............h...h...h...C..C", "", 4, 20, rStadium, 20, 16, 2, 0, 0, 20 },
 { "Parade March", 0, 112, 2, r16, 0,
   "A..tA..tA.tAA.A.Z...Z...A.t.A...", "................4...3...2...1...", "1...4...1...4...1...4...1.4.1...", "h...x...h...x...h...x...h...C...", "", 3, 40, rRoom, 40, 20, 2, 0, 0, 25 },
 { "Roll Off", 0, 116, 1, r16, 0,
   "Z...A...Z...A...O...O...A.t.R...", "........1.2.3...1.1.2.2.3.3.4...", "1.......1.......1...1...1.2.U...", "................h...h...h...C...", "................2...2...........", 4, 15, rRoom, 60, 20, 2, 0, 0, 20 },
 { "Flam Factory", 0, 124, 1, r16, 0,
   "F.tF.tF.tF.tF.F.F.tFgtF.tFgtFAFA", "1..1..2..2..3.3.4..4..3..3..2.1.", "1.....3...1.....1.....3...1.2.3.", "h...h...h...h...h...h...h...h...", "", 3, 10, rPlate, 30, 16, 2, 0, 0, 25 },
 { "Six Eight", 0, 108, 0, r8T, 0,
   "AttAttAttFttAttAttDttF.A", "...1.....2.....1.....234", "1.....2.....1.....1.2.3.", "h..h..h..h..h..h..h..C..", "", 3, 25, rStadium, 25, 20, 2, 0, 0, 25 },

 { "Halftime Show", 1, 100, 3, r16, 8,
   "..g.A..g..g.A.gg..g.A..g..g.R.RR", "............1234........4.4.3.21", "1..1..1...1.1...1..1..1...1.3.1.", "h.h.h.h.h.h.h.o.h.h.h.h.h.h.C...", "..............2.............2...", 4, 35, rStadium, 35, 24, 2, 0, 0, 45 },
 { "Homecoming", 1, 92, 3, r16, 14,
   "....A..g.g..A.......A..g.g.gF.F.", "..3...2.........1.....3...2...1.", "1..1..3...1...3.1..1..3...1.1.3.", "h.o.h.o.h.o.h.o.h.o.h.o.h.o.C...", "", 4, 30, rStadium, 30, 22, 4, 10, 0, 45 },
 { "Second Line", 1, 96, 2, r16, 28,
   "AggAggAgggAgAgggAggAggAgggAgDgAg", "......3.......2.......3...4.2.1.", "1..1..1.....2...1..1..1...1.2...", "h...x...h...x...h...x...h...x.o.", "", 2, 15, rRoom, 50, 22, 2, 0, 0, 30 },
 { "Samba March", 1, 104, 0, r16, 10,
   "AttAtAttAtAttAttAttAtAttAtAttRtt", "3.3.33.3.3.33.3.3.3.33.3.33.4.4.", "4...1...4...1..14...1...4...1.11", "h.h.h.h.h.h.h.h.h.h.h.h.h.h.h.h.", "", 3, 20, rRoom, 55, 20, 2, 0, 0, 30 },
 { "Show Stopper", 1, 126, 3, r16, 0,
   "R..R..R.ttttA...R..R..R.ttttF.R.", "........1122....4..3..2.1122....", "U..U..U.....U...U..U..U.....U.U.", "C..C..C.h.h.h...C..C..C.h.h.C.C.", "........2222............3333....", 4, 25, rGated, 70, 30, 2, 0, 0, 50 },
 { "Stadium Stomp", 1, 84, 3, r16, 0,
   "....R.......R.......R.......R.tt", "............................1.2.", "U.U.....U.U.....U.U.....U.U.....", "........................h.h.C...", "..............................2.", 4, 55, rStadium, 60, 34, 2, 0, 0, 55 },

 { "Boom Bap Line", 2, 90, 2, r16, 34,
   "....A..g.g..A.......A..g.g..A.g.", "..............2.............3.1.", "1.....1.1..1....1..1..1...1.....", "h.h.h.h.h.h.h.o.h.h.h.h.h.h.o.h.", "", 1, 10, rRoom, 35, 18, 2, 0, 0, 50 },
 { "Marching Trap", 2, 142, 4, r16, 0,
   "........A..............ttA..t.tt", "............3.2.............3.21", "1.....1...1.....1..1......1.....", "h.h.h.hhh.h.h.h.h.h.h.h.h.hhh.h.", "......2.........3.....2.....2...", 2, 10, rPlate, 30, 16, 5, 12, 0, 60 },
 { "Drill Team", 2, 142, 4, r16, 0,
   "........A.....g.........A.....A.", "...3..2........3..2...1.........", "1......1..3.....1..1....2..3....", "h..h..h.h..h..h.h..h..h.h..h..h.", "..............2...3...........2.", 1, 5, rPlate, 25, 14, 5, 14, 0, 60 },
 { "Lunch Table", 2, 96, 1, r16, 12,
   "c.gcK.g.c.gcK.ggc.gcK.g.c.ccK.gc", "................................", "1..1..1...1.....1..1..1...1.1...", "............................h.h.", "..............................2.", 1, 0, rRoom, 20, 14, 2, 0, 0, 40 },
 { "Dirty South", 2, 150, 3, r16, 0,
   "........A.......t.t.t.t.A...tttt", "4..4..3...3...2.4..4..3.....1.1.", "1.....1.....1...1.....1...1.....", "h.h.h.h.o.h.h.h.h.h.h.h.o.h.h.h.", "............................2222", 4, 20, rStadium, 20, 18, 5, 8, 0, 60 },
 { "Gated 80s", 2, 108, 3, r16, 0,
   "....R.......R.......R.......R...", "..........4.................4321", "1.....1.1.......1.....1.1.1.....", "h.h.h.h.h.h.h.h.h.h.h.h.h.h.h.h.", "", 1, 0, rGated, 75, 48, 2, 0, 0, 45 },

 { "Jersey Club", 3, 136, 4, r16, 0,
   "....A..c..c.A.......A..c..c.A.cc", "..................3.2...........", "1...1...1..1..1.1...1...1..1..1.", "..h...h...h...h...h...h...h...h.", "..............................22", 2, 0, rRoom, 40, 14, 4, 10, 0, 60 },
 { "Dembow Line", 3, 96, 3, r16, 0,
   "...A..A....A..A....A..A....A..Ag", "..............................21", "1...1...1...1...1...1...1...1...", "h.h.h.h.h.h.h.h.h.h.h.h.h.h.h.o.", "", 2, 10, rRoom, 40, 16, 4, 12, 0, 50 },
 { "Afro Cadence", 3, 106, 1, r16, 14,
   "c..c..c...c.c...c..c..c...c.c.g.", "..3...2..3....1...3...2..4..3.1.", "1.....1...1.....1.....1...1...3.", "h.hhh.hhh.hhh.hhh.hhh.hhh.hhh.o.", "", 2, 10, rRoom, 45, 18, 5, 16, 0, 35 },
 { "Praise Break", 3, 160, 1, r16, 0,
   "..A...A...A...A...A...A...A.AAFA", "........................1.2.3.4.", "1...1...1...1.1.1...1...1...1.1.", "h.o.h.o.h.o.h.o.h.o.h.o.h.o.C...", "", 2, 5, rRoom, 40, 16, 2, 0, 0, 35 },
 { "Breakbeat Line", 3, 128, 0, r16, 12,
   "....A..g.g..A..g....A..g.g....A.", "..............................2.", "1.1.......11....1.1.......1.....", "h.h.h.h.h.h.h.h.h.h.h.h.h.o.h.h.", "", 1, 10, rRoom, 40, 18, 2, 0, 0, 60 },
 { "Ghost Town", 3, 76, 2, r16, 18,
   "....c.......A..g....c...g...Z...", "......2...3...........4...3...1.", "1.........1.....1......1........", "h...h...h...o...h...h...h...h...", "", 2, 45, rReverse, 55, 40, 6, 34, 45, 25 },
};

inline uint8_t strokeFor (int lane, char c)
{
    if (lane == gSnare) switch (c) { case 't': return sTap; case 'A': return sAccent; case 'g': return sGhost; case 'R': return sRimshot; case 'c': return sRimClick; case 'F': return sFlam; case 'D': return sDrag; case 'Z': return sBuzz; case 'O': return sRoll; case 'K': return sBackstick; default: return sNone; }
    if (lane == gTenor) return c >= '1' && c <= '4' ? (uint8_t) (sTenor1 + c - '1') : (uint8_t) sNone;
    if (lane == gBass) return c >= '1' && c <= '4' ? (uint8_t) (sBass1 + c - '1') : c == 'U' ? (uint8_t) sBassAll : (uint8_t) sNone;
    switch (c) { case 'h': return sHat; case 'o': return sHatOpen; case 'x': return sHatChoke; case 'C': return sCrash; default: return sNone; }
}
// The strokes a lane can hold, in the order its brush steps through them.
inline const uint8_t* laneStrokes (int lane, int& n)
{
    static const uint8_t a[10] = { sTap, sAccent, sGhost, sRimshot, sRimClick, sFlam, sDrag, sBuzz, sRoll, sBackstick }, b[4] = { sTenor1, sTenor2, sTenor3, sTenor4 }, c[5] = { sBass1, sBass2, sBass3, sBass4, sBassAll }, d[4] = { sHat, sHatOpen, sHatChoke, sCrash };
    n = lane == 0 ? 10 : lane == 1 ? 4 : lane == 2 ? 5 : 4; return lane == 0 ? a : lane == 1 ? b : lane == 2 ? c : d;
}
} // namespace dl
