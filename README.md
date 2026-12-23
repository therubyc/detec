# Detec

Eigene Audio-Effekte (JUCE 8, VST3 + Standalone).

| Plugin | Was |
|---|---|
| **Detec Drive** | Sättigung, Oberfläche wie im Mockup, 8 Charaktere, 6 Presets |
| **Detec Patch** | Freie Verkabelung à la Patchbay: 8 Knoten, Kabel inkl. Rückkopplung, 4 Mod-Quellen, 16 Mod-Kabel, 7 Patch-Presets |
| **Detec Rack** | 4 Slots in Serie, jedes Modul in jeden Slot: Drive, Gate, Echo, Pan |

## Bauen (Windows)
Doppelklick auf `build.bat`. Beim ersten Mal lädt CMake JUCE 8.0.15 herunter.
Danach in Ableton: Einstellungen → Plug-ins → "VST3 Custom Folder" auf
`build/DetecRack_artefacts/Release/VST3` (bzw. `DetecDrive_…`) setzen, oder die .vst3 nach
`C:\Program Files\Common Files\VST3` kopieren. Bei einem Update Ableton neu scannen lassen.

## Module
- **Drive**: IN → Low Cut → Tone → Drive (4× Oversampling) → High Cut → Mix → Output.
  Charaktere: Tube, Tape, Fold (Detec) sowie Density, Spiral, Purest, Mojo, DeRez (Airwindows, MIT).
  ALGO A/B im Display (ziehen, Doppelklick = Standard) ändern ihre Bedeutung je Charakter (z. B. Bias/Sag, Density/Highpass, Rate/Rez).
  SUPERNOVA = +20 dB, ANTI = nur hören, was die Sättigung hinzufügt, RAW = ohne Oversampling, IN/OUT = knackfreier Bypass,
  LINK = Output folgt dem Drive. Das rote Display zeigt Preset und den zuletzt bewegten Wert.
- **Gate**: 16 Steps im Display zeichnen, 16 Presets (◀ ▶) plus RAND. Modi Gate / Trem / Pan,
  Rate 1/8 – 1/32 inkl. Triolen, Length, Attack, Release, Swing, Mix. Synchron zur DAW.
- **Filter**: eigener Analog-Kern mit 4 Schaltungen (Ladder, Diode, OTA, MS) mit Bauteil-Toleranz, Drift, Rauschboden und
  2× interner Rate; Reso über 1.0 = Selbstoszillation. LP/BP/HP mit 12 oder 24 dB, Drive im Loop. Bewegt von LFO (Sinus, Dreieck, Up, Down, Square, synchron),
  Hüllkurve (Auto-Wah), Zufalls-Steps oder NOTES (Steps in Moll-Pentatonik, damit der singende Filter Melodien spielt), mit GLIDE; Depth ±4 Oktaven, Sens, Glide, Mix, Output. 22 Presets, davon 8 mit Selbstoszillation.
- **Dual Filter**: zwei Filter A (weiß) und B (rot), seriell oder parallel, eine Modulation für beide;
  B FOLLOW = 1 gleich, −1 gegenläufig. 16 Presets.
- **Pan**: Auto-Panner. AUTO läuft im Takt (1/1 – 1/8T, Sinus, Dreieck, Rechteck, Rampe, Zufall),
  TRIGGER springt bei jedem Treffer über der Threshold auf die andere Seite. Depth, Center, Phase, Smooth, Mix.
- **Echo**: TIME synchron (1/32 – 1/1 inkl. Triolen/punktiert) oder frei 1 ms – 2,5 s (SYNC aus).
  10 Stile mit eigener Klangfarbe, Wow/Flutter, Rauschen und Sättigung: Studio, Loop, Tube, Bucket, Pedal, Oil, Cassette, Digi, Lofi, Clean.
  Modi Single, Dual (eigene Zeit rechts via SPREAD), Ping und Rhythm (8 Tap-Muster wie Gallop, Clave, Bounce, Shuffle, Stutter).
  Feedback bis 115 %, Saturation, Wobble, Diffuse (Richtung Hall), Groove (Shuffle), Feel (rush/drag), Low/High Cut im Loop,
  Duck, Freeze, Mix. 28 Presets. Höhere Frontplatte mit Tap-Display.

## Detec Patch
- 8 Knoten, jeder mit beliebigem Modul. Kabel vom Ausgang (rechte Buchse) zum Eingang (linke Buchse) ziehen,
  dasselbe Kabel nochmal ziehen = entfernen, Rechtsklick auf einen Eingang = alle Kabel dort lösen.
- Mehrere Kabel in einen Eingang werden gemischt; ein leerer Knoten reicht Audio durch (Merge-Punkt).
- Kabel zurück zu einem früheren Knoten = Rückkopplung (amber), mit Schutz gegen Aufschaukeln.
- 4 Mod-Quellen (LFO, Follow, Random, synchron), von der amber Buchse auf jeden Knopf ziehen = Mod-Kabel;
  Stärke und Löschen rechts in MOD CABLES. Moduliert wird im Regelweg des Knopfs.
- Knoten anklicken = seine volle Frontplatte unten.
## Presets
Jedes Modul hat Presets (◀ ▶ im Display oben): Drive 14, Gate 16, Echo 12, Pan 12 – von dezent bis kaputt.
Dazu 10 Rack-Presets, die alle vier Slots auf einmal setzen (Trance Chop, Dub Station, Lofi Bounce, Broken Radio …).
`tests/Render.cpp` + `tests/make_sources.py` rendern jedes Preset als Hörbeispiel.

## Rack
- Pro Slot SER/PAR: PAR läuft parallel zum Slot darüber (gleicher Eingang, Ausgänge gemittelt, Laufzeiten ausgeglichen).
- Slot am Namen (SLOT n) greifen und auf einen anderen Slot ziehen = verschieben. Oben zeigt das Display die Signalkette.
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
Airwindows-Algorithmen (Density, Spiral, PurestDrive, Mojo, DeRez): Copyright (c) Chris Johnson, MIT-Lizenz, siehe licenses/AIRWINDOWS-LICENSE.txt. Der Hinweis muss in jeder veröffentlichten Version mitgeliefert werden.
