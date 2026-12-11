#include "PluginEditor.h"
#include "BinaryData.h"

static juce::Colour ampleBg() { return juce::Colour(0xff141a24); }

static void styleSlider(juce::Slider& s)
{
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 16);
    s.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffff8c1a));
    s.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
    s.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff0c1017));
}
static void styleLabel(juce::Label& l, int sz = 12, juce::Justification j = juce::Justification::centred)
{
    l.setFont(juce::Font((float) sz, juce::Font::bold));
    l.setColour(juce::Label::textColourId, juce::Colours::white);
    l.setJustificationType(j);
}

BaixoEBPEditor::BaixoEBPEditor(BaixoEBPAudioProcessor& p)
    : juce::AudioProcessorEditor(&p), processor(p), keyboard(p), libraryButton(*this, MenuButton::Library), ampButton(*this, MenuButton::Amp), sustainLed(*this)
{
    setSize(1100, 345);
    bassPhoto = juce::ImageCache::getFromMemory(BinaryData::Bass_jpg, BinaryData::Bass_jpgSize);
    setResizable(false, false);

    auto& apvts = processor.apvts;
    styleSlider(volumeSlider); styleSlider(toneSlider); styleSlider(releaseSlider);
    styleSlider(driveSlider); styleSlider(preampSlider);
    volumeAtt  = std::make_unique<SliderAttachment>(apvts, "volume", volumeSlider);
    toneAtt    = std::make_unique<SliderAttachment>(apvts, "tone", toneSlider);
    releaseAtt = std::make_unique<SliderAttachment>(apvts, "release", releaseSlider);
    driveAtt   = std::make_unique<SliderAttachment>(apvts, "drive", driveSlider);
    preampAtt  = std::make_unique<SliderAttachment>(apvts, "preamp", preampSlider);

    styleLabel(volumeLabel, 12);  volumeLabel.setText("Volume", juce::dontSendNotification);
    styleLabel(toneLabel, 12);    toneLabel.setText("Tone", juce::dontSendNotification);
    styleLabel(releaseLabel, 12); releaseLabel.setText("Release", juce::dontSendNotification);
    addAndMakeVisible(volumeLabel); addAndMakeVisible(volumeSlider);
    addAndMakeVisible(toneLabel);   addAndMakeVisible(toneSlider);
    addAndMakeVisible(releaseLabel); addAndMakeVisible(releaseSlider);
    styleLabel(driveLabel, 12);  driveLabel.setText("Drive", juce::dontSendNotification);
    styleLabel(preampLabel, 12); preampLabel.setText("Preamp", juce::dontSendNotification);
    addAndMakeVisible(driveLabel); addAndMakeVisible(driveSlider);
    addAndMakeVisible(preampLabel); addAndMakeVisible(preampSlider);

    styleLabel(ampLabel, 12); ampLabel.setText("Amplificador", juce::dontSendNotification);
    addAndMakeVisible(ampLabel);
    addAndMakeVisible(ampButton);
    updateAmpButtonText();

    styleLabel(libLabel, 12); libLabel.setText("Biblioteca", juce::dontSendNotification);
    addAndMakeVisible(libLabel);
    addAndMakeVisible(libraryButton);
    refreshLibraryMenu();

    styleLabel(sustainLabel, 10, juce::Justification::centredLeft);
    sustainLabel.setText("Sustain", juce::dontSendNotification);
    sustainLabel.setColour(juce::Label::textColourId, juce::Colour(0xff9fb4c8));
    addAndMakeVisible(sustainLed);
    addAndMakeVisible(sustainLabel);

    styleLabel(statusLabel, 11, juce::Justification::centredLeft);
    statusLabel.setColour(juce::Label::textColourId, juce::Colour(0xff9fb4c8));
    addAndMakeVisible(statusLabel);

    samplesButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff232f42));
    samplesButton.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    addAndMakeVisible(samplesButton);
    samplesButton.onClick = [this]
    {
        // Escolhe a pasta-raiz das bibliotecas: uma subpasta por biblioteca, cada uma com Variacoes/*.sfz
        fileChooser = std::make_unique<juce::FileChooser>(
            "Pasta-raiz das bibliotecas (uma subpasta por biblioteca, com Variacoes/)",
            processor.getSamplesRoot());
        fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
            [this](const juce::FileChooser& chooser)
            {
                auto f = chooser.getResult();
                if (f.isDirectory())
                {
                    processor.setSamplesRootChoice(f);
                    refreshLibraryMenu();
                    // carrega a variacao principal encontrada (preferencia: growlybass_clean)
                    juce::File preferred;
                    for (auto& vars : libVarFiles)
                        for (auto& v : vars)
                            if (v.getFileName().equalsIgnoreCase("growlybass_clean.sfz")) preferred = v;
                    if (preferred == juce::File() && !libVarFiles.empty() && !libVarFiles[0].empty())
                        preferred = libVarFiles[0][0];
                    if (preferred != juce::File())
                    {
                        processor.loadSamplesAsync(preferred);
                        lastShownCount = -1;
                        updateLibraryButtonText();
                    }
                }
                fileChooser.reset();
            });
    };
    updateRangeLabel();
    addAndMakeVisible(keyboard);

    startTimerHz(30);
}


