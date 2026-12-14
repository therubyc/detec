# Detec

Eigene Audio-Effekte. Erstes Plugin: **Detec Drive** (v0.1, VST3 + Standalone).

## Bauen (Windows)
Doppelklick auf `build.bat`. Beim ersten Mal lädt CMake JUCE 8.0.15 herunter (dauert ein paar Minuten).
Danach liegt das Plugin unter `build/DetecDrive_artefacts/Release/VST3/Detec Drive.vst3`.
In Ableton: Einstellungen → Plug-ins → "VST3 Custom Folder" auf diesen Ordner setzen, oder die .vst3 nach
`C:\Program Files\Common Files\VST3` kopieren.

## Bauen über GitHub
Repo pushen → Actions baut Windows und macOS automatisch (`.github/workflows/build.yml`),
die fertigen Dateien liegen unter dem Lauf als "Artifacts". Mac-Builds sind unsigniert.

## Signalfluss Detec Drive
IN-Trim → Low Cut → Tone → Drive (4× Oversampling) → High Cut → Mix → Output.
Character: Smooth, Tube (mit Bias), Fold, Hard. Supernova = +20 dB Drive. Kein verstecktes Auto-Gain.
Alle Parameter werden über 20 ms geglättet, damit spätere Modulation nicht knackt.

## Lizenzen
JUCE 8: AGPLv3 oder kommerzielle JUCE-Lizenz (für Closed-Source-Verkauf nötig, siehe juce.com).
Airwindows-Code (MIT) ist noch nicht enthalten; beim Einbau Copyright-Hinweis von Chris Johnson mitliefern.
