#include "MainComponent.h"

using namespace juce;

// ventana que muestra la interfaz del plugin
class PluginWindow : public DocumentWindow
{
public:
    PluginWindow (const String& name, AudioProcessorEditor* editor, std::function<void()> onClose)
        : DocumentWindow (name, Colours::darkgrey, DocumentWindow::closeButton),
          closeCallback (std::move (onClose))
    {
        setUsingNativeTitleBar (true);
        setContentOwned (editor, true);
        setResizable (editor->isResizable(), false);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }

    void closeButtonPressed() override { closeCallback(); }

private:
    std::function<void()> closeCallback;
};

static String fmtTime (double sec)
{
    if (sec < 0) sec = 0;
    const int m = (int) (sec / 60.0);
    return String::formatted ("%d:%06.3f", m, sec - m * 60.0);
}

MainComponent::MainComponent()
{
    formats.registerBasicFormats();
    pluginFormats.addFormat (new VST3PluginFormat());

    pluginListFile = File::getSpecialLocation (File::userApplicationDataDirectory)
                         .getChildFile ("WaveForge").getChildFile ("plugins.xml");
    pluginListFile.getParentDirectory().createDirectory();
    if (auto xml = parseXML (pluginListFile))
        knownPlugins.recreateFromXml (*xml);
    knownPlugins.addChangeListener (this);

    setWantsKeyboardFocus (true);

    // --- botones ---
    addButton ("Abrir",      [this] { openFile(); });
    addButton ("Guardar",    [this] { saveFile (false); });
    addButton ("Guardar como", [this] { saveFile (true); });
    addButton ("Deshacer",   [this] { doUndo(); });
    addButton ("Rehacer",    [this] { doRedo(); });
    addButton ("Cortar",     [this] { cut(); });
    addButton ("Copiar",     [this] { copy(); });
    addButton ("Pegar",      [this] { paste(); });
    addButton ("Borrar",     [this] { deleteSel(); });
    addButton ("Silencio",   [this] { silenceSel(); });
    addButton ("Normalizar", [this] { normalizeAudio(); });
    addButton ("Fade In",    [this] { fade (true); });
    addButton ("Fade Out",   [this] { fade (false); });
    addButton ("Invertir",   [this] { reverseSel(); });
    addButton ("+3 dB",      [this] { applyGain (3.0f); });
    addButton ("-3 dB",      [this] { applyGain (-3.0f); });
    addButton ("Zoom +",     [this] { view.zoomIn(); });
    addButton ("Zoom -",     [this] { view.zoomOut(); });
    addButton ("Ver todo",   [this] { view.zoomAll(); });
    addButton ("Ver seleccion", [this] { view.zoomToSelection(); });
    addButton ("Reproducir", [this] { togglePlay(); });
    playButton = buttons.getLast();
    addButton ("Bucle",      [this] {
        loopButton->setToggleState (! loopButton->getToggleState(), dontSendNotification);
        player.setLooping (loopButton->getToggleState());
    });
    loopButton = buttons.getLast();
    addButton ("Buscar plugins", [this] { scanPlugins(); });
    addButton ("Elegir efecto",  [this] { choosePlugin(); });
    addButton ("Abrir efecto",   [this] { editPlugin(); });
    addButton ("Aplicar efecto", [this] { applyPlugin(); });
    addButton ("Quitar efecto",  [this] { clearPlugin(); });

    addAndMakeVisible (view);

    status.setColour (Label::textColourId, Colours::lightgrey);
    status.setJustificationType (Justification::centredLeft);
    status.setFont (Font (FontOptions (13.0f)));
    addAndMakeVisible (status);

    // --- audio ---
    auto err = deviceManager.initialiseWithDefaultDevices (0, 2);
    if (err.isNotEmpty())
        showError ("No se pudo iniciar el audio: " + err);
    sourcePlayer.setSource (&player);
    deviceManager.addAudioCallback (&sourcePlayer);

    setSize (1100, 640);
    startTimerHz (15);
}

MainComponent::~MainComponent()
{
    stopTimer();
    knownPlugins.removeChangeListener (this);
    pluginWindow.reset();
    deviceManager.removeAudioCallback (&sourcePlayer);
    sourcePlayer.setSource (nullptr);
    player.setPlugin (nullptr);
}