void BaixoEBPEditor::refreshLibraryMenu()
{
    libLabels.clear();
    libVarFiles.clear();
    auto root = processor.getSamplesRoot();
    auto pretty = [](const juce::String& folder)
    {
        if (folder == "BlackAndBlueBasses") return juce::String("Black And Blue Basses");
        if (folder == "BassYR-FreePats") return juce::String("Bass YR (FreePats)");
        if (folder == "Rickenbacker4001") return juce::String("Rickenbacker 4001");
        return folder;
    };
    struct LibEntry { juce::String label; juce::File dir; std::vector<juce::File> vars; };
    std::vector<LibEntry> libs;
    auto subdirs = root.findChildFiles(juce::File::findDirectories, false);
    for (auto& d : subdirs)
    {
        std::vector<juce::File> vars;
        auto found = d.findChildFiles(juce::File::findFiles, true, "*.sfz");
        for (auto& f : found)
        {
            auto full = f.getFullPathName();
            auto name = f.getFileName().toLowerCase();
            if (full.contains("/maps/") || full.contains("/controls/")) continue;
            if (name.contains("_controls") || name.contains("_map.")) continue;
            vars.push_back(f);
        }
        if (vars.empty()) continue;
        std::sort(vars.begin(), vars.end(), [](const juce::File& a, const juce::File& b){ return a.getFullPathName() < b.getFullPathName(); });
        libs.push_back({ pretty(d.getFileName()), d, vars });
    }
    std::sort(libs.begin(), libs.end(), [](const LibEntry& a, const LibEntry& b){ return a.label < b.label; });
    for (auto& l : libs)
    {
        libLabels.push_back(l.label);
        libVarFiles.push_back(l.vars);
    }
    updateLibraryButtonText();
}

void BaixoEBPEditor::updateLibraryButtonText()
{
    auto current = processor.getSampleFile();
    lastShownSampleFile = current;
    auto rootPath = processor.getSamplesRoot().getFullPathName();
    for (size_t li = 0; li < libVarFiles.size(); ++li)
    {
        for (auto& f : libVarFiles[li])
        {
            if (f.getFullPathName() == current || f.getFileName() == juce::File(current).getFileName())
            {
                libraryButton.text = libLabels[li] + "  /  " + f.getFileName();
                libraryButton.repaint();
                return;
            }
        }
    }
    libraryButton.text = current.isEmpty() ? "(nenhuma biblioteca)" : juce::File(current).getFileName();
    libraryButton.repaint();
}

