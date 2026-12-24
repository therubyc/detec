#include "../src/plugins/Plugins.h"
#include "../src/plugins/Patch.h"
#include <juce_gui_basics/juce_gui_basics.h>
using namespace juce;

static void run (AudioProcessor& p, const char* name)
{
    printf ("");
    p.setPlayConfigDetails (2, 2, 48000, 512);
    p.prepareToPlay (48000, 512);
    AudioBuffer<float> b (2, 512); MidiBuffer m; Random r (1);
    float peak = 0; bool bad = false;
    for (int blk = 0; blk < 400; ++blk)
    {
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) b.setSample (c, i, (blk % 50 < 10 ? (r.nextFloat() * 2 - 1) * 0.5f : 0.f));
        p.processBlock (b, m);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) { auto v = b.getSample (c, i); if (! std::isfinite (v)) bad = true; peak = jmax (peak, std::abs (v)); }
    }
    printf ("%s: peak %.2f  nan %d  latency %d\n", name, peak, (int) bad, p.getLatencySamples());
    auto* ed = p.createEditorIfNeeded();
    std::function<void (Component*, int)> dump = [&] (Component* c, int d) {
        if (d < 6 && String (typeid (*c).name()).containsIgnoreCase ("Chips")) printf ("%*s%s %s\n", d * 2, "", typeid (*c).name(), c->getBounds().toString().toRawUTF8());
        if (String (typeid (*c).name()).containsIgnoreCase ("Vu")) printf ("VU %s vis %d\n", c->getBounds().toString().toRawUTF8(), (int) c->isVisible());
        for (auto* ch : c->getChildren()) dump (ch, d + 1); };
    dump (ed, 0);
    if (String (name) == "rack") ed->setSize (1440, 1300);
    if (String (name).startsWith ("patch")) ed->resized();
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    File f (File::getCurrentWorkingDirectory().getChildFile (String (name) + ".png"));
    f.deleteFile(); FileOutputStream os (f); PNGImageFormat().writeImageToStream (img, os);
    p.editorBeingDeleted (ed); delete ed;
}

int main()
{
    ScopedJuceInitialiser_GUI gui;
    { detec::DriveProcessor d; run (d, "drive"); }
    { detec::RackProcessor r;
      // push feedback to max to check the echo loop stays bounded
      r.state.getParameter ("s3_echo_feedback")->setValueNotifyingHost (1.f);
      r.applyRackPreset (1);
      r.state.getParameter ("s1_type")->setValueNotifyingHost (r.state.getParameter ("s1_type")->convertTo0to1 (5.f));
      r.state.getParameter ("s2_type")->setValueNotifyingHost (r.state.getParameter ("s2_type")->convertTo0to1 (6.f));
      r.slots[0][4]->applyPreset (r.state, "s1_filter_", 4);
      r.slots[1][5]->applyPreset (r.state, "s2_filter2_", 3);
      r.applyRackPreset (14);
      r.mods->addRoute (0, "s2_filter_cutoff");
      r.mods->addRoute (2, "s3_gate_depth");
      run (r, "rack"); }
    { detec::RackProcessor r;   // Airwindows chain with mod cables
      auto setType = [&r] (int s, float t) { auto* p = r.state.getParameter ("s" + String (s) + "_type"); p->setValueNotifyingHost (p->convertTo0to1 (t)); };
      setType (1, 11.f); setType (2, 9.f); setType (3, 8.f); setType (4, 10.f);
      for (int s = 0; s < 4; ++s) r.state.getParameter ("s" + String (s + 1) + "_on")->setValueNotifyingHost (1.f);
      jassert (r.mods->addRoute (0, "s4_galactic_b") >= 0);
      jassert (r.mods->addRoute (1, "s3_pressure_a") >= 0);
      run (r, "rack_aw"); }
    { detec::RackProcessor r;   // every rack preset, then a swap must carry the mod cables along
      for (int i = 0; i < (int) detec::RackProcessor::rackPresets().size(); ++i)
      {
          r.applyRackPreset (i);
          int cables = 0; for (int k = 0; k < detec::ModEngine::numRoutes; ++k) cables += r.mods->routeActive (k) ? 1 : 0;
          std::printf ("rack preset %s: %d cables\n", detec::RackProcessor::rackPresets()[(size_t) i].name, cables);
      }
      for (int i = 0; i < (int) detec::RackProcessor::rackPresets().size(); ++i)
          if (String (detec::RackProcessor::rackPresets()[(size_t) i].name) == "AMP IN A BOX") r.applyRackPreset (i);
      r.swapSlots (0, 1);
      for (int k = 0; k < detec::ModEngine::numRoutes; ++k) if (r.mods->routeActive (k)) std::printf ("after swap: %s\n", r.mods->routeLabel (k).toRawUTF8());
      r.swapSlots (0, 1);
      run (r, "rack_amp"); }
    { detec::RackProcessor r;
      for (int i = 0; i < (int) detec::RackProcessor::rackPresets().size(); ++i)
          if (String (detec::RackProcessor::rackPresets()[(size_t) i].name) == "CONSOLE STRIP") r.applyRackPreset (i);
      run (r, "rack_console"); }
    { detec::RackProcessor r;
      for (int i = 0; i < (int) detec::RackProcessor::rackPresets().size(); ++i)
          if (String (detec::RackProcessor::rackPresets()[(size_t) i].name) == "SHIMMER WASH") r.applyRackPreset (i);
      run (r, "rack_fx"); }
    for (int i = 0; i < (int) detec::PatchProcessor::patchPresets().size(); ++i)
    {
        detec::PatchProcessor pp; pp.applyPatchPreset (i);
        run (pp, (i == 3 ? "patch" : ("patchtest" + String (i)).toRawUTF8()));
    }
    return 0;
}