void MainComponent::addButton (const String& text, std::function<void()> fn)
{
    auto* b = buttons.add (new TextButton (text));
    b->onClick = std::move (fn);
    b->setWantsKeyboardFocus (false);
    b->setColour (TextButton::buttonColourId, Colour (0xff2a2a35));
    b->setColour (TextButton::buttonOnColourId, Colour (0xffff5a1f));
    addAndMakeVisible (b);
}

void MainComponent::paint (Graphics& g)
{
    g.fillAll (Colour (0xff15151c));
}

void MainComponent::resized()
{
    auto area = getLocalBounds().reduced (6);

    const int bw = 92, bh = 26, gap = 4;
    const int perRow = jmax (1, area.getWidth() / (bw + gap));
    const int rows = (buttons.size() + perRow - 1) / perRow;
    toolbarHeight = rows * (bh + gap);

    auto bar = area.removeFromTop (toolbarHeight);
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setBounds (bar.getX() + (i % perRow) * (bw + gap),
                               bar.getY() + (i / perRow) * (bh + gap), bw, bh);

    status.setBounds (area.removeFromBottom (22));
    area.removeFromTop (4);
    view.setBounds (area);
}

void MainComponent::timerCallback()
{
    playButton->setButtonText (player.isPlaying() ? "Detener" : "Reproducir");

    String t = "WaveForge";
    if (doc.length() > 0)
    {
        t = doc.file.getFileName();
        if (t.isEmpty()) t = "Sin titulo";
        if (doc.modified) t += " *";
        t += " - WaveForge";
    }
    if (t != lastTitle)
    {
        lastTitle = t;
        if (onTitleChange) onTitleChange (t);
    }

    String s;
    if (doc.length() > 0)
    {
        s << doc.numChannels() << " canal(es) | " << (int) doc.sampleRate << " Hz | "
          << fmtTime ((double) doc.length() / doc.sampleRate);
        if (view.hasSelection())
        {
            int64 a, b;
            view.getRange (a, b);
            s << " | Seleccion: " << fmtTime ((double) a / doc.sampleRate) << " - "
              << fmtTime ((double) b / doc.sampleRate)
              << " (" << fmtTime ((double) (b - a) / doc.sampleRate) << ")";
        }
        else
        {
            s << " | Cursor: " << fmtTime ((double) view.getCursor() / doc.sampleRate);
        }
    }
    else
        s = "Sin archivo";

    s << " | Efecto: " << (pluginName.isEmpty() ? String ("ninguno") : pluginName);
    status.setText (s, dontSendNotification);
}

void MainComponent::changeListenerCallback (ChangeBroadcaster*)
{
    savePluginList();
}

void MainComponent::savePluginList()
{
    if (auto xml = knownPlugins.createXml())
        xml->writeTo (pluginListFile);
}

void MainComponent::showError (const String& msg)
{
    AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "WaveForge", msg);
}

bool MainComponent::keyPressed (const KeyPress& k)
{
    const auto cmd = ModifierKeys::commandModifier;
    if (k == KeyPress::spaceKey)                              { togglePlay(); return true; }
    if (k == KeyPress ('o', cmd, 0))                          { openFile(); return true; }
    if (k == KeyPress ('s', cmd, 0))                          { saveFile (false); return true; }
    if (k == KeyPress ('z', cmd, 0))                          { doUndo(); return true; }
    if (k == KeyPress ('y', cmd, 0))                          { doRedo(); return true; }
    if (k == KeyPress ('x', cmd, 0))                          { cut(); return true; }
    if (k == KeyPress ('c', cmd, 0))                          { copy(); return true; }
    if (k == KeyPress ('v', cmd, 0))                          { paste(); return true; }
    if (k == KeyPress ('a', cmd, 0))                          { view.selectAll(); return true; }
    if (k == KeyPress::deleteKey || k == KeyPress::backspaceKey) { deleteSel(); return true; }
    return false;
}

// ======================= archivo =======================
void MainComponent::filesDropped (const StringArray& files, int, int)
{
    if (files.size() > 0)
        loadFile (File (files[0]));
}

void MainComponent::openFile()
{
    chooser = std::make_unique<FileChooser> ("Abrir audio", File(), formats.getWildcardForAllFormats());
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [this] (const FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f != File()) loadFile (f);
                          });
}