void BaixoEBPEditor::showLibraryMenu(MenuButton* button)
{
    if (button == nullptr || button->menuOpen) return;
    juce::PopupMenu menu;
    menuFileById.clear();
    int nextId = 1000;
    auto current = processor.getSampleFile();
    auto rootPath = processor.getSamplesRoot().getFullPathName();
    for (size_t li = 0; li < libVarFiles.size(); ++li)
    {
        juce::PopupMenu sub;
        {
            // subpastas viram submenu (ex.: Dedos/Muted/Slap), na mesma hierarquia das pastas
            std::map<juce::String, juce::PopupMenu> subcatMenus;
            std::vector<juce::String> subcatOrder;
            for (auto& f : libVarFiles[li])
            {
                auto rel = f.getFullPathName().substring(rootPath.length() + 1);
                auto afterLib = rel.substring(rel.indexOfChar('/') + 1);
                if (afterLib.startsWithIgnoreCase("Variacoes/")) afterLib = afterLib.substring(10);
                bool isCurrent = f.getFullPathName() == current || f.getFileName() == juce::File(current).getFileName();
                int thisId = nextId++;
                menuFileById[thisId] = f;
                auto slash = afterLib.indexOfChar('/');
                if (slash > 0)
                {
                    auto cat = afterLib.substring(0, slash);
                    if (!subcatMenus.count(cat)) { subcatMenus[cat] = juce::PopupMenu(); subcatOrder.push_back(cat); }
                    subcatMenus[cat].addItem(thisId, afterLib.substring(slash + 1), true, isCurrent);
                }
                else
                {
                    sub.addItem(thisId, afterLib, true, isCurrent);
                }
            }
            for (auto& cat : subcatOrder) sub.addSubMenu(cat, subcatMenus[cat]);
        }
        menu.addSubMenu(libLabels[li], sub);
    }
    button->menuOpen = true;
    juce::Component::SafePointer<BaixoEBPEditor> safeThis(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(button).withMinimumWidth(340),
        [safeThis, button](int result)
        {
            button->menuOpen = false;
            if (safeThis == nullptr || result == 0) return;
            auto it = safeThis->menuFileById.find(result);
            if (it != safeThis->menuFileById.end())
            {
                safeThis->processor.loadSamplesAsync(it->second);
                safeThis->lastShownCount = -1;
                safeThis->updateLibraryButtonText();
            }
        });
}

void BaixoEBPEditor::showMenuFor(MenuButton* button)
{
    if (button->kind == MenuButton::Library) showLibraryMenu(button);
    else showAmpMenu(button);
}

void BaixoEBPEditor::updateAmpButtonText()
{
    float curF = *processor.apvts.getRawParameterValue("ampmodel");
    int idx = juce::roundToInt(curF);
    lastShownAmp = idx;
    auto models = BaixoEBPAudioProcessor::ampModels();
    ampButton.text = (idx >= 0 && idx < (int) models.size()) ? models[(size_t) idx].label
                                                            : juce::String("Off (DI direto)");
    ampButton.repaint();
}

void BaixoEBPEditor::showAmpMenu(MenuButton* button)
{
    if (button == nullptr || button->menuOpen) return;
    // so entram modelos cujos arquivos foram encontrados nas pastas padrao
    auto models = BaixoEBPAudioProcessor::ampModels();
    if (models.empty()) return;
    float curF = *processor.apvts.getRawParameterValue("ampmodel");
    int cur = juce::roundToInt(curF);
    ampIdById.clear();
    int nextId = 2000;
    juce::PopupMenu menu;
    ampIdById[nextId] = 0;
    menu.addItem(nextId++, "Off (DI direto)", true, cur == 0);

    // um submenu por classe encontrada em disco (nome da pasta)
    std::map<juce::String, juce::PopupMenu> byClass;
    std::vector<juce::String> classOrder;
    for (int i = 1; i < (int) models.size(); ++i)
    {
        auto cls = models[(size_t) i].group;
        if (cls.isEmpty()) cls = "Outros";
        if (!byClass.count(cls)) { byClass[cls] = juce::PopupMenu(); classOrder.push_back(cls); }
        ampIdById[nextId] = i;
        byClass[cls].addItem(nextId++, models[(size_t) i].label, true, i == cur);
    }
    std::sort(classOrder.begin(), classOrder.end());
    for (auto& cls : classOrder) menu.addSubMenu(cls, byClass[cls]);

    button->menuOpen = true;
    juce::Component::SafePointer<BaixoEBPEditor> safeThis(this);
    int total = (int) models.size();
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(button).withMinimumWidth(340),
        [safeThis, button, total](int result)
        {
            button->menuOpen = false;
            if (safeThis == nullptr || result == 0) return;
            auto it = safeThis->ampIdById.find(result);
            if (it == safeThis->ampIdById.end()) return;
            int idx = it->second;
            float norm = total > 1 ? (float) idx / (float) (total - 1) : 0.0f;
            if (auto* param = safeThis->processor.apvts.getParameter("ampmodel"))
                param->setValueNotifyingHost(norm);
            safeThis->processor.loadAmpModel(idx);
            safeThis->updateAmpButtonText();
        });
}


