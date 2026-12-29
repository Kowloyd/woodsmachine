#include "PluginEditor.h"
#include "PresetBrowser.h"
#include "SequencerGrid.h"
using namespace juce; using namespace wwx;
namespace
{
/// Container with absolutely placed children (page coordinates 1184 x 724).
struct Page : Component
{
    explicit Page (WoodwindsProcessor& p) : proc (p) {}
    template <typename T, typename... A> T& place (Rectangle<int> r, A&&... a) { auto c = std::make_unique<T> (std::forward<A> (a)...); auto& ref = *c; addAndMakeVisible (ref); ref.setBounds (r); kids.push_back (std::move (c)); return ref; }
    Panel& panel (const String& t, Rectangle<int> r, int cols, std::initializer_list<int> ps, Colour a = Style::amber) { auto& p = place<Panel> (r, proc, t, a); p.columns (cols).add (ps); p.resized(); return p; }
    WoodwindsProcessor& proc; std::vector<std::unique_ptr<Component>> kids;
};

struct ModSummary final : Component, private Timer
{
    explicit ModSummary (WoodwindsProcessor& p) : proc (p), lines (p) { addAndMakeVisible (lines); startTimerHz (4); } void resized() override { lines.setBounds (getLocalBounds().withTrimmedTop (22).reduced (7, 5)); }
    void paint (Graphics& g) override { Style::drawPanel (g, getLocalBounds().toFloat().reduced (1), "Modulation Overview   " + String (count) + " / 32"); } void timerCallback() override { int n = 0; for (int i = 0; i < kNumMatrix; ++i) n += proc.value (mat (i, xSrc)) > .5 && proc.value (mat (i, xDst)) > .5 && proc.value (mat (i, xOn)) > .5; if (n != count) { count = n; repaint(); } }
    WoodwindsProcessor& proc; ModLines lines; int count = 0;
};

struct EngineStrip final : Component
{
    EngineStrip (WoodwindsProcessor& p, int e, int on, const String& n) : name (n), eng (e), sw (p, on, "On", Style::engine (e)), level (p, on + 1, "Level", Style::engine (e)), pan (p, on + 2, "Pan", Style::engine (e)), send (p, on + 3, "FX Send", Style::engine (e)), meter (p, e, true) { for (Component* c : { (Component*) &sw, (Component*) &level, (Component*) &pan, (Component*) &send, (Component*) &meter }) addAndMakeVisible (c); }
    void paint (Graphics& g) override { Style::drawPanel (g, getLocalBounds().toFloat().reduced (1), {}); g.setColour (Style::engine (eng)); g.fillRoundedRectangle (6, 6, float (getWidth() - 12), 3, 1.5f); g.setFont (Style::font (12.5f, true)); g.drawText (name, 10, 11, getWidth() - 20, 16, Justification::centredLeft); }
    void resized() override { auto r = getLocalBounds().reduced (9, 6).withTrimmedTop (23); meter.setBounds (r.removeFromRight (12)); r.removeFromRight (4); sw.setBounds (r.removeFromTop (20)); level.setBounds (r.removeFromTop (72)); auto h = r.getWidth() / 2; pan.setBounds (r.removeFromLeft (h)); send.setBounds (r); }
    String name; int eng; Toggle sw; Knob level, pan, send; Meter meter;
};

struct MainPage final : Page
{
    explicit MainPage (WoodwindsProcessor& p) : Page (p)
    {
        place<PresetBrowser> ({ 0, 0, 392, 636 }, p); const char* n[] { "A  PHYSICAL", "B  AIR", "C  SPECTRAL", "D  EXPERIMENTAL" }; const int on[] { EngAOn, EngBOn, EngCOn, EngDOn }; for (int i = 0; i < 4; ++i) place<EngineStrip> ({ 396 + i * 134, 0, 132, 190 }, p, i, on[i], n[i]);
        panel ("Instrument", { 936, 0, 248, 112 }, 4, {}).columns (4).add (PInst, "Instrument").add (PArtic, "Articulation").resized();
        panel ("Tuning & Character", { 936, 114, 248, 160 }, 5, {}).columns (5).add (Tune, "Fine").add (Transpose, "Transpose").add (Tuning, "System").add (PNatural, "Natural").add (VoicePitch, "Pitch").add (PBreath, "Breath").add (PHuman, "Human").add (PWild, "Wild").add (SMorph, "Morph").resized();
        auto& r = place<Panel> ({ 396, 192, 536, 172 }, p, "Engine Routing"); (void) r; place<RoutingView> ({ 404, 218, 300, 138 }, p); auto& rc = place<Holder> ({ 706, 214, 222, 146 }, p); rc.grid (4, { { Routing, "Mode" }, { EngFb, "Feedback" }, { FbTone, "Fb Tone" }, { XAD, "A>D FM" }, { XDA, "D>A" }, { XBA, "B>A" }, { XAB, "A>B AM" } });
        panel ("Voice", { 396, 366, 340, 176 }, 6, {}).columns (6).add (VoiceMode, "Mode").add (GlideMode, "Portamento").add (Steal, "Priority").add (Polyphony, "Voices").add (Unison, "Unison").add (UniDetune, "Detune").add (UniSpread, "Spread").add (GlideTime, "Glide").add (PanSpread, "Pan Spread").add (VelSens, "Vel Sens").add (VoiceLevel, "Level").add (VoicePan, "Pan").add (VoiceSend, "FX Send").resized();
        panel ("Voice Filter", { 738, 366, 194, 176 }, 4, {}).columns (3).add (VfType, "Type").add (VfCut, "Cutoff").add (VfRes, "Reson").add (VfKey, "Keytrack").add (VfEnv, "Env 2").resized();
        place<ModSummary> ({ 936, 276, 248, 266 }, p);
        auto& fx = place<Panel> ({ 396, 544, 788, 92 }, p, "Effects Overview"); fx.columns (8); const int fo[][2] { { FltOn, FltMix }, { SatOn, SatMix }, { FldOn, FldMix }, { DstOn, DstMix }, { GdlOn, GdlMix }, { SdlOn, SdlMix }, { RevOn, RevMix }, { ResOn, ResMix } }; const char* fn[] { "Filter", "Saturation", "Wavefolder", "Distortion", "Grain Delay", "Spec Delay", "Reverb", "Resonator" };
        for (int i = 0; i < 8; ++i) { place<Toggle> ({ 406 + i * 96, 568, 92, 20 }, p, fo[i][0], fn[i]); place<Knob> ({ 418 + i * 96, 588, 60, 46 }, p, fo[i][1], "Mix").compact (true); }
        auto& k = place<MidiKeyboardComponent> ({ 0, 640, 1184, 84 }, p.keyboard(), MidiKeyboardComponent::horizontalKeyboard); k.setAvailableRange (24, 108); k.setKeyWidth (1184.f / 50.f); k.setColour (MidiKeyboardComponent::whiteNoteColourId, Colour (0xffb9bcc0)); k.setColour (MidiKeyboardComponent::blackNoteColourId, Style::black); k.setColour (MidiKeyboardComponent::keyDownOverlayColourId, Style::amber); k.setColour (MidiKeyboardComponent::mouseOverKeyOverlayColourId, Style::amber.withAlpha (0.3f)); k.setColour (MidiKeyboardComponent::shadowColourId, Colours::transparentBlack);
    }
    struct Holder final : Component { explicit Holder (WoodwindsProcessor& p) : proc (p) {} void grid (int cols, std::initializer_list<std::pair<int, const char*>> l) { int c = 0, r = 0; const int w = getWidth() / cols, h = getHeight() / 2; for (auto [i, n] : l) { auto x = makeControl (proc, i, n, Style::amber); const int cells = x->preferredCells(); if (c + cells > cols) { c = 0; ++r; } x->setBounds (c * w + 1, r * h + 1, w * cells - 2, h - 2); addAndMakeVisible (*x); c += cells; if (c >= cols) { c = 0; ++r; } ctl.add (x.release()); } } WoodwindsProcessor& proc; OwnedArray<ParamControl> ctl; };
};

struct PhysicalPage final : Page
{
    explicit PhysicalPage (WoodwindsProcessor& p) : Page (p)
    {
        auto& i = place<Panel> ({ 0, 0, 1184, 196 }, p, "Instrument Selection"); (void) i; place<Toggle> ({ 14, 30, 160, 20 }, p, EngAOn, "Engine A on"); place<Choice> ({ 14, 56, 190, 42 }, p, PInst, "Instrument"); place<Choice> ({ 14, 104, 190, 42 }, p, OsPhys, "Model oversampling"); place<Meter> ({ 14, 160, 190, 14 }, p, 0); place<BoreView> ({ 214, 28, 960, 158 }, p);
        panel ("Bore Geometry", { 0, 200, 292, 256 }, 3, { PBoreLen, PBoreDia, PTaper, PToneHole, PRegister, PInton }); panel ("Reed Parameters", { 296, 200, 292, 256 }, 3, { PReedStiff, PReedOpen, PReedPress }); panel ("Embouchure & Air Jet", { 592, 200, 292, 256 }, 3, { PEmb, PBreath, PNoise, PJetPos, PJetVel }); panel ("Resonance", { 888, 200, 296, 256 }, 3, { PReson, PDamp, PRad, PBody });
        panel ("Articulation, Dynamics & Glissando", { 0, 460, 588, 264 }, 7, {}).columns (7).add (PArtic, "Articulation").add (PArtAmt, "Amount").add (PFlutRate, "Tongue Rate").add (PMpVent, "Multiph. Vent").add (PKeyClick, "Key Clicks").add (KeySwitch, "Keysw.")
            .add (PGlissRange, "Gliss Range").add (PGlissTime, "Gliss Time").add (PGlissDelay, "Gliss Delay").add (PFpLevel, "fp Level").add (PFpTime, "fp Drop").add (PFpCresc, "fp Cresc").add (PFpSwell, "fp Swell")
            .add (PDynLow, "Soft Level").add (PDynTime, "Cresc Time").add (PTremInt, "Trem Interval").add (PTremRate, "Trem Rate").add (PTremSync, "Sync").add (PTremDiv, "Trem Note").resized(); panel ("Performance", { 592, 460, 292, 264 }, 3, { PAttack, PRelease, VelSens, PVibRate, PVibDepth, PVibDelay, PNatural, PHuman, PWild }); panel ("Output & Cross-Modulation", { 888, 460, 296, 264 }, 3, {}).columns (3).add (EngALevel, "Level").add (EngAPan, "Pan").add (EngASend, "FX Send").add (XDA, "Exp > Breath").add (XBA, "Air > Breath").resized();
    }
};
struct AirPage final : Page
{
    explicit AirPage (WoodwindsProcessor& p) : Page (p)
    {
        const auto a = Style::engine (1); auto& h = place<Panel> ({ 0, 0, 1184, 110 }, p, "Air & Breath Engine", a); (void) h; place<Toggle> ({ 16, 36, 150, 20 }, p, EngBOn, "Engine B on", a); place<Choice> ({ 180, 34, 230, 44 }, p, AMode, "Sound mode"); place<Meter> ({ 430, 44, 740, 18 }, p, 1);
        panel ("Breath", { 0, 114, 392, 300 }, 3, { AInten, AAtk, ARel, AMod, AModRate, AInstab }, a); panel ("Pressure", { 396, 114, 392, 300 }, 3, { APress, ADens, AKey }, a); panel ("Turbulence", { 792, 114, 392, 300 }, 3, { ATurb, AWind, AOrganic }, a);
        panel ("Jet & Reed Instability", { 0, 418, 292, 306 }, 3, { AJet, AJetAmt, AReed }, a); panel ("Noise", { 296, 418, 292, 306 }, 3, { AColor, ABand, AWidth }, a); panel ("Air Resonance", { 592, 418, 292, 306 }, 2, { AReson }, a); panel ("Output & Cross-Modulation", { 888, 418, 296, 306 }, 3, {}, a).columns (3).add (EngBLevel, "Level").add (EngBPan, "Pan").add (EngBSend, "FX Send").add (XAB, "Phys > Air AM").add (XBA, "Air > Phys").resized();
    }
};
struct SpectralPage final : Page
{
    explicit SpectralPage (WoodwindsProcessor& p) : Page (p)
    {
        const auto a = Style::engine (2); place<SpectrumView> ({ 0, 0, 784, 368 }, p); auto& s = panel ("Engine & FFT", { 788, 0, 396, 182 }, 4, {}, a); s.columns (4).add (EngCOn, "On").add (SLatComp, "Lat. Comp").add (SFft, "FFT size").add (SOver, "Overlap").add (EngCLevel, "Level").add (EngCPan, "Pan").resized(); panel ("Input & Send", { 788, 186, 396, 182 }, 4, {}, a).columns (4).add (SInA, "Physical").add (SInB, "Air").add (SInD, "Experimental").add (EngCSend, "FX Send").resized();
        panel ("Morph", { 0, 372, 392, 172 }, 6, {}, a).columns (6).add (SMorphA, "Source").add (SMorphB, "Target").add (SMorph, "Position").resized(); panel ("Freeze & Time", { 396, 372, 388, 172 }, 4, {}, a).columns (4).add (SFreeze, "Freeze").add (SPos, "Position").add (SStretch, "Stretch").add (SFb, "Feedback").resized(); panel ("Pitch & Formant", { 788, 372, 396, 172 }, 3, {}, a).columns (3).add (SPitch, "Pitch").add (SFormant, "Formant").add (SWarp, "Warp").resized();
        panel ("Partial Processing", { 0, 548, 588, 176 }, 4, {}, a).columns (4).add (SPartials, "Extraction").add (SGate, "Gate").add (SHarm, "Harmonic").add (SInharm, "Inharmonic").resized(); panel ("Diffusion", { 592, 548, 592, 176 }, 2, {}, a).columns (2).add (SBlur, "Blur").add (SSmear, "Smear").resized();
    }
};
struct ExperimentalPage final : Page
{
    explicit ExperimentalPage (WoodwindsProcessor& p) : Page (p)
    {
        const auto a = Style::engine (3); static const char* names[] { "Pipe", "Reed", "Air", "Formant", "Modal", "Granular", "Noise", "Feedback" }; static const char* sh[] { "Stop>Open", "Opening", "Diffusion", "Vowel", "Stretch", "Scatter", "Focus", "Loop Len" }; static const char* co[] { "Bright", "Hardness", "Overtone", "Shift", "Bright", "Odd Harm", "Clock", "Bright" };
        for (int i = 0; i < 8; ++i) panel (names[i], { i * 148, 0, 146, 424 }, 2, {}, a).columns (2).add (osc (i, oOn), "On").add (osc (i, oLevel), "Level").add (osc (i, oPitch), "Pitch").add (osc (i, oShape), sh[i]).add (osc (i, oColor), co[i]).add (osc (i, oMod), "FM < " + String (names[(i + 7) % 8])).add (osc (i, oPan), "Pan").resized();
        panel ("Engine D", { 0, 428, 300, 296 }, 4, {}, a).columns (4).add (EngDOn, "On").add (EngDLevel, "Level").add (EngDPan, "Pan").add (EngDSend, "FX Send").add (EReson, "Reson").add (EFb, "Feedback").add (XAD, "Phys FM").add (EGrDens, "Grain Dens").add (EGrSize, "Grain Size").resized();
        panel ("Multiphonic Generator", { 304, 428, 392, 296 }, 4, {}, a).columns (4).add (MLevel, "Level").add (MCount, "Partials").add (MSpread, "Spread").add (MReson, "Resonance").add (MOffset, "Offset").add (MModRate, "Mod Rate").add (MModDepth, "Mod Depth").resized();
        auto& q = place<Panel> ({ 700, 428, 484, 296 }, p, "Partials: level / offset", a); (void) q; for (int i = 0; i < 8; ++i) { place<Bar> ({ 716 + i * 57, 456, 48, 176 }, p, mp (i, mpLevel), true, a); place<Knob> ({ 710 + i * 57, 640, 60, 72 }, p, mp (i, mpOffset), "P" + String (i + 1), a); }
    }
};

struct MatrixRow final : Component
{
    MatrixRow (WoodwindsProcessor& p, int i) : idx (i), on (p, mat (i, xOn), String (i + 1)), src (p, mat (i, xSrc)), dst (p, mat (i, xDst)), pol (p, mat (i, xPol)), curve (p, mat (i, xCurve)), amt (p, mat (i, xAmt)), smooth (p, mat (i, xSmooth), false, Style::engine (1)) { for (Component* c : { (Component*) &on, (Component*) &src, (Component*) &dst, (Component*) &pol, (Component*) &curve, (Component*) &amt, (Component*) &smooth }) addAndMakeVisible (c); }
    void paint (Graphics& g) override { if (idx & 1) { g.setColour (Colours::black.withAlpha (0.16f)); g.fillRect (getLocalBounds()); } }
    void resized() override { auto r = getLocalBounds().reduced (3, 1); on.setBounds (r.removeFromLeft (42)); src.setBounds (r.removeFromLeft (116).reduced (1, 0)); dst.setBounds (r.removeFromLeft (180).reduced (1, 0)); amt.setBounds (r.removeFromLeft (140).reduced (4, 2)); pol.setBounds (r.removeFromLeft (84).reduced (1, 0)); curve.setBounds (r.removeFromLeft (94).reduced (1, 0)); smooth.setBounds (r.reduced (4, 2)); }
    int idx; Toggle on; Choice src, dst, pol, curve; Bar amt, smooth;
};
struct MatrixPanel final : Component
{
    explicit MatrixPanel (WoodwindsProcessor& p) { for (int i = 0; i < kNumMatrix; ++i) addAndMakeVisible (rows.add (new MatrixRow (p, i))); }
    void resized() override { const double h = (getHeight() - 42) / 32.0; for (int i = 0; i < rows.size(); ++i) { const int y = 38 + int (i * h); rows[i]->setBounds (5, y, getWidth() - 10, 38 + int ((i + 1) * h) - y); } }
    void paint (Graphics& g) override { Style::drawPanel (g, getLocalBounds().toFloat().reduced (1), "Modulation Matrix"); g.setColour (Style::dim); g.setFont (Style::font (10)); const std::pair<int, const char*> h[] { { 52, "Source" }, { 168, "Destination" }, { 350, "Amount" }, { 488, "Polarity" }, { 572, "Curve" }, { 668, "Smooth" } }; for (auto [x, n] : h) g.drawText (n, x, 22, 100, 14, Justification::left); }
    OwnedArray<MatrixRow> rows;
};
/// Four tabbed copies of one block (LFO 1-4 or Env 1-4) with a graph on top.
template <typename View> struct TabbedBlock final : Component
{
    TabbedBlock (WoodwindsProcessor& p, String t, std::function<void (Panel&, int)> fillPanel) : title (std::move (t)), view (p, 0) { addAndMakeVisible (view); for (int i = 0; i < 4; ++i) { auto* b = tabs.add (new TextButton (String (i + 1))); b->setClickingTogglesState (true); b->setRadioGroupId (5); b->onClick = [this, i] { show (i); }; addAndMakeVisible (b); auto* q = blocks.add (new Panel (p, {})); fillPanel (*q, i); addChildComponent (q); } show (0); }
    void show (int i) { tabs[i]->setToggleState (true, dontSendNotification); for (int k = 0; k < 4; ++k) blocks[k]->setVisible (k == i); view.setIndex (i); }
    void paint (Graphics& g) override { Style::drawPanel (g, getLocalBounds().toFloat().reduced (1), title); } void resized() override { for (int i = 0; i < 4; ++i) tabs[i]->setBounds (getWidth() - 150 + i * 31, 3, 29, 17); auto r = getLocalBounds().withTrimmedTop (23).reduced (6, 3); view.setBounds (r.removeFromTop (62)); r.removeFromTop (2); for (auto* b : blocks) b->setBounds (r); }
    String title; View view; OwnedArray<TextButton> tabs; OwnedArray<Panel> blocks;
};
struct ModulationPage final : Page
{
    explicit ModulationPage (WoodwindsProcessor& p) : Page (p)
    {
        place<MatrixPanel> ({ 0, 0, 760, 724 }, p);
        place<TabbedBlock<LfoView>> ({ 764, 0, 420, 246 }, p, "LFO", [] (Panel& q, int i) { q.columns (8).add (lfo (i, lWave), "Wave").add (lfo (i, lDiv), "Division").add (lfo (i, lRetrig), "Trigger").add (lfo (i, lSync), "Sync").add (lfo (i, lPulse), "Width").add (lfo (i, lRate), "Rate").add (lfo (i, lPhase), "Phase").add (lfo (i, lDepth), "Depth").add (lfo (i, lDelay), "Delay").add (lfo (i, lFade), "Fade In").add (lfo (i, lStereo), "Stereo"); });
        place<TabbedBlock<EnvView>> ({ 764, 248, 420, 246 }, p, "Envelope  (1 = Amplitude)", [] (Panel& q, int i) { q.columns (6).add (env (i, eA), "Attack").add (env (i, eH), "Hold").add (env (i, eD), "Decay").add (env (i, eS), "Sustain").add (env (i, eR), "Release").add (env (i, eVel), "Velocity").add (env (i, eAC), "A Curve").add (env (i, eDC), "D Curve").add (env (i, eRC), "R Curve").add (env (i, eLoop), "Loop").add (env (i, eSync), "Sync"); });
        panel ("Random, Sample & Hold, Follower", { 764, 496, 420, 112 }, 12, {}).columns (12).add (Rnd1Rate, "Rnd1").add (Rnd1Smooth, "Smth1").add (Rnd2Rate, "Rnd2").add (Rnd2Smooth, "Smth2").add (Sh1Rate, "S&H1").add (Sh1Src, "Src 1").add (Sh2Rate, "S&H2").add (Sh2Src, "Src 2").add (EfAtk, "F.Atk").add (EfRel, "F.Rel").resized();
        place<ModSummary> ({ 764, 610, 420, 114 }, p);
    }
};
struct SequencerPage final : Page
{
    explicit SequencerPage (WoodwindsProcessor& p) : Page (p)
    {
        auto& f = place<Panel> ({ 0, 0, 1184, 446 }, p, "32-Step Grid"); (void) f; auto& g = place<SequencerGrid> ({ 8, 24, 1168, 414 }, p); const std::pair<const char*, std::function<void()>> bs[] { { "Randomize", [&g] { g.randomise(); } }, { "1-16 > 17-32", [&g] { g.copyFirstHalf(); } }, { "Clear", [&g] { g.clear(); } } }; for (int i = 0; i < 3; ++i) { auto& b = place<TextButton> ({ 850 + i * 100, 3, 96, 17 }, bs[i].first); b.onClick = bs[i].second; }
        panel ("Clock & Pattern", { 0, 450, 400, 274 }, 6, {}).columns (6).add (QOn, "On").add (QBpm, "Tempo").add (QDiv, "Step length").add (QClock, "Clock").add (QTrig, "Run mode").add (QDir, "Direction").add (QLen, "Steps").add (QSwing, "Swing").add (QGate, "Gate").add (QProb, "Probab.").resized();
        panel ("Euclidean", { 404, 450, 180, 136 }, 3, {}).columns (3).add (QEucOn, "On").add (QEucPulse, "Pulses").add (QEucRot, "Rotate").resized(); panel ("Lane Lengths", { 404, 588, 180, 136 }, 4, {}).columns (4).add (QLane1, "1").add (QLane2, "2").add (QLane3, "3").add (QLane4, "4").resized();
        panel ("Generative Wind", { 588, 450, 596, 274 }, 8, {}).columns (8).add (QGenOn, "On").add (QGenSeed, "Seed").add (QScale, "Scale (also quantizes steps)").add (QRoot, "Root").add (QGenLo, "Low").add (QGenHi, "High").add (QGenDens, "Density").add (QGenRand, "Random").add (QGenProb, "Probab.").add (QGenCplx, "Complexity").add (QGenEvo, "Evolution").add (QGenVar, "Variation").add (QGenRep, "Repetition").resized();
    }
};
struct FxPage final : Page
{
    explicit FxPage (WoodwindsProcessor& p) : Page (p)
    {
        panel ("Multimode Filter", { 0, 0, 294, 186 }, 4, {}).columns (4).add (FltOn, "On").add (FltType, "Type").add (FltMix, "Mix").add (FltCut, "Cutoff").add (FltRes, "Reson").add (FltDrive, "Drive").resized(); panel ("Tube Saturation", { 297, 0, 294, 186 }, 3, {}).columns (3).add (SatOn, "On").add (SatDrive, "Drive").add (SatBias, "Bias").add (SatTone, "Tone").add (SatMix, "Mix").resized();
        panel ("Wavefolder", { 594, 0, 294, 186 }, 3, {}).columns (3).add (FldOn, "On").add (FldAmt, "Fold").add (FldSym, "Symmetry").add (FldTone, "Tone").add (FldMix, "Mix").resized(); panel ("Distortion", { 891, 0, 293, 186 }, 4, {}).columns (4).add (DstOn, "On").add (DstType, "Type").add (DstDrive, "Drive").add (DstTone, "Tone").add (DstMix, "Mix").resized();
        panel ("Granular Delay", { 0, 190, 440, 262 }, 5, {}).columns (5).add (GdlOn, "On").add (GdlSync, "Sync").add (GdlDiv, "Division").add (GdlTime, "Time").add (GdlFb, "Feedback").add (GdlSize, "Grain").add (GdlDens, "Density").add (GdlPitch, "Pitch").add (GdlSpread, "Scatter").add (GdlMix, "Mix").resized(); panel ("Spectral Delay", { 444, 190, 294, 262 }, 3, {}).columns (3).add (SdlOn, "On").add (SdlTime, "Time").add (SdlTilt, "Tilt").add (SdlScat, "Scatter").add (SdlFb, "Feedback").add (SdlMix, "Mix").resized();
        panel ("Hybrid Reverb", { 742, 190, 442, 262 }, 5, {}).columns (5).add (RevOn, "On").add (RevMix, "Wet/Dry").add (RevSize, "Size").add (RevDecay, "Decay").add (RevPre, "Pre-Delay").add (RevEarly, "Early").add (RevLate, "Late").add (RevDamp, "Damping").add (RevDiff, "Diffusion").add (RevMod, "Modulate").add (RevWidth, "Width").add (RevFreeze, "Freeze").resized();
        panel ("Experimental Resonator", { 0, 456, 294, 268 }, 3, {}).columns (3).add (ResOn, "On").add (ResFreq, "Frequency").add (ResStruct, "Structure").add (ResDecay, "Decay").add (ResBright, "Brightness").add (ResMix, "Mix").resized();
        auto& r = panel ("Routing Matrix: slot order", { 297, 456, 441, 268 }, 8, {}); r.columns (8).add (FxRouting, "Routing"); r.add (OsFx, "Oversampling").add (FxFb, "Feedback").add (FxMix, "Chain Mix"); for (int i = 0; i < 8; ++i) r.add (kFxSlot0 + i, "Slot " + String (i + 1)); r.resized();
        panel ("Engine Sends", { 742, 456, 218, 268 }, 2, {}).columns (2).add (EngASend, "Physical").add (EngBSend, "Air").add (EngCSend, "Spectral").add (EngDSend, "Experimental").add (VoiceSend, "Per Voice").resized(); auto& m = panel ("Master Output", { 964, 456, 220, 268 }, 1, {}); (void) m; place<Knob> ({ 990, 500, 90, 100 }, p, MasterVol, "Volume"); place<Meter> ({ 1112, 486, 40, 226 }, p, -1, true);
    }
};
struct SettingsPage final : Page, private Timer
{
    SettingsPage (WoodwindsProcessor& p, WoodwindsEditor& e) : Page (p), ed (e)
    {
        panel ("MIDI", { 0, 0, 392, 200 }, 4, {}).columns (4).add (PbRange, "Bend Range").add (VelSens, "Vel Sens").add (CcA, "CC A").add (CcB, "CC B").add (KeySwitch, "Keyswitches").resized(); panel ("MPE", { 396, 0, 392, 200 }, 2, {}).columns (2).add (MpeOn, "MPE enabled").add (MpeRange, "Per-note bend range").resized(); panel ("Quality & Oversampling", { 792, 0, 392, 200 }, 4, {}).columns (4).add (Quality, "Engine quality").add (SOver, "Spectral overlap").add (OsPhys, "Physical model").add (OsFx, "Effects").resized();
        auto& t = panel ("Tuning", { 0, 204, 588, 252 }, 6, {}); t.columns (6).add (Tuning, "Tuning system").add (Tune, "Fine tune").add (Transpose, "Transpose").resized(); 
        auto button = [this] (Rectangle<int> r, const String& n, std::function<void()> f) -> TextButton& { auto& b = place<TextButton> (r, n); b.onClick = std::move (f); return b; };
        button ({ 16, 418, 150, 26 }, "Load Scala .scl", [this] { choose ("*.scl", scl, true); }); button ({ 172, 418, 150, 26 }, "Load map .kbm", [this] { choose ("*.kbm", kbm, false); }); button ({ 328, 418, 150, 26 }, "Reset custom table", [this] { scl.clear(); kbm.clear(); proc.editExtra ([] (ExtraState& x) { x.customTuning = builtInTuning (0); }); status = "Custom table reset to 12-TET"; repaint(); });
        auto& s = place<Panel> ({ 592, 204, 592, 252 }, p, "GUI Scaling & Audio"); (void) s; const float sc[] { .5f, .75f, 1.f, 1.25f, 1.5f }; for (int i = 0; i < 5; ++i) button ({ 612 + i * 110, 236, 104, 28 }, String (roundToInt (sc[i] * 100)) + "%", [this, v = sc[i]] { ed.setScale (v); });
        auto& l = place<Panel> ({ 0, 460, 1184, 264 }, p, "MIDI Learn Assignments"); (void) l; button ({ 1060, 463, 116, 17 }, "Clear all", [this] { proc.clearAllCc(); repaint(); }); startTimerHz (4);
    }
    void choose (const String& pat, String& dest, bool scale)
    {
        chooser = std::make_unique<FileChooser> ("Load tuning", File(), pat); chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this, &dest, scale] (const FileChooser& c) { const auto f = c.getResult(); if (f == File()) return; if (f.getSize() > 1 << 20) { status = "File is too large"; repaint(); return; } dest = f.loadFileAsString(); if (! scale && scl.isEmpty()) scl = "12-TET\n12\n100.\n200.\n300.\n400.\n500.\n600.\n700.\n800.\n900.\n1000.\n1100.\n2/1\n";
            TuningTable t; std::string e; if (parseScala (scl.toStdString(), kbm.toStdString(), t, e)) { proc.editExtra ([&] (ExtraState& x) { x.customTuning = t; }); proc.setValue (Tuning, 10); status = "Loaded " + f.getFileName(); } else { status = String (e); dest.clear(); } repaint(); });
    }
    void timerCallback() override { repaint (0, 460, 1184, 264); repaint (592, 270, 592, 180); }
    void paintOverChildren (Graphics& g) override
    {
        g.setFont (Style::font (12)); g.setColour (Style::text); g.drawText (status, 16, 392, 560, 20, Justification::centredLeft); int y = 280; const auto row = [&] (const String& a, const String& b) { g.setColour (Style::dim); g.drawText (a, 616, y, 180, 20, Justification::left); g.setColour (Style::text); g.drawText (b, 800, y, 370, 20, Justification::left); y += 24; };
        row ("Sample rate", String (proc.getSampleRate(), 0) + " Hz"); row ("Block size", String (proc.getBlockSize()) + " samples"); row ("Reported latency", String (proc.getLatencySamples()) + " samples (" + String (proc.getLatencySamples() * 1000.0 / jmax (1.0, proc.getSampleRate()), 1) + " ms)"); row ("Wrapper", String (AudioProcessor::getWrapperTypeDescription (proc.wrapperType)) + "  v" + JucePlugin_VersionString); row ("Outputs", "Main + 4 optional engine buses"); g.setColour (Style::dim); g.drawText ("Drag the lower right corner for any size between 50% and 150%.", 616, y + 4, 540, 18, Justification::left);
        int n = 0; for (int cc = 0; cc < 128; ++cc) if (const int p = proc.paramForCc (cc); p >= 0) { const int cx = 16 + (n / 9) * 290, cy = 490 + (n % 9) * 24; ++n; g.setColour (Style::amber); g.drawText ("CC " + String (cc), cx, cy, 50, 20, Justification::left); g.setColour (Style::text); g.drawText (String (ParamTable::get()[p].name), cx + 54, cy, 220, 20, Justification::left); }
        if (proc.learning() >= 0) { g.setColour (Style::engine (3)); g.drawText ("Move a controller to assign: " + String (ParamTable::get()[proc.learning()].name), 16, 700, 700, 20, Justification::left); } else if (n == 0) { g.setColour (Style::dim); g.drawText ("No assignments yet. Right-click a knob, choose MIDI Learn, then move a hardware controller.", 16, 490, 900, 20, Justification::left); }
    }
    WoodwindsEditor& ed; std::unique_ptr<FileChooser> chooser; String scl, kbm, status { "Custom Table uses Scala files; built-in systems need no file." };
};
}
std::unique_ptr<Component> createPage (int i, WoodwindsProcessor& p, WoodwindsEditor& e)
{ switch (i) { case 0: return std::make_unique<MainPage> (p); case 1: return std::make_unique<PhysicalPage> (p); case 2: return std::make_unique<AirPage> (p); case 3: return std::make_unique<SpectralPage> (p); case 4: return std::make_unique<ExperimentalPage> (p); case 5: return std::make_unique<ModulationPage> (p); case 6: return std::make_unique<SequencerPage> (p); case 7: return std::make_unique<FxPage> (p); default: return std::make_unique<SettingsPage> (p, e); } }