void MainComponent::loadFile (const File& f)
{
    player.stop();
    String err;
    if (! doc.load (f, formats, err))
    {
        showError (err);
        return;
    }
    view.clearSelection();
    view.setCursor (0);
    view.documentChanged();
    view.zoomAll();
}

void MainComponent::saveFile (bool saveAs)
{
    if (doc.length() == 0) return;

    auto doSave = [this] (File f)
    {
        if (! f.hasFileExtension ("wav;flac"))
            f = f.withFileExtension ("wav");
        String err;
        if (! doc.save (f, err))
            showError (err);
    };

    if (! saveAs && doc.file.existsAsFile())
    {
        auto f = doc.file;
        // los formatos que solo sabemos leer (mp3, ogg...) se guardan como wav
        if (! f.hasFileExtension ("wav;flac"))
            f = f.withFileExtension ("wav");
        doSave (f);
        return;
    }

    chooser = std::make_unique<FileChooser> ("Guardar como (WAV 24 bit o FLAC)",
                                             doc.file.existsAsFile() ? doc.file.withFileExtension ("wav")
                                                                     : File::getSpecialLocation (File::userMusicDirectory),
                                             "*.wav;*.flac");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles
                              | FileBrowserComponent::warnAboutOverwriting,
                          [doSave] (const FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f != File()) doSave (f);
                          });
}

// ======================= edicion =======================
void MainComponent::afterEdit()
{
    view.documentChanged();
}

void MainComponent::doUndo()
{
    player.stop();
    if (doc.undo()) afterEdit();
}

void MainComponent::doRedo()
{
    player.stop();
    if (doc.redo()) afterEdit();
}

void MainComponent::copy()
{
    if (! view.hasSelection()) return;
    int64 s, e;
    view.getRange (s, e);
    clipboard = doc.copyRange (s, e);
}

void MainComponent::cut()
{
    if (! view.hasSelection()) return;
    player.stop();
    int64 s, e;
    view.getRange (s, e);
    clipboard = doc.copyRange (s, e);
    doc.pushUndo();
    doc.deleteRange (s, e);
    view.clearSelection();
    view.setCursor (s);
    afterEdit();
}

void MainComponent::deleteSel()
{
    if (! view.hasSelection()) return;
    player.stop();
    int64 s, e;
    view.getRange (s, e);
    doc.pushUndo();
    doc.deleteRange (s, e);
    view.clearSelection();
    view.setCursor (s);
    afterEdit();
}

void MainComponent::paste()
{
    if (clipboard.getNumSamples() == 0 || doc.length() == 0) return;
    player.stop();
    doc.pushUndo();
    int64 at = view.getCursor();
    if (view.hasSelection())
    {
        int64 s, e;
        view.getRange (s, e);
        doc.deleteRange (s, e);
        at = s;
    }
    doc.insert (at, clipboard);
    view.setSelection (at, at + clipboard.getNumSamples());
    view.setCursor (at);
    afterEdit();
}

void MainComponent::silenceSel()
{
    if (doc.length() == 0) return;
    int64 s, e;
    view.getRange (s, e);
    player.stop();
    doc.pushUndo();
    doc.silence (s, e);
    afterEdit();
}

void MainComponent::reverseSel()
{
    if (doc.length() == 0) return;
    int64 s, e;
    view.getRange (s, e);
    player.stop();
    doc.pushUndo();
    doc.reverse (s, e);
    afterEdit();
}

void MainComponent::normalizeAudio()
{
    if (doc.length() == 0) return;
    int64 s, e;
    view.getRange (s, e);
    const float pk = doc.peak (s, e);
    if (pk < 1.0e-6f) return;
    player.stop();
    doc.pushUndo();
    doc.gain (s, e, 0.989f / pk);   // -0.1 dB
    afterEdit();
}

void MainComponent::fade (bool fadeIn)
{
    if (doc.length() == 0) return;
    int64 s, e;
    view.getRange (s, e);
    player.stop();
    doc.pushUndo();
    doc.ramp (s, e, fadeIn ? 0.0f : 1.0f, fadeIn ? 1.0f : 0.0f);
    afterEdit();
}

void MainComponent::applyGain (float db)
{
    if (doc.length() == 0) return;
    int64 s, e;
    view.getRange (s, e);
    player.stop();
    doc.pushUndo();
    doc.gain (s, e, Decibels::decibelsToGain (db));
    afterEdit();
}

