// Renders the editor to PNG files (for checking the look without a DAW).
#include <juce_gui_basics/juce_gui_basics.h>
#include "Plugin/PluginProcessor.h"
#include "Plugin/PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    auto proc = std::make_unique<ThrowbackProcessor>();
    proc->setPlayConfigDetails (2, 2, 48000.0, 512);
    proc->prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
    ed->setSize (960, 745);

    auto snap = [&] (const juce::String& name)
    {
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        auto f = outDir.getChildFile (name);
        f.deleteFile();
        juce::FileOutputStream os (f);
        png.writeImageToStream (img, os);
        std::printf ("wrote %s\n", f.getFullPathName().toRawUTF8());
    };

    juce::MessageManager::getInstance()->runDispatchLoopUntil (1200);
    snap ("snap_intro.png");
    juce::MessageManager::getInstance()->runDispatchLoopUntil (4000);
    snap ("snap_main.png");

    auto set = [&] (const char* id, float v) { proc->apvts.getParameter (id)->setValueNotifyingHost (proc->apvts.getParameter (id)->convertTo0to1 (v)); };
    set ("backifier", 0.9f); set ("amount", 1.0f); set ("mix", 1.0f);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (6000);
    snap ("snap_full.png");

    // open Advanced and the library through their buttons
    if (auto* v = ed->getChildComponent (0))
    {
        for (auto* c : v->getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*> (c))
                if (b->getButtonText() == "ADVANCED") { b->triggerClick(); break; }
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        snap ("snap_advanced.png");
        for (auto* c : v->getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*> (c))
                if (b->getButtonText() == "ADVANCED") { b->triggerClick(); break; }
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        auto pos = juce::Point<float> (160.0f, 214.0f);
        juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), pos, {}, juce::MouseInputSource::defaultPressure,
                            0, 0, 0, 0, v, v, juce::Time::getCurrentTime(), pos, juce::Time::getCurrentTime(), 1, false);
        v->mouseUp (e);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        snap ("snap_library.png");
    }
    ed.reset();
    proc->releaseResources();
    proc.reset();
    return 0;
}
