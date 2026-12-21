# Audioverarbeitung: Lautstärkeanpassung und Audio-Effekte

[English](audio-processing.md) | **Deutsch**

*Dies ist die deutsche Übersetzung der [englischen Fassung](audio-processing.md). Im Zweifelsfall ist die englische Fassung maßgeblich.
Die Bezeichnungen der Bedienelemente sind wie in der (englischsprachigen) Oberfläche angegeben.*

Zurück zur [README](../../README.de.md) · [Dokumentationsübersicht](../README.de.md)

## Inhaltsverzeichnis
<!-- TOC -->
* [Überblick](#überblick)
* [Automatische Lautstärkeanpassung](#automatische-lautstärkeanpassung)
* [Audio-Effekte](#audio-effekte)
    * [Ein- und Ausschalten](#ein--und-ausschalten)
    * [Presets](#presets)
    * [User-Presets](#user-presets)
    * [Welches Preset ist aktiv?](#welches-preset-ist-aktiv)
    * [Einstellungen](#einstellungen)
    * [Dynamics: Kompression und Expansion](#dynamics-kompression-und-expansion)
    * [Stereobreite](#stereobreite)
    * [Reverb (Hall)](#reverb-hall)
    * [Tipps](#tipps)
* [Technische Hinweise](#technische-hinweise)
<!-- TOC -->

## Überblick

DABstar kann das dekodierte Audiosignal in zwei Stufen bearbeiten, die einzeln oder gemeinsam nutzbar sind:

1. Die **automatische Lautstärkeanpassung** hält verschiedene Dienste und Sendungen auf etwa gleicher Lautheit.
2. Die **Audio-Effekte** verändern den Klang: Dynamik (Kompression oder Expansion), Bässe, Höhen, Stereobreite und Hall.
   Fertige Presets decken typische Anwendungen ab, z. B. einen Nachtmodus, einen Mono-Schalter oder bessere Sprachverständlichkeit.

Das Signal durchläuft diese Schritte:

```
dekodiertes Audio → Lautstärkeanpassung → Bässe/Höhen → Stereobreite → Dynamik → Hall → Limiter → Ausgabe
                                          └─────────────────── Audio-Effekte ───────────────────┘
```

Beide Stufen werden in der Gruppe **Audio** des Konfigurationsfensters eingestellt.
Im Hauptfenster schaltet die kleine Schaltfläche **L** die Lautstärkeanpassung und die Schaltfläche **E** die Audio-Effekte ein und aus (untere Zeile, rechts neben der Pegelanzeige).
Alle Bedienelemente haben Tooltips mit weiteren Erklärungen und ihren Standardwerten.

## Automatische Lautstärkeanpassung

Verschiedene Dienste (und Sendungen) werden oft mit recht unterschiedlicher Lautheit ausgestrahlt. Die automatische Lautstärkeanpassung passt die Lautstärke so an,
dass die Lautheit nahe einem Zielwert bleibt. Eingeschaltet wird sie mit „Automatic volume leveling“ im Konfigurationsfenster oder mit der Schaltfläche **L**
im Hauptfenster.

- Die Kurzzeit-Lautheit (EBU R128 / ITU-R BS.1770) wird gemessen, und die Verstärkung wird langsam an die Ziel-Lautheit angepasst.
- Leiser regeln geht schneller als lauter regeln, und nach einem Dienstwechsel passt sich die Verstärkung schnell an.
- Bei Stille und Sprechpausen wird die Verstärkung gehalten, sodass Pausen nicht angehoben werden.
- Ein Spitzenbegrenzer (Limiter) verhindert das Übersteuern angehobener Audiosignale.
- Im aktiven Zustand zeigt die Lautheitsanzeige die angewandte Verstärkung in ΔLU (cyan), und die Pegelanzeige zeigt das angepasste Audiosignal.

| Einstellung | Standard | Bereich   | Beschreibung                                          |
|-------------|----------|-----------|-------------------------------------------------------|
| Target      | −14 LUFS | −30 … −10 | Die Lautheit, auf die das Audiosignal angepasst wird  |
| Reaction    | 5 s      | 1 … 30    | Wie schnell die Verstärkung Lautheitsänderungen folgt |
| Max. cut    | 15 dB    | 0 … 30    | Maximale Absenkung für lautes Audio                   |
| Max. boost  | 10 dB    | 0 … 20    | Maximale Verstärkung für leises Audio                 |

Die Lautstärkeanpassung arbeitet über längere Zeiträume (Sekunden) und gleicht Unterschiede zwischen Diensten und Sendungen aus.
Die Dynamik der Audio-Effekte arbeitet über kurze Zeiträume (Millisekunden) und gleicht laute und leise Stellen innerhalb von Musik oder Sprache aus.

## Audio-Effekte

Vorbild für die Audio-Effekte war der „Nachtmodus“ älterer Surround-Verstärker: Laute Stellen werden leiser und leise Stellen lauter,
sodass man nachts nicht nachregeln muss, und der Klang wird dumpfer und schmaler, als hörte man die Musik von weiter weg.
Sie können aber mehr, z. B. auf Mono schalten, die Sprachverständlichkeit verbessern oder einen dezenten Hall hinzufügen.

### Ein- und Ausschalten

- Konfigurationsfenster: Kontrollkästchen **Audio effects**.
- Hauptfenster: **Linksklick** auf die Schaltfläche **E** schaltet ein und aus (violett: ein, grau: aus).
- Hauptfenster: **Rechtsklick** auf die Schaltfläche **E** öffnet ein Menü mit allen Presets.
  Das Preset, das den aktuellen Einstellungen entspricht, ist abgehakt, und die Wahl eines Presets schaltet die Audio-Effekte auch ein.

Umgeschaltet wird mit einer kurzen Überblendung (100 ms), daher gibt es keine Knackser.
Im ausgeschalteten Zustand läuft das Audiosignal unverändert durch.

### Presets

Die Schaltflächen unter dem Kontrollkästchen **Audio effects** setzen alle Effekt-Parameter auf einmal.
Danach lässt sich jeder Parameter von Hand ändern.

| Schaltfläche | Zweck | Dynamics | Threshold | Attack | Release | Bass | Treble | Width | Reverb |
|--------------|-------|:--------:|:---------:|:------:|:-------:|:----:|:------:|:-----:|:------:|
| Neutral | Alle Effekte neutral, der Klang bleibt unverändert, ein guter Ausgangspunkt für eigene Einstellungen | Off | −30 dB | 5 ms | 250 ms | 0 dB | 0 dB | 100 % | 0 % |
| Night   | Nachtmodus: gleichmäßige Lautstärke, weichere Bässe, etwas dumpfer und schmaler mit einem Hauch Raum | 3:1 | −30 dB | 5 ms | 250 ms | −7 dB | −5 dB | 70 % | 30 % |
| Mono    | Beide Kanäle bekommen dasselbe Signal, sonst ändert sich nichts | Off | −30 dB | 5 ms | 250 ms | 0 dB | 0 dB | 0 % | 0 % |
| Speech  | Klare Sprache (Wortbeiträge, Nachrichten) bei Umgebungslärm oder geringer Lautstärke | 5:1 | −36 dB | 5 ms | 250 ms | −8 dB | +2 dB | 100 % | 0 % |
| Far     | Musik von weit weg, dumpf, ohne Druck, mit Hall | Off | −30 dB | 5 ms | 250 ms | −10 dB | −8 dB | 70 % | 75 % |
| Punch   | Gibt stark komprimierten Sendungen etwas Lebendigkeit zurück | 1:1.25 | −6 dB | 5 ms | 250 ms | +2 dB | +2 dB | 100 % | 0 % |

### User-Presets

Die sechs Schaltflächen **User 1** … **User 6** unter den Presets speichern eigene Einstellungen:

- **Rechtsklick** auf eine User-Schaltfläche: **Save current settings to User n** speichert alle Effekt-Parameter in dieser Schaltfläche.
  **Clear User n** leert sie wieder.
- **Linksklick** lädt die gespeicherten Einstellungen.
- Eine leere User-Schaltfläche hat ausgegrauten Text, ein Klick darauf bewirkt nichts.
- Gespeicherte User-Presets erscheinen auch im Preset-Menü der Schaltfläche **E** im Hauptfenster (unter einem Trennstrich).

Die User-Presets stehen in der Einstellungsdatei `~/.config/dabstar/settings03.ini` (Gruppe `[AudioEffectsUserPresets]`).
**Set to Defaults…** behält sie, außer die Option **Clear audio effects user presets** ist gewählt.

### Welches Preset ist aktiv?

Die Schaltfläche des Presets, dessen Werte genau den aktuellen Einstellungen entsprechen, ist violett, alle anderen sind grau.
Ist keine Schaltfläche violett, sind eigene Einstellungen aktiv.
Das wird nur aus den aktuellen Werten abgeleitet: Ändert man einen Wert von Hand, verschwindet die Markierung, und stellt man die Werte eines Presets wieder ein, kommt sie zurück.
Das Preset-Menü der Schaltfläche **E** zeigt denselben Zustand mit einem Häkchen.

### Einstellungen

| Einstellung | Standard | Bereich          | Beschreibung |
|-------------|----------|------------------|--------------|
| Dynamics    | Off      | 1:2 … Off … 20:1 | Kompression (2:1 … 20:1) oder Expansion (1:1.25 … 1:2), siehe [unten](#dynamics-kompression-und-expansion) |
| Threshold   | −30 dB   | −60 … 0 dB       | Pegel, ab dem die Dynamikbearbeitung einsetzt. Nur einstellbar, wenn Dynamics nicht Off ist |
| Attack      | 5 ms     | 1 … 200 ms       | Wie schnell die Dynamik auf steigenden Pegel reagiert. Nur einstellbar, wenn Dynamics nicht Off ist |
| Release     | 250 ms   | 10 … 2000 ms     | Wie schnell die Dynamik sinkendem Pegel folgt. Nur einstellbar, wenn Dynamics nicht Off ist |
| Bass        | 0 dB     | −20 … +6 dB      | Kuhschwanzfilter unterhalb von etwa 150 Hz. Negative Werte vermeiden dröhnende Bässe und klingen entfernter |
| Treble      | 0 dB     | −20 … +6 dB      | Kuhschwanzfilter oberhalb von etwa 4,5 kHz. Negative Werte klingen dumpfer und entfernter |
| Width       | 100 %    | 0 … 200 %        | Stereobreite: 100 % unverändert, kleinere Werte machen das Stereobild schmaler, 0 % ergibt Mono, größere Werte machen es breiter, siehe [unten](#stereobreite) |
| Reverb      | 0 %      | 0 … 100 %        | Anteil eines dunklen, diffusen Halls, siehe [unten](#reverb-hall) |

### Dynamics: Kompression und Expansion

Das Verhältnis (Ratio) gibt an, um wie viele dB sich der Eingangspegel ändern muss, damit sich der Ausgangspegel um 1 dB ändert.

**Kompression** (2:1, 3:1, 5:1, 8:1, 20:1): Pegel oberhalb des Thresholds werden abgesenkt. Bei 3:1 kommt eine Stelle, die 9 dB über dem Threshold liegt, nur noch 3 dB darüber heraus.
Eine Ausgleichsverstärkung (Makeup Gain) hebt danach alles so an, dass ein Pegel von −12 dBFS seine Lautheit behält: Laute Stellen werden leiser, leise Stellen lauter.
Liegt der Threshold über −12 dBFS, gibt es keine Ausgleichsverstärkung, und nur die lautesten Spitzen werden abgesenkt.
Stille und Rauschen unterhalb von etwa −55 dBFS werden nicht angehoben (Noise-Expander).

| Ratio | Wirkung |
|-------|---------|
| 2:1   | Sanfte Kompression |
| 3:1   | Deutliche Kompression, gut zum Hören in der Nacht |
| 5:1   | Starke Kompression |
| 8:1   | Sehr starke Kompression |
| 20:1  | Fast ein Limiter, alle Stellen sind etwa gleich laut |

Oberhalb von 5:1 ändert sich die Dynamik kaum noch, aber die Nebenwirkungen nehmen zu: hörbares „Pumpen“ nach lauten Stellen, angehobenes Rauschen in leisen Stellen
und ein flacher, ermüdender Klang. Die hohen Verhältnisse sind für sehr geringe Lautstärken oder laute Umgebungen gedacht.

**Expansion** (1:1.25, 1:1.5, 1:2): das Gegenteil. Pegel oberhalb des Thresholds bleiben unverändert, leisere Stellen werden abgesenkt (um höchstens 24 dB), die Dynamik wird also größer.
Eine milde Expansion (1:1.25) gibt stark komprimierten Sendungen etwas Druck zurück. Starke Expansion klingt unnatürlich:
Sprache wird sprunghaft, leise Stellen verschwinden fast, und das Audio wird insgesamt leiser.

**Threshold, Attack und Release:**

- **Threshold**: Je niedriger, desto mehr Stellen werden komprimiert (bzw. desto weniger expandiert).
- **Attack**: Kurze Zeiten fangen laute Stellen schnell ab. Lange Zeiten lassen kurze Transienten (z. B. Schlagzeug) durch, das erhält mehr Druck.
  Spitzen fängt der Limiter nach der Dynamik immer ab.
- **Release**: Kurze Zeiten heben leise Stellen nach lauten schnell wieder an, können aber hörbares Pumpen und Verzerrungen tiefer Töne verursachen.
  Lange Zeiten klingen ruhiger, aber leise Stellen nach lauten bleiben eine Weile zu leise.

### Stereobreite

Die Stereobreite verändert das Seitensignal (die Differenz zwischen links und rechts), das Mittensignal (z. B. eine Stimme in der Mitte) bleibt unverändert.

- **Unter 100 %** wird das Stereobild schmaler, 0 % ergibt Mono.
- **Über 100 %** wird es breiter, bei 200 % wird das Seitensignal verdoppelt (+6 dB). Breit produzierte Musik klingt dann räumlicher,
  besonders mit Kopfhörern oder eng stehenden Lautsprechern. Etwa 120 … 150 % sind meist sinnvoll, darüber klingt es oft künstlich.

Bei Mono-Sendungen (viele Wortprogramme) bewirkt die Verbreiterung nichts, da sie kein Seitensignal haben.
DAB+-Dienste mit niedriger Bitrate (unter etwa 64 kbit/s) nutzen oft HE-AAC v2 mit „Parametric Stereo“, bei dem der Stereoeindruck im Empfänger erzeugt wird.
Die Verbreiterung betont dessen Artefakte und das Rauschen im Seitensignal, das klingt eher verwaschen als breit.
Bei starker Verbreiterung kann die Stereokorrelation im Hauptfenster unter 0 fallen, und die Mitte (Stimme) wird dünn.

Der Hall wird von der Stereobreite nicht verändert.

### Reverb (Hall)

Der Hall ist dunkel und diffus (kurze Vorverzögerung, stark gedämpfte Höhen) und stereo, auch bei einem Mono-Eingang.
Zusammen mit abgesenkten Bässen und Höhen klingt es, als hörte man die Musik aus der Ferne.

Mit steigendem Wert wird der Direktschall leiser und der Hall lauter, die Lautheit bleibt etwa gleich.
Die Skala ist bei kleinen Werten feiner, sodass sich ein dezenter Raumeindruck leicht einstellen lässt:

| Reverb | Hallpegel | Direktschall |
|-------:|----------:|-------------:|
| 0 %    | aus       | 0 dB         |
| 10 %   | −36 dB    | 0 dB         |
| 30 %   | −17 dB    | −0,1 dB      |
| 50 %   | −8,5 dB   | −0,7 dB      |
| ~70 %  | −3 dB     | −3 dB        |
| 100 %  | 0 dB      | aus (nur Hall) |

### Tipps

- **Nachts oder bei geringer Lautstärke**: Preset **Night**. Stechen laute Stellen noch heraus, 5:1 oder einen niedrigeren Threshold versuchen.
- **Mono**: Preset **Mono**, z. B. bei schwachem Stereosignal oder einem einzelnen Lautsprecher.
- **Breiterer Klang**: Width auf etwa 120 … 150 % stellen (bei Stereomusik mit guter Bitrate).
- **Wortbeiträge und Nachrichten**: Preset **Speech**, auch hilfreich bei Umgebungslärm.
- **Entfernter Klang**: Preset **Far**, mehr Hall ergibt mehr Entfernung.
- **Stark komprimierte Pop-Sender**: Preset **Punch** gibt etwas Lebendigkeit zurück.
- Lautstärkeanpassung (**L**) und Audio-Effekte (**E**) lassen sich gemeinsam nutzen: Die Anpassung gleicht Dienste aus, die Effekte formen den Klang.

## Technische Hinweise

- Die Bass- und Höhenfilter sind Biquad-Kuhschwanzfilter („Audio EQ Cookbook“, Flankensteilheit S = 1).
- Die Stereobreite wird in Mitte/Seite-Darstellung geändert, Änderungen von Breite und Hall werden geglättet (50 ms).
- Die Dynamik nutzt eine stereo-gekoppelte Spitzenwert-Hüllkurve (beide Kanäle bekommen dieselbe Verstärkung, damit das Stereobild nicht wandert) mit einem weichen Knie von 6 dB.
- Der Hall ist ein Hall nach Art von Freeverb (8 Kammfilter und 4 Allpassfilter je Kanal, 25 ms Vorverzögerung, etwa 1,5 s Nachhallzeit).
  Er wird mit dem Mittensignal gespeist, die Ausgänge links und rechts sind dekorreliert.
  Direktschall und Hall werden leistungsgleich überblendet, mit dem quadrierten Reverb-Wert.
- Ein Limiter (Grenze −1 dBFS, 50 ms Release) fängt Transienten ab, denen die Dynamik nicht folgen kann.
