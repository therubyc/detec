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


// v0.12: host only sees macros of the current module
static void paramTest()
{
    auto pump = [] {};
    auto setNorm = [] (AudioProcessorParameter* p, float v) { p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture(); };
    detec::RackProcessor r;
    r.setPlayConfigDetails (2, 2, 48000, 512); r.prepareToPlay (48000, 512);
    AudioBuffer<float> b (2, 512); MidiBuffer m;
    std::printf ("rack host params: %d (macros per slot %d)\n", r.getParameters().size(), detec::SlotParams::numMacros());
    { detec::PatchProcessor pp; std::printf ("patch host params: %d\n", pp.getParameters().size()); }
    auto* type = r.state.getParameter ("s1_type");
    int filterType = 0; for (size_t t = 0; t < detec::moduleTypes().size(); ++t) if (detec::moduleTypes()[t].id == "filter") filterType = (int) t + 1;
    setNorm (type, type->convertTo0to1 ((float) filterType));
    r.processBlock (b, m); r.slotParams[0]->flush();
    auto* m1 = r.state.getParameter ("s1_p01");
    std::printf ("after type=filter: macro1 name '%s' text '%s'\n", m1->getName (40).toRawUTF8(), m1->getCurrentValueAsText().toRawUTF8());
    // host automation -> inner
    auto* inner1 = r.inner->state.getParameter ("s1_filter_" + r.slots[0][(size_t) filterType - 1]->specs()[0].key);
    setNorm (m1, 0.25f); r.processBlock (b, m);
    std::printf ("host sets macro 0.25 -> inner %.3f %s\n", inner1->getValue(), std::abs (inner1->getValue() - 0.25f) < 1e-3f ? "OK" : "FAIL");
    // knob -> host
    setNorm (inner1, 0.8f); pump();
    std::printf ("knob sets inner 0.8 -> macro %.3f %s\n", m1->getValue(), std::abs (m1->getValue() - 0.8f) < 1e-3f ? "OK" : "FAIL");
    r.processBlock (b, m);
    std::printf ("after block inner still %.3f %s\n", inner1->getValue(), std::abs (inner1->getValue() - 0.8f) < 1e-3f ? "OK" : "FAIL");
    // state round trip
    MemoryBlock mb; r.getStateInformation (mb);
    detec::RackProcessor r2; r2.setStateInformation (mb.getData(), (int) mb.getSize()); r2.slotParams[0]->flush();
    auto* inner2 = r2.inner->state.getParameter (inner1->getParameterID());
    std::printf ("state roundtrip inner %.3f, macro %.3f, name '%s' %s\n", inner2->getValue(), r2.state.getParameter ("s1_p01")->getValue(),
                 r2.state.getParameter ("s1_p01")->getName (40).toRawUTF8(), std::abs (inner2->getValue() - 0.8f) < 1e-3f ? "OK" : "FAIL");
    // console rule check
    {
        detec::RackProcessor c;
        auto byName = [&c] (const char* n) { for (int i = 0; i < (int) detec::RackProcessor::rackPresets().size(); ++i) if (String (detec::RackProcessor::rackPresets()[(size_t) i].name) == n) c.applyRackPreset (i); };
        byName ("CONSOLE DRUMS");
        auto k = c.consoleCheck(); std::printf ("console drums: problem %d  %s\n", (int) k.problem, k.text.substring (0, 60).toRawUTF8());
        c.swapSlots (1, 2);   // put a slot after Console Ch
        k = c.consoleCheck(); std::printf ("ch not last: problem %d  %s\n", (int) k.problem, k.text.substring (0, 70).toRawUTF8());
        if (k.fix) k.fix();
        k = c.consoleCheck(); std::printf ("after fix: problem %d  chain %s\n", (int) k.problem, c.chainText().toRawUTF8());
        setNorm (c.state.getParameter ("rack_out"), c.state.getParameter ("rack_out")->convertTo0to1 (3.f));
        k = c.consoleCheck(); std::printf ("out +3: problem %d  %s\n", (int) k.problem, k.text.substring (0, 50).toRawUTF8());
        byName ("CONSOLE MASTER"); c.swapSlots (0, 1);
        k = c.consoleCheck(); std::printf ("buss not first: problem %d  %s\n", (int) k.problem, k.text.substring (0, 50).toRawUTF8());
    }
    // legacy (v0.11) project: module params were host PARAM children
    ValueTree legacy ("PARAMETERS");
    legacy.appendChild (ValueTree ("PARAM", { { "id", "s1_type" }, { "value", filterType } }), nullptr);
    legacy.appendChild (ValueTree ("PARAM", { { "id", inner1->getParameterID() }, { "value", inner1->convertFrom0to1 (0.6f) } }), nullptr);
    MemoryBlock lb; AudioProcessor::copyXmlToBinary (*legacy.createXml(), lb);
    detec::RackProcessor r3; r3.setStateInformation (lb.getData(), (int) lb.getSize()); r3.slotParams[0]->flush();
    std::printf ("legacy load inner %.3f %s\n", r3.inner->state.getParameter (inner1->getParameterID())->getValue(),
                 std::abs (r3.inner->state.getParameter (inner1->getParameterID())->getValue() - 0.6f) < 1e-3f ? "OK" : "FAIL");
}

