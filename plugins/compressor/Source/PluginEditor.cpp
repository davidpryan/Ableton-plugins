#include "PluginEditor.h"

using namespace cmp;
using namespace cmp::ui;

namespace
{
void setupLabel (juce::Label& l, const juce::String& t, juce::Justification j = juce::Justification::centredLeft, float size = 12.f)
{
    l.setText (t, juce::dontSendNotification); l.setJustificationType (j);
    l.setFont (juce::FontOptions (size, juce::Font::bold)); l.setColour (juce::Label::textColourId, dim);
    l.setInterceptsMouseClicks (false, false);
}
}

CompressorEditor::CompressorEditor (CompressorProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      bypassBtn (p.apvts, bypass, "Bypass", grCol),
      tabOn { Toggle (p.apvts, cpEnable, "", compCol), Toggle (p.apvts, mbEnable, "", mbCol), Toggle (p.apvts, trEnable, "", tsCol), Toggle (p.apvts, ckEnable, "", ckCol) },
      kIn (p.apvts, inGain, "INPUT", masterCol), kOut (p.apvts, outGain, "OUTPUT", masterCol), kMix (p.apvts, mix, "MIX", masterCol),
      msBtn (p.apvts, msMode, "Mid / Side", masterCol),
      compHist (p, HistoryDisplay::Comp, compCol), compCurve (p, CurveDisplay::CompCurve, compCol),
      style (p.apvts, cpStyle), detector (p.apvts, cpDetect), busRatioC (p.apvts, busRatio), busAttackC (p.apvts, busAttack), busReleaseC (p.apvts, busRelease),
      kThr (p.apvts, cpThresh, "THRESHOLD", compCol), kRatio (p.apvts, cpRatio, "RATIO", compCol), kKnee (p.apvts, cpKnee, "KNEE", compCol),
      kAtk (p.apvts, cpAttack, "ATTACK", compCol), kRel (p.apvts, cpRelease, "RELEASE", compCol), kMakeup (p.apvts, cpMakeup, "GAIN", compCol),
      kCMix (p.apvts, cpMix, "COMP MIX", compCol), kRange (p.apvts, cpRange, "RANGE", compCol), kLook (p.apvts, cpLookahead, "LOOKAHEAD", compCol),
      kLink (p.apvts, cpLink, "LINK", compCol), kChar (p.apvts, cpChar, "CHARACTER", compCol), kScHp (p.apvts, cpScHp, "SC HIGH-PASS", compCol),
      kScLp (p.apvts, cpScLp, "SC LOW-PASS", compCol), kPeak (p.apvts, opPeak, "PEAK REDUCTION", compCol, true),
      tAutoRel (p.apvts, cpAutoRel, "Auto Release", compCol), tAutoGain (p.apvts, cpAutoGain, "Auto Gain", compCol),
      tScExt (p.apvts, cpScExt, "Ext. Sidechain", compCol), tScListen (p.apvts, cpScListen, "Listen", compCol),
      tLimit (p.apvts, opLimit, "Limit", compCol), tNoise (p.apvts, opNoise, "Noise", compCol),
      bandDisplay (p), bModeC (p.apvts, mb1Mode), phaseC (p.apvts, mbPhase),
      kMbKnee (p.apvts, mbKnee, "KNEE", mbCol), kBThr (p.apvts, mb1Thr, "THRESHOLD", mbCol), kBRatio (p.apvts, mb1Ratio, "RATIO", mbCol),
      kBAtt (p.apvts, mb1Att, "ATTACK", mbCol), kBRel (p.apvts, mb1Rel, "RELEASE", mbCol), kBGain (p.apvts, mb1Gain, "GAIN", mbCol),
      kBRange (p.apvts, mb1Range, "RANGE", mbCol),
      tBSolo (p.apvts, mb1Solo, "Solo", mbCol), tBByp (p.apvts, mb1Byp, "Bypass Band", mbCol), tBSc (p.apvts, mb1Sc, "Ext. Sidechain", mbCol),
      tsHist (p, HistoryDisplay::Trans, tsCol),
      kTsAtk (p.apvts, trAttack, "ATTACK", tsCol, true), kTsSus (p.apvts, trSustain, "SUSTAIN", tsCol, true), kTsSpeed (p.apvts, trSpeed, "SPEED", tsCol), kTsOut (p.apvts, trOut, "OUTPUT", tsCol),
      tTsSc (p.apvts, trScExt, "Ext. Sidechain", tsCol),
      ckHist (p, HistoryDisplay::Clip, ckCol), ckCurve (p, CurveDisplay::ClipCurve, ckCol),
      kCkDrive (p.apvts, ckDrive, "DRIVE", ckCol, true), kCkCeil (p.apvts, ckCeiling, "CEILING", ckCol), kCkKnee (p.apvts, ckKnee, "SOFTNESS", ckCol), kCkMix (p.apvts, ckMix, "CLIP MIX", ckCol),
      ckShapeC (p.apvts, ckShape), ckOsC (p.apvts, ckOS)
{
    setLookAndFeel (&lnf);
    setResizable (true, true);
    setResizeLimits (700, 448, 1800, 1152);
    getConstrainer()->setFixedAspectRatio (1000.0 / 640.0);
    setSize (1000, 640);

    addAndMakeVisible (content);
    auto add = [this] (juce::Component& c) { content.addAndMakeVisible (c); };

    for (auto* b : { &presetPrev, &presetNext, &presetBtn, &saveBtn, &abBtn, &copyBtn, &undoBtn, &redoBtn }) add (*b);
    add (bypassBtn);
    presetBtn.setTooltip ("Browse presets");
    presetPrev.onClick = [this] { stepPreset (-1); };
    presetNext.onClick = [this] { stepPreset (+1); };
    presetBtn.onClick = [this] { showPresetMenu(); };
    saveBtn.onClick = [this] { savePresetDialog(); };
    abBtn.setTooltip ("Switch between two settings to compare"); copyBtn.setTooltip ("Copy the current settings into the other slot");
    abBtn.onClick = [this] { proc.toggleAB(); abBtn.setButtonText (proc.isSlotB() ? "B" : "A"); copyBtn.setButtonText (proc.isSlotB() ? "B>A" : "A>B"); };
    copyBtn.onClick = [this] { proc.copyToOtherSlot(); };
    abBtn.setButtonText (proc.isSlotB() ? "B" : "A"); copyBtn.setButtonText (proc.isSlotB() ? "B>A" : "A>B");   // editor reopened on slot B
    undoBtn.onClick = [this] { proc.undoManager.undo(); };
    redoBtn.onClick = [this] { proc.undoManager.redo(); };

    static const char* tabNames[4] = { "COMPRESSOR", "MULTIBAND", "TRANSIENT", "CLIPPER" };
    for (int i = 0; i < 4; ++i)
    {
        tabBtn[i].setButtonText (tabNames[i]);
        tabBtn[i].setClickingTogglesState (false);
        tabBtn[i].onClick = [this, i] { setTab (i); };
        add (tabBtn[i]); add (tabOn[i]);
        tabOn[i].setButtonText ("");
    }

    for (auto* k : { &kIn, &kOut, &kMix }) add (*k);
    add (msBtn); add (inMeter); add (outMeter);
    inMeter.label = "IN"; outMeter.label = "OUT";
    setupLabel (latencyLabel, "", juce::Justification::centredRight, 11.f); add (latencyLabel);
    setupLabel (scLabel, "", juce::Justification::centredLeft, 11.f); add (scLabel);

    for (juce::Component* c : std::initializer_list<juce::Component*> { &compHist, &compCurve, &needle, &grBar, &style, &detector, &busRatioC, &busAttackC, &busReleaseC,
        &kThr, &kRatio, &kKnee, &kAtk, &kRel, &kMakeup, &kCMix, &kRange, &kLook, &kLink, &kChar, &kScHp, &kScLp, &kPeak,
        &tAutoRel, &tAutoGain, &tScExt, &tScListen, &tLimit, &tNoise, &styleLbl, &detLbl, &busRatioLbl, &busAtkLbl, &busRelLbl, &scGroupLbl,
        &bandDisplay, &bandsC, &bModeC, &kMbKnee, &kBThr, &kBRatio, &kBAtt, &kBRel, &kBGain, &kBRange, &tBSolo, &tBByp, &tBSc, &bandsLbl, &bandTitle, &modeLbl, &phaseC, &phaseLbl,
        &tsHist, &kTsAtk, &kTsSus, &kTsSpeed, &kTsOut, &tTsSc, &ckHist, &ckCurve, &kCkDrive, &kCkCeil, &kCkKnee, &kCkMix, &ckShapeC, &ckOsC, &ckShapeLbl, &ckOsLbl })
        add (*c);
    setupLabel (styleLbl, "STYLE"); setupLabel (detLbl, "DETECTOR"); setupLabel (busRatioLbl, "RATIO"); setupLabel (busAtkLbl, "ATTACK"); setupLabel (busRelLbl, "RELEASE");
    setupLabel (scGroupLbl, "SIDECHAIN"); setupLabel (bandsLbl, "BANDS"); setupLabel (phaseLbl, "PHASE"); setupLabel (modeLbl, "MODE"); setupLabel (ckShapeLbl, "SHAPE"); setupLabel (ckOsLbl, "OVERSAMPLING");
    setupLabel (bandTitle, "BAND 1", juce::Justification::centredLeft, 14.f); bandTitle.setColour (juce::Label::textColourId, mbCol);
    bandDisplay.onSelect = [this] (int b) { selectBand (b); };

    for (int i = 2; i <= 8; ++i) bandsC.addItem (juce::String (i), i);
    bandsC.setTooltip (cmp::getParamHelp (mbBands));
    bandsAtt = std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter (kParamDefs[mbBands].id),
        [this] (float v) { bandsC.setSelectedId ((int) (v + 0.5f), juce::dontSendNotification); });
    bandsAtt->sendInitialUpdate();
    bandsC.onChange = [this] { bandsAtt->setValueAsCompleteGesture ((float) bandsC.getSelectedId()); };

    selectBand (0);
    setTab (0);
    updatePresetLabel();
    startTimerHz (30);
}

