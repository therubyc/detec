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

## DDs Claude Mix (v0.14): fertige Channel-Strips
73 Rack-Presets zum Draufziehen und Loslegen, nach Instrument sortiert und gleich laut wie das Original
(damit du fair vergleichst). Klick auf den Preset-Namen im Rack öffnet den Browser:
**DDS CLAUDE MIX** > Vocals (16), Drums (18), Bass (9), Gitarren (8), Keys und Synths (10), Busse und Master (10), FX Returns (2).
Danach die älteren Bänke: Detec Classics, Airwindows Racks, Console, Themed.
So benutzt du sie: Preset auf die passende Spur, dann nur noch zwei Dinge nachstellen:
1. **Comp THRESHOLD**, bis die GR-Anzeige bei lauten Stellen etwa 3-6 dB zeigt (deine Spur ist lauter oder leiser als unsere Testspur).
2. **RACK OUT** oder den Ableton-Fader für die Balance.
FX Returns gehören auf einen Return-Kanal (100 % nass). ANALOG SUM nutzt Console Buss: dann Console Ch als letztes auf die Spuren.

### EQ
LOW CUT (20 = aus), LOW (Shelf) + LOW FREQ, LOW MID / HIGH MID (Glocken) mit FREQ und Q, HIGH (Shelf) + HIGH FREQ,
HIGH CUT (22k = aus), OUTPUT. CHARACTER: Clean (neutral), British (weich, warm), American (punchy, Glocken werden schmaler,
je mehr du drehst), Tube (breite Shelves, Röhrenwärme; der Trick „Bass gleichzeitig boosten und knapp darüber absenken“
ist das Preset TUBE LOW TRICK). Die Kurve ist im Display zu sehen. 34 Presets nach Instrument.

### Comp
THRESHOLD (wo er anfängt), STYLE, RATIO, ATTACK (langsam = Schlag kommt durch = Punch), RELEASE (schnell = Energie,
langsam = ruhig), MAKEUP, KNEE, SC LOW CUT (Bass löst nicht aus, kein Pumpen), MIX (Parallel-Kompression).
STYLE: **VCA** sauber und punchy (Busse, Drums), **FET** schnell und aggressiv (Vocals, Rooms), **Opto** weich, lässt nach
starker Kompression langsamer los (Vocals, Bass), **Vari-Mu** sanft, wird mit mehr Pegel stärker, warm (Mix-Bus).
Display: GR = wie viel er gerade wegnimmt, OUT = Ausgangspegel. Crush hat dieselbe Anzeige. 26 Presets.

## Eigene Effekte (v0.13)
- **Prism** (Kristall-Echo): schneidet den Klang in Stücke und schickt sie zurück.
  PITCH = Verschiebung in Halbtönen, SPLICE = Stücklänge (kurz = Glitzern, lang = Phrasen), DELAY frei oder im Takt,
  RECYCLE = Rückführung (sie klettern Runde für Runde weiter), REVERSE = rückwärts, FINE = Verstimmung in Cent,
  SPREAD = links/rechts verschieden, TONE = dunkler, MIX.
- **Phase** (Phaser): DEPTH = wie weit, SOURCE = LFO / ENV (folgt deiner Lautstärke) / STEPS, RATE im Takt oder FREE + HZ,
  STAGES 4–16 (mehr = tiefer, mehr Jet), CENTER, FEEDBACK (singt; negativ = hohle Kerben), COLOR Vintage = warm sättigend,
  SPREAD = Stereo-Versatz, MIX (0.5 = klassisch).
- **Shift** (Verbreiterer): DETUNE = wie weit verstimmt (bis 30 Cent), STYLE I still / II atmend / III tief,
  DELAY = wie spät die Kopien kommen, FOCUS = Bass bleibt mittig, MIX.
- **Plate** (Plattenhall): DECAY = Länge, PREDELAY = Lücke vor dem Hall, DAMPING = Höhen sterben schneller,
  TONE = Helligkeit rein, LOW CUT = Matsch raus, MOTION = Bewegung, weniger metallisch, MIX.
- **Crush** (Quetsch-Kompressor): CRUSH = wie hart, DARKNESS = Höhen zähmen, RELEASE schnell = pumpt,
  CHARACTER Grind / Punch (lässt die Schläge zuerst durch), MIX für Parallel-Kompression, OUTPUT.
- **Alter** (Tonhöhe + Formant): PITCH = Note in Halbtönen, FORMANT = Stimmcharakter (runter = größer, hoch = kleiner),
  MODE Transpose / Robot (fester Ton), DRIVE, MIX (halb = Harmonie mit sich selbst), OUTPUT.
  Für einzelne Stimmen oder Linien gedacht (erkennt die Tonhöhe). Hat ca. 70 ms Latenz, die Ableton automatisch ausgleicht.

