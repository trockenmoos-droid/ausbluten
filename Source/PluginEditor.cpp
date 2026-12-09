#include "PluginEditor.h"
#include "BinaryData.h"

namespace ab
{
using namespace ui;

static constexpr int W = 1100, H = 750;
static const juce::Rectangle<int> sheetArea { 30, 84, 480, 640 };
static constexpr int panelX = 560;

// one of Christoph's scans as a transparent ink layer (for faint traces on the paper)
static juce::Image inkTrace (const juce::String& file, int w, int h)
{
    auto img = renderSheet ("asset:" + file);
    if (! img.isValid()) return {};
    const auto m = inkMap (img, w, h);
    juce::Image out (juce::Image::ARGB, w, h, true);
    juce::Image::BitmapData bd (out, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            bd.setPixelColour (x, y, col::ink.withAlpha (juce::jlimit (0.0f, 1.0f, m[(size_t) (y * w + x)])));
    return out;
}

static juce::Image makeBackdrop()
{
    juce::Image img (juce::Image::RGB, W, H, true);
    juce::Graphics g (img);
    // moss around the sheet
    g.setGradientFill (juce::ColourGradient (col::moss, 0, 0, col::mossDeep, (float) W, (float) H, false));
    g.fillAll();
    juce::Random r (5);
    for (int i = 0; i < 900; ++i)
    {
        g.setColour ((r.nextBool() ? col::lichen : juce::Colour (0xff3d5233)).withAlpha (0.05f + 0.08f * r.nextFloat()));
        const float s = 1.0f + r.nextFloat() * 2.5f;
        g.fillEllipse (r.nextFloat() * W, r.nextFloat() * H, s, s);
    }
    // the deckle-edged sheet of handmade paper
    const auto sheet = juce::Rectangle<float> (9, 9, W - 18, H - 18);
    juce::Path deckle;
    auto edge = [&] (juce::Point<float> a, juce::Point<float> b, int seed)
    {
        const float len = a.getDistanceFrom (b);
        const auto n = (b - a) / len; const juce::Point<float> nrm { -n.y, n.x };
        for (float t = 0; t < len; t += 3.0f)
        {
            const float j = (jitter ((int) t, seed) - 0.5f) * 3.4f + (jitter ((int) (t / 17), seed + 9) - 0.5f) * 3.0f;
            deckle.lineTo (a + n * t + nrm * j);
        }
    };
    deckle.startNewSubPath (sheet.getTopLeft());
    edge (sheet.getTopLeft(), sheet.getTopRight(), 11);
    edge (sheet.getTopRight(), sheet.getBottomRight(), 12);
    edge (sheet.getBottomRight(), sheet.getBottomLeft(), 13);
    edge (sheet.getBottomLeft(), sheet.getTopLeft(), 14);
    deckle.closeSubPath();
    for (int i = 8; i > 0; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.05f));
        g.fillPath (deckle, juce::AffineTransform::translation (1.0f, (float) i * 0.6f));
    }
    auto paper = makePaper (W, H, 8, true);
    g.saveState();
    g.reduceClipRegion (deckle);
    g.setOpacity (1.0f);   // images are drawn with the current colour's alpha
    g.drawImageAt (paper, 0, 0);

    // traces of Christoph's own drawings, very faint, like a page used before
    if (auto t = inkTrace ("04_Strudel.jpg", 300, 420); t.isValid())
    {
        g.setOpacity (0.07f);
        g.drawImage (t, juce::Rectangle<float> ((float) W - 330, (float) H - 470, 300, 420), juce::RectanglePlacement::centred);
    }
    if (auto t = inkTrace ("01_Glueck.jpg", 220, 275); t.isValid())
    {
        g.setOpacity (0.06f);
        g.drawImage (t, juce::Rectangle<float> ((float) panelX + 120, -40, 220, 275), juce::RectanglePlacement::centred);
    }
    g.setOpacity (1.0f);