CompressorEditor::~CompressorEditor() { stopTimer(); setLookAndFeel (nullptr); }

juce::Colour CompressorEditor::tabColour (int t) const { return t == 0 ? compCol : t == 1 ? mbCol : t == 2 ? tsCol : ckCol; }

void CompressorEditor::paint (juce::Graphics& g) { g.fillAll (bg); }

void CompressorEditor::resized()
{
    content.setBounds (0, 0, 1000, 640);
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / 1000.f));
    layoutAll();
}

void CompressorEditor::layoutRow (juce::Rectangle<int> area, std::vector<juce::Component*> items, int itemW, int gap)
{
    int x = area.getX();
    for (auto* c : items) { c->setBounds (x, area.getY(), itemW, area.getHeight()); x += itemW + gap; }
}

void CompressorEditor::setTab (int t)
{
    tab = t;
    layoutAll();
}

void CompressorEditor::layoutAll()
{
    // header
    presetPrev.setBounds (14, 10, 26, 26); presetBtn.setBounds (44, 10, 250, 26); presetNext.setBounds (298, 10, 26, 26);
    saveBtn.setBounds (330, 10, 52, 26); abBtn.setBounds (394, 10, 34, 26); copyBtn.setBounds (432, 10, 44, 26);
    undoBtn.setBounds (488, 10, 50, 26); redoBtn.setBounds (542, 10, 50, 26);
    bypassBtn.setBounds (900, 10, 86, 26);

    // tabs
    for (int i = 0; i < 4; ++i)
    {
        const int x = 14 + i * 190;
        tabBtn[i].setBounds (x + 26, 50, 156, 30);
        tabOn[i].setBounds (x, 52, 24, 26);
    }

    // main area
    const juce::Rectangle<int> main (44, 90, 912, 450);
    const bool isComp = tab == TabComp, isMb = tab == TabMb, isTs = tab == TabTs;
    const int st = (int) (proc.apvts.getRawParameterValue (kParamDefs[cpStyle].id)->load() + 0.5f);
    const bool opto = st == S_Opto, bus = st == S_Bus;

    auto show = [] (std::initializer_list<juce::Component*> cs, bool v) { for (auto* c : cs) c->setVisible (v); };
    show ({ &compHist, &compCurve, &needle, &grBar, &style, &detector, &busRatioC, &busAttackC, &busReleaseC, &kThr, &kRatio, &kKnee, &kAtk, &kRel, &kMakeup, &kCMix, &kRange, &kLook, &kLink, &kChar, &kScHp, &kScLp, &kPeak,
            &tAutoRel, &tAutoGain, &tScExt, &tScListen, &tLimit, &tNoise, &styleLbl, &detLbl, &busRatioLbl, &busAtkLbl, &busRelLbl, &scGroupLbl }, false);
    show ({ &bandDisplay, &bandsC, &bModeC, &kMbKnee, &kBThr, &kBRatio, &kBAtt, &kBRel, &kBGain, &kBRange, &tBSolo, &tBByp, &tBSc, &bandsLbl, &bandTitle, &modeLbl, &phaseC, &phaseLbl }, false);
    show ({ &tsHist, &kTsAtk, &kTsSus, &kTsSpeed, &kTsOut, &tTsSc }, false);
    show ({ &ckHist, &ckCurve, &kCkDrive, &kCkCeil, &kCkKnee, &kCkMix, &ckShapeC, &ckOsC, &ckShapeLbl, &ckOsLbl }, false);

    const int kw = 96, kh = 104;
    for (int i = 0; i < 4; ++i)
    {
        tabBtn[i].setColour (juce::TextButton::buttonColourId, i == tab ? tabColour (i).withAlpha (0.35f) : panel2);
        tabBtn[i].setToggleState (i == tab, juce::dontSendNotification);
        tabBtn[i].repaint();
    }

    if (isComp)
    {
        show ({ &compHist, &compCurve, &style, &styleLbl, &kMakeup, &kCMix, &kScHp, &kScLp, &tScExt, &tScListen, &scGroupLbl }, true);
        compHist.setBounds (main.getX(), main.getY(), 620, 204);
        compCurve.setBounds (main.getX() + 628, main.getY(), 284, 110);
        grBar.setBounds (main.getX() + 628, main.getY() + 120, 284, 26);
        needle.setBounds (main.getX() + 628, main.getY() + 116, 284, 88);
        grBar.setVisible (! (opto || bus)); needle.setVisible (opto || bus);

        const int y1 = main.getY() + 214, y2 = y1 + kh + 4;
        styleLbl.setBounds (main.getX(), y1, 80, 14); style.setBounds (main.getX(), y1 + 16, 130, 26);
        if (opto)
        {
            show ({ &kPeak, &tLimit, &tNoise }, true);
            kPeak.setBounds (main.getX() + 150, y1 - 6, 130, 124);
            kMakeup.setBounds (main.getX() + 290, y1 - 6, 130, 124);
            tLimit.setBounds (main.getX() + 440, y1 + 12, 100, 32);
            tNoise.setBounds (main.getX() + 440, y1 + 56, 100, 32);
            kCMix.setBounds (main.getX() + 560, y1, kw, kh);
            kChar.setVisible (true); kChar.setBounds (main.getX() + 662, y1, kw, kh);
            kLink.setVisible (true); kLink.setBounds (main.getX() + 764, y1, kw, kh);
        }
        else if (bus)
        {
            show ({ &busRatioC, &busAttackC, &busReleaseC, &busRatioLbl, &busAtkLbl, &busRelLbl }, true);
            kThr.setVisible (true); kThr.setBounds (main.getX() + 150, y1 - 6, 120, 120);
            busRatioLbl.setBounds (main.getX() + 290, y1, 80, 14); busRatioC.setBounds (main.getX() + 290, y1 + 16, 90, 26);
            busAtkLbl.setBounds (main.getX() + 390, y1, 80, 14); busAttackC.setBounds (main.getX() + 390, y1 + 16, 90, 26);
            busRelLbl.setBounds (main.getX() + 490, y1, 80, 14); busReleaseC.setBounds (main.getX() + 490, y1 + 16, 90, 26);
            kMakeup.setBounds (main.getX() + 600, y1, kw, kh);
            kCMix.setBounds (main.getX() + 702, y1, kw, kh);
            kLink.setVisible (true); kLink.setBounds (main.getX() + 804, y1, kw, kh);
            kKnee.setVisible (true); kKnee.setBounds (main.getX() + 290, y1 + 52, 90, 50);  // compact below the selectors
            kKnee.setVisible (false);
        }
        else
        {
            show ({ &kThr, &kRatio, &kKnee, &kAtk, &kRel, &kRange, &kLook, &kLink, &kChar, &detector, &detLbl, &tAutoRel, &tAutoGain }, true);
            layoutRow ({ main.getX() + 140, y1, 780, kh }, { &kThr, &kRatio, &kKnee, &kAtk, &kRel, &kMakeup, &kCMix }, kw, 8);
            tAutoRel.setBounds (main.getX(), y1 + 50, 130, 24); tAutoGain.setBounds (main.getX(), y1 + 78, 130, 24);
            layoutRow ({ main.getX() + 140, y2, 800, kh }, { &kRange, &kLook, &kLink, &kChar }, kw, 8);
            detLbl.setBounds (main.getX(), y2 + 2, 80, 14); detector.setBounds (main.getX(), y2 + 18, 130, 26);
        }
        // sidechain group (all styles share the same cluster, bottom row)
        const int scx = opto ? main.getX() + 150 : (bus ? main.getX() + 150 : main.getX() + 140 + 4 * (kw + 8) + 24);
        const int scy = (opto || bus) ? y2 + 22 : y2;
        scGroupLbl.setBounds (scx, scy - 2, 90, 14);
        kScHp.setBounds (scx, scy + 12, kw, kh - 10); kScLp.setBounds (scx + kw + 6, scy + 12, kw, kh - 10);
        tScExt.setBounds (scx + 2 * kw + 16, scy + 24, 112, 28); tScListen.setBounds (scx + 2 * kw + 16, scy + 58, 112, 28);
        if (opto || bus) { tAutoRel.setVisible (false); tAutoGain.setVisible (false); }
    }
    else if (isMb)
    {
        show ({ &bandDisplay, &bandsC, &bandsLbl, &kMbKnee, &kBThr, &kBRatio, &kBAtt, &kBRel, &kBGain, &kBRange, &tBSolo, &tBByp, &tBSc, &bandTitle, &bModeC, &modeLbl, &phaseC, &phaseLbl }, true);
        bandDisplay.setBounds (main.getX(), main.getY(), 912, 290);
        const int y1 = main.getY() + 300;
        bandTitle.setBounds (main.getX(), y1, 100, 22);
        bandsLbl.setBounds (main.getX() + 700, y1, 60, 14); bandsC.setBounds (main.getX() + 700, y1 + 18, 70, 26);
        phaseLbl.setBounds (main.getX() + 780, y1, 60, 14); phaseC.setBounds (main.getX() + 780, y1 + 18, 100, 26);
        modeLbl.setBounds (main.getX(), y1 + 26, 100, 14); bModeC.setBounds (main.getX(), y1 + 42, 100, 26);
        tBSolo.setBounds (main.getX(), y1 + 76, 100, 24); tBByp.setBounds (main.getX(), y1 + 104, 100, 24); tBSc.setBounds (main.getX(), y1 + 132, 100, 24);
        layoutRow ({ main.getX() + 120, y1, 700, 124 }, { &kBThr, &kBRatio, &kBAtt, &kBRel, &kBGain, &kBRange }, 108, 8);
        kMbKnee.setBounds (main.getX() + 840, y1 + 20, 72, 90);
    }
    else if (isTs)
    {
        show ({ &tsHist, &kTsAtk, &kTsSus, &kTsSpeed, &kTsOut, &tTsSc }, true);
        tsHist.setBounds (main.getX(), main.getY(), 912, 250);
        kTsAtk.setBounds (main.getX() + 80, main.getY() + 262, 190, 180); kTsSus.setBounds (main.getX() + 290, main.getY() + 262, 190, 180);
        kTsSpeed.setBounds (main.getX() + 520, main.getY() + 290, 120, 130); kTsOut.setBounds (main.getX() + 650, main.getY() + 290, 120, 130);
        tTsSc.setBounds (main.getX() + 790, main.getY() + 330, 120, 30);
    }
    else
    {
        show ({ &ckHist, &ckCurve, &kCkDrive, &kCkCeil, &kCkKnee, &kCkMix, &ckShapeC, &ckOsC, &ckShapeLbl, &ckOsLbl }, true);
        ckHist.setBounds (main.getX(), main.getY(), 620, 250);
        ckCurve.setBounds (main.getX() + 628, main.getY(), 284, 250);
        kCkDrive.setBounds (main.getX() + 10, main.getY() + 262, 190, 180);
        kCkCeil.setBounds (main.getX() + 216, main.getY() + 290, 120, 130); kCkKnee.setBounds (main.getX() + 346, main.getY() + 290, 120, 130); kCkMix.setBounds (main.getX() + 476, main.getY() + 290, 120, 130);
        ckShapeLbl.setBounds (main.getX() + 640, main.getY() + 290, 120, 14); ckShapeC.setBounds (main.getX() + 640, main.getY() + 308, 130, 28);
        ckOsLbl.setBounds (main.getX() + 640, main.getY() + 350, 140, 14); ckOsC.setBounds (main.getX() + 640, main.getY() + 368, 130, 28);
    }

    // footer
    kIn.setBounds (44, 548, 100, 86); kMix.setBounds (152, 548, 100, 86); kOut.setBounds (260, 548, 100, 86);
    msBtn.setBounds (380, 570, 110, 28);
    scLabel.setBounds (500, 570, 250, 28);
    latencyLabel.setBounds (760, 570, 196, 28);
    inMeter.setBounds (6, 90, 32, 540); outMeter.setBounds (962, 90, 32, 540);
}