// ------------------------------------------------------------------ botao Biblioteca (menu em cascata)
void BaixoEBPEditor::MenuButton::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(juce::Colour(0xff141a24));
    g.fillRoundedRectangle(r, 3.0f);
    g.setColour(juce::Colour(0xff3a4658));
    g.drawRoundedRectangle(r, 3.0f, 1.0f);
    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(13.0f, juce::Font::plain));
    g.drawText(text, r.reduced(8, 0), juce::Justification::centredLeft, true);
    // seta para a direita (indica submenu lateral)
    juce::Path arrow;
    auto cx = r.getRight() - 16.0f;
    auto cy = r.getCentreY();
    arrow.addTriangle(cx - 4.0f, cy - 5.0f, cx - 4.0f, cy + 5.0f, cx + 5.0f, cy);
    g.setColour(juce::Colour(0xff9fb4c8));
    g.fillPath(arrow);
}

void BaixoEBPEditor::MenuButton::mouseEnter(const juce::MouseEvent&)
{
    if (!menuOpen) ed.showMenuFor(this);
}

void BaixoEBPEditor::MenuButton::mouseDown(const juce::MouseEvent&)
{
    if (!menuOpen) ed.showMenuFor(this);
}

void BaixoEBPEditor::updateRangeLabel()
{
    auto mn = processor.sampleMin.load(), mx = processor.sampleMax.load();
    juce::String lib = (mn >= 0 && mx >= mn)
        ? BaixoEBPAudioProcessor::noteNamePt(mn) + "-" + BaixoEBPAudioProcessor::noteNamePt(mx)
        : "...";
    rangeLabel.setText("A0-C8 | biblioteca: " + lib + " (teclas escuras)", juce::dontSendNotification);
}

void BaixoEBPEditor::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop(46);
    samplesButton.setBounds(top.removeFromRight(124).reduced(12, 6));
    rangeLabel.setBounds(top.reduced(6, 4).withTrimmedRight(6));
    styleLabel(rangeLabel, 12, juce::Justification::centredRight);
    addAndMakeVisible(rangeLabel);
    updateRangeLabel();

    // faixa da imagem (Bass.jpg com overlay escuro) com os controles
    auto band = r.removeFromTop(122).reduced(12, 6);
    auto knobArea = band.removeFromLeft(540);
    auto setKnob = [](juce::Rectangle<int> area, juce::Slider& sl, juce::Label& l)
    {
        l.setBounds(area.removeFromTop(18));
        sl.setBounds(area.reduced(4, 0));
    };
    auto k1 = knobArea.removeFromLeft(108); setKnob(k1, volumeSlider, volumeLabel);
    auto k2 = knobArea.removeFromLeft(108); setKnob(k2, toneSlider, toneLabel);
    auto k3 = knobArea.removeFromLeft(108); setKnob(k3, releaseSlider, releaseLabel);
    auto k4 = knobArea.removeFromLeft(108); setKnob(k4, driveSlider, driveLabel);
    auto k5 = knobArea.removeFromLeft(108); setKnob(k5, preampSlider, preampLabel);

    auto comboArea = band.removeFromLeft(360);
    const int comboW = 345, comboH = 30;
    libLabel.setBounds(comboArea.removeFromTop(16));
    libraryButton.setBounds(comboArea.removeFromTop(comboH).withWidth(comboW));
    comboArea.removeFromTop(8);
    ampLabel.setBounds(comboArea.removeFromTop(16));
    ampButton.setBounds(comboArea.removeFromTop(comboH).withWidth(comboW));

    {
        auto ledRow = band.removeFromTop(22);
        sustainLed.setBounds(ledRow.removeFromLeft(20).reduced(3, 2));
        sustainLabel.setBounds(ledRow.removeFromLeft(64));
    }
    statusLabel.setBounds(band.reduced(8, 6));

    r.removeFromTop(10); // respiro entre a imagem e o teclado
    keyboard.setBounds(r.reduced(8, 3).withBottom(getHeight() - 5)); // proporcao de piano: tecla ~21px x ~160px
}