    // a wet, darker margin under the living sheet: as if it had just been lifted out of the vat
    const auto s = sheetArea.toFloat();
    for (int i = 0; i < 10; ++i)
    {
        g.setColour (juce::Colour (0xff6a6450).withAlpha (0.025f));
        g.fillRoundedRectangle (s.expanded (12.0f - (float) i), 10.0f);
    }
    for (int i = 0; i < 5; ++i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.04f));
        g.fillRect (s.translated (1.0f, 1.0f + (float) i * 0.7f));
    }
    for (int i = 0; i < 6; ++i)
    {
        g.setColour (col::paperDk.withAlpha (0.06f));
        g.strokePath (deckle, juce::PathStrokeType (14.0f - i * 2.0f));
    }
    g.restoreState();
    return img;
}

// the title, slightly bled into the paper
static void drawTitle (juce::Graphics& g, const juce::String& text, float x, float y, float size)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (font (size, true, 0.16f), text, x, y);
    juce::Path p;
    ga.createPath (p);
    for (int i = 0; i < 4; ++i)
    {
        g.setColour (col::ink.withAlpha (0.035f + 0.02f * (float) i));
        g.strokePath (p, juce::PathStrokeType (7.0f - (float) i * 1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                      juce::AffineTransform::translation (0.4f * (float) i, 0.8f));
    }
    g.setColour (col::ink);
    g.fillPath (p);
}

