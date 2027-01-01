#include "Pages.h"
#include <juce_gui_extra/juce_gui_extra.h>

namespace vce
{
using namespace theme;
using J = juce::Justification;

/** Theme maker: pick a theme, change its colours with a live preview, save, import and export. */
class ThemePage : public Page, private juce::ChangeListener
{
public:
    explicit ThemePage (Processor& pr) : Page (pr)
    {
        panel (31, 148, 504, 520, "COLOR THEME");
        panel (513, 148, 986, 520, "PREVIEW", "these controls work on the current sound");

        auto button = [&] (juce::String t, float x, float y, float w, std::function<void()> f)
        { auto& b = make<PushButton> (std::move (t), std::move (f)); b.setBounds (juce::roundToInt (x) - originX, juce::roundToInt (y) - pageTop, juce::roundToInt (w), 22); return &b; };
        chooser = button ("", 42, 177, 210, [this] { chooseTheme(); });
        button ("Save as...", 260, 177, 74, [this] { saveAs(); });
        button ("Import...", 339, 177, 74, [this] { importTheme(); });
        button ("Export...", 418, 177, 74, [this] { exportTheme(); });
        button ("Show my themes", 42, 488, 120, [] { folder().createDirectory(); folder().revealToUser(); });
        button ("Back", 432, 488, 60, [this] { goTo (configTab); });

        picker.setBounds (220 - originX, 214 - pageTop, 272, 262);
        picker.addChangeListener (this);
        addAndMakeVisible (picker);
        select (0);

        // preview
        knob (Cut1, "CUTOFF 1", 560, 215, Knob::accent, 28); knob (Res1, "RESONANCE", 640, 218, Knob::accent); knob (Pan, "PANORAMA", 710, 218, Knob::centreDot);
        knob (ChoMix, "CHORUS", 780, 218); knob (LfoAmount, "LFO 2 > CUT", 850, 218, Knob::accent);
        fader (FA, "ATTACK", 550, 305); fader (FD, "DECAY", 590, 305); fader (FS, "SUSTAIN", 630, 305); fader (FR, "RELEASE", 670, 305);
        Page::select (F1Mode, "FILTER 1", 720, 300, 100); Page::select (SatCurve, "SATURATION", 720, 345, 100);
        make<WaveBox> (proc.param (O1Wave), "WAVE", WaveBox::osc, &proc.param (O1Shape), &proc.param (O1PW)).place ({ 850.0f - originX, 300.0f - pageTop, 96, 54 }, 366.0f - pageTop);
        led (L1Mode, "Poly", 550, 430, 50, 0); led (L1Mode, "Mono", 610, 430, 50, 1);
        for (int i = 0; i < 2; ++i) { auto* b = button (i ? "SELECTED" : "BUTTON", 720.0f + 85 * (float) i, 419, 80, {}); b->setActive (i == 1); }
        refresh();
    }
    ~ThemePage() override { picker.removeChangeListener (this); remember(); }

    void refresh() override
    {
        if (shown == revision) return;
        shown = revision;
        chooser->setText (palette().name + (modified() ? " *" : ""));
        syncPicker();
        repaint();
    }

private:
    static constexpr int LfoAmount = L2Cut1;
    static constexpr float rowY = 214, rowH = 33;

    static std::vector<Palette> all()
    {
        auto l = builtIn();
        auto files = folder().findChildFiles (juce::File::findFiles, false, "*");      // whatever is not a theme is skipped
        files.sort();
        for (auto& f : files) if (auto p = load (f)) if (std::find (l.begin(), l.end(), *p) == l.end()) l.push_back (*p);
        return l;
    }
    static bool modified() { for (auto& p : all()) if (p == palette()) return false; return true; }

    void select (int r) { role = r; syncPicker(); repaint(); }
    void syncPicker() { const auto c = palette().colours[(size_t) role]; if (picker.getCurrentColour() != c) picker.setCurrentColour (c, juce::dontSendNotification); }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        auto p = palette();
        const auto c = picker.getCurrentColour().withAlpha (1.0f);
        if (p.colours[(size_t) role] == c) return;
        p.colours[(size_t) role] = c;
        use (p); refresh();
    }
    void take (const Palette& p) { use (p); remember(); refresh(); }