Die Modulauswahl ist jetzt nach Kategorien sortiert: Drive & Dirt, Filter & EQ, Dynamics, Modulation, Delay & Echo,
Reverb, Pitch, Console & Color.

## Airwindows-Module (MIT, Chris Johnson)
Original-Algorithmen, automatisch portiert (`tools/port_airwindows.py`). Alle Regler 0..1 wie im Original; dazu
TRIM (Detec-Zusatz, ±12 dB nach dem Effekt), damit Presets gleich laut sind und A/B fair bleibt. Jeder Regler hat
einen Hilfetext im Display (Maus drüber).
- **Capacitor**: weicher Tief-/Hochpass. LOWPASS 1 = offen, kleiner = dunkler. HIGHPASS 0 = offen, größer = dünner.
  NONLIN: laute Stellen verschieben die Filter wie alte Kondensatoren. DRY/WET. Presets: Warm Top, Telephone, Thin Out, Muffled, Breathing.
- **Pressure**: Kompressor mit Vari-Mu-Gefühl. PRESSURE = Stärke (inkl. Makeup), SPEED = Rückstellzeit (hoch = pumpt),
  MEWINESS = Kurve (1 knackig, 0 weich/röhrig), OUTPUT mit Soft-Clipper. Presets: Gentle Glue, Drum Smash, Pump, Vocal Level, Squashed.
- **Point**: Transienten-Former. POINT über Mitte = mehr Anschlag, darunter = weicher/mehr Sustain; INPUT TRIM ±12 dB;
  REACTION = wie kurz ein Anschlag sein muss. Presets: Snappy Drums, Soft Hits, Click, Sustain.
- **Galactic**: riesiger dunkler Hall. BIGNESS = Größe, REPLACE = Fahnenlänge (niedrig = endlos), BRIGHTNESS, DETUNE = Schweben,
  DRY/WET. Presets: Space Pad, Dark Room, Endless, Bright Hall, Full Wet.
- **ToTape**: ganze Bandmaschine. INPUT = wie heiß aufs Band, SOFTEN = Höhen runden, HEAD B = Bass-Buckel des Tonkopfs,
  FLUTTER = Leiern, OUTPUT, DRY/WET. Presets: Clean Tape, Hot Tape, Worn Machine, Bass Bump.

### Konsolen
- **Console Ch / Console Buss** (Console7): ein Paar. So benutzt du es in Ableton:
  1. Auf **jede** Spur ein Detec Rack mit *Console Ch* (am besten als letztes Gerät der Spur).
  2. Den Ableton-Spurfader auf 0 dB lassen und stattdessen mit **FADER** im Console Ch mischen (0.772 = keine Pegeländerung).
  3. Auf den **Master** genau ein Detec Rack mit *Console Buss* (als erstes Gerät auf dem Master).
  Channel „kodiert“ jede Spur, Buss „dekodiert“ die Summe: die Spuren addieren sich wie auf einem analogen Pult
  (mehr Tiefe, besserer Zusammenhalt). Eine Spur allein klingt fast unverändert, das ist Absicht.
  Gruppen: Console Ch auf die Spuren in der Gruppe, Console Buss auf die Gruppe, und die Gruppe selbst bekommt wieder ein Console Ch.
  Nicht mischen mit anderen Konsolen-Paaren auf denselben Spuren.
  **Goldene Regel: nach Console Ch ändert nichts mehr den Pegel** (kein Effekt danach, Rack OUT 0 dB, Ableton-Fader 0 dB),
  **vor Console Buss auch nicht.** Das Rack prüft das selbst: Sobald ein Console-Modul drin ist, erscheint unter dem Kopf eine
  Zeile. Türkis = alles richtig (mit Erinnerung an die Regel), Amber = falsch (z. B. ein Slot nach Console Ch, Rack OUT nicht 0 dB,
  Console Buss nicht vorne, Console Ch parallel). **FIX** stellt es mit einem Klick richtig. Console Ch und Buss haben deshalb
  auch keinen TRIM-Regler. Nur den Ableton-Fader kann das Plugin nicht sehen, daran erinnert die Zeile.
  Fertige Rack-Presets: CONSOLE TRACK, DRUMS, BASS, VOCAL, SYNTH (letztes Gerät auf der Spur), CONSOLE GROUP (Gruppe:
  Buss vorne, Ch hinten), CONSOLE MASTER (erstes Gerät auf dem Master). Auf der Hörbeispiel-Seite gibt es einen Vergleich
  „ohne Console / mit Console“ aus drei Spuren.
