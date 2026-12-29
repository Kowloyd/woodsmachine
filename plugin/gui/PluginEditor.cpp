#include "PluginEditor.h"
using namespace juce;
static const char* const kTabs[] { "MAIN", "PHYSICAL", "AIR", "SPECTRAL", "EXPERIMENTAL", "MODULATION", "SEQUENCER", "FX", "SETTINGS" };
WoodwindsEditor::WoodwindsEditor (WoodwindsProcessor& p) : AudioProcessorEditor (p), proc (p), meter (p, -1), volume (p, wwx::MasterVol, "Volume")
{
    setLookAndFeel (&style); addAndMakeVisible (canvas); canvas.setSize (kWidth, kHeight);
    for (int i = 0; i < kPages; ++i) { auto* b = tabs.add (new TextButton (kTabs[i])); b->setRadioGroupId (77); b->setClickingTogglesState (true); b->onClick = [this, i] { showPage (i); }; canvas.addAndMakeVisible (b); b->setBounds (12 + i * 107, 56, 104, 25); }
    prev.onClick = [this] { proc.presets().step (-1); }; next.onClick = [this] { proc.presets().step (1); }; name.onClick = [this] { showPage (0); }; prev.setTitle ("Previous preset"); next.setTitle ("Next preset"); canvas.addAndMakeVisible (prev); canvas.addAndMakeVisible (next); canvas.addAndMakeVisible (name); prev.setBounds (430, 14, 26, 28); name.setBounds (458, 14, 300, 28); next.setBounds (760, 14, 26, 28);
    randomPage.onClick = [this] { using S = wwx::RandomScope; static constexpr S scopes[] { S::Musical, S::Physical, S::Air, S::Spectral, S::Experimental, S::Modulation, S::Sequencer, S::Effects, S::Musical }; proc.presets().randomise (scopes[proc.editorPage], Random::getSystemRandom().nextInt64()); };
    undo.onClick = [this] { proc.presets().undoRandom(); }; undo.setTooltip ("Back to the sound before the last randomize"); canvas.addAndMakeVisible (randomPage); canvas.addAndMakeVisible (undo); randomPage.setBounds (222, 14, 138, 28); undo.setBounds (363, 14, 56, 28);
    canvas.addAndMakeVisible (meter); meter.setBounds (988, 58, 200, 20); canvas.addAndMakeVisible (volume); volume.setBounds (1128, 1, 62, 49); volume.compact (true); volume.labelColour = Style::black;
    proc.presets().addChangeListener (this); limits.setFixedAspectRatio (double (kWidth) / kHeight); limits.setSizeLimits (kWidth / 2, kHeight / 2, kWidth * 3 / 2, kHeight * 3 / 2); setConstrainer (&limits); setResizable (true, true); showPage (proc.editorPage); updateName(); setSize (roundToInt (kWidth * proc.editorScale), roundToInt (kHeight * proc.editorScale)); startTimerHz (10);
}
WoodwindsEditor::~WoodwindsEditor() { proc.presets().removeChangeListener (this); for (auto& p : pages) p.reset(); setLookAndFeel (nullptr); }
void WoodwindsEditor::setScale (float s) { s = jlimit (0.5f, 1.5f, s); setSize (roundToInt (kWidth * s), roundToInt (kHeight * s)); }
void WoodwindsEditor::showPage (int i)
{ i = jlimit (0, kPages - 1, i); proc.editorPage = i; tabs[i]->setToggleState (true, dontSendNotification); for (auto& p : pages) if (p) p->setVisible (false); auto& p = pages[size_t (i)]; if (! p) { p = createPage (i, proc, *this); canvas.addChildComponent (*p); p->setBounds (8, 88, kWidth - 16, kHeight - 96); } p->setVisible (true);
  randomPage.setButtonText (i == 0 ? "Randomize" : (i == 8 ? "Random" : "Random " + String (kTabs[i]).substring (0, 1) + String (kTabs[i]).substring (1).toLowerCase().replace ("x", i == 7 ? "X" : "x"))); randomPage.setEnabled (i != 8); randomPage.setTooltip (i == 0 ? String ("Varies the current sound") : "Randomizes only the " + String (kTabs[i]) + " page. Amount is set on MAIN"); }
void WoodwindsEditor::changeListenerCallback (ChangeBroadcaster*) { updateName(); }
void WoodwindsEditor::updateName() { const auto n = proc.presets().currentName() + (proc.presets().modified() ? " *" : ""); if (name.getButtonText() != n) name.setButtonText (n); undo.setEnabled (proc.presets().canUndo()); }
void WoodwindsEditor::timerCallback() { updateName(); const int v = proc.telemetry().voices.load(); if (v != voices) { voices = v; canvas.repaint (800, 0, 320, 55); } }
void WoodwindsEditor::paint (Graphics& g) { g.fillAll (Style::base); }
void WoodwindsEditor::resized() { const float s = float (getWidth()) / kWidth; proc.editorScale = jlimit (0.5f, 1.5f, s); canvas.setTransform (AffineTransform::scale (s)); }
void WoodwindsEditor::Canvas::paint (Graphics& g)
{
    g.fillAll (Style::base); g.drawImageAt (Style::brushed (kWidth, 52), 0, 0); g.setColour (Colours::black.withAlpha (0.35f)); g.fillRect (0, 50, kWidth, 2); g.setColour (Colour (0xff101113)); g.setFont (Style::font (23, true)); g.drawText ("WOODWINDS", 16, 5, 200, 28, Justification::centredLeft); g.setFont (Style::font (11.5f, true)); g.setColour (Colour (0xff5b3400)); g.drawText ("E X P E R I M E N T A L", 17, 29, 220, 14, Justification::centredLeft);
    const auto d = Rectangle<float> (846, 9, 120, 34); Style::drawScreen (g, d); g.setColour (Style::amber); g.setFont (Style::font (17, true)); g.drawText (String (jmax (0, ed.voices)).paddedLeft ('0', 2) + " / 16", d.reduced (8, 0), Justification::centredRight); g.setFont (Style::font (9.5f)); g.setColour (Style::dim); g.drawText ("VOICES", d.reduced (8, 0), Justification::centredLeft);
}