//==============================================================================
Editor::Editor (Processor& p) : AudioProcessorEditor (p), proc (p), sheet (p), meter (p)
{
    setLookAndFeel (&look);
    backdrop = makeBackdrop();
    addAndMakeVisible (sheet);
    addAndMakeVisible (meter);
    sheet.onLoadRequest = [this] { openImageChooser(); };

    auto& s = proc.apvts;
    auto knob = [&] (const char* id, const juce::String& n, bool big = false)
    {
        auto* k = new Knob (s, id, n, big); owned.add (k); knobs[id] = k; addAndMakeVisible (k); return k;
    };
    auto choice = [&] (const char* id, const juce::String& n)
    {
        auto* c = new Choice (s, id, n); owned.add (c); choices[id] = c; addAndMakeVisible (c); return c;
    };
    auto toggle = [&] (const char* id, const juce::String& n)
    {
        auto* t = new Toggle (s, id, n); owned.add (t); toggles[id] = t; addAndMakeVisible (t); return t;
    };

    knob (pid::wet, U ("Nässe"), true)->slider.setTooltip (U ("Wie schnell und wie weit die Tusche im Papier läuft"));
    knob (pid::absorb, U ("Saugfähigkeit"), true)->slider.setTooltip (U ("Wie stark das Papier die Tusche bremst und festhält: hoch = Flecken bleiben stehen, das Papier trocknet schneller"));
    knob (pid::pigment, "Pigment", true)->slider.setTooltip (U ("Dichte und Kontrast der Tusche, und wie viel neue Tusche nachkommt (von selbst fallende Tropfen, Nachsickern aus der Zeichnung)"));
    knob (pid::form, "Form")->slider.setTooltip (U ("Wie die Tusche wächst: Tropfen, Korallen, Fasern, Labyrinth, Wellen"));
    knob (pid::speed, "Tempo")->slider.setTooltip (U ("Geschwindigkeit der Simulation (läuft unabhängig vom Audio)"));
    toggle (pid::freeze, "EINFRIEREN")->setTooltip (U ("Hält das Blatt an. Der Klang bleibt stehen, die Resonatoren werden fast still, weil sich nichts mehr bewegt."));
    toggle (pid::dropNote, "TROPFEN PER NOTE")->setTooltip (U ("Jede MIDI-Note lässt einen Tropfen fallen: hohe Noten oben, tiefe unten, Anschlag = Größe"));
    choice (pid::res, U ("AUFLÖSUNG"));

    toggle (pid::drone, "DRONE")->setTooltip (U ("Klingt ohne MIDI. Eine gespielte Note setzt den Grundton, bis der Grundton-Regler bewegt wird."));
    rootKnob = knob (pid::root, "Grundton");
    rootKnob->slider.setTooltip (U ("Grundton im Drone-Modus. Mit MIDI bestimmt die tiefste gehaltene Note den Grundton."));
    knob (pid::spread, "Umfang")->slider.setTooltip (U ("Wie viele Oktaven die 24 Bänder überspannen (unten tief, oben hoch)"));
    knob (pid::glide, "Gleiten");
    choice (pid::scale, "SKALA");

    knob (pid::tone, "Ton/Reson.")->slider.setTooltip (U ("Links: gehaltene Töne, so laut wie die Tusche im Band. Rechts: Resonatoren, angeschlagen von den Wachstumsfronten."));
    knob (pid::excite, "Anregung")->slider.setTooltip (U ("Wie stark Bewegung im Bild die Resonatoren anschlägt (auch Modulationsrad)"));
    knob (pid::ring, "Nachklang")->slider.setTooltip (U ("Ausklingzeit der Resonatoren"));
    knob (pid::bright, "Helligkeit")->slider.setTooltip (U ("Obertöne der Oszillatoren; dichte Tusche klingt heller"));
    knob (pid::drift, "Drift")->slider.setTooltip (U ("Langsames Verstimmen und Atmen der Bänder"));
    knob (pid::att, "Attack");
    knob (pid::rel, "Release");

    knob (pid::cutoff, "Filter");
    knob (pid::reso, "Resonanz");
    knob (pid::room, "Raum");
    knob (pid::damp, U ("Dämpfung"));
    knob (pid::mix, "Anteil");
    knob (pid::gain, "Pegel");

    for (auto* b : { &prevBtn, &nextBtn, &presetBtn, &sheetBtn, &loadBtn, &lockBtn, &resetBtn }) addAndMakeVisible (b);
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (1); };
    presetBtn.onClick = [this] { showPresetMenu(); };
    sheetBtn.onClick = [this] { showSheetMenu(); };
    loadBtn.onClick = [this] { openImageChooser(); };
    resetBtn.onClick = [this] { proc.resetToDrawing(); };
    resetBtn.setTooltip (U ("Zurück auf die Zeichnung: das Blatt beginnt von vorn"));
    lockBtn.setClickingTogglesState (true);
    lockBtn.setToggleState (proc.sheetLocked, juce::dontSendNotification);
    lockBtn.onClick = [this] { proc.sheetLocked = lockBtn.getToggleState(); };
    lockBtn.setTooltip (U ("Zeichnung fixieren: Presets wechseln nur Papier und Klang, nicht das Bild"));
    loadBtn.setTooltip (U ("Eigenes Bild laden (PNG/JPG) - es wird im Projekt mitgespeichert. Oder einfach aufs Blatt ziehen."));

    setSize (W, H);
    startTimerHz (30);
}

Editor::~Editor() { stopTimer(); setLookAndFeel (nullptr); }