- **Channel9**: Klang eines einzelnen Pult-Kanals, ohne Paar. CONSOLE wählt Neve (warm), API (punchy), SSL (straff),
  Teac (lofi), Mackie (hell); DRIVE = wie stark. Auf einzelne Spuren oder Gruppen.
- **Buss Colors**: Farbe eines Summen-Busses (Dark, Rock, Lush, Vibe, Holo, Punch, Steel, Tube). Für Gruppen und Master;
  INPUT TRIM hoch = mehr Farbe, OUTPUT TRIM gleicht aus. Preset-Rack *CONSOLE STRIP* = Channel9 > Buss Colors > Air.

### Distortion
- **Tube2**: Röhrenstufe. TUBE = wie viel Röhre, INPUT = wie hart hinein.
- **Mackity**: übersteuerter günstiger Mischpult-Kanal. IN TRIM = wie hart, OUT PAD = Pegel danach.
- **Distortion**: fünf Clipper (Density fett, Drive klassisch, Spiral weich, Mojo laut/rund, Dyno spitz). INPUT ist der Drive-Knopf,
  DRY/WET für Parallel-Verzerrung.
- **Cabs**: Gitarren-/Bassboxen, gehört **hinter** eine Verzerrung. CAB TYPE, INTENSE, ROOM LOUD (Lautsprecher bricht auf),
  CAB SIZE, OFF AXIS (Mikro von der Seite = dunkler). Preset-Rack *AMP IN A BOX* = Distortion > Cabs > MatrixVerb,
  dort steuert die Lautstärke (FOLLOW) den Drive.

### FX
- **Ensemble**: mehrere Chorus-Stimmen wie eine String-Machine. RANGE = Breite, SPEED = Tempo.
- **Vibrato**: Tonhöhen-Wobble. Mit DEPTH anfangen; FM DEPTH/FM SPEED machen es unregelmäßig (tape-artig);
  INV/WET unter 1 mischt trocken dazu = Chorus/Flanger.
- **Melt**: verschmierte, schmelzende Delay-Wolke. DEPTH = wie stark, RANGE = wie lang.
- **MatrixVerb**: Digital-Hall. ROOM SIZE, FILTER, DAMPING, SPEED + VIBRATO (Schimmern), FLAVOR (glatt bis metallisch), DRY/WET.
- **TapeDelay**: Band-Echo, Zeit frei (nicht synchron). REGEN = Wiederholungen, FREQ + RESO = Farbe und Singen der Echos, FLUTTER.
- **Air**: Höhen-EQ bei 22k/15k/11k, Mitte = neutral. Q = Bandbreite.

### Runde 3 (v0.13)
- **Righteous**: Mixbus-Sättigung, verdichtet auf eine Ziellautheit (TARGET).
- **Desk**: altes Pult hart gefahren. OVERDRIVE, HI CHOKE (Höhen werden bei Lautem gedrückt), POWER SAG, FREQUENCY, OUTPUT, DRY/WET.
- **Coils**: Übertrager. SATURATE, CHEAPNESS (kleiner Trafo: weniger Bass, mehr Mitten), DRY/WET.
- **Interstage**: Klang zwischen zwei analogen Stufen, ohne Regler.
- **Huge**: große Sättigung, NASTY bringt hässliche Obertöne.
- **Gringer**: Gleichrichter-Fuzz eine Oktave höher, ohne Regler.
- **Chamber**: Hallraum mit harten Wänden. LONGNESS, BIGNESS, LITENESS (frühe Reflexionen), DARKNESS, WETNESS.
- **Verbity**: weicher Allround-Hall. BIGNESS, LONGNESS, DARKNESS, WETNESS.
- **DeEss**: nimmt S- und T-Laute raus. INTENSE (in der Mitte anfangen), MAX DS, FREQ (tiefer für tiefe Stimmen).
- **Flutter**: schnelles Bandleiern, ein Knopf.
- **Chorus**: sauberer Stereo-Chorus. DEPTH, SPEED.
- **Taps**: vier saubere Echos ohne Feedback, TIME + Lautstärke je Tap.

Wählbare Modi (Konsole, Farbe, Box, Mode) sind Tasten statt Knöpfe. Lange Erklärungen laufen im Display durch.