// ======================= reproduccion =======================
void MainComponent::togglePlay()
{
    if (player.isPlaying())
    {
        player.stop();
        return;
    }
    if (doc.length() == 0) return;

    int64 s, e;
    if (view.hasSelection())
        view.getRange (s, e);
    else
    {
        s = view.getCursor();
        e = doc.length();
        if (s >= e - 1) s = 0;
    }
    player.play (s, e, loopButton->getToggleState());
}

// ======================= plugins =======================
void MainComponent::scanPlugins()
{
    auto* list = new PluginListComponent (pluginFormats, knownPlugins,
                                          pluginListFile.getSiblingFile ("scan-crash.txt"), nullptr);
    list->setSize (720, 520);

    DialogWindow::LaunchOptions o;
    o.content.setOwned (list);
    o.dialogTitle = "Plugins VST3 (menu Opciones > Buscar nuevos plugins)";
    o.dialogBackgroundColour = Colour (0xff15151c);
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = true;
    o.launchAsync();
}

void MainComponent::choosePlugin()
{
    if (knownPlugins.getNumTypes() == 0)
    {
        showError ("Todavia no hay plugins. Usa primero 'Buscar plugins'.");
        return;
    }
    auto types = knownPlugins.getTypes();
    Array<int> order;
    for (int i = 0; i < types.size(); ++i)
        order.add (i);
    std::sort (order.begin(), order.end(), [&types] (int a, int b)
    {
        return types.getReference (a).name.compareIgnoreCase (types.getReference (b).name) < 0;
    });

    PopupMenu menu;
    for (int i : order)
        menu.addItem (i + 1, types.getReference (i).name + "  (" + types.getReference (i).manufacturerName + ")");

    menu.showMenuAsync (PopupMenu::Options(), [this] (int result)
    {
        if (result <= 0) return;
        auto list = knownPlugins.getTypes();
        if (result - 1 < list.size())
            loadPlugin (list.getReference (result - 1));
    });
}

void MainComponent::loadPlugin (const PluginDescription& desc)
{
    const double sr = player.getDeviceRate();
    const int bs = player.getDeviceBlock();
    const String name = desc.name;

    pluginFormats.createPluginInstanceAsync (desc, sr, bs,
        [this, name] (std::unique_ptr<AudioPluginInstance> inst, const String& error)
        {
            if (inst == nullptr)
            {
                showError ("No se pudo cargar el plugin: " + error);
                return;
            }
            pluginWindow.reset();
            player.setPlugin (std::move (inst));
            pluginName = name;
            editPlugin();
        });
}

void MainComponent::editPlugin()
{
    auto* p = player.getPlugin();
    if (p == nullptr)
    {
        showError ("Primero elegi un efecto.");
        return;
    }
    if (pluginWindow != nullptr)
    {
        pluginWindow->toFront (true);
        return;
    }

    AudioProcessorEditor* ed = p->hasEditor() ? p->createEditorIfNeeded() : nullptr;
    if (ed == nullptr)
        ed = new GenericAudioProcessorEditor (*p);

    pluginWindow = std::make_unique<PluginWindow> (pluginName, ed, [this]
    {
        MessageManager::callAsync ([this] { pluginWindow.reset(); });
    });
}

void MainComponent::clearPlugin()
{
    pluginWindow.reset();
    player.setPlugin (nullptr);
    pluginName = {};
}

void MainComponent::applyPlugin()
{
    if (player.getPlugin() == nullptr)
    {
        showError ("Primero elegi un efecto con 'Elegir efecto'.");
        return;
    }
    if (doc.length() == 0) return;

    int64 s, e;
    view.getRange (s, e);
    const int n = (int) (e - s);
    if (n <= 0) return;

    player.stop();
    doc.pushUndo();

    auto sub = doc.copyRange (s, e);
    AudioBuffer<float> st (2, n);
    st.copyFrom (0, 0, sub, 0, 0, n);
    st.copyFrom (1, 0, sub, jmin (1, sub.getNumChannels() - 1), 0, n);

    {
        MouseCursor::showWaitCursor();
        const bool ok = player.processOffline (st, doc.sampleRate);
        MouseCursor::hideWaitCursor();
        if (! ok)
        {
            showError ("El efecto no pudo procesar el audio.");
            return;
        }
    }

    doc.replaceRange (s, st);
    afterEdit();
}