    void chooseTheme()
    {
        juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel());
        const auto l = all();
        for (size_t i = 0; i < l.size(); ++i)
        {
            if (i == builtIn().size()) m.addSeparator();
            m.addItem ((int) i + 1, l[i].name, true, l[i] == palette());
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (chooser), [safe = SafePointer<ThemePage> (this), l] (int r) { if (r > 0 && safe != nullptr) safe->take (l[(size_t) r - 1]); });
    }

    void saveAs()
    {
        dialog = std::make_unique<juce::AlertWindow> ("Save theme", "Name of the theme", juce::MessageBoxIconType::NoIcon, getTopLevelComponent());
        dialog->setLookAndFeel (&getLookAndFeel());
        dialog->addTextEditor ("n", isBuiltIn (palette().name) ? "My " + palette().name : palette().name); dialog->getTextEditor ("n")->setInputRestrictions (40);
        dialog->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey)); dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        dialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe = SafePointer<ThemePage> (this)] (int r)
        {
            if (safe == nullptr) return;
            safe->dialog->setVisible (false);
            if (r == 1) safe->store (safe->dialog->getTextEditorContents ("n").trim());
        }));
    }
    void store (const juce::String& name)
    {
        if (name.isEmpty() || juce::File::createLegalFileName (name).isEmpty()) { say ("Give the theme a name"); return; }
        if (isBuiltIn (name)) { say ("\"" + name + "\" is a built-in theme: choose another name"); return; }
        auto p = palette(); p.name = name;
        const auto f = fileFor (name);
        auto write = [safe = SafePointer<ThemePage> (this), p, f] { if (safe == nullptr) return; if (save (f, p)) { safe->take (p); safe->say ("Theme saved"); } else safe->say ("Could not write the theme file"); };
        if (f.existsAsFile()) confirm ("Replace \"" + name + "\"?", "Replace", write); else write();
    }
    void confirm (const juce::String& question, const juce::String& yes, std::function<void()> f)
    {
        dialog = std::make_unique<juce::AlertWindow> ("Theme", question, juce::MessageBoxIconType::NoIcon, getTopLevelComponent());
        dialog->setLookAndFeel (&getLookAndFeel());
        dialog->addButton (yes, 1); dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        dialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe = SafePointer<ThemePage> (this), f] (int r) { if (safe == nullptr) return; safe->dialog->setVisible (false); if (r == 1) f(); }));
    }

    void importTheme()
    {
        files = std::make_unique<juce::FileChooser> ("Import theme", juce::File(), "*");
        files->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe = SafePointer<ThemePage> (this)] (const juce::FileChooser& c)
        {
            if (safe == nullptr || c.getResult() == juce::File()) return;
            if (auto p = load (c.getResult()))
            {
                if (isBuiltIn (p->name)) p->name << " (imported)";
                use (*p); safe->store (p->name);
            }
            else safe->say ("That file is not a valid theme");
        });
    }
    void exportTheme()
    {
        const auto name = juce::File::createLegalFileName (palette().name) + extension;
        files = std::make_unique<juce::FileChooser> ("Export theme", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (name), "*" + juce::String (extension));
        files->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [safe = SafePointer<ThemePage> (this)] (const juce::FileChooser& c)
        { if (safe != nullptr && c.getResult() != juce::File()) safe->say (save (c.getResult().withFileExtension (extension), palette()) ? "Theme exported" : "Could not write the theme file"); });
    }
    static bool isBuiltIn (const juce::String& n) { for (auto& p : builtIn()) if (p.name.equalsIgnoreCase (n)) return true; return false; }
    void say (const juce::String& s) { message = s; repaint(); }

    void paintPage (Graphics& g) override
    {
        for (int i = 0; i < (int) numRoles; ++i)
        {
            const Rectangle<float> r (42, rowY + rowH * (float) i, 170, rowH - 4);
            theme::button (g, r, false, false, i == role);
            const auto c = palette().colours[(size_t) i], sw = c;
            g.setColour (sw); g.fillRoundedRectangle (r.getX() + 6, r.getY() + 5, 19, 19, 3);
            g.setColour (Colour (0x50ffffff)); g.drawRoundedRectangle (r.getX() + 6, r.getY() + 5, 19, 19, 3, 0.8f);
            label (g, roleName (i), r.getX() + 36, r.getY() + 9.5f, 9.6f, medium, text, J::left);
            label (g, "#" + c.toDisplayString (false), r.getX() + 36, r.getY() + 20.5f, 8.2f, regular, textDim, J::left);
        }
        label (g, message, 172, 499, 9.2f, regular, redText, J::left);
        g.setColour (textDim); g.setFont (font (9.4f));
        g.drawFittedText ("Every shade on screen follows from these eight colours. Play a note to see the modulation dot move. A saved theme is a small text file that you can share.", Rectangle<int> (532, 468, 440, 36), J::topLeft, 2, 1.0f);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const float x = e.position.x + originX, y = e.position.y + pageTop - rowY;
        if (x >= 42 && x < 212 && y >= 0 && y < rowH * (float) numRoles) select ((int) (y / rowH));
    }

    PushButton* chooser = nullptr;
    juce::ColourSelector picker { juce::ColourSelector::showColourAtTop | juce::ColourSelector::editableColour | juce::ColourSelector::showColourspace, 2, 6 };
    int role = 0, shown = -1; juce::String message;
    std::unique_ptr<juce::AlertWindow> dialog; std::unique_ptr<juce::FileChooser> files;
};

std::unique_ptr<Page> makeThemePage (Processor& p) { return std::make_unique<ThemePage> (p); }
}