## Automation in Ableton (ab v0.12)
Der Host sieht nicht mehr alle Regler aller Module (das waren tausende), sondern pro Slot bzw. Patch-Knoten:
Modul, On, Routing (bzw. Level/Pan im Patch) und **S1 P1…P24**. Diese 24 stehen immer für die Regler des Moduls,
das gerade im Slot ist, und heißen auch so (z. B. „S2 Filter Cutoff“, Wert „1200 Hz“). Rack: ca. 145 statt über 2000 Parameter.
Wechselst du das Modul, zeigen dieselben Parameter die Regler des neuen Moduls; bestehende Automation auf P1…P24 steuert
dann die neuen Regler (wie bei Hardware-Macros). Die Werte aller Module werden trotzdem komplett im Projekt gespeichert,
alte Projekte (v0.11 und früher) werden beim Laden übernommen. Ob Ableton die Namen sofort aktualisiert, ist noch nicht
auf Windows getestet; notfalls Gerät einmal ein-/ausklappen.

## Modulation (Rack und Patch)
- 4 Quellen oben: **LFO** (Welle, synchron), **FOLLOW** (folgt der Lautstärke des Eingangs), **RANDOM** (neuer Wert pro Schritt),
  **STEPS** (8-Step-Muster). RATE = Tempo zur DAW, SHAPE = Wellenform, SMOOTH = gleitet zwischen Werten, UNI = nur nach oben statt um den Knopf herum.
- Amber Buchse auf **jeden** Knopf ziehen = Mod-Kabel. Der Knopf bekommt einen amber Ring, der live zeigt, wohin die Mod ihn gerade schiebt.
- Rack-Presets speichern Mod-Quellen und Mod-Kabel mit. Verschiebst du einen Slot, wandern seine Kabel mit.
- Rechts unter MOD CABLES: Stärke (links der Mitte = umgekehrt) und X zum Löschen. Bis zu 16 Kabel, gespeichert mit dem Projekt.
- Moduliert wird im Regelweg des Knopfs, also klingt ein halber Ausschlag auch bei Cutoff/Zeit nach „halb“.

## Detec Patch
So einfach wie möglich, ohne Kabelsalat:
- **8 Kacheln** (N1–N8): oben Modul wählen, ON, LEVEL (wie laut der Knoten weitergibt) und PAN. Die Zeile FROM zeigt, was ihn speist.
- **Matrix rechts**: Spalte speist Zeile. Klick auf ein Feld = verbinden/trennen. Zeile OUT = was am Ende zu hören ist.
  Amber Felder = Rückkopplung (ein späterer Knoten speist einen früheren); geschützt gegen Aufschaukeln, LEVEL runter zum Zähmen.
- Mehrere Quellen in einen Knoten werden gemischt; ein leerer Knoten reicht durch (Merge-Punkt).
- Kopf: Patch-Presets (◀ ▶), **RANDOM PATCH** (zufälliges, aber spielbares Netz inkl. Mod-Kabeln), **INIT** (alles leer, IN geht direkt auf OUT),
  IN, MIX (trocken ↔ Netz), OUT. Die Zeile darunter erklärt das Preset bzw. den Regler unter der Maus.
- Kachel anklicken = volle Frontplatte des Moduls unten.
- 9 Presets: Chain, Split Bands, Parallel Echoes, Mod Storm, Feedback Garden, Tape Space, Punch and Glue, Glitch Loop, Singing Network.

## Presets
Drive 14, Gate 16, Echo 28, Pan 12, Filter 22, Dual 16, dazu 3–6 Presets pro Airwindows-Modul (19 Module),
138 Rack-Presets: 73 im DDs Claude Mix, dazu 65 ältere (ab Nr. 31 nach Thema: Vocals, Drums, Bass, Synth/Keys, Gitarre, Ambient, Mixbus; teils mit Mod-Kabeln;
leise Presets heben RACK OUT selbst an) und 12 Patch-Presets. Detec Patch gleicht jetzt die Latenz von Alter aus
(das trockene Signal wartet; Wege mit und ohne Alter, die sich mischen, laufen aber weiterhin versetzt). `tests/Render.cpp` + `tests/make_sources.py` rendern jedes Preset als Hörbeispiel.

## Rack
- Pro Slot SER/PAR: PAR läuft parallel zum Slot darüber (gleicher Eingang, Ausgänge gemittelt, Laufzeiten ausgeglichen).
- Slot am Namen (SLOT n) greifen und auf einen anderen Slot ziehen = verschieben. Oben zeigt das Display die Signalkette.
- Modul pro Slot im Dropdown links wählen, ON schaltet den Slot stumm/aktiv, UP/DN tauscht mit dem Nachbarslot
  (alle Einstellungen wandern mit).
- Oben die 4 Mod-Quellen und MOD CABLES (siehe Modulation).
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
