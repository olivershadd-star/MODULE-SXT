#pragma once
// Repris de MODULAR (ANKS Labs) : l'editeur de dessin des 8 macros. GPL-3.0-or-later.
// Editeur du dessin uniquement : aucune modification des gestes REC ni des destinations.
class DrawGrid final : public juce::Component {
public:
    using Drawing = anks::performance::Drawing;
    explicit DrawGrid(MS2Processor& p) : processor(p) { setComponentID("macro_draw_grid"); }
    int macro = 0, tool = 0, divisions = 16, brush = 0;
    bool snap = false;
    void sync() {
        if (!dragging)
            history[size_t(macro)].bind(processor.macroInfo(macro).settings.drawing);
        repaint();
    }
    const Drawing& drawing() const { return history[size_t(macro)].current; }
    void select(int index) {
        macro = juce::jlimit(0, 7, index);
        selected.fill(false);
        sync();
        tool = drawing().nodeCount > 1 ? 2 : drawing().detailed ? 1 : 0;
    }
    template <class F> void change(F&& f) {
        sync();
        auto& h = history[size_t(macro)];
        if (h.current.locked)
            return;
        h.remember();
        f(h.current);
        publish();
    }
    void setTool(int next) {
        tool = next;
        if (next == 2)
            change([](auto& d) { d.toPoints(); });
        selected.fill(false);
        repaint();
    }
    void smooth() {
        change([](auto& d) { d.smooth(); });
        tool = 1;
    }
    void undo(bool forward) {
        auto& h = history[size_t(macro)];
        if (forward ? h.redo() : h.undo()) {
            publish();
            selected.fill(false);
            tool = drawing().nodeCount > 1 ? 2 : drawing().detailed ? 1 : 0;
        }
    }
    void reset() {
        const auto initial = history[size_t(macro)].initial;
        change([&](auto& d) { d = initial; });
        selected.fill(false);
        tool = drawing().nodeCount > 1 ? 2 : drawing().detailed ? 1 : 0;
    }
    void lock() {
        auto& d = history[size_t(macro)].current;
        d.locked = !d.locked;
        publish(false);
    }
    void segment(int form) {
        change([&](auto& d) {
            for (int i = 0; i + 1 < d.nodeCount; ++i)
                if (selected[size_t(i)])
                    d.nodes[size_t(i)].form = form;
            d.bake();
        });
    }
    void eraseSelection() {
        change([&](auto& d) {
            for (int i = d.nodeCount - 2; i > 0; --i)
                if (selected[size_t(i)])
                    d.erasePoint(i);
        });
        selected.fill(false);
    }
    void selectionTransform(bool stretch, float amount);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
private:
    MS2Processor& processor;
    std::array<anks::performance::DrawHistory, 8> history;
    std::array<bool, anks::performance::drawNodeLimit> selected{};
    std::array<anks::performance::DrawNode, anks::performance::drawNodeLimit> original{};
    bool dragging = false, selecting = false;
    int grabbed = -1, handle = -1, lastX = -1;
    float lastY = 0, initialTension = 0;
    juce::Point<float> start, end;
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced(12, 24); }
    juce::Point<float> position(juce::Point<float> p, bool aim) const {
        auto r = area();
        float x = juce::jlimit(0.f, 1.f, (p.x - r.getX()) / r.getWidth());
        float y = juce::jlimit(0.f, 1.f, (r.getBottom() - p.y) / r.getHeight());
        if (aim && snap)
            x = std::round(x * divisions) / divisions;
        return {x, y};
    }
    juce::Point<float> screen(float x, float y) const {
        auto r = area();
        return {r.getX() + x * r.getWidth(), r.getBottom() - y * r.getHeight()};
    }
    int hit(juce::Point<float> p, bool midpoint) const;
    void paintNotes(juce::Graphics&) const;
    void paintNodes(juce::Graphics&) const;
    void drawStroke(juce::Point<float> p);
    void stepStroke(juce::Point<float> p);
    void dragPoints(juce::Point<float> p);
    void beginPoints(const juce::MouseEvent&);
    void publish(bool activate = true) {
        auto& h = history[size_t(macro)];
        const auto external = processor.macroInfo(macro).settings.drawing;
        if (external != h.saved) {
            h.bind(external);
            repaint();
            return;
        }
        processor.setMacroDrawing(macro, h.current, activate);
        h.saved = h.current;
        repaint();
    }
};
inline int DrawGrid::hit(juce::Point<float> p, bool midpoint) const {
    const auto& d = drawing();
    for (int i = 0; i < d.nodeCount - (midpoint ? 1 : 0); ++i) {
        const auto& n = d.nodes[size_t(i)];
        const float x = midpoint ? (n.x + d.nodes[size_t(i + 1)].x) * .5f : n.x;
        const float y = midpoint ? float(d.at(x)) : n.y;
        if (screen(x, y).getDistanceFrom(p) < (midpoint ? 8 : 10))
            return i;
    }
    return -1;
}
inline void DrawGrid::mouseDown(const juce::MouseEvent& e) {
    sync();
    if (drawing().locked)
        return;
    start = end = e.position;
    lastX = grabbed = handle = -1;
    selecting = false;
    if (tool == 2 && e.mods.isShiftDown() && hit(e.position, false) < 0) {
        selecting = dragging = true;
        selected.fill(false);
        return;
    }
    history[size_t(macro)].remember();
    dragging = true;
    if (tool == 2)
        beginPoints(e);
    else if (tool == 0)
        stepStroke(position(e.position, false));
    else
        drawStroke(position(e.position, brush > 0));
    repaint();
}
inline void DrawGrid::beginPoints(const juce::MouseEvent& e) {
    auto& d = history[size_t(macro)].current;
    d.toPoints();
    grabbed = hit(e.position, false);
    if (e.mods.isPopupMenu() || e.mods.isAltDown()) {
        d.erasePoint(grabbed);
        grabbed = -1;
        return;
    }
    if (grabbed < 0)
        handle = hit(e.position, true);
    if (handle >= 0) {
        initialTension = d.nodes[size_t(handle)].tension;
        if (e.getNumberOfClicks() > 1) {
            d.nodes[size_t(handle)].tension = initialTension = 0;
            d.bake();
        }
        return;
    }
    if (grabbed < 0) {
        selected.fill(false);
        auto p = position(e.position, true);
        grabbed = d.addPoint(p.x, p.y);
    }
    if (grabbed >= 0 && !selected[size_t(grabbed)]) {
        if (!e.mods.isShiftDown())
            selected.fill(false);
        selected[size_t(grabbed)] = true;
    }
    original = d.nodes;
}
inline void DrawGrid::mouseDrag(const juce::MouseEvent& e) {
    if (!dragging)
        return;
    end = e.position;
    auto& d = history[size_t(macro)].current;
    if (selecting) {
        const auto rect = juce::Rectangle<float>::leftTopRightBottom(
            std::min(start.x, end.x), std::min(start.y, end.y),
            std::max(start.x, end.x), std::max(start.y, end.y));
        for (int i = 0; i < d.nodeCount; ++i)
            selected[size_t(i)] = rect.contains(screen(d.nodes[size_t(i)].x, d.nodes[size_t(i)].y));
    } else if (tool == 0) {
        stepStroke(position(e.position, false));
    } else if (tool == 1) {
        drawStroke(position(e.position, brush > 0));
    } else if (handle >= 0) {
        d.nodes[size_t(handle)].tension = juce::jlimit(-1.f, 1.f, initialTension + (start.y - end.y) / 150);
        d.bake();
    } else if (grabbed >= 0) {
        dragPoints(position(e.position, !e.mods.isShiftDown()));
    }
    repaint();
}
inline void DrawGrid::mouseUp(const juce::MouseEvent&) {
    if (!dragging)
        return;
    dragging = false;
    if (!selecting)
        publish();
    selecting = false;
    repaint();
}
inline void DrawGrid::stepStroke(juce::Point<float> p) {
    auto& d = history[size_t(macro)].current;
    const int step = std::min(d.steps() - 1, int(p.x * d.steps()));
    const int from = lastX < 0 ? step : lastX;
    for (int k = std::min(from, step); k <= std::max(from, step); ++k)
        d.value[size_t(k)] = p.y;
    d.detailed = false;
    d.shape = anks::performance::drawStairs;
    d.nodeCount = d.smoothPass = 0;
    lastX = step;
}
inline void DrawGrid::drawStroke(juce::Point<float> p) {
    auto& d = history[size_t(macro)].current;
    if (brush) {
        const int cell = std::min(divisions - 1, int(p.x * divisions));
        const int begin = cell * anks::performance::drawResolution / divisions;
        const int finish = (cell + 1) * anks::performance::drawResolution / divisions;
        d.sampleLegacy();
        for (int i = begin; i <= finish; ++i) {
            const float t = float(i - begin) / (finish - begin);
            const float y = brush == 1 ? t : brush == 2 ? 1 - std::abs(2 * t - 1)
                                                       : .5f - .5f * std::cos(6.28318530718f * t);
            d.table[size_t(i)] = p.y * y;
        }
        d.nodeCount = d.smoothPass = 0;
        return;
    }
    const int x = juce::roundToInt(p.x * anks::performance::drawResolution);
    d.stroke(lastX < 0 ? x : lastX, lastX < 0 ? p.y : lastY, x, p.y);
    lastX = x;
    lastY = p.y;
}
inline void DrawGrid::dragPoints(juce::Point<float> p) {
    auto& d = history[size_t(macro)].current;
    const auto begin = position(start, !juce::ModifierKeys::getCurrentModifiers().isShiftDown());
    float dx = p.x - begin.x, dy = p.y - begin.y;
    float low = -1, high = 1, lowY = -1, highY = 1;
    for (int i = 0; i < d.nodeCount; ++i) {
        if (!selected[size_t(i)])
            continue;
        const auto& n = original[size_t(i)];
        lowY = std::max(lowY, -n.y);
        highY = std::min(highY, 1 - n.y);
        if (i == 0 || i == d.nodeCount - 1) {
            low = std::max(low, 0.f);
            high = std::min(high, 0.f);
        } else {
            if (!selected[size_t(i - 1)])
                low = std::max(low, original[size_t(i - 1)].x + 1e-5f - n.x);
            if (!selected[size_t(i + 1)])
                high = std::min(high, original[size_t(i + 1)].x - 1e-5f - n.x);
        }
    }
    dx = juce::jlimit(low, high, dx);
    dy = juce::jlimit(lowY, highY, dy);
    for (int i = 0; i < d.nodeCount; ++i)
        if (selected[size_t(i)]) {
            d.nodes[size_t(i)] = original[size_t(i)];
            d.nodes[size_t(i)].x += dx;
            d.nodes[size_t(i)].y += dy;
        }
    d.bake();
}
inline void DrawGrid::selectionTransform(bool stretch, float amount) {
    change([&](auto& d) {
        int first = -1, last = -1;
        for (int i = 0; i < d.nodeCount; ++i)
            if (selected[size_t(i)]) {
                first = first < 0 ? i : first;
                last = i;
            }
        if (first < 0 || first == last)
            return;
        const float centre = (d.nodes[size_t(first)].x + d.nodes[size_t(last)].x) * .5f;
        const auto before = d.nodes;
        for (int i = first; i <= last; ++i) {
            if (!selected[size_t(i)])
                continue;
            auto& p = d.nodes[size_t(i)];
            if (stretch && i > 0 && i < d.nodeCount - 1)
                p.x = centre + (p.x - centre) * amount;
            else if (!stretch)
                p.y = juce::jlimit(0.f, 1.f, p.y + amount * (p.x - centre));
        }
        for (int i = 1; i < d.nodeCount; ++i)
            if (d.nodes[size_t(i)].x <= d.nodes[size_t(i - 1)].x + 1e-6f) {
                d.nodes = before;
                return;
            }
        d.bake();
    });
}
inline void DrawGrid::paintNotes(juce::Graphics& g) const {
    const auto r = area();
    const auto& d = drawing();
    const auto steps = processor.synthStepsOn();
    g.setColour(juce::Colour(0xffe8466f).withAlpha(.35f));
    for (int i = 0; i < d.steps(); ++i)
        if (steps[size_t(i % 64)])
            g.fillRect(r.getX() + r.getWidth() * i / d.steps(), r.getY() - 12,
                       r.getWidth() / d.steps() - 1, 7.f);
    const auto beat = processor.transportBeat.load();
    if (beat >= 0) {
        const float x = r.getX() + r.getWidth() * float(std::fmod(beat / (4. * d.bars), 1.));
        g.setColour(juce::Colour(0xffded6c7));
        g.drawVerticalLine(juce::roundToInt(x), r.getY(), r.getBottom());
    }
}
inline void DrawGrid::paintNodes(juce::Graphics& g) const {
    if (tool != 2)
        return;
    const auto& d = drawing();
    for (int i = 0; i < d.nodeCount; ++i) {
        const auto& n = d.nodes[size_t(i)];
        const auto p = screen(n.x, n.y);
        g.setColour(juce::Colour(selected[size_t(i)] ? 0xffd7b75d : 0xffe8466f));
        g.fillEllipse(p.x - 4, p.y - 4, 8, 8);
        if (i + 1 < d.nodeCount) {
            const float x = (n.x + d.nodes[size_t(i + 1)].x) * .5f;
            const auto h = screen(x, float(d.at(x)));
            g.drawRect(juce::Rectangle<float>(h.x - 3, h.y - 3, 6, 6));
        }
    }
}
inline void DrawGrid::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(0xff121014));
    const auto r = area();
    const auto& d = drawing();
    g.setColour(juce::Colour(0xff382c33));
    for (int i = 0; i <= divisions; ++i)
        g.drawVerticalLine(juce::roundToInt(r.getX() + r.getWidth() * i / divisions),
                           r.getY(), r.getBottom());
    for (int i = 0; i <= 4; ++i)
        g.drawHorizontalLine(juce::roundToInt(r.getY() + r.getHeight() * i / 4), r.getX(), r.getRight());
    if (!d.detailed && d.shape == anks::performance::drawStairs) {
        for (int i = 0; i < d.steps(); ++i) {
            g.setColour(juce::Colour(0xffe8466f).withAlpha(.55f));
            const float h = d.value[size_t(i)] * r.getHeight();
            g.fillRect(r.getX() + r.getWidth() * i / d.steps() + 1, r.getBottom() - h,
                       r.getWidth() / d.steps() - 2, h);
        }
    }
    juce::Path path;
    for (int i = 0; i <= 800; ++i) {
        const auto p = screen(float(i) / 800, float(d.at(std::min(i / 800., .999999))));
        if (i == 0)
            path.startNewSubPath(p);
        else
            path.lineTo(p);
    }
    g.setColour(juce::Colour(d.locked ? 0xff948780 : 0xffd7b75d));
    g.strokePath(path, juce::PathStrokeType(2));
    paintNotes(g);
    paintNodes(g);
    if (selecting) {
        g.setColour(juce::Colour(0xffd7b75d).withAlpha(.3f));
        g.fillRect(juce::Rectangle<float>::leftTopRightBottom(std::min(start.x, end.x),
                   std::min(start.y, end.y), std::max(start.x, end.x), std::max(start.y, end.y)));
    }
}
class DrawingTab final : public juce::Button {
public:
    DrawingTab(MS2Processor& p, int index) : juce::Button("Macro " + juce::String(index + 1)),
                                               processor(p), macro(index) {}
    void paintButton(juce::Graphics& g, bool over, bool) override {
        g.setColour(juce::Colour(getToggleState() ? 0xff493039 : over ? 0xff30242b : 0xff211b21));
        g.fillRect(getLocalBounds().reduced(1));
        g.setColour(juce::Colour(0xffded6c7));
        g.drawText(juce::String(macro + 1), 4, 2, 20, getHeight() - 4, juce::Justification::centred);
        const auto d = processor.macroInfo(macro).settings.drawing;
        juce::Path path;
        for (int i = 0; i <= 48; ++i) {
            const float x = 28 + (getWidth() - 34) * i / 48.f;
            const float y = getHeight() - 5 - float(d.at(i / 48.)) * (getHeight() - 10);
            if (i == 0)
                path.startNewSubPath(x, y);
            else
                path.lineTo(x, y);
        }
        g.setColour(juce::Colour(getToggleState() ? 0xffd7b75d : 0xffe8466f));
        g.strokePath(path, juce::PathStrokeType(1.3f));
    }
private:
    MS2Processor& processor;
    int macro;
};
class MacroDrawPanel final : public juce::Component, private juce::Timer {
public:
    explicit MacroDrawPanel(MS2Processor& p) : processor(p), grid(p) {
        setComponentID("macro_draw_panel");
        addAndMakeVisible(grid);
        addAndMakeVisible(title);
        addAndMakeVisible(help);
        title.setFont(juce::Font(12.f));
        help.setFont(juce::Font(11.f));
        setupTabs();
        setupTools();
        setupActions();
        addAndMakeVisible(close);
        close.setButtonText("Fermer");
        close.onClick = [this] { setVisible(false); };
        startTimerHz(20);
    }
    void open(int macro) {
        grid.select(macro);
        setVisible(true);
        toFront(true);
        refresh();
    }
    void paint(juce::Graphics& g) override {
        g.fillAll(juce::Colour(0xff181418));
        g.setColour(juce::Colour(0xffe8466f));
        g.drawRect(getLocalBounds(), 2);
    }
    void resized() override;
private:
    MS2Processor& processor;
    DrawGrid grid;
    std::array<std::unique_ptr<DrawingTab>, 8> tabs;
    std::array<juce::TextButton, 3> tools;
    std::array<juce::TextButton, 19> actions;
    juce::TextButton close, active;
    juce::ToggleButton snap{"Aimant"};
    juce::ComboBox forms, brush, divisions, bars, segments;
    juce::Label title, help;
    anks::performance::Drawing clipboard;
    bool hasClipboard = false, updating = false;
    void setupTabs();
    void setupTools();
    void setupChoices();
    void setupGridChoices();
    void setupActions();
    void action(int);
    void refresh();
    void timerCallback() override {
        if (isVisible())
            refresh();
    }
};
inline void MacroDrawPanel::setupTabs() {
    for (int i = 0; i < 8; ++i) {
        auto& tab = tabs[size_t(i)];
        tab = std::make_unique<DrawingTab>(processor, i);
        tab->setComponentID("draw_tab_" + juce::String(i));
        addAndMakeVisible(*tab);
        tab->onClick = [this, i] {
            grid.select(i);
            refresh();
        };
    }
}
inline void MacroDrawPanel::setupTools() {
    const char* names[] = {"Paliers", "Main levee", "Points"};
    for (int i = 0; i < 3; ++i) {
        auto& button = tools[size_t(i)];
        addAndMakeVisible(button);
        button.setComponentID("draw_tool_" + juce::String(i));
        button.setButtonText(names[i]);
        button.onClick = [this, i] {
            grid.setTool(i);
            refresh();
        };
    }
    addAndMakeVisible(active);
    active.setButtonText("Dessin actif");
    active.setClickingTogglesState(true);
    active.setComponentID("draw_active");
    active.onClick = [this] { processor.activateDrawing(grid.macro, active.getToggleState()); };
    addAndMakeVisible(snap);
    snap.onClick = [this] { grid.snap = snap.getToggleState(); };
    for (auto* box : {&forms, &brush, &divisions, &bars, &segments})
        addAndMakeVisible(*box);
    setupChoices();
}
inline void MacroDrawPanel::setupChoices() {
    forms.addItemList({"Vague", "Rampe +", "Rampe -", "Triangle", "Douce", "Paliers",
                       "Tout en bas", "Tout au milieu", "Tout en haut"}, 1);
    forms.setTextWhenNothingSelected("Forme / niveau");
    forms.onChange = [this] {
        const int shape = forms.getSelectedId() - 1;
        if (shape < 0)
            return;
        grid.change([&](auto& d) {
            if (shape < 6)
                d.preset(shape);
            else
                d.fill((shape - 6) * .5f);
        });
        forms.setSelectedId(0, juce::dontSendNotification);
    };
    brush.addItemList({"Trait libre", "Pinceau rampe", "Pinceau triangle", "Pinceau sinus"}, 1);
    brush.setSelectedId(1, juce::dontSendNotification);
    brush.onChange = [this] {
        grid.brush = brush.getSelectedId() - 1;
        grid.setTool(1);
    };
    setupGridChoices();
}
inline void MacroDrawPanel::setupGridChoices() {
    for (int n : {4, 8, 16, 32, 64})
        divisions.addItem("Grille " + juce::String(n), n);
    divisions.setSelectedId(16, juce::dontSendNotification);
    divisions.onChange = [this] {
        grid.divisions = divisions.getSelectedId();
        grid.repaint();
    };
    for (int n = 1; n <= anks::performance::drawMaxBars; ++n)
        bars.addItem(juce::String(n) + " mesure(s)", n);
    bars.setComponentID("macro_draw_bars");
    bars.onChange = [this] {
        if (!updating)
            grid.change([&](auto& d) { d.bars = bars.getSelectedId(); });
    };
    segments.addItemList({"Courbe", "Courbe en S", "Maintien", "Escalier", "Onde", "Triangle",
                          "Impulsion"}, 1);
    segments.setTextWhenNothingSelected("Segment selectionne");
    segments.onChange = [this] {
        if (segments.getSelectedId())
            grid.segment(segments.getSelectedId() - 1);
        segments.setSelectedId(0, juce::dontSendNotification);
    };
}
inline void MacroDrawPanel::setupActions() {
    const char* names[] = {"Lisser", "Annuler", "Retablir", "Dessin initial", "Copier", "Coller",
                            "Verrouiller", "Inverser", "Raccorder", "Varier 5 %", "Reduire",
                            "Amplifier", "Phase -", "Phase +", "Etirer +", "Etirer -",
                            "Incliner +", "Incliner -", "Supprimer points"};
    for (int i = 0; i < int(actions.size()); ++i) {
        auto& button = actions[size_t(i)];
        addAndMakeVisible(button);
        button.setButtonText(names[i]);
        button.setComponentID("draw_action_" + juce::String(i));
        button.onClick = [this, i] {
            action(i);
            refresh();
        };
    }
    actions[0].setTooltip("1 : adoucir les angles ; 2 : arrondir ; 3 et plus : aplatir progressivement");
    actions[3].setTooltip("Retrouver le dessin au debut de cette session d'edition ; annulable");
    actions[9].setTooltip("Variation legere du dessin, annulable");
}
inline void MacroDrawPanel::action(int id) {
    if (id == 0)
        grid.smooth();
    else if (id == 1 || id == 2)
        grid.undo(id == 2);
    else if (id == 3)
        grid.reset();
    else if (id == 4) {
        clipboard = grid.drawing();
        hasClipboard = true;
    } else if (id == 5 && hasClipboard) {
        grid.change([&](auto& d) {
            const bool locked = d.locked;
            d = clipboard;
            d.locked = locked;
        });
    } else if (id == 6)
        grid.lock();
    else if (id == 7)
        grid.change([](auto& d) { d.invert(); });
    else if (id == 8)
        grid.change([](auto& d) { d.join(); });
    else if (id == 9)
        grid.change([](auto& d) { d.vary(.05f, uint32_t(juce::Random::getSystemRandom().nextInt()) | 1); });
    else if (id == 10 || id == 11)
        grid.change([&](auto& d) { d.transform(id == 10 ? .9f : 1.1f, 0); });
    else if (id == 12 || id == 13)
        grid.change([&](auto& d) { d.transform(1, (id == 12 ? -1.f : 1.f) / (16 * d.bars)); });
    else if (id >= 14 && id <= 17)
        grid.selectionTransform(id < 16, id == 14 ? 1.1f : id == 15 ? .9f : id == 16 ? .16f : -.16f);
    else if (id == 18)
        grid.eraseSelection();
}
inline void MacroDrawPanel::refresh() {
    grid.sync();
    const auto m = processor.macroInfo(grid.macro).settings;
    juce::String destination = processor.macroTargetsText(grid.macro);
    title.setText("DESSIN / Macro " + juce::String(grid.macro + 1) + " -> " + destination +
                  " / Lissage " + juce::String(m.drawing.smoothPass), juce::dontSendNotification);
    const auto tips = grid.tool == 2
        ? "Points : glisser. Carre : courber. Maj : selection. Alt : supprimer."
        : "Paliers par pas. Main levee : trait continu. Lisser : arrondir puis aplatir.";
    help.setText(tips, juce::dontSendNotification);
    updating = true;
    bars.setSelectedId(m.drawing.bars, juce::dontSendNotification);
    active.setToggleState(m.mode == 2, juce::dontSendNotification);
    updating = false;
    for (int i = 0; i < 8; ++i) {
        tabs[size_t(i)]->setToggleState(i == grid.macro, juce::dontSendNotification);
        tabs[size_t(i)]->repaint();
    }
    for (int i = 0; i < 3; ++i)
        tools[size_t(i)].setToggleState(i == grid.tool, juce::dontSendNotification);
    actions[5].setEnabled(hasClipboard && !m.drawing.locked);
    actions[6].setButtonText(m.drawing.locked ? "Deverrouiller" : "Verrouiller");
}
inline void MacroDrawPanel::resized() {
    const int width = getWidth() - 24;
    const int tabWidth = width / 8;
    for (int i = 0; i < 8; ++i)
        tabs[size_t(i)]->setBounds(12 + i * tabWidth, 10, tabWidth - 3, 36);
    const int cell = width / 10;
    for (int i = 0; i < 3; ++i)
        tools[size_t(i)].setBounds(12 + i * cell, 54, cell - 4, 26);
    forms.setBounds(12 + 3 * cell, 54, cell + 24, 26);
    brush.setBounds(40 + 4 * cell, 54, cell + 28, 26);
    divisions.setBounds(72 + 5 * cell, 54, cell - 4, 26);
    snap.setBounds(72 + 6 * cell, 54, cell - 8, 26);
    bars.setBounds(12 + 8 * cell, 54, cell - 4, 26);
    active.setBounds(12 + 9 * cell, 54, cell - 4, 26);
    for (int i = 0; i < 19; ++i) {
        const int count = i < 9 ? 9 : 10;
        const int w = width / count;
        actions[size_t(i)].setBounds(12 + (i < 9 ? i : i - 9) * w, i < 9 ? 88 : 122, w - 4, 26);
    }
    segments.setBounds(12, 156, 180, 26);
    title.setBounds(202, 156, width - 300, 26);
    close.setBounds(getWidth() - 100, 156, 88, 26);
    grid.setBounds(12, 190, width, getHeight() - 224);
    help.setBounds(12, getHeight() - 28, width, 20);
}