void BaixoEBPEditor::paint(juce::Graphics& g)
{
    g.fillAll(ampleBg());
    const int W = getWidth();

    // cabecalho
    juce::Rectangle<float> head(0, 0, (float) W, 46.0f);
    juce::ColourGradient grad(juce::Colour(0xff26354d), 0, 0, juce::Colour(0xff101722), 0, 46, false);
    g.setGradientFill(grad);
    g.fillRect(head);
    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(22.0f, juce::Font::bold));
    g.drawText("BAIXO EBP", 22, 3, 240, 24, juce::Justification::left);
    g.setFont(juce::Font(11.0f, juce::Font::plain));
    g.setColour(juce::Colour(0xff9fb4c8));
    g.drawText("Finger Bass estilo Precision - bibliotecas SFZ (CC0/CC-BY) em Samples/", 22, 28, 470, 15, juce::Justification::left);

    // faixa da imagem Bass.jpg (foto do baixo) com overlay escuro — controles por cima
    juce::Rectangle<int> band(0, 46, W, 122);
    if (bassPhoto.isValid())
    {
        float destA = (float) band.getWidth() / (float) band.getHeight();
        float srcA = (float) bassPhoto.getWidth() / (float) bassPhoto.getHeight();
        int sw = bassPhoto.getWidth(), sh = bassPhoto.getHeight();
        if (srcA > destA) sw = (int) (sh * destA); else sh = (int) (sw / destA);
        int sx = juce::jlimit(0, bassPhoto.getWidth() - sw, (int) ((bassPhoto.getWidth() - sw) * 0.62f));
        int sy = juce::jlimit(0, bassPhoto.getHeight() - sh, (int) ((bassPhoto.getHeight() - sh) * 0.35f));
        g.drawImage(bassPhoto, band.getX(), band.getY(), band.getWidth(), band.getHeight(), sx, sy, sw, sh);
        g.setColour(juce::Colour(0xb3000000)); // overlay escuro p/ nao competir com os controles
        g.fillRect(band.toFloat());
        juce::ColourGradient fade(juce::Colour(0x00000000), 0, (float) band.getBottom() - 26.0f,
                                  ampleBg(), 0, (float) band.getBottom(), false);
        g.setGradientFill(fade);
        g.fillRect(band.withTop(band.getBottom() - 26).toFloat());
    }

}

void BaixoEBPEditor::timerCallback()
{
    int n = processor.lastNote.load();
    int vel = processor.lastVelocity.load();
    if (n != lastShownNote)
    {
        lastShownNote = n;
        if (n >= 0)
        {
            double f = BaixoEBPAudioProcessor::noteFrequency(n);
            statusLabel.setText("Ultima nota: " + BaixoEBPAudioProcessor::noteNamePt(n) +
                                "  (" + juce::String(f, 1) + " Hz, vel " + juce::String(vel) + ")" +
                                (processor.usingFallback.load() ? "  [synth fallback - samples nao carregados]" : ""),
                                juce::dontSendNotification);
        }
    }
    if (processor.sampleMin.load() != lastShownMin || processor.sampleMax.load() != lastShownMax)
    {
        lastShownMin = processor.sampleMin.load(); lastShownMax = processor.sampleMax.load();
        updateRangeLabel();
    }
    if (processor.getSampleFile() != lastShownSampleFile) updateLibraryButtonText();
    { float af = *processor.apvts.getRawParameterValue("ampmodel"); if (juce::roundToInt(af) != lastShownAmp) updateAmpButtonText(); }
    int cnt = processor.loadedCount.load();
    if (cnt != lastShownCount)
    {
        lastShownCount = cnt;
        statusLabel.setText(processor.usingFallback.load()
            ? "Samples: nenhum carregado (synth fallback). Use Samples... para apontar a pasta Growlybass."
            : "Samples carregados: " + juce::String(cnt) + " WAVs de " + juce::File(processor.getSampleFile()).getFileName(),
            juce::dontSendNotification);
    }
    keyboard.repaint();
    sustainLed.repaint();
}