void CompressorEditor::selectBand (int b)
{
    selBand = juce::jlimit (0, 7, b);
    bandDisplay.selected = selBand;
    kBThr.bind (bandParam (selBand, BF_Thr)); kBRatio.bind (bandParam (selBand, BF_Ratio)); kBAtt.bind (bandParam (selBand, BF_Att));
    kBRel.bind (bandParam (selBand, BF_Rel)); kBGain.bind (bandParam (selBand, BF_Gain)); kBRange.bind (bandParam (selBand, BF_Range));
    bModeC.bind (proc.apvts, bandParam (selBand, BF_Mode));
    tBSolo.bind (proc.apvts, bandParam (selBand, BF_Solo)); tBByp.bind (proc.apvts, bandParam (selBand, BF_Byp)); tBSc.bind (proc.apvts, bandParam (selBand, BF_Sc));
    bandTitle.setText ("BAND " + juce::String (selBand + 1), juce::dontSendNotification);
}

void CompressorEditor::timerCallback()
{
    const auto m = proc.takeMeters();
    inMeter.push (m.inPk[0], m.inPk[1]); outMeter.push (m.outPk[0], m.outPk[1]);
    const float inPk = std::max (m.inPk[0], m.inPk[1]), outPk = std::max (m.outPk[0], m.outPk[1]);
    const float grNow = m.compGr;
    if (tab == TabComp)
    {
        compHist.push (inPk, outPk, grNow);
        const float inDb = juce::Decibels::gainToDecibels (inPk, -90.f);
        compCurve.setLive (inDb, inDb - grNow);
        needle.set (grNow); grBar.set (grNow);
    }
    else if (tab == TabMb) bandDisplay.update (m);
    else if (tab == TabTs) tsHist.push (inPk, outPk, m.tsGain);
    else
    {
        ckHist.push (inPk, outPk, m.clipRed);
        const float inDb = juce::Decibels::gainToDecibels (inPk, -90.f);
        ckCurve.setLive (inDb, juce::Decibels::gainToDecibels (outPk, -90.f));
    }
    const int st = (int) (proc.apvts.getRawParameterValue (kParamDefs[cpStyle].id)->load() + 0.5f);
    const int nb = (int) (proc.apvts.getRawParameterValue (kParamDefs[mbBands].id)->load() + 0.5f);
    if (st != lastStyle || nb != lastBands) { lastStyle = st; lastBands = nb; if (selBand >= nb) selectBand (nb - 1); layoutAll(); }
    const int lat = proc.getReportedLatency();
    latencyLabel.setText ("Latency " + juce::String (lat) + " samples (" + juce::String (1000.0 * lat / proc.getSampleRateHz(), 1) + " ms)", juce::dontSendNotification);
    scLabel.setText (proc.isSidechainConnected() ? "Sidechain input active" : "Sidechain input not connected", juce::dontSendNotification);
    updatePresetLabel();
    undoBtn.setEnabled (proc.undoManager.canUndo()); redoBtn.setEnabled (proc.undoManager.canRedo());
}