void Editor::paint (juce::Graphics& g)
{
    g.setOpacity (1.0f);
    g.drawImageAt (backdrop, 0, 0);

    drawTitle (g, "AUSBLUTEN", 32, 56, 34.0f);
    brushStroke (g, 34, 250, 66, 3.0f, col::green, 9);
    g.setColour (col::inkSoft);
    g.setFont (font (12.5f, false, 0.05f));
    g.drawText (U ("generativer Synth · Tusche auf nassem Papier"), 288, 26, 280, 18, juce::Justification::centredLeft);
    g.setColour (col::inkFaint);
    g.drawText (U ("by trockenmoos  ·  v") + juce::String (JucePlugin_VersionString), 288, 44, 260, 18, juce::Justification::centredLeft);

    for (auto& gr : groups)
    {
        g.setColour (col::ink);
        g.setFont (font (11.5f, true, 0.18f));
        g.drawText (gr.title, gr.area.getX(), gr.area.getY(), gr.area.getWidth(), 16, juce::Justification::centredLeft);
        const float tw = juce::GlyphArrangement::getStringWidth (font (11.5f, true, 0.18f), gr.title);
        brushStroke (g, (float) gr.area.getX() + tw + 10, (float) gr.area.getRight() - 4, (float) gr.area.getY() + 9, 1.3f,
                     col::inkFaint, gr.title.hashCode() & 0xff);
    }

    g.setColour (col::inkSoft);
    g.setFont (font (11.5f, false, 0.02f));
    g.drawText (U ("Klick ins Blatt: Tropfen  ·  Ziehen: Spur  ·  Shift oder Rechtsklick: klares Wasser"),
                panelX, 318, W - panelX - 30, 16, juce::Justification::centredLeft);

    // seal: a small moss-green stamp, as on a print
    const auto seal = juce::Rectangle<float> ((float) W - 82, (float) H - 74, 48, 48);
    g.setColour (col::green.withAlpha (0.85f));
    g.drawRoundedRectangle (seal, 6.0f, 2.6f);
    g.drawRoundedRectangle (seal.reduced (4), 3.5f, 0.9f);
    g.setFont (font (8.0f, true, 0.04f));
    g.drawText ("TROCKEN", seal.withTrimmedBottom (24).withTrimmedTop (8), juce::Justification::centred);
    g.drawText ("MOOS", seal.withTrimmedTop (24).withTrimmedBottom (8), juce::Justification::centred);
}

void Editor::resized()
{
    // header: presets
    auto hdr = juce::Rectangle<int> (W - 30 - 300, 26, 300, 28);
    nextBtn.setBounds (hdr.removeFromRight (28)); hdr.removeFromRight (4);
    prevBtn.setBounds (hdr.removeFromLeft (28)); hdr.removeFromLeft (4);
    presetBtn.setBounds (hdr);

    sheet.setBounds (sheetArea);
    meter.setBounds (sheetArea.getRight() + 8, sheetArea.getY(), 16, sheetArea.getHeight());

    groups.clear();
    const int x0 = panelX, kw = 70, kh = 92;
    auto group = [&] (const char* title, int x, int y, int w) { groups.push_back ({ U (title), { x, y, w, 20 } }); };

    // PAPIER
    group ("PAPIER", x0, 84, W - 30 - x0);
    knobs[pid::wet]->setBounds (x0, 106, 112, 128);
    knobs[pid::absorb]->setBounds (x0 + 118, 106, 112, 128);
    knobs[pid::pigment]->setBounds (x0 + 236, 106, 112, 128);
    knobs[pid::form]->setBounds (x0 + 362, 116, kw, kh);
    knobs[pid::speed]->setBounds (x0 + 362 + kw, 116, kw, kh);
    {
        auto r = juce::Rectangle<int> (x0, 248, W - 30 - x0, 26);
        toggles[pid::freeze]->setBounds (r.removeFromLeft (112)); r.removeFromLeft (8);
        resetBtn.setBounds (r.removeFromLeft (124)); r.removeFromLeft (8);
        toggles[pid::dropNote]->setBounds (r.removeFromLeft (150)); r.removeFromLeft (14);
        choices[pid::res]->setBounds (r.getX(), 236, juce::jmin (90, r.getWidth()), 40);
    }
    {
        auto r = juce::Rectangle<int> (x0, 284, W - 30 - x0, 26);
        sheetBtn.setBounds (r.removeFromLeft (266)); r.removeFromLeft (8);
        loadBtn.setBounds (r.removeFromLeft (110)); r.removeFromLeft (8);
        lockBtn.setBounds (r.removeFromLeft (48));
    }

    // STIMMUNG
    group ("STIMMUNG", x0, 346, W - 30 - x0);
    toggles[pid::drone]->setBounds (x0, 392, 78, 26);
    knobs[pid::root]->setBounds (x0 + 88, 368, kw, kh);
    knobs[pid::spread]->setBounds (x0 + 88 + kw, 368, kw, kh);
    knobs[pid::glide]->setBounds (x0 + 88 + 2 * kw, 368, kw, kh);
    choices[pid::scale]->setBounds (x0 + 88 + 3 * kw + 14, 384, W - 30 - (x0 + 88 + 3 * kw + 14), 40);

    // KLANG
    group ("KLANG", x0, 470, W - 30 - x0);
    {
        int x = x0;
        for (auto* id : { pid::tone, pid::excite, pid::ring, pid::bright, pid::drift, pid::att, pid::rel })
        { knobs[id]->setBounds (x, 492, kw, kh); x += kw; }
    }

    // FILTER · HALL · AUSGANG
    {
        int x = x0;
        group ("FILTER", x, 598, 2 * kw);
        for (auto* id : { pid::cutoff, pid::reso }) { knobs[id]->setBounds (x, 620, kw, kh); x += kw; }
        x += 16;
        group ("HALL", x, 598, 3 * kw);
        for (auto* id : { pid::room, pid::damp, pid::mix }) { knobs[id]->setBounds (x, 620, kw, kh); x += kw; }
        x += 16;
        group ("AUSGANG", x, 598, kw);
        knobs[pid::gain]->setBounds (x, 620, kw, kh);
    }
}

