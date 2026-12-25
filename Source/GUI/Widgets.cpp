#include "Widgets.h"
namespace ui
{
juce::Font font (float s, bool bold) { return juce::Font (juce::FontOptions (s, bold ? juce::Font::bold : juce::Font::plain)); }
void drawText (juce::Graphics& g, const juce::String& t, juce::Rectangle<int> r, float s, juce::Colour c, juce::Justification j, bool b) { g.setColour (c); g.setFont (font (s, b)); g.drawFittedText (t, r, j, 1, 0.75f); }

Look::Look()
{
    using namespace col; setColour (juce::PopupMenu::backgroundColourId, panel); setColour (juce::PopupMenu::textColourId, steelHi); setColour (juce::PopupMenu::highlightedBackgroundColourId, red); setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::ComboBox::textColourId, steelHi); setColour (juce::Label::textColourId, steelHi); setColour (juce::TextEditor::backgroundColourId, ink); setColour (juce::TextEditor::textColourId, steelHi); setColour (juce::TextEditor::outlineColourId, line); setColour (juce::TextEditor::focusedOutlineColourId, copper); setColour (juce::TextEditor::highlightColourId, red);
    setColour (juce::ListBox::backgroundColourId, ink); setColour (juce::ScrollBar::thumbColourId, dim); setColour (juce::TooltipWindow::backgroundColourId, ink); setColour (juce::TooltipWindow::textColourId, steelHi); setColour (juce::TooltipWindow::outlineColourId, copper); setColour (juce::BubbleComponent::backgroundColourId, ink); setColour (juce::BubbleComponent::outlineColourId, copper);
    setColour (juce::ResizableWindow::backgroundColourId, bg); setColour (juce::DocumentWindow::textColourId, steelHi); setColour (juce::CaretComponent::caretColourId, copperHi);
}
void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const float d = (float) juce::jmin (w, h) - 4, r = d / 2, cx = (float) x + (float) w / 2, cy = (float) y + (float) h / 2, a = a0 + pos * (a1 - a0);
    juce::Path tr; tr.addCentredArc (cx, cy, r, r, 0, a0, a1, true); g.setColour (col::ink); g.strokePath (tr, juce::PathStrokeType (3.5f));
    const bool bip = s.getMinimum() < 0 && s.getMaximum() > 0; const float from = bip ? a0 + (float) s.valueToProportionOfLength (0) * (a1 - a0) : a0;
    juce::Path v; v.addCentredArc (cx, cy, r, r, 0, juce::jmin (from, a), juce::jmax (from, a), true); g.setColour (s.isMouseOverOrDragging() ? col::copperHi : col::copper); g.strokePath (v, juce::PathStrokeType (3.0f));
    const float k = r - 5; juce::ColourGradient body (juce::Colour (0xff5d636a), cx - k * 0.6f, cy - k, juce::Colour (0xff26292d), cx + k * 0.5f, cy + k, false); g.setGradientFill (body); g.fillEllipse (cx - k, cy - k, 2 * k, 2 * k);
    // brushed cap: a conical sheen from thin radial strokes
    const float c = k * 0.78f; g.setGradientFill (juce::ColourGradient (juce::Colour (0xff43484e), cx - c, cy - c, juce::Colour (0xff30343a), cx + c, cy + c, false)); g.fillEllipse (cx - c, cy - c, 2 * c, 2 * c);
    for (int i = 0; i < 40; ++i) { const float t = (float) i * juce::MathConstants<float>::twoPi / 40, sh = std::pow (std::abs (std::cos (t - 0.8f)), 6.0f); g.setColour (juce::Colours::white.withAlpha (0.02f + 0.09f * sh)); g.drawLine (cx, cy, cx + std::sin (t) * c, cy - std::cos (t) * c, 0.8f); }
    g.setColour (col::ink); g.drawEllipse (cx - k, cy - k, 2 * k, 2 * k, 1.0f);
    juce::Path n; n.addRoundedRectangle (-1.4f, -k + 1.5f, 2.8f, k * 0.52f, 1.2f); g.setColour (col::steelHi); g.fillPath (n, juce::AffineTransform::rotation (a).translated (cx, cy));
}
void Look::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    juce::Rectangle<float> t ((float) x, (float) y + (float) h / 2 - 3, (float) w, 6); g.setColour (col::ink); g.fillRoundedRectangle (t, 3);
    const float zero = s.getMinimum() < 0 ? (float) x + (float) (s.valueToProportionOfLength (0) * w) : (float) x; g.setColour (col::copper); g.fillRoundedRectangle (juce::jmin (zero, pos), t.getY(), std::abs (pos - zero), 6, 3); g.setColour (col::steelHi); g.fillRoundedRectangle (pos - 3, t.getY() - 4, 6, 14, 2);
}
void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f); const bool on = b.getToggleState(); g.setGradientFill (juce::ColourGradient (on ? col::red.brighter (0.15f) : juce::Colour (0xff3a3f45).brighter (over ? 0.12f : 0), 0, 0, on ? col::red.darker (0.3f) : juce::Colour (0xff282c30), 0, r.getHeight(), false));
    g.fillRoundedRectangle (r, 3); g.setColour (down ? col::copper : on ? col::redHi : col::line); g.drawRoundedRectangle (r, 3, 1);
}
void Look::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) { ui::drawText (g, b.getButtonText(), b.getLocalBounds().reduced (4, 0), 12.5f, b.isEnabled() ? (b.getToggleState() ? juce::Colours::white : col::steelHi) : col::dim.withAlpha (0.5f), juce::Justification::centred, true); }
void Look::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b)
{
    juce::Rectangle<float> r (0.5f, 0.5f, (float) w - 1, (float) h - 1); g.setColour (col::ink); g.fillRoundedRectangle (r, 3); g.setColour (b.isMouseOver (true) ? col::copper : col::line); g.drawRoundedRectangle (r, 3, 1);
    juce::Path a; const float cx = (float) w - 10, cy = (float) h / 2; a.addTriangle (cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 3); g.setColour (col::copper); g.fillPath (a);
}
void Look::positionComboBoxText (juce::ComboBox& b, juce::Label& l) { l.setBounds (4, 0, b.getWidth() - 20, b.getHeight()); l.setFont (getComboBoxFont (b)); l.setMinimumHorizontalScale (0.7f); }
void Look::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    const float h = 18, w = 34; juce::Rectangle<float> r (((float) b.getWidth() - w) / 2, ((float) b.getHeight() - h) / 2, w, h); const bool on = b.getToggleState(); g.setColour (on ? col::red : col::ink); g.fillRoundedRectangle (r, h / 2); g.setColour (over ? col::copper : col::line); g.drawRoundedRectangle (r, h / 2, 1);
    g.setColour (on ? col::steelHi : col::dim); g.fillEllipse (on ? r.getRight() - h + 3 : r.getX() + 3, r.getY() + 3, h - 6, h - 6);
}
// ------------------------------------------------------------------------------------------------------------------
Control::Control (WaterphoneProcessor& o, int i, juce::String l) : index (i), p (o), label (l.isEmpty() ? juce::String (o.param (i).def.name) : l)
{
    auto& q = p.param (i); setTooltip (juce::String (q.def.name) + "  (right-click: MIDI learn, lock, reset)");
    if (q.def.kind == wp::Kind::C)
    {
        box = std::make_unique<juce::ComboBox>(); int k = 1; for (auto& c : q.def.choices) box->addItem (c, k++); ca = std::make_unique<juce::ComboBoxParameterAttachment> (q, *box); addAndMakeVisible (*box); box->addMouseListener (this, true); box->setTitle (label);
    }
    else if (q.def.kind == wp::Kind::B) { button = std::make_unique<juce::ToggleButton>(); ba = std::make_unique<juce::ButtonParameterAttachment> (q, *button); addAndMakeVisible (*button); button->addMouseListener (this, false); button->setTitle (label); }
    else
    {
        slider = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox); sa = std::make_unique<juce::SliderParameterAttachment> (q, *slider); slider->setDoubleClickReturnValue (true, q.def.def); slider->setTitle (label);
        slider->onValueChange = [this] { repaint(); }; slider->onDragStart = [this] { p.presets->pushUndo(); }; addAndMakeVisible (*slider); slider->addMouseListener (this, false); slider->setPopupMenuEnabled (false);
    }
}
Control::~Control() { sa = nullptr; ca = nullptr; ba = nullptr; }
void Control::resized()
{
    auto r = getLocalBounds(); if (slider) { r.removeFromBottom (27); slider->setBounds (r.withSizeKeepingCentre (juce::jmin (r.getWidth(), maxKnob), juce::jmin (r.getHeight(), maxKnob))); }
    else { r.removeFromBottom (14); if (box) box->setBounds (r.withSizeKeepingCentre (juce::jmin (r.getWidth() - 4, 170), 24)); else button->setBounds (r.withSizeKeepingCentre (50, 24)); }
}
void Control::paint (juce::Graphics& g)
{
    auto r = getLocalBounds(); auto t = r.removeFromBottom (14); drawText (g, label, t, 11.5f, p.locks[index] ? col::redHi : col::steel, juce::Justification::centred);
    if (slider) drawText (g, p.param (index).getText (p.param (index).getValue(), 0), r.removeFromBottom (13), 11.5f, col::copperHi, juce::Justification::centred);
    if (p.learnTarget.load() == index) { g.setColour (col::redHi); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1), 4, 1.5f); }
}
void Control::mouseDown (const juce::MouseEvent& e) { if (e.mods.isPopupMenu()) showMenu (p, index, this); }
void Control::showMenu (WaterphoneProcessor& p, int i, juce::Component* c)
{
    juce::PopupMenu m; const int cc = p.ccFor (i); m.addSectionHeader (juce::String (p.param (i).def.name) + (cc >= 0 ? "  -  CC " + juce::String (cc) : juce::String()));
    m.addItem (1, p.learnTarget.load() == i ? "Cancel MIDI Learn" : "MIDI Learn"); m.addItem (2, "Forget MIDI CC", cc >= 0); m.addSeparator(); m.addItem (3, "Lock (randomizer and presets leave it alone)", true, p.locks[i]); m.addItem (4, "Reset to Default");
    juce::Component::SafePointer<juce::Component> safe (c); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (c), [&p, i, cc, safe] (int r) { if (safe == nullptr) return; if (r == 1) p.learnTarget = p.learnTarget.load() == i ? -1 : i; else if (r == 2) p.ccMap[(size_t) cc] = -1; else if (r == 3) p.locks[i] = ! p.locks[i]; else if (r == 4) { p.presets->pushUndo(); p.set (i, p.param (i).def.def); } safe->repaint(); });
}
// ------------------------------------------------------------------------------------------------------------------
Panel::Panel (WaterphoneProcessor& p, juce::String t, std::vector<int> ps, int c, juce::StringArray l) : title (std::move (t)), columns (c) { for (size_t i = 0; i < ps.size(); ++i) { items.push_back (std::make_unique<Control> (p, ps[i], (int) i < l.size() ? l[(int) i] : juce::String())); addAndMakeVisible (*items.back()); } }
void Panel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1); g.setGradientFill (juce::ColourGradient (col::panelHi, 0, 0, col::panel, 0, r.getHeight(), false)); g.fillRoundedRectangle (r, 5); g.setColour (col::line); g.drawRoundedRectangle (r, 5, 1);
    drawText (g, title.toUpperCase(), getLocalBounds().reduced (12, 0).removeFromTop (25), 12.5f, col::copperHi, juce::Justification::centredLeft, true);
}
void Panel::resized()
{
    auto r = getLocalBounds().reduced (5); r.removeFromTop (20); const int n = (int) items.size(), rows = juce::jmax (1, (n + columns - 1) / columns); const float h = (float) r.getHeight() / (float) rows;
    std::vector<float> w ((size_t) columns, 0.0f); float sum = 0;       // a column is as wide as its widest kind of control, so rows stay aligned
    for (int i = 0; i < n; ++i) w[(size_t) (i % columns)] = juce::jmax (w[(size_t) (i % columns)], items[(size_t) i]->weight());
    for (float v : w) sum += v;
    const int knob = juce::jmin (82, juce::roundToInt ((float) r.getWidth() / sum) - 4);      // same knob size across the panel
    for (int i = 0; i < n; ++i)
    {
        items[(size_t) i]->maxKnob = knob; float x = (float) r.getX(); for (int c = 0; c < i % columns; ++c) x += w[(size_t) c] / sum * (float) r.getWidth();
        const float cw = w[(size_t) (i % columns)] / sum * (float) r.getWidth();
        items[(size_t) i]->setBounds (juce::Rectangle<float> (x, (float) r.getY() + h * (float) (i / columns), cw, h).withSizeKeepingCentre (cw - 2, juce::jmin (h - 2, 118.0f)).toNearestInt());
    }
}
// ------------------------------------------------------------------------------------------------------------------
constexpr int kNameW = 92;
LaneGrid::LaneGrid (WaterphoneProcessor& o, std::vector<Lane> l, int c, std::function<int()> h, std::function<int()> e) : p (o), lanes (std::move (l)), cols (c), head (std::move (h)), enabled (std::move (e)) { seen.resize (lanes.size() * (size_t) cols, -99); startTimerHz (24); }
juce::Rectangle<float> LaneGrid::cell (int r, int c) const { const float w = (float) (getWidth() - kNameW - 6) / (float) cols, h = (float) (getHeight() - 24) / (float) lanes.size(); return { (float) kNameW + w * (float) c, 20 + h * (float) r, w, h }; }
bool LaneGrid::hit (juce::Point<float> q, int& r, int& c) const { const auto a = cell (0, 0); c = (int) std::floor ((q.x - a.getX()) / a.getWidth()); r = (int) std::floor ((q.y - a.getY()) / a.getHeight()); return c >= 0 && c < cols && r >= 0 && r < (int) lanes.size(); }
void LaneGrid::timerCallback() { bool ch = false; for (size_t r = 0; r < lanes.size(); ++r) for (int c = 0; c < cols; ++c) { const float v = p.param (lanes[r].param (c)).real(); auto& s = seen[r * (size_t) cols + (size_t) c]; if (v != s) { s = v; ch = true; } } const int h = (head ? head() : -1) + 100 * (enabled ? enabled() : 0); if (h != lastHead) { lastHead = h; ch = true; } if (ch) repaint(); }
void LaneGrid::paint (juce::Graphics& g)
{
    g.setColour (col::panel); g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (1), 5); g.setColour (col::line); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1), 5, 1);
    const int on = enabled ? enabled() : cols, hd = head ? head() : -1;
    for (int c = 0; c < cols; ++c) { const auto q = cell (0, c); drawText (g, juce::String (c + 1), { (int) q.getX(), 3, (int) q.getWidth(), 16 }, 11.5f, c == hd ? col::copperHi : col::dim, juce::Justification::centred, c == hd); }
    if (hover.isNotEmpty()) drawText (g, hover, { 8, 3, kNameW - 10, 16 }, 11.5f, col::copperHi, juce::Justification::centredLeft, true);
    for (int r = 0; r < (int) lanes.size(); ++r)
    {
        const auto q0 = cell (r, 0); drawText (g, lanes[(size_t) r].name, { 8, (int) q0.getY(), kNameW - 14, (int) q0.getHeight() }, 11.5f, col::steel, juce::Justification::centredLeft);
        for (int c = 0; c < cols; ++c)
        {
            const auto q = cell (r, c).reduced (1.5f); const auto& pr = p.param (lanes[(size_t) r].param (c)); const float n = pr.getValue(); const float dim = c < on ? 1.0f : 0.3f;
            g.setColour (c == hd ? juce::Colour (0xff34302d) : c % 4 == 0 && cols == 16 ? juce::Colour (0xff181a1d) : col::ink); g.fillRect (q);
            if (pr.def.kind == wp::Kind::B) { if (n > 0.5f) { g.setColour ((c == hd ? col::redHi : col::red).withMultipliedAlpha (dim)); g.fillRoundedRectangle (q.reduced (2), 2); } continue; }
            const float z = pr.def.min < 0 ? 0.5f : 0.0f, y0 = q.getBottom() - z * q.getHeight(), y1 = q.getBottom() - n * q.getHeight(); g.setColour ((c == hd ? col::copperHi : col::copper).withMultipliedAlpha (0.8f * dim)); g.fillRect (q.getX() + 2, juce::jmin (y0, y1), q.getWidth() - 4, juce::jmax (1.5f, std::abs (y1 - y0)));
            if (pr.def.kind == wp::Kind::I && q.getHeight() > 13) drawText (g, juce::String ((int) pr.real()), q.toNearestInt(), 11, col::steelHi.withAlpha (dim), juce::Justification::centred);
        }
    }
}
void LaneGrid::mouseMove (const juce::MouseEvent& e) { int r, c; const auto old = hover; if (hit (e.position, r, c)) { const auto& q = p.param (lanes[(size_t) r].param (c)); hover = juce::String (c + 1) + ": " + q.getText (q.getValue(), 0); setMouseCursor (juce::MouseCursor::UpDownResizeCursor); } else { hover = {}; setMouseCursor (juce::MouseCursor::NormalCursor); } if (hover != old) repaint(); }
void LaneGrid::mouseDown (const juce::MouseEvent& e) { int r, c; row = -1; if (! hit (e.position, r, c)) return; if (e.mods.isPopupMenu()) { Control::showMenu (p, lanes[(size_t) r].param (c), this); return; } p.presets->pushUndo(); row = r; edit (e, true); }
void LaneGrid::mouseDrag (const juce::MouseEvent& e) { if (row >= 0) edit (e, false); }
void LaneGrid::mouseUp (const juce::MouseEvent&) { for (int i : touched) p.param (i).endChangeGesture(); touched.clear(); row = -1; }
void LaneGrid::edit (const juce::MouseEvent& e, bool first)
{
    const auto a = cell (row, 0); const int c = juce::jlimit (0, cols - 1, (int) std::floor ((e.position.x - a.getX()) / a.getWidth())); auto& q = p.param (lanes[(size_t) row].param (c));
    if (std::find (touched.begin(), touched.end(), q.index) == touched.end()) { q.beginChangeGesture(); touched.push_back (q.index); }
    if (q.def.kind == wp::Kind::B) { if (first) paintOn = q.real() < 0.5f; q.setValueNotifyingHost (paintOn ? 1.0f : 0.0f); }
    else { float n = juce::jlimit (0.0f, 1.0f, (a.getBottom() - 1.5f - e.position.y) / (a.getHeight() - 3)); if (q.def.min < 0 && std::abs (n - 0.5f) < 0.04f) n = 0.5f; if (e.mods.isAltDown()) n = q.def.toNorm (q.def.def); q.setValueNotifyingHost (q.def.toNorm (q.def.fromNorm (n))); }
    hover = juce::String (c + 1) + ": " + q.getText (q.getValue(), 0); repaint();
}
}