void CompressorEditor::updatePresetLabel()
{
    const auto t = proc.presets.currentName.isEmpty() ? juce::String ("Init") : proc.presets.currentName;
    if (presetBtn.getButtonText() != t) presetBtn.setButtonText (t);
}

void CompressorEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    int id = 1;
    menu.addItem (id++, "Init (reset all)");
    menu.addSeparator();
    const auto& fac = proc.presets.factory();
    for (auto& cat : proc.presets.categories())
    {
        juce::PopupMenu sub;
        for (size_t i = 0; i < fac.size(); ++i)
            if (fac[i].category == cat) sub.addItem (1000 + (int) i, fac[i].name, true, fac[i].name == proc.presets.currentName);
        menu.addSubMenu (cat, sub);
    }
    const auto& usr = proc.presets.user();
    if (! usr.empty())
    {
        juce::PopupMenu sub, del;
        for (size_t i = 0; i < usr.size(); ++i) { sub.addItem (2000 + (int) i, usr[i].name); del.addItem (3000 + (int) i, usr[i].name); }
        menu.addSeparator(); menu.addSubMenu ("User presets", sub); menu.addSubMenu ("Delete user preset", del);
    }
    menu.addSeparator();
    menu.addItem (4000, "Open preset folder");
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetBtn).withMinimumWidth (presetBtn.getWidth()),
        [this, safe = juce::Component::SafePointer<CompressorEditor> (this)] (int r)
        {
            if (safe == nullptr || r == 0) return;
            auto& pm = proc.presets;
            if (r == 1) pm.applyInit();
            else if (r >= 1000 && r < 2000) pm.apply (pm.factory()[(size_t) (r - 1000)]);
            else if (r >= 2000 && r < 3000) pm.apply (pm.user()[(size_t) (r - 2000)]);
            else if (r >= 3000 && r < 4000) pm.deleteUser (pm.user()[(size_t) (r - 3000)].name);
            else if (r == 4000) { pm.userFolder().createDirectory(); pm.userFolder().revealToUser(); }
            updatePresetLabel();
        });
}