int main()
{
    ScopedJuceInitialiser_GUI gui;
    paramTest();
    { detec::DriveProcessor d; run (d, "drive"); }
    { detec::RackProcessor r;
      // push feedback to max to check the echo loop stays bounded
      r.inner->state.getParameter ("s3_echo_feedback")->setValueNotifyingHost (1.f);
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
          if (String (detec::RackProcessor::rackPresets()[(size_t) i].name) == "CONSOLE DRUMS") r.applyRackPreset (i);
      run (r, "rack_console"); }
    { detec::RackProcessor r;
      for (int i = 0; i < (int) detec::RackProcessor::rackPresets().size(); ++i)
          if (String (detec::RackProcessor::rackPresets()[(size_t) i].name) == "CONSOLE DRUMS") r.applyRackPreset (i);
      r.swapSlots (1, 2);   // Console Ch no longer last -> amber warning
      run (r, "rack_console_bad"); }
    { detec::RackProcessor r;
      for (int i = 0; i < (int) detec::RackProcessor::rackPresets().size(); ++i)
          if (String (detec::RackProcessor::rackPresets()[(size_t) i].name) == "SHIMMER WASH") r.applyRackPreset (i);
      run (r, "rack_fx"); }
    { detec::RackProcessor r;   // new own effects
      for (int i = 0; i < (int) detec::RackProcessor::rackPresets().size(); ++i)
          if (String (detec::RackProcessor::rackPresets()[(size_t) i].name) == "VOCAL CHAIN") r.applyRackPreset (i);
      run (r, "rack_vocal"); }
    { detec::RackProcessor r;
      for (int i = 0; i < (int) detec::RackProcessor::rackPresets().size(); ++i)
          if (String (detec::RackProcessor::rackPresets()[(size_t) i].name) == "HARMONY CLOUD") r.applyRackPreset (i);
      run (r, "rack_new"); }
    { detec::RackProcessor r;
      for (int i = 0; i < (int) detec::RackProcessor::rackPresets().size(); ++i)
          if (String (detec::RackProcessor::rackPresets()[(size_t) i].name) == "POP LEAD") r.applyRackPreset (i);
      run (r, "rack_mix"); }
    for (int i = 0; i < (int) detec::PatchProcessor::patchPresets().size(); ++i)
    {
        detec::PatchProcessor pp; pp.applyPatchPreset (i);
        run (pp, (i == 3 ? "patch" : ("patchtest" + String (i)).toRawUTF8()));
    }
    return 0;
}