bool BaixoEBPEditor::keyPressed(const juce::KeyPress& key)
{
    // mapeamento tipo DAW: 'a' = Do2 (36), etc.
    static const std::map<int, int> map =
    {
        { 'a', 0 }, { 'w', 1 }, { 's', 2 }, { 'e', 3 }, { 'd', 4 }, { 'f', 5 },
        { 't', 6 }, { 'g', 7 }, { 'y', 8 }, { 'h', 9 }, { 'u', 10 }, { 'j', 11 },
        { 'k', 12 }, { 'o', 13 }, { 'l', 14 }, { 'p', 15 }, { ';', 16 },
        { 'z', -12 }, { 'x', -10 }, { 'c', -8 }, { 'v', -7 }, { 'b', -5 }, { 'n', -3 }, { 'm', -1 }
    };
    int code = key.getTextCharacter();
    auto it = map.find(code);
    if (it == map.end()) return false;
    int cBase = 36; // Do2 fixo p/ as teclas do PC
    int note = cBase + it->second;
    if (note < 0 || note > 127) return false;
    pcKeyToNote[code] = note;
    processor.guiNoteOn(note, 96);
    return true;
}

bool BaixoEBPEditor::keyStateChanged(bool isKeyDown)
{
    if (isKeyDown) return false;
    for (auto& kv : pcKeyToNote)
    {
        auto kp = juce::KeyPress(kv.first, 0, 0);
        if (!kp.isCurrentlyDown())
        {
            processor.guiNoteOff(kv.second);
            pcKeyToNote.erase(kv.first);
            return true;
        }
    }
    return false;
}

// ------------------------------------------------------------------ teclado
bool BaixoEBPEditor::KeyboardView::isBlack(int midi) const
{
    int pc = ((midi % 12) + 12) % 12;
    return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
}

int BaixoEBPEditor::KeyboardView::noteAt(const juce::Point<int>& pos, int& velOut) const
{
    velOut = 96;
    if (!getLocalBounds().contains(pos)) return -1;
    auto b = getLocalBounds();
    int whiteCount = 0;
    for (int i = 0; i < numNotes; ++i) if (!isBlack(lowNote + i)) ++whiteCount;
    float ww = (float) b.getWidth() / (float) juce::jmax(1, whiteCount);
    float fracY = (float) pos.y / (float) b.getHeight();
    velOut = juce::jlimit(40, 127, (int) (127.0f - fracY * 55.0f));

    // pretas primeiro (ficam por cima)
    int wi = -1;
    for (int i = 0; i < numNotes; ++i)
    {
        int midi = lowNote + i;
        if (isBlack(midi))
        {
            float cx = (float) (wi + 1) * ww;
            juce::Rectangle<float> r(cx - ww * 0.32f, 0.0f, ww * 0.64f, (float) b.getHeight() * 0.62f);
            if (r.contains(pos.toFloat())) return midi;
        }
        else ++wi;
    }
    int w = (int) (pos.x / ww);
    wi = -1;
    for (int i = 0; i < numNotes; ++i)
    {
        int midi = lowNote + i;
        if (!isBlack(midi))
        {
            ++wi;
            if (wi == w) return midi;
        }
    }
    return -1;
}