void CompressorEditor::stepPreset (int dir)
{
    auto& pm = proc.presets;
    std::vector<const cmp::Preset*> all;
    for (auto& p : pm.factory()) all.push_back (&p);
    for (auto& p : pm.user()) all.push_back (&p);
    if (all.empty()) return;
    int cur = -1;
    for (size_t i = 0; i < all.size(); ++i) if (all[i]->name == pm.currentName) cur = (int) i;
    const int next = ((cur < 0 ? (dir > 0 ? -1 : 0) : cur) + dir + (int) all.size()) % (int) all.size();
    pm.apply (*all[(size_t) next]);
    updatePresetLabel();
}

void CompressorEditor::savePresetDialog()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name your preset. It is saved in Documents/Compressor/Presets.", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.presets.currentName == "Init" ? juce::String() : proc.presets.currentName, "Name");
    w->addTextEditor ("cat", proc.presets.currentCategory.isEmpty() ? juce::String ("User") : proc.presets.currentCategory, "Category");
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, safe = juce::Component::SafePointer<CompressorEditor> (this)] (int r)
    {
        if (r == 1 && safe != nullptr) proc.presets.saveUser (w->getTextEditorContents ("name"), w->getTextEditorContents ("cat"));
        updatePresetLabel();
    }), true);
}
