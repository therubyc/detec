# Detec

Eigene Audio-Effekte (JUCE 8, VST3 + Standalone).

| Plugin | Was |
|---|---|
| **Detec Drive** | Sättigung mit eigener Hardware-Oberfläche, 6 Presets |
| **Detec Rack** | 4 Slots in Serie, jedes Modul in jeden Slot: Drive, Gate, Echo |

## Bauen (Windows)
Doppelklick auf `build.bat`. Beim ersten Mal lädt CMake JUCE 8.0.15 herunter.
Danach in Ableton: Einstellungen → Plug-ins → "VST3 Custom Folder" auf
`build/DetecRack_artefacts/Release/VST3` (bzw. `DetecDrive_…`) setzen, oder die .vst3 nach
`C:\Program Files\Common Files\VST3` kopieren. Bei einem Update Ableton neu scannen lassen.

## Module
- **Drive**: IN → Low Cut → Tone → Drive (4× Oversampling, 5 Kennlinien: Smooth, Tube, Tape, Fold, Hard, plus Bias)
  → High Cut → Mix → Output. SUPERNOVA = +20 dB. LINK senkt den Output mit dem Drive (an/aus, nichts versteckt).
- **Gate**: 16 Steps, im Display mit der Maus zeichnen, Patterns A–D. Modi Gate / Trem / Pan,
  Rate 1/8–1/32, Length, Attack, Release, Swing, Mix. Läuft zur DAW synchron (steht die DAW, läuft es frei).
- **Echo**: Zeit synchron (1/16 – 1/2), Feedback bis 110 % (der Loop sättigt), Tone im Loop,
  Engine Tape (Wow, Flutter, Drift, Sättigung) oder Digital, Mono oder Ping, Wobble, Duck, Freeze, Mix.

## Rack
- Modul pro Slot im Dropdown links wählen, ON schaltet den Slot stumm/aktiv, UP/DN tauscht mit dem Nachbarslot
  (alle Einstellungen wandern mit).
- Jeder Parameter jedes Slots ist ein normaler Automations-Parameter in Ableton – damit auch per Ableton-LFO,
  Clip-Hüllkurve usw. steuerbar, ohne Max-for-Live-Mapping-Tricks.

## Code-Aufbau
- `src/core` – DSP: jedes Effekt ist ein `Module` mit Parameter-Liste. Neues Modul = Klasse + Eintrag in `moduleTypes()`.
- `src/ui` – Look (Knöpfe, VFD, Tasten, VU, 7-Segment, Step-Editor) und automatische Modul-Frontplatten.
- `src/plugins` – die zwei Plugins und ihre Editoren.
- `tests/Smoke.cpp` – Rauschtest + Screenshot der Oberflächen (`-DDETEC_TESTS=ON`).

## Bauen über GitHub
Repo pushen → Actions baut Windows und macOS (`.github/workflows/build.yml`), Ergebnis unter "Artifacts".

## Lizenzen
JUCE 8: AGPLv3 oder kommerzielle JUCE-Lizenz (für Closed-Source-Verkauf nötig, siehe juce.com).
Schriften Jost und VT323: SIL Open Font License (assets/OFL-*.txt).
Airwindows-Code (MIT) ist noch nicht enthalten; beim Einbau Copyright-Hinweis von Chris Johnson mitliefern.
