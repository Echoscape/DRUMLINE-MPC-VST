// Writes what the screen would show after playing for a moment, for tools/preview.py (VALUES=file). Arguments: file [Param=plain ...]
#include "../src/Drumline.cpp"
static VstTimeInfo info;
static VstIntPtr host (AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : op == audioMasterGetTime ? (VstIntPtr) &info : 0; }
int main (int argc, char** argv)
{
    AEffect* e = VSTPluginMain (host); auto& p = *static_cast<mpc::Plugin*> (e->object); e->dispatcher (e, effMainsChanged, 0, 1, nullptr, 0); float l[128], r[128]; float* o[2] = { l, r }; e->processReplacing (e, nullptr, o, 128);
    for (int a = 2; a < argc; ++a) { const std::string s = argv[a]; const size_t q = s.find ('='); for (int i = 0; i < p.numParams(); ++i) if (p.param (i).name == s.substr (0, q)) p.set (i, std::stof (s.substr (q + 1))); }
    info.sampleRate = 44100; info.tempo = 120; info.flags = kVstTransportPlaying | kVstTempoValid | kVstPpqPosValid; for (int b = 0; b < 190; ++b) { e->processReplacing (e, nullptr, o, 128); info.ppqPos += 256.0 / 44100; }
    std::this_thread::sleep_for (std::chrono::milliseconds (90)); FILE* f = std::fopen (argv[1], "w"); std::fprintf (f, "{");
    for (int i = 0; i < p.numParams(); ++i) { std::string t; if (! p.formatValue (i, p.get (i), t)) t = p.param (i).display (p.get (i)); std::fprintf (f, "%s\"%s\":[%f,\"%s\"]", i ? "," : "", p.param (i).name.c_str(), p.getNormalised (i), t.c_str()); }
    std::fprintf (f, "}"); std::fclose (f); e->dispatcher (e, effClose, 0, 0, nullptr, 0);
}