void Editor::timerCallback()
{
    sheet.tick();
    meter.tick();
    const bool drone = proc.apvts.getRawParameterValue (pid::drone)->load() > 0.5f;
    rootKnob->setAlpha (drone ? 1.0f : 0.45f);
    if (proc.presetVersion.load() != presetSeen)
    {
        presetSeen = proc.presetVersion.load();
        presetBtn.setButtonText (proc.getPresetName());
        lockBtn.setToggleState (proc.sheetLocked, juce::dontSendNotification);
    }
    if (proc.sheetVersion.load() != sheetSeen)
    {
        sheetSeen = proc.sheetVersion.load();
        sheetBtn.setButtonText ("Zeichnung: " + proc.getSheetName());
    }
}

void Editor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.loadFactoryPreset ((proc.getCurrentProgram() + d + n) % n);
}

void Editor::showPresetMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Presets by trockenmoos");
    const auto& all = factoryPresets();
    juce::String cat;
    for (int i = 0; i < (int) all.size(); ++i)
    {
        if (all[(size_t) i].category != cat) { cat = all[(size_t) i].category; m.addSectionHeader (cat); }
        m.addItem (i + 1, all[(size_t) i].name, true, i == proc.getCurrentProgram() && proc.getPresetName() == all[(size_t) i].name);
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetBtn), [this] (int r) { if (r > 0) proc.loadFactoryPreset (r - 1); });
}

void Editor::showSheetMenu()
{
    juce::PopupMenu m;
    const auto& lib = sheetLibrary();
    const auto cur = proc.getSheetId();
    m.addSectionHeader ("Tuschezeichnungen von Christoph Campregher");
    for (size_t i = 0; i < lib.size(); ++i)
        if (lib[i].scan) m.addItem ((int) i + 1, lib[i].name, true, lib[i].id == cur);
    m.addSectionHeader ("Im Code gezeichnet");
    for (size_t i = 0; i < lib.size(); ++i)
        if (! lib[i].scan) m.addItem ((int) i + 1, lib[i].name, true, lib[i].id == cur);
    m.addSeparator();
    if (cur == "user") m.addItem (900, "Eigenes Bild: " + proc.getSheetName(), false, true);
    m.addItem (901, U ("Eigenes Bild laden…"));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (sheetBtn), [this] (int r)
    {
        const auto& l = sheetLibrary();
        if (r == 901) openImageChooser();
        else if (r > 0 && r <= (int) l.size()) proc.selectSheet (l[(size_t) r - 1].id);
    });
}

void Editor::openImageChooser()
{
    chooser = std::make_unique<juce::FileChooser> ("Zeichnung laden", juce::File::getSpecialLocation (juce::File::userPicturesDirectory),
                                                   "*.png;*.jpg;*.jpeg;*.gif");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (f.existsAsFile() && ! proc.loadImageFile (f))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "AUSBLUTEN",
                                                    "Das Bild konnte nicht gelesen werden (PNG, JPG oder GIF).");
    });
}
}
