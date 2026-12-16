#include "Views.h"

namespace seed::ui
{
namespace
{
juce::Font font(float h, bool bold = false)
{
    return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain));
}
constexpr float kInner = 0.24f; // where branches start, as a fraction of the radius
} // namespace

// ============================================================ GardenView

juce::Point<float> GardenView::dirOf(int i) const
{
    const float a = -juce::MathConstants<float>::halfPi + ((float) i + 0.5f) * juce::MathConstants<float>::twoPi / (float) Garden::kBranches;
    return { std::cos(a), std::sin(a) };
}

juce::Point<float> GardenView::tipOf(int i, float len) const
{
    const float r = radius() * (kInner + (1.0f - kInner) * juce::jlimit(0.0f, 1.0f, len / Garden::kMaxLength));
    return centre() + dirOf(i) * r;
}

int GardenView::nodeAt(juce::Point<float> p) const
{
    const auto& g = proc.getGarden();
    for (int i = 0; i < Garden::kBranches; ++i)
        if (p.getDistanceFrom(tipOf(i, g.branch(i).length)) < 17.0f) return i;
    if (p.getDistanceFrom(centre()) < radius() * 0.17f) return -1;
    return -2;
}

void GardenView::drawBranch(juce::Graphics& g, int i)
{
    const auto& gd = proc.getGarden();
    const float len = gd.branch(i).length;
    const auto c = centre();
    const auto d = dirOf(i);
    const juce::Point<float> perp { -d.y, d.x };
    const auto start = c + d * (radius() * 0.15f);
    const auto tip = tipOf(i, len);
    const float L = tip.getDistanceFrom(start);
    const float curl = ((i % 2) ? 1.0f : -1.0f) * L * 0.22f;
    const auto c1 = start + d * (L * 0.35f) + perp * curl;
    const auto c2 = start + d * (L * 0.7f) - perp * (curl * 0.4f);

    juce::Path stem;
    stem.startNewSubPath(start);
    stem.cubicTo(c1, c2, tip);
    const bool sel = proc.getSelected() == i;
    const auto col = Colours::forGenome(gd.child(i));
    g.setColour(Colours::stem.interpolatedWith(col, 0.25f).withAlpha(sel ? 1.0f : 0.8f));
    g.strokePath(stem, juce::PathStrokeType(sel ? 4.0f : 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // leaves along the stem, more as the branch grows
    auto bez = [&](float t) {
        const float u = 1.0f - t;
        return start * (u * u * u) + c1 * (3 * u * u * t) + c2 * (3 * u * t * t) + tip * (t * t * t);
    };
    const int leaves = 1 + (int) (len * 4.0f);
    for (int k = 0; k < leaves; ++k)
    {
        const float t = 0.25f + 0.6f * (float) k / (float) juce::jmax(1, leaves);
        const auto p = bez(t);
        const auto q = bez(t + 0.02f);
        const float ang = std::atan2(q.y - p.y, q.x - p.x) + ((k % 2) ? 0.9f : -0.9f);
        const float size = 7.0f + 5.0f * len;
        juce::Path leaf;
        leaf.addEllipse(0, -size * 0.22f, size, size * 0.44f);
        g.setColour(Colours::leafDim.interpolatedWith(col, 0.3f).withAlpha(0.85f));
        g.fillPath(leaf, juce::AffineTransform::rotation(ang).translated(p.x, p.y));
    }

    // the pod (the patch at the tip)
    const float r = sel ? 13.0f + pulse * 6.0f : 11.0f;
    if (sel || hover == i)
    {
        g.setColour(col.withAlpha(0.25f));
        g.fillEllipse(juce::Rectangle<float>(r * 3.4f, r * 3.4f).withCentre(tip));
    }
    juce::ColourGradient grad(col.brighter(0.5f), tip.x - r * 0.4f, tip.y - r * 0.5f, col.darker(0.4f), tip.x + r, tip.y + r, true);
    g.setGradientFill(grad);
    g.fillEllipse(juce::Rectangle<float>(r * 2, r * 2).withCentre(tip));
    if (sel)
    {
        g.setColour(Colours::text);
        g.drawEllipse(juce::Rectangle<float>(r * 2 + 6, r * 2 + 6).withCentre(tip), 1.8f);
    }
    if (partner == i)
    {
        juce::Path ring;
        ring.addEllipse(juce::Rectangle<float>(r * 2 + 12, r * 2 + 12).withCentre(tip));
        juce::Path dashed;
        const float dashes[] = { 4.0f, 3.0f };
        juce::PathStrokeType(1.6f).createDashedStroke(dashed, ring, dashes, 2);
        g.setColour(Colours::gold);
        g.fillPath(dashed);
    }
    g.setColour(Colours::bg.withAlpha(0.8f));
    g.setFont(font(10.5f, true));
    g.drawText(juce::String(i + 1), juce::Rectangle<float>(r * 2, r * 2).withCentre(tip), juce::Justification::centred);
}

void GardenView::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto c = centre();
    juce::ColourGradient bgGrad(Colours::soil.brighter(0.12f), c.x, c.y, Colours::bg, c.x + radius() * 1.4f, c.y, true);
    g.setGradientFill(bgGrad);
    g.fillRoundedRectangle(b, 8.0f);
    g.setColour(Colours::panelEdge);
    g.drawRoundedRectangle(b.reduced(0.5f), 8.0f, 1.0f);

    // growth rings
    for (int k = 1; k <= 4; ++k)
    {
        const float r = radius() * (kInner + (1.0f - kInner) * (float) k / 4.0f);
        g.setColour(Colours::panelEdge.withAlpha(k == 4 ? 0.55f : 0.3f));
        g.drawEllipse(juce::Rectangle<float>(r * 2, r * 2).withCentre(c), 1.0f);
    }

    for (int i = 0; i < Garden::kBranches; ++i) drawBranch(g, i);

    // the seed
    const auto& gd = proc.getGarden();
    const float sr = radius() * 0.15f + (proc.getSelected() == -1 ? pulse * 6.0f : 0.0f);
    const auto scol = Colours::forGenome(gd.getSeed());
    g.setColour(scol.withAlpha(0.18f + 0.05f * std::sin(phase)));
    g.fillEllipse(juce::Rectangle<float>(sr * 3.2f, sr * 3.2f).withCentre(c));
    juce::ColourGradient sg(scol.brighter(0.6f), c.x - sr * 0.4f, c.y - sr * 0.6f, scol.darker(0.6f), c.x + sr, c.y + sr, true);
    g.setGradientFill(sg);
    g.fillEllipse(juce::Rectangle<float>(sr * 2, sr * 1.7f).withCentre(c));
    if (proc.getSelected() == -1)
    {
        g.setColour(Colours::text);
        g.drawEllipse(juce::Rectangle<float>(sr * 2 + 8, sr * 1.7f + 8).withCentre(c), 1.8f);
    }
    if (partner == -1)
    {
        g.setColour(Colours::gold);
        g.drawEllipse(juce::Rectangle<float>(sr * 2 + 16, sr * 1.7f + 16).withCentre(c), 1.4f);
    }
    g.setColour(Colours::bg.withAlpha(0.85f));
    g.setFont(font(11.0f, true));
    g.drawText("SEED", juce::Rectangle<float>(sr * 2, 14).withCentre(c.translated(0, -6)), juce::Justification::centred);
    g.setFont(font(10.0f));
    g.drawText("gen " + juce::String(gd.getGeneration()), juce::Rectangle<float>(sr * 2, 14).withCentre(c.translated(0, 7)),
               juce::Justification::centred);

    // hint
    g.setColour(Colours::textDim);
    g.setFont(font(11.5f));
    g.drawText("Click a pod to hear it,  drag it to grow,  double-click to plant,  shift-click to pick a crossbreed partner",
               b.reduced(12, 8).removeFromTop(16), juce::Justification::centredLeft);
}

void GardenView::mouseMove(const juce::MouseEvent& e)
{
    const int h = nodeAt(e.position);
    if (h != hover)
    {
        hover = h;
        if (h == -1) setTooltip("The seed: the parent of all 8 branches. Click to hear it.");
        else if (h >= 0)
            setTooltip("Branch " + juce::String(h + 1) + ": click to hear, drag in or out to change how far it grows from the seed, "
                       "double-click to plant it as the next seed.");
        else setTooltip({});
        setMouseCursor(h >= 0 ? juce::MouseCursor::DraggingHandCursor : h == -1 ? juce::MouseCursor::PointingHandCursor
                                                                             : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void GardenView::mouseDown(const juce::MouseEvent& e)
{
    const int h = nodeAt(e.position);
    dragMoved = false;
    dragBranch = -2;
    if (h == -2) return;
    if (e.mods.isShiftDown())
    {
        partner = partner == h ? -2 : h;
        repaint();
        if (auto* p = getParentComponent()) p->repaint();
        return;
    }
    dragBranch = h;
}

void GardenView::mouseDrag(const juce::MouseEvent& e)
{
    if (dragBranch < 0 || e.getDistanceFromDragStart() < 3) return;
    dragMoved = true;
    const auto d = dirOf(dragBranch);
    const auto v = e.position - centre();
    const float proj = (v.x * d.x + v.y * d.y) / radius();
    const float len = (proj - kInner) / (1.0f - kInner) * Garden::kMaxLength;
    if (proc.getSelected() != dragBranch) proc.selectNode(dragBranch, false);
    proc.setBranchLength(dragBranch, len);
}

void GardenView::mouseUp(const juce::MouseEvent&)
{
    if (dragBranch == -2) return;
    proc.selectNode(dragBranch, proc.auditionOnClick);
    dragBranch = -2;
}

void GardenView::mouseDoubleClick(const juce::MouseEvent& e)
{
    const int h = nodeAt(e.position);
    if (h >= 0)
    {
        proc.plantNode(h);
        partner = -2;
        proc.previewNode();
    }
}

// ============================================================ DnaView

juce::Rectangle<float> DnaView::barArea() const
{
    return getLocalBounds().toFloat().reduced(10, 0).withTrimmedTop(30).withTrimmedBottom(26);
}

juce::Rectangle<float> DnaView::barRect(int gene) const
{
    const auto a = barArea();
    const float gap = 8.0f;
    const float w = (a.getWidth() - gap * (kNumGroups - 1)) / (float) NumGenes;
    const int grp = (int) geneInfo(gene).group;
    return { a.getX() + w * (float) gene + gap * (float) grp, a.getY(), w, a.getHeight() };
}

juce::Rectangle<float> DnaView::groupHeader(int group) const
{
    int first = -1, last = -1;
    for (int i = 0; i < NumGenes; ++i)
        if ((int) geneInfo(i).group == group) { if (first < 0) first = i; last = i; }
    const auto a = barRect(first), b = barRect(last);
    return { a.getX(), 6.0f, b.getRight() - a.getX(), 20.0f };
}

int DnaView::geneAt(float x) const
{
    for (int i = 0; i < NumGenes; ++i)
    {
        const auto r = barRect(i);
        if (x >= r.getX() - 1 && x < r.getRight() + 1) return i;
    }
    return -1;
}

void DnaView::setFromY(int gene, float y)
{
    if (gene < 0 || proc.getGarden().isGeneLocked(gene)) return;
    const auto r = barRect(gene);
    proc.setGene(gene, 1.0f - (y - r.getY()) / r.getHeight());
}

void DnaView::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour(Colours::panel);
    g.fillRoundedRectangle(b, 8.0f);
    g.setColour(Colours::panelEdge);
    g.drawRoundedRectangle(b.reduced(0.5f), 8.0f, 1.0f);

    const auto cur = proc.currentGenome();
    const auto seedG = proc.getGarden().getSeed();
    const auto& gd = proc.getGarden();

    for (int grp = 0; grp < kNumGroups; ++grp)
    {
        const auto h = groupHeader(grp);
        const bool locked = gd.isLocked((Group) grp);
        const auto col = Colours::group((Group) grp);
        g.setColour(locked ? col.withAlpha(0.22f) : juce::Colours::transparentBlack);
        g.fillRoundedRectangle(h, 4.0f);
        g.setColour(locked ? col : col.withAlpha(0.85f));
        g.setFont(font(11.0f, true));
        const juce::String label = juce::String(groupName((Group) grp)).toUpperCase();
        g.drawText(label, h.reduced(2, 0), juce::Justification::centred, true);
        if (locked)
        {
            // small padlock
            auto lk = juce::Rectangle<float>(8, 7).withCentre({ h.getRight() - 7, h.getCentreY() + 2 });
            g.fillRoundedRectangle(lk, 1.5f);
            juce::Path shackle;
            shackle.addCentredArc(lk.getCentreX(), lk.getY(), 2.6f, 3.0f, 0, -juce::MathConstants<float>::halfPi,
                                  juce::MathConstants<float>::halfPi, true);
            g.strokePath(shackle, juce::PathStrokeType(1.3f));
        }
    }

    for (int i = 0; i < NumGenes; ++i)
    {
        const auto r = barRect(i).reduced(1.0f, 0);
        const auto& gi = geneInfo(i);
        const bool locked = gd.isGeneLocked(i);
        const auto col = Colours::group(gi.group).withAlpha(locked ? 0.35f : (hoverGene == i ? 1.0f : 0.8f));
        g.setColour(Colours::bg);
        g.fillRoundedRectangle(r, 2.0f);
        const float v = cur[(size_t) i];
        juce::Rectangle<float> fill;
        if (gi.bipolar)
        {
            const float mid = r.getCentreY();
            const float y = r.getBottom() - v * r.getHeight();
            fill = juce::Rectangle<float>(r.getX(), juce::jmin(mid, y), r.getWidth(), std::fabs(mid - y) + 1.0f);
            g.setColour(Colours::panelEdge);
            g.drawHorizontalLine((int) mid, r.getX(), r.getRight());
        }
        else
            fill = r.withTop(r.getBottom() - v * r.getHeight());
        g.setColour(col);
        g.fillRoundedRectangle(fill, 2.0f);
        // seed value tick
        const float sy = r.getBottom() - seedG[(size_t) i] * r.getHeight();
        g.setColour(Colours::text.withAlpha(0.85f));
        g.fillRect(r.getX() - 1.0f, sy - 0.75f, r.getWidth() + 2.0f, 1.5f);
    }

    // readout
    auto foot = getLocalBounds().toFloat().reduced(12, 4).removeFromBottom(20);
    g.setFont(font(12.0f));
    if (hoverGene >= 0)
    {
        const bool tonal = proc.isTonal();
        g.setColour(Colours::group(geneInfo(hoverGene).group));
        g.drawText(geneInfo(hoverGene).name, foot, juce::Justification::centredLeft);
        g.setColour(Colours::text);
        g.drawText(juce::String(geneText(hoverGene, cur[(size_t) hoverGene], tonal)) + "   (seed " +
                       juce::String(geneText(hoverGene, seedG[(size_t) hoverGene], tonal)) + ")",
                   foot, juce::Justification::centredRight);
    }
    else
    {
        g.setColour(Colours::textDim);
        g.drawText("DNA: drag a bar to edit, double-click to reset, click a group name to lock it", foot,
                   juce::Justification::centredLeft);
    }
}

void DnaView::mouseMove(const juce::MouseEvent& e)
{
    const int gidx = barArea().expanded(0, 4).contains(e.position) ? geneAt(e.position.x) : -1;
    if (gidx != hoverGene) { hoverGene = gidx; repaint(); }
}

void DnaView::mouseDown(const juce::MouseEvent& e)
{
    for (int grp = 0; grp < kNumGroups; ++grp)
        if (groupHeader(grp).contains(e.position))
        {
            proc.setLocked((Group) grp, !proc.getGarden().isLocked((Group) grp));
            repaint();
            lastPainted = -1;
            return;
        }
    lastPainted = geneAt(e.position.x);
    if (barArea().expanded(0, 4).contains(e.position)) setFromY(lastPainted, e.position.y);
    else lastPainted = -1;
    repaint();
}

void DnaView::mouseDrag(const juce::MouseEvent& e)
{
    if (lastPainted < 0) return;
    const int gidx = geneAt(e.position.x);
    if (gidx >= 0) { lastPainted = gidx; hoverGene = gidx; }
    setFromY(lastPainted, e.position.y);
    repaint();
}

void DnaView::mouseDoubleClick(const juce::MouseEvent& e)
{
    const int gidx = geneAt(e.position.x);
    if (gidx >= 0 && barArea().contains(e.position) && !proc.getGarden().isGeneLocked(gidx))
        proc.setGene(gidx, proc.getGarden().getSeed()[(size_t) gidx]);
    repaint();
}

// ============================================================ MatchPanel

MatchPanel::MatchPanel(SeedSynthProcessor& p) : proc(p)
{
    addAndMakeVisible(loadButton);
    addAndMakeVisible(matchButton);
    loadButton.setTooltip("Pick a short recording (WAV, AIFF, FLAC, OGG). You can also drag a file from Live's browser onto the plug-in.");
    matchButton.setTooltip("Grow a patch that sounds like the recording. Locked groups stay as they are.");
    loadButton.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser>("Choose a sound to match", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                             [this](const juce::FileChooser& fc) {
                                 const auto f = fc.getResult();
                                 if (f.existsAsFile()) loadFile(f);
                             });
    };
    matchButton.onClick = [this] {
        if (proc.isMatching()) proc.stopMatch();
        else proc.startMatch();
        refresh();
    };
    refresh();
}

void MatchPanel::loadFile(const juce::File& f)
{
    error.clear();
    if (!proc.loadMatchTarget(f, error)) {}
    refresh();
}

void MatchPanel::refresh()
{
    matchButton.setEnabled(proc.hasMatchTarget());
    matchButton.setButtonText(proc.isMatching() ? "Stop" : "Match");
    loadButton.setEnabled(!proc.isMatching());
    repaint();
}

void MatchPanel::resized()
{
    auto r = getLocalBounds().reduced(12, 10);
    r.removeFromTop(22);
    auto row = r.removeFromBottom(30);
    loadButton.setBounds(row.removeFromLeft(120));
    row.removeFromLeft(8);
    matchButton.setBounds(row.removeFromLeft(90));
    r.removeFromBottom(8);
    dropArea = r;
}

void MatchPanel::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour(Colours::panel);
    g.fillRoundedRectangle(b, 8.0f);
    g.setColour(Colours::panelEdge);
    g.drawRoundedRectangle(b.reduced(0.5f), 8.0f, 1.0f);

    auto head = getLocalBounds().reduced(12, 8).removeFromTop(18).toFloat();
    g.setColour(Colours::gold);
    g.setFont(font(12.0f, true));
    g.drawText("SOUND MATCH", head, juce::Justification::centredLeft);
    g.setColour(Colours::textDim);
    g.setFont(font(11.0f));
    if (proc.isMatching())
        g.drawText("growing... " + juce::String((int) std::lround(proc.getMatchPercent())) + "% alike", head, juce::Justification::centredRight);
    else if (proc.getLastMatchPercent() >= 0)
        g.drawText("last match " + juce::String((int) std::lround(proc.getLastMatchPercent())) + "% alike", head,
                   juce::Justification::centredRight);

    auto da = dropArea.toFloat();
    g.setColour(dragHover ? Colours::leaf.withAlpha(0.15f) : Colours::bg);
    g.fillRoundedRectangle(da, 6.0f);
    juce::Path border;
    border.addRoundedRectangle(da.reduced(0.5f), 6.0f);
    juce::Path dashed;
    const float dashes[] = { 5.0f, 4.0f };
    juce::PathStrokeType(1.0f).createDashedStroke(dashed, border, dashes, 2);
    g.setColour(dragHover ? Colours::leaf : Colours::panelEdge.brighter(0.2f));
    g.fillPath(dashed);

    const auto& audio = proc.getMatchTargetAudio();
    if (audio.empty())
    {
        g.setColour(error.isNotEmpty() ? Colours::gold : Colours::textDim);
        g.setFont(font(12.0f));
        g.drawFittedText(error.isNotEmpty() ? error : "Drop a short sound here (a note, a hit, a texture),\nthen press Match to grow a patch that sounds like it.",
                         dropArea.reduced(10), juce::Justification::centred, 3);
        return;
    }
    // waveform
    auto wave = da.reduced(8, 18);
    const int cols = (int) wave.getWidth();
    g.setColour(Colours::leaf.withAlpha(0.75f));
    for (int x = 0; x < cols; ++x)
    {
        const size_t a = (size_t) x * audio.size() / (size_t) cols, e = juce::jmax(a + 1, (size_t) (x + 1) * audio.size() / (size_t) cols);
        float pk = 0;
        for (size_t i = a; i < e && i < audio.size(); ++i) pk = juce::jmax(pk, std::fabs(audio[i]));
        const float h = pk * wave.getHeight() * 0.5f;
        g.fillRect(wave.getX() + (float) x, wave.getCentreY() - h, 1.0f, juce::jmax(1.0f, h * 2));
    }
    if (proc.isMatching())
    {
        const float pr = proc.getMatchProgress();
        g.setColour(Colours::gold.withAlpha(0.18f));
        g.fillRect(wave.withWidth(wave.getWidth() * pr));
        g.setColour(Colours::gold);
        g.fillRect(wave.getX() + wave.getWidth() * pr - 1, wave.getY(), 2.0f, wave.getHeight());
    }
    g.setColour(Colours::text);
    g.setFont(font(11.0f));
    g.drawText(proc.getMatchTargetInfo(), da.reduced(8, 2).removeFromBottom(16), juce::Justification::centredLeft, true);
    if (error.isNotEmpty())
    {
        g.setColour(Colours::gold);
        g.drawText(error, da.reduced(8, 2).removeFromTop(16), juce::Justification::centredLeft, true);
    }
}
} // namespace seed::ui