void BaixoEBPEditor::SustainLed::paint(juce::Graphics& g)
{
    bool on = false;
    for (auto& pd : ed.processor.pedalDown) if (pd.load()) { on = true; break; }
    auto r = getLocalBounds().toFloat().reduced(1.0f);
    auto centre = r.getCentre();
    float rad = juce::jmin(r.getWidth(), r.getHeight()) * 0.5f;
    g.setColour(juce::Colour(0xff0a0d13));
    g.fillEllipse(centre.x - rad, centre.y - rad, rad * 2.0f, rad * 2.0f);
    g.setColour(juce::Colour(0xff3a4658));
    g.drawEllipse(centre.x - rad, centre.y - rad, rad * 2.0f, rad * 2.0f, 1.0f);
    float inner = rad * 0.62f;
    if (on)
    {
        g.setColour(juce::Colour(0x66ff8c1a));
        g.fillEllipse(centre.x - rad * 0.85f, centre.y - rad * 0.85f, rad * 1.7f, rad * 1.7f);
        g.setColour(juce::Colour(0xffff8c1a));
    }
    else
    {
        g.setColour(juce::Colour(0xff2a2f38));
    }
    g.fillEllipse(centre.x - inner, centre.y - inner, inner * 2.0f, inner * 2.0f);
}

void BaixoEBPEditor::KeyboardView::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour(juce::Colour(0xff0a0e15));
    g.fillRect(b);

    int whiteCount = 0;
    for (int i = 0; i < numNotes; ++i) if (!isBlack(lowNote + i)) ++whiteCount;
    float ww = b.getWidth() / (float) juce::jmax(1, whiteCount);

    juce::Colour orange(0xffff8c1a);
    int wi = -1;
    // brancas
    for (int i = 0; i < numNotes; ++i)
    {
        int midi = lowNote + i;
        if (isBlack(midi)) continue;
        ++wi;
        juce::Rectangle<float> r((float) wi * ww, 0.0f, ww, b.getHeight());
        bool active = proc.noteActive[midi].load();
        bool covered = proc.sampleMin.load() >= 0 && midi >= proc.sampleMin.load() && midi <= proc.sampleMax.load();
        // notas que a biblioteca compreende: tonalidade mais escura
        g.setColour(active ? orange : (covered ? juce::Colour(0xffb3a98d) : juce::Colour(0xfff2ead8)));
        g.fillRect(r);
        g.setColour(juce::Colour(0xff8a8f98));
        g.drawRect(r, 0.5f);
        if ((midi % 12) == 0)
        {
            g.setColour(active ? juce::Colours::white : juce::Colour(0xff555b66));
            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText(BaixoEBPAudioProcessor::noteNamePt(midi), r.withHeight(b.getHeight()).reduced(1),
                       juce::Justification::centredBottom);
        }
    }
    // pretas
    wi = -1;
    for (int i = 0; i < numNotes; ++i)
    {
        int midi = lowNote + i;
        if (!isBlack(midi)) { ++wi; continue; }
        float cx = (float) (wi + 1) * ww;
        juce::Rectangle<float> r(cx - ww * 0.32f, 0.0f, ww * 0.64f, b.getHeight() * 0.62f);
        bool active = proc.noteActive[midi].load();
        bool covered = proc.sampleMin.load() >= 0 && midi >= proc.sampleMin.load() && midi <= proc.sampleMax.load();
        g.setColour(active ? orange : (covered ? juce::Colour(0xff030405) : juce::Colour(0xff454b56)));
        g.fillRect(r);
        g.setColour(juce::Colour(0xff3a3f47));
        g.drawRect(r, 0.5f);
    }
}

void BaixoEBPEditor::KeyboardView::mouseDown(const juce::MouseEvent& e)
{
    int vel = 96;
    int n = noteAt(e.getPosition(), vel);
    if (n >= 0) { pressedNote = n; proc.guiNoteOn(n, vel); }
}
void BaixoEBPEditor::KeyboardView::mouseDrag(const juce::MouseEvent& e)
{
    int vel = 96;
    int n = noteAt(e.getPosition(), vel);
    if (n >= 0 && n != pressedNote)
    {
        if (pressedNote >= 0) proc.guiNoteOff(pressedNote);
        pressedNote = n;
        proc.guiNoteOn(n, vel);
    }
}
void BaixoEBPEditor::KeyboardView::mouseUp(const juce::MouseEvent&)
{
    if (pressedNote >= 0) proc.guiNoteOff(pressedNote);
    pressedNote = -1;
}
