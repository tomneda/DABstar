# DABstar

[English](README.md) | **Deutsch**

*Dies ist die deutsche Übersetzung der [englischen README](README.md). Im Zweifelsfall ist die englische Fassung maßgeblich.
Die Bezeichnungen der Bedienelemente sind wie in der (englischsprachigen) Oberfläche angegeben.*

## Inhaltsverzeichnis
<!-- TOC -->
* [Bilder von DABstar](#bilder-von-dabstar)
    * [Hauptfenster](#hauptfenster)
        * [Kopfzeile](#kopfzeile)
        * [Karte „Läuft gerade“](#karte-läuft-gerade)
        * [Dynamic Label und Dynamic Label Plus](#dynamic-label-und-dynamic-label-plus)
        * [Werkzeug-Schaltflächen im Hauptfenster](#werkzeug-schaltflächen-im-hauptfenster)
        * [Untere Zeile: Anzeigen und Messinstrumente](#untere-zeile-anzeigen-und-messinstrumente)
            * [Ampelanzeigen](#ampelanzeigen)
            * [Messinstrumente](#messinstrumente)
        * [Dateiplayer im Hauptfenster](#dateiplayer-im-hauptfenster)
    * [Fenster Ensemble-Liste (Gerätemodus)](#fenster-ensemble-liste-gerätemodus)
    * [Fenster Ensemble-Liste (Dateimodus)](#fenster-ensemble-liste-dateimodus)
    * [Konfigurationsfenster](#konfigurationsfenster)
        * [Sprache der Tooltips](#sprache-der-tooltips)
        * [Set to Defaults](#set-to-defaults)
    * [Fenster Scope, Spektrum, Korrelation, Statistik](#fenster-scope-spektrum-korrelation-statistik)
    * [Fenster FIB-Inhalt](#fenster-fib-inhalt)
    * [Journaline-Fenster](#journaline-fenster)
    * [EPG-Fenster](#epg-fenster)
    * [TII-Liste mit Details der empfangenen Sender](#tii-liste-mit-details-der-empfangenen-sender)
    * [Kartenansicht der empfangenen Sender](#kartenansicht-der-empfangenen-sender)
    * [Dialog zur Programmaktualisierung](#dialog-zur-programmaktualisierung)
    * [Fenster mit Versions- und Copyright-Informationen](#fenster-mit-versions--und-copyright-informationen)
    * [Fenster mit Details zum gewählten Audiodienst](#fenster-mit-details-zum-gewählten-audiodienst)
    * [PRS-Korrelationsfenster über einen ganzen DAB-Rahmen (CIR)](#prs-korrelationsfenster-über-einen-ganzen-dab-rahmen-cir)
    * [Einige der Gerätefenster](#einige-der-gerätefenster)
* [Releases](#releases)
* [Einführung und Geschichte](#einführung-und-geschichte)
* [Ensemble-Liste](#ensemble-liste)
    * [Zwei Betriebsarten](#zwei-betriebsarten)
    * [Bedienelemente](#bedienelemente)
    * [Favoriten und Notizen](#favoriten-und-notizen)
    * [Farbcodierung in der Tabelle](#farbcodierung-in-der-tabelle)
    * [Filter-Chips](#filter-chips)
    * [Gespeicherte Daten pro Ensemble](#gespeicherte-daten-pro-ensemble)
* [Dienstliste](#dienstliste)
    * [Filter-Chips und Filtertext](#filter-chips-und-filtertext)
    * [Favoriten](#favoriten)
    * [Sortierung](#sortierung)
    * [Ziel-Schaltfläche](#ziel-schaltfläche)
    * [Aktion am Dateiende (Stop / Loop / ANS)](#aktion-am-dateiende-stop--loop--ans)
    * [Schnelle Dateiwiedergabe](#schnelle-dateiwiedergabe)
    * [Deep Scan von Dateien](#deep-scan-von-dateien)
    * [Hinweise zum Suchlauf](#hinweise-zum-suchlauf)
* [EPG (Elektronischer Programmführer)](#epg-elektronischer-programmführer)
* [Speichern von Slides, MOT-Objekten und EPG](#speichern-von-slides-mot-objekten-und-epg)
* [ETI-Dateiwiedergabe](#eti-dateiwiedergabe)
* [Drag and Drop](#drag-and-drop)
* [Kohärente Demodulation](#kohärente-demodulation)
* [Iterative Viterbi- und Reed-Solomon-Dekodierung (DAB+)](#iterative-viterbi--und-reed-solomon-dekodierung-dab)
* [Automatische Lautstärkeanpassung](#automatische-lautstärkeanpassung)
* [Audio-Effekte](#audio-effekte)
* [Konfigurations- und Datendateien](#konfigurations--und-datendateien)
* [Installation unter Linux aus dem aktuellen Mainline-Stand](#installation-unter-linux-aus-dem-aktuellen-mainline-stand)
* [Lizenzen](#lizenzen)
    * [OpenStreetMap](#openstreetmap)
    * [Landesflaggen](#landesflaggen)
    * [Journaline](#journaline)
<!-- TOC -->

Ausführlichere Dokumente (Audioverarbeitung, kohärente Demodulation, Bauen) sind in der [Dokumentationsübersicht](docs/README.de.md) aufgeführt.
Die Änderungen der einzelnen Versionen stehen in den (englischen) [Versionshinweisen](docs/release-notes/README.md).

---

## Bilder von DABstar

### Hauptfenster

![](res/for_readme/mainwidget.png)

(Fahren Sie mit der Maus über die Elemente, um Tooltip-Informationen zu erhalten.)

Das Hauptfenster gliedert sich in eine Kopfzeile, die Dienstliste auf der linken Seite, rechts die Karte „Läuft gerade“ mit dem Slide, die Werkzeugleiste
und den Dynamic-Label-Bereich sowie eine untere Zeile mit Anzeigen, Messinstrumenten und der Lautstärkeregelung.
Das Hauptfenster hat keine feste Mindestgröße mehr, der Slide skaliert mit dem Fenster.

#### Kopfzeile

| Element             | Bedeutung                                                                                                                     |
|---------------------|-------------------------------------------------------------------------------------------------------------------------------|
| Logo und Version    | Ein Klick zeigt die [Versions- und Copyright-Informationen](#fenster-mit-versions--und-copyright-informationen)               |
| Ensemblename        | Name des empfangenen Ensembles (der Tooltip zeigt die EId). Darunter: Kanal · Frequenz · Land                                 |
| Signalbalken        | Aus dem SNR abgeleitete Empfangsqualität (5 Balken bei 4 / 7 / 10 / 14 / 18 dB)                                               |
| Sender              | Name des gewählten empfangenen Senders (TII) und eine Zeile mit Entfernung, Richtung, TII-Main-/Sub-ID und dessen Index *i/N*. Mit „Auto. iterate over TII entries“ werden alle empfangenen Sender nacheinander angezeigt |
| EWS                 | Das Ensemble nimmt am Emergency Warning System teil (in Deutschland ASA)                                                      |
| EPG / SI / LOGO     | SPI-Aktivität des Ensembles: Programminformationen, Dienstinformationen und Senderlogos. Dauerhaft: empfangen, flackernd: wird gerade empfangen. Der EPG-Tooltip zeigt den Zeitraum der empfangenen Sendungen |
| Uhr                 | DAB-Zeit mit dem Datum darunter (mit dem Zusatz „UTC“, wenn „Use UTC time“ gewählt ist). Solange keine DAB-Zeit empfangen wird, zeigt sie `--:--:--` |

#### Karte „Läuft gerade“

Die Karte oberhalb des Slides zeigt das Senderlogo (über SPI empfangen, sonst einen farbigen Platzhalter mit den Initialen des Dienstes),
den Dienstnamen (der Tooltip zeigt die SId), den Programmtyp sowie die gerade laufende Sendung aus dem [EPG](#epg-elektronischer-programmführer)
mit ihrer Startzeit, den verbleibenden Minuten und einem Fortschrittsbalken (der Tooltip zeigt auch die nächste Sendung).

Die Statusanzeigen unter dem Dienstnamen sind in zwei Zeilen angeordnet; jede Spalte enthält zusammengehörende Anzeigen
(Subkanal, Audiocodec, Stereo, Audioausgabe, Verkehrsfunk, PAD-Daten, Journaline). Inaktive Anzeigen sind grau dargestellt:

| Anzeige | Bedeutung                                                                                                                                                                                             |
|---------|-------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| 72 kbps | Eingangsbitrate des AAC-Decoders (einschließlich MOT-Daten)                                                                                                                                           |
| EEP 3-A | Der aktuelle (Viterbi-)Fehlerschutzmodus                                                                                                                                                              |
| HE-AAC  | Der verwendete Audiodecoder (DAB+: HE-AAC, DAB: MP2)                                                                                                                                                  |
| SBR     | Ob Spectral Band Replication aktiv ist                                                                                                                                                                |
| Stereo  | Ob der Stereomodus aktiv ist                                                                                                                                                                          |
| PS      | Ob Parametric Stereo aktiv ist                                                                                                                                                                        |
| 48 kSps | Die Abtastrate des Audiosignals                                                                                                                                                                       |
| DRC     | Dynamic Range Control: Der Sender überträgt DRC-Daten (DAB+: im AAC-Datenstrom, nur mit dem FDK-AAC-Decoder erkennbar und nur, wenn auch ein Referenzpegel oder Presentation Mode gesendet wird; DAB: im F-PAD). Die DRC-Daten werden noch nicht auf das Audiosignal angewendet |
| TP      | Traffic Programme: Der Dienst unterstützt Verkehrsdurchsagen (FIG 0/18)                                                                                                                               |
| ANN     | Ob gerade eine Durchsage (Announcement) gesendet wird (FIG 0/19). Ihre Art (z. B. Road Traffic Flash) wird anstelle des Programmtyps angezeigt                                                        |
| SLS     | Slideshow: leuchtet dauerhaft, wenn der Dienst sie signalisiert, flackert während MOT-Slideshow-Daten empfangen werden                                                                                |
| DL+     | Dynamic Label Plus: leuchtet dauerhaft, solange DL-Plus-Tags (z. B. Interpret, Titel) vorliegen, flackert, wenn neue DL-Plus-Daten empfangen werden                                                   |
| JRN     | [Journaline](#journaline-fenster): leuchtet dauerhaft, solange Journaline-Daten vorliegen, flackert, wenn neue Journaline-Daten empfangen werden                                                      |
| ALT     | Alternativen: Der Dienst wird auch über UKW (FM, FIG 0/6 und FIG 0/21) oder in anderen DAB-Ensembles (FIG 0/24 und FIG 0/21) gesendet, nur von manchen Ensembles übertragen. Der Tooltip zeigt die UKW-Frequenzen und die DAB-Kanäle |

#### Dynamic Label und Dynamic Label Plus

Unter dem Slide wird das Dynamic Label in beschrifteten Zeilen angezeigt. Sendet der Dienst Dynamic-Label-Plus-Tags (DL Plus), werden diese ausgewertet:

| Zeile                | Inhalt                                                                                                                                   |
|----------------------|------------------------------------------------------------------------------------------------------------------------------------------|
| Text                 | Der Dynamic-Label-Text                                                                                                                   |
| Artist / Title       | Interpret und Titel des laufenden Songs. Ohne laufenden Song, aber mit Sendungs-Tags zeigen diese Zeilen stattdessen **Programme** und **Host** |
| Homepage             | Anklickbarer Link aus den DL-Plus-Tags (Homepage der Sendung oder Info-URL). Ohne solche Tags wird die erste URL im Text verwendet, wenn in der Konfiguration „Homepage from dyn. label“ gewählt ist |
| More                 | Weitere DL-Plus-Tags (z. B. Album, Komponist, Nachrichten, Wetter, Telefon, E-Mail, …) als „Schlüssel: Text“, wechselnd alle 5 Sekunden  |

Leere Felder werden mit einem abgeblendeten „–“ dargestellt, lange Texte laufen durch. Suchlauffortschritt, Warnungen und Fehlermeldungen (z. B. Geräteprobleme) werden vorübergehend stattdessen in diesem Bereich angezeigt.

#### Werkzeug-Schaltflächen im Hauptfenster

Die Werkzeug-Schaltflächen rechts neben dem Slide sind gruppiert und mit Kurztexten beschriftet (fahren Sie mit der Maus darüber, um Tooltip-Informationen zu erhalten):

| Gruppe       | Schaltfläche | Funktion                                                                                                                              |
|--------------|--------------|---------------------------------------------------------------------------------------------------------------------------------------|
| SERVICE DATA | EPG          | Öffnet den Programmführer (siehe [EPG](#epg-elektronischer-programmführer)). Aktiv, wenn Programmdaten des aktuellen oder anderer Ensembles vorliegen, rot, wenn nur veraltete Daten des aktuellen Ensembles vorliegen |
|              | JRN          | Öffnet das [Journaline](#journaline-fenster)-Fenster, aktiv, sobald Journaline-Daten empfangen werden                                 |
|              | SLS          | Öffnet den Ordner mit den gespeicherten Slides (siehe [Speichern von Slides, MOT-Objekten und EPG](#speichern-von-slides-mot-objekten-und-epg)). Wird gerade ein Slide angezeigt, wird dessen Ordner geöffnet und der Slide ausgewählt |
| RECORDING    | AAC          | Speichert die Audio-Frames (AAC oder MP2) in eine Datei                                                                               |
|              | WAV          | Speichert die Audioausgabe als unkomprimierte PCM-Datei                                                                               |
|              | DYL          | Speichert den Dynamic-Label-Text in eine Datei                                                                                        |
|              | ETI          | Speichert den Ensemble-Inhalt als ETI-Datei (kann wieder abgespielt werden, siehe [ETI-Dateiwiedergabe](#eti-dateiwiedergabe))        |
|              | RAW          | Speichert das rohe Eingangssignal (IQ-Samples) in eine Datei                                                                          |
| ANALYSIS     | AUD          | Zeigt die [Details des gewählten Audiodienstes](#fenster-mit-details-zum-gewählten-audiodienst)                                       |
|              | FIB          | Zeigt die Liste des [FIB-Inhalts](#fenster-fib-inhalt)                                                                                |
|              | CIR          | Zeigt die [Kanalimpulsantwort](#prs-korrelationsfenster-über-einen-ganzen-dab-rahmen-cir) (Channel Impulse Response) eines ganzen DAB-Rahmens |
|              | TII          | Zeigt die detaillierte [TII-Liste](#tii-liste-mit-details-der-empfangenen-sender) (benötigt die Empfängerkoordinaten in der Konfiguration) |
|              | MAP          | Zeigt die [Karte](#kartenansicht-der-empfangenen-sender) der empfangenen Sender                                                       |
|              | SIG          | Zeigt [Spektrum, Konstellation und weitere Ansichten des DAB-Signals](#fenster-scope-spektrum-korrelation-statistik)                  |
|              | SDR          | Zeigt das Bedienfenster des [SDR-Geräts](#einige-der-gerätefenster)                                                                   |

Unter der Dienstliste wählen Sie die Quelle mit **Play files** oder **Play on** (mit der Geräteauswahl), und die Schaltfläche **ENS** öffnet
die [Ensemble-Liste](#ensemble-liste), um Live-Kanäle oder Sample-/ETI-Dateien zu durchsuchen.

Schaltflächen, deren Funktion im aktuellen Zustand nicht nutzbar ist (z. B. kein laufender Kanal, ein laufender Suchlauf oder ETI-Dateiwiedergabe), sind deaktiviert.

#### Untere Zeile: Anzeigen und Messinstrumente

![](res/for_readme/mainwidget_snr_mer.png)

Von links nach rechts: die Schaltfläche **C**/**D** (schaltet zwischen [kohärenter und differentieller Demodulation](#kohärente-demodulation) um), Ampelanzeigen, die Reed-Solomon-Dekodieranzeige, der Umschalter **A/Q**, die Pegelanzeige, die Schaltflächen **L** und **E**,
die Lautheits-/Korrelationsanzeige, Stummschaltung, Lautstärke und die Konfigurationsschaltfläche.

##### Ampelanzeigen

Die Ampelanzeigen liefern in Echtzeit Diagnoseinformationen zu Signalqualität, Synchronisation, Fehlerkorrektur und Audiodekodierung:

| Anzeige   | Bedeutung | Details / Schwellwerte |
|-----------|-----------|------------------------|
| **COH**   | Zustandsanzeige der kohärenten Demodulation *(nur aktiv, wenn die kohärente Demodulation gewählt ist)* | **Grün**: Kanalschätzung bereit, kohärente Demodulation in Verwendung<br>**Rotgelb**: Kanalschätzung noch nicht bereit, differentielle Demodulation in Verwendung<br>**Aus**: Differentielle Demodulation gewählt |
| **FIC**   | Qualitätsanzeige für FIC/FIB (Fast Information Channel/Block) | **Grün**: ≥ 95 % FIB-CRC erfolgreich<br>**Gelbgrün**: ≥ 85 % FIB-CRC erfolgreich<br>**Gelb**: ≥ 65 % FIB-CRC erfolgreich<br>**Rotgelb**: ≥ 45 % FIB-CRC erfolgreich<br>**Rot**: < 45 % FIB-CRC erfolgreich *(wenn nicht grün, ist ein Empfang sehr unwahrscheinlich)* |
| **FRM**   | Qualitätsanzeige für Frame-/Superframe-Synchronisation und Fire-Code-Header | **Grün**: 0 Frame-/Superframe-Fehler<br>**Gelbgrün**: 1 Fehler<br>**Gelb**: 2–3 Fehler<br>**Rotgelb**: 4–5 Fehler<br>**Rot**: > 5 Fehler |
| **RSC**   | Anzeige für Reed-Solomon-/CRC-Fehler *(nur DAB+)* | **Grün**: Fehlerfreier Empfang (keine RS- oder CRC-Fehler)<br>**Gelb**: Fehler erkannt, aber durch Reed-Solomon erfolgreich korrigiert<br>**Rot**: Nicht korrigierbare Fehler (hörbare Aussetzer im Audio) |
| **AAC**   | Qualitätsanzeige für Syntax/Bitstrom der AAC-Kerndekodierung *(nur DAB+)* | **Grün**: 0 AAC-Dekodierfehler<br>**Gelbgrün**: 1 Fehler<br>**Gelb**: 2–3 Fehler<br>**Rotgelb**: 4–5 Fehler<br>**Rot**: > 5 Fehler |
| **ABS**   | Anzeige des Audiopufferzustands (Audio Bit Stream) | **Grün**: Pufferfüllstand normal<br>**Rot**: Pufferfüllstand kritisch (zu niedrig oder zu hoch)<br>**Gelbgrün** / **Rotgelb**: Anpassung der Audiorate aktiv (ca. 1 % Anpassung der Audiogeschwindigkeit) |

##### Messinstrumente

| Element                   | Bedeutung                                                                                                                                       |
|---------------------------|-------------------------------------------------------------------------------------------------------------------------------------------------|
| RS / IT                   | Fehlerrate der DAB+-Reed-Solomon-Codewörter über etwa 3 Sekunden. **RS**: nicht korrigierbare Codewörter nach der ersten Viterbi-Dekodierung, **IT**: nach der [iterativen Dekodierung](#iterative-viterbi--und-reed-solomon-dekodierung-dab) weiterhin nicht korrigierbare Codewörter |
| A/Q                       | Schaltet die Pegelanzeige zwischen Audiopegel (**A**, links/rechts in dBFS) und Signalqualität (**Q**, SNR- und MER-Balkenanzeige) um. Während der ETI-Dateiwiedergabe deaktiviert |
| L                         | Schaltet die [automatische Lautstärkeanpassung](#automatische-lautstärkeanpassung) ein (cyan) oder aus (grau)                                   |
| E                         | Schaltet die [Audio-Effekte](#audio-effekte) ein (violett) oder aus (grau), ein Rechtsklick öffnet das Preset-Menü                              |
| Lautheit / Korrelation    | Oben: Kurzzeit-Lautheit (3 s, EBU R128 / ITU-R BS.1770) in LUFS; bei aktiver Lautstärkeanpassung die angewandte Verstärkung in ΔLU (cyan). Unten: Stereokorrelation von −1 bis +1 (+1: Mono, 0 bis +1: normales Stereo, um 0: sehr breit, unter 0: Phasenprobleme) |

#### Dateiplayer im Hauptfenster

![](res/for_readme/mainwidget_fileplayer.png)

(Hier wird eine ETI-Datei abgespielt, daher sind einige Schaltflächen deaktiviert.)

Wird eine aufgezeichnete IQ-Sample-Datei (RAW, WAV/SDR oder XML) oder eine ETI-Datei (siehe [ETI-Dateiwiedergabe](#eti-dateiwiedergabe)) abgespielt, erscheint
unterhalb der unteren Zeile des Hauptfensters eine Dateiplayer-Leiste (im Gerätemodus ist sie ausgeblendet). Sie zeigt:

| Element                 | Bedeutung                                                                                                     |
|-------------------------|---------------------------------------------------------------------------------------------------------------|
| Dateiname               | Der Pfad der abgespielten Datei (bei zu großer Länge in der Mitte gekürzt, der Tooltip zeigt den vollständigen Pfad) |
| Play/Pause-Schaltfläche | Hält die Wiedergabe der Datei an oder setzt sie fort                                                          |
| Schnell-Schaltfläche    | Spielt die Datei so schnell wie möglich und ohne Ton ab (siehe [Schnelle Dateiwiedergabe](#schnelle-dateiwiedergabe)) |
| Zeit                    | Verstrichene Zeit / Gesamtdauer der Datei                                                                     |
| Positionsschieber       | Zeigt die aktuelle Position innerhalb der Datei. Ziehen Sie den Griff (oder klicken Sie auf die Schiene), um an eine andere Position zu springen |
| Aktion am Dateiende     | Was beim Erreichen des Dateiendes passiert: **Stop**, **Loop** oder **ANS** (siehe [Aktion am Dateiende](#aktion-am-dateiende-stop--loop--ans)) |

Während eines Dateisuchlaufs zeigt die Leiste nur den Fortschritt an, ihre Bedienelemente sind gesperrt.

Dateien und Ordner können auch auf das Hauptfenster oder die Ensemble-Liste gezogen werden, siehe [Drag and Drop](#drag-and-drop).

### Fenster Ensemble-Liste (Gerätemodus)

Die Ensemble-Liste im Geräte-/Kanalsuchlauf-Modus. Die Tabelle zeigt alle bekannten DAB-Kanäle mit ihrem
Suchlaufstatus, Ensemblenamen, Ensemble-ID, ITU-Ländercode, Signalqualität (SNR/MER) und mehr.
Die Farbcodierung verschafft einen schnellen Überblick: Noch nicht durchsuchte Kanäle erscheinen grünlich, erfolgreich durchsuchte
in neutralem Grau, und Kanäle ohne erkennbares Signal sind rot hervorgehoben.

![](res/for_readme/ensemble-list-device.png)

### Fenster Ensemble-Liste (Dateimodus)

Die Ensemble-Liste im Dateiwiedergabe-Modus. Hier können Sie aufgezeichnete DAB-IQ-Sample-Dateien hinzufügen,
sie automatisch durchsuchen lassen und den Überblick behalten, welche Dateien brauchbare DAB-Signale enthalten.
Die Schaltfläche „Remove 'No signals'“ hilft, die Liste von ungültigen Aufnahmen zu bereinigen. Für jeden Eintrag können Favoriten und persönliche Notizen gesetzt werden.

![](res/for_readme/ensemble-list-file.png)

### Konfigurationsfenster

![](res/for_readme/configuration.png)


(Ausführliche Erklärungen finden Sie in den Tooltips, jeder Tooltip zeigt auch den Standardwert.)

Die Einstellungen sind gruppiert in:

| Gruppe            | Einstellungen                                                                                                                    |
|-------------------|----------------------------------------------------------------------------------------------------------------------------------|
| Audio             | Tonausgabe, Verzögerung der Spitzenpegelanzeige, Testton, Verschleierung von Audioaussetzern, die [automatische Lautstärkeanpassung](#automatische-lautstärkeanpassung) und die [Audio-Effekte](#audio-effekte) mit ihren Parametern und Presets |
| Updates           | Automatische Suche nach Updates und manuelle Suche                                                                               |
| General           | Immer im Vordergrund, Schließen ohne Nachfrage, UTC-Zeit, Homepage aus dem Dynamic Label, native Dateidialoge, [Sprache der Tooltips](#sprache-der-tooltips) |
| File Saving       | Basispfad und die Optionen zum [Speichern von Slides, MOT-Objekten und EPG](#speichern-von-slides-mot-objekten-und-epg), natives IQ-Format für RAW-Dumps |
| Signal Processing | [Demodulation](#kohärente-demodulation) sowie Optionen zur DC-/IQ-Korrektur                                                      |
| TII Settings      | TII-Iteration, TII-Kollisionen bei einer Sub-ID, TII-Schwellwert und Laden der TII-Tabelle                                       |
| Home Location     | Breiten- und Längengrad des Empfängers (benötigt für TII-Entfernungen und die Karte)                                             |

#### Sprache der Tooltips

Die Tooltips gibt es auf Englisch und Deutsch. Alle anderen Texte der Oberfläche sind immer englisch, da längere Wörter das Layout stören könnten.
**Tooltip language** in der Gruppe *General* bietet *System* (Standard, verwendet die Sprache des Betriebssystems), *English* und *Deutsch*.
Eine Änderung wirkt erst beim nächsten Programmstart.

#### Set to Defaults

**Set to Defaults…** öffnet einen Dialog, in dem Sie auswählen, was zurückgesetzt werden soll. Mit **Reset and restart** führt DABstar die gewählten Aktionen aus und startet neu.

![](res/for_readme/set-defaults.png)

| Option                                                                | Vorausgewählt |
|-----------------------------------------------------------------------|:-------------:|
| Fenstergrößen und -positionen zurücksetzen                            |     nein      |
| Heimatposition zurücksetzen                                           |     nein      |
| User-Presets der Audio-Effekte löschen                                |     nein      |
| FFTW-Wisdom-Datei löschen (`fftwf_wisdom.txt`, wird neu erzeugt)      |      ja       |
| Standardeinstellungen setzen (außer Spitzenpegel, Heimatposition und User-Presets) | ja |
| Ensemble-/Dienst-Datenbank löschen (einschließlich Favoriten)         |     nein      |
| Cache-Ordner löschen (Senderlogos, EPG-Daten, Kartenkacheln, FFTW-Wisdom) |   nein    |

### Fenster Scope, Spektrum, Korrelation, Statistik

![](res/for_readme/scope-spec-corr.png)

Zeigt Spektrum-Scope, IQ-Konstellation, Impulsantwort/Korrelation und trägerbezogene Größen mit interaktivem horizontalem und vertikalem Zoomen/Verschieben.

### Fenster FIB-Inhalt

![](res/for_readme/fib-content.png)

Zeigt den Inhalt des FIC (Fast Information Channel) des aktuellen Ensembles. Für die Audiodienste werden auch die unterstützten Durchsagearten,
die Anwendungen im X-PAD, die UKW-Frequenzen (**Also on FM**) und die anderen DAB-Ensembles mit demselben Dienst (**Also on DAB**) aufgeführt, soweit vom Sender übertragen.
**Also on FM** und **Also on DAB** stehen auch im [Fenster mit Details zum gewählten Audiodienst](#fenster-mit-details-zum-gewählten-audiodienst).

Die Zeile des gerade gespielten Dienstes ist markiert. Ein Doppelklick auf einen Audiodienst wählt ihn aus (und spielt ihn ab), die anderen Zeilen reagieren nicht auf Klicks.
Mit **Save to CSV** lässt sich der Inhalt als CSV-Datei speichern, **Open save folder** öffnet den Speicherordner und markiert die zuletzt gespeicherte Datei.

### Journaline-Fenster

![](res/for_readme/journaline.png)

Journaline wird als eigenständiger Datendienst unterstützt und ebenso, wenn es innerhalb des X-PAD eines Audiodienstes übertragen wird (signalisiert über FIG 0/13).

### EPG-Fenster

![](res/for_readme/epg.png)

Zeigt den Programmführer des aktuellen Ensembles und die zwischengespeicherten Programmführer der anderen Ensembles der Dienstliste, siehe [EPG](#epg-elektronischer-programmführer).

### TII-Liste mit Details der empfangenen Sender

![](res/for_readme/TII-list.png)

Zeigt die erkannten Senderkennungen (Transmitter Identification Information, TII) einschließlich Main-/Sub-ID, Senderstandort, Entfernung, Azimut und Signalstärke. Die Senderliste kann direkt im CSV- oder KML-Format exportiert werden, etwa für die Darstellung in externen Karten oder für Ausbreitungsanalysen.

### Kartenansicht der empfangenen Sender

![](res/for_readme/map.png)

Die Karte wird direkt in einem eigenen DABstar-Fenster dargestellt (die Kartenkacheln werden aus dem Internet geladen und lokal zwischengespeichert).
Ziehen Sie mit der Maus, um die Karte zu verschieben, zoomen Sie mit dem Mausrad oder per Doppelklick, und klicken Sie auf einen Sender, um seine Details anzuzeigen.

Die Leiste rechts listet die empfangenen Sender auf und bietet diese Bedienelemente:

| Element                           | Funktion                                                                                                                                                                                                                                                                                      |
|-----------------------------------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| Map                               | Kartenhintergrund: **OpenStreetMap** (Straßenkarte), **OpenTopoMap** (topografische Karte mit Höhenlinien und Schummerung) oder **Sentinel-2 (satellite)** (wolkenloses Satellitenbild mit 10 m pro Pixel, unter Windows 10 und älter nicht verfügbar, da der Server TLS 1.3 verlangt)        |
| Google Earth                      | Exportiert die angezeigten Sender, die Heimatposition und die geschätzte Empfängerposition in eine KML-Datei und öffnet sie in Google Earth Pro (falls nicht installiert, in dem für KML-Dateien registrierten Programm)                                                                      |
| Google Earth Web                  | Exportiert dieselben Daten (ohne den Unsicherheitsbereich) in eine KML-Datei im Download-Ordner und öffnet die Webseite von Google Earth. Die Datei muss dort mit *File > Open local KML file* geöffnet werden, eine Anmeldung ist nicht nötig                                                |
| Estimate receiver position (exp.) | Schätzt die Empfängerposition aus den Pegeln und Laufzeiten von mindestens 3 empfangenen Sendern und markiert sie mit einem blauen Kreuz, z.B. für Aufnahmen mit unbekanntem Standort. **Dies ist experimentell:** Das Ergebnis ist bestenfalls eine grobe Region und kann völlig falsch sein |
| Show uncertainty area             | Zeigt eine blaue Fläche, in der sich der Empfänger laut Modell befinden könnte: je kräftiger, desto wahrscheinlicher                                                                                                                                                                          |

Dieselbe Ansicht mit der topografischen Karte (OpenTopoMap):

![](res/for_readme/map_topo.png)

### Dialog zur Programmaktualisierung

![](res/for_readme/update.png)

### Fenster mit Versions- und Copyright-Informationen

![](res/for_readme/copyright-information.png)

### Fenster mit Details zum gewählten Audiodienst

![](res/for_readme/tech-details.png)
![](res/for_readme/tech-details2.png)

Das Fenster zeigt die Audio-, Empfangs- und Multiplex-Details des Dienstes (Codec, Bitrate, durch Reed-Solomon korrigierte Bytes und nicht korrigierbare
Codewörter, verlorene Audio-Frames, Capacity Units, …).
Die Audioanzeige unterstützt mehrere Darstellungsarten (FFT-Spektrum ungefüllt/gefüllt, 8 logarithmische Bänder oder aus) mit interaktivem horizontalem und vertikalem Zoomen/Verschieben.

### PRS-Korrelationsfenster über einen ganzen DAB-Rahmen (CIR)

![](res/for_readme/corr-over-frame.png)

### Einige der Gerätefenster

![](res/for_readme/device-rtlsdr.png)
![](res/for_readme/device-rtltcp.png)
![](res/for_readme/device-hackrf.png)
![](res/for_readme/device-sdrplay.png)

Die Gerätekonfigurationsfenster bieten hardwarespezifische Einstellungen (Verstärkung, AGC, PPM-Korrektur, Bandbreite). Unterstützte RTL-SDR- und RTL-TCP-Geräte zeigen zusätzlich den erkannten Tuner-Chiptyp (z. B. R820T, R828D, E4000, FC0012/13, FC2580) sowie Bibliotheks-/Firmware-Informationen an.

---

## Releases
Die aktuellen AppImage-Versionen finden Sie auf der
[Linux-Release-Seite](https://github.com/tomneda/DABstar/releases/).

**Hinweis für ältere Hardware:** Die veröffentlichten Programmversionen (das Linux-AppImage und voraussichtlich auch die Windows-Version) werden mit Qt 6.12.1 gebaut.
Qt-Versionen nach 6.9.3 benötigen eine CPU mit SSE4.2, daher laufen sie auf älteren CPUs wie dem Core 2 Duo nicht mehr.
Bauen Sie DABstar auf solcher Hardware selbst mit Qt 6.9.3 oder älter (siehe [Bauen und Installieren](docs/building.de.md)).

[old-dab](https://github.com/old-dab) stellt auch Windows-Versionen bereit, siehe die
[Windows-Release-Seite](https://github.com/old-dab/DABstar/releases).
Der Funktionsumfang kann sich zwischen Linux und Windows etwas unterscheiden, selbst bei gleicher Versionsnummer.

Für Macs mit Apple Silicon (M1 und neuer) kann die Release-Seite auch eine `DABstar-<Version>-macos-arm64.dmg` bereitstellen.
Diese Version ist experimentell, da sie automatisch gebaut und vom Autor nicht auf einem echten Mac getestet wird.
Öffnen Sie die `.dmg`-Datei und ziehen Sie `DABstar.app` nach `Programme`. Da die App nicht mit einer Apple-Developer-ID signiert ist,
verweigert macOS den ersten Start. Erlauben Sie ihn einmalig unter **Systemeinstellungen → Datenschutz & Sicherheit → Trotzdem öffnen**.
Die Treiber für RTL-SDR, HackRF und AirSpy sind enthalten.

## Einführung und Geschichte
Der Vorgänger von [DABstar](https://github.com/tomneda/DABstar) wurde im Juni 2023 ursprünglich von Jan van Katwijks großartiger Arbeit [Qt-DAB](https://github.com/JvanKatwijk/qt-dab)
abgespalten (Fork), und zwar von [Commit](https://github.com/JvanKatwijk/qt-dab/commits/b083a8e169ca2b7dd47167a07b92fa5a1970b249) ([Tree](https://github.com/JvanKatwijk/qt-dab/tree/b083a8e169ca2b7dd47167a07b92fa5a1970b249)) vom 30.05.2023. Einige danach in Qt-DAB vorgenommene Korrekturen und Anpassungen sind übernommen.

Da inzwischen (nicht nur gefühlt) Hunderte bis Tausende Arbeitsstunden darin stecken, es riesige Änderungen und Ergänzungen (aber auch Reduzierungen) gab und es auch in Zukunft größere Änderungen geben wird,
habe ich mich entschieden, dem Projekt den neuen Namen **DABstar** zu geben.

Mir ist aufgefallen, dass Qt-DAB seit Version 6.x auch neue Codeteile und Ideen von hier verwendet. Das freut mich sehr :smiley:.
Es ist sehr erfüllend, dass meine Arbeit etwas zurückgeben kann.

Ich versuche, auf dem aktuellen Stand des `main`-Branches stets einen funktionierenden Zustand zu halten; verwenden Sie diesen also, um die Software selbst zu bauen.
**Bitte verwenden Sie keinen anderen Branch als den `main`-Branch.**
Die anderen Branches dienen der Entwicklung, Sicherung und für Tests und funktionieren in ihrem aktuellen Zustand nicht immer.

Empfohlen ist, einen [Tag](https://github.com/tomneda/DABstar/tags) einer veröffentlichten Version auszuchecken, diese sind besser getestet.

Seit Herbst 2024 trägt [old-dab](https://github.com/old-dab) wesentlich zu DABstar bei, insbesondere bei Synchronisation, Dekodierung und Performance – vielen Dank dafür!


## Ensemble-Liste

Die **Ensemble-Liste** ist ein eigenes Fenster zum Katalogisieren und Durchsuchen von DAB-Ensembles (Gruppen von Radiosendern), entweder über ein
angeschlossenes SDR-Gerät oder aus zuvor aufgezeichneten IQ-Sample-Dateien.

**So wird sie geöffnet:** Klicken Sie im Hauptfenster auf die blaue Schaltfläche **ENS** (Ensemble List).

### Zwei Betriebsarten
(Auswahl im Hauptfenster mit **Play files** oder **Play on**, links neben der Schaltfläche **ENS**)

| Betriebsart                    | Beschreibung                                                                                                         |
|--------------------------------|----------------------------------------------------------------------------------------------------------------------|
| Geräte-/Kanalsuchlauf          | Durchsucht alle Standard-DAB-Kanäle über das angeschlossene SDR-Gerät und speichert das Ergebnis für jeden Kanal.    |
| Dateisuchlauf                  | Durchsucht einen Ordner (oder mehrere Ordner) mit aufgezeichneten DAB-IQ- oder ETI-Dateien und katalogisiert, welche davon gültige Signaldaten enthalten. |

### Bedienelemente

| Bedienelement                              | Modus     | Beschreibung                                                                                                                                                                                                                                      |
|--------------------------------------------|:----------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| Reset database                             | beide     | Löscht die Datenbank des aktuellen Modus. Damit lässt sich ein vollständiger neuer Suchlauf erzwingen. Favoriten und Notizen bleiben erhalten. *Hinweis: Das erneute Durchsuchen vieler Dateien dauert eine Weile.*                              |
| Service list: current only                 | beide     | Filtert die **Dienstliste** im Hauptfenster, sodass nur das aktuell gewählte Ensemble angezeigt wird (wie der Kanal-Chip in der Dienstliste).                                                                                                     |
| Start scan                                 | beide     | Durchsucht die aktuell in der Liste sichtbaren Einträge. Während des Suchlaufs zeigt die Schaltfläche den Fortschritt („Stop scan 42%“) und beendet den Suchlauf beim Anklicken. Nach dem Suchlauf werden der zuvor gespielte Kanal bzw. die Datei und der Dienst wieder ausgewählt. Einzelne Zeilen können auch durch direktes Anklicken durchsucht werden. |
| Suchlaufart (links von „Start scan“)       | nur Datei | **Quick scan**: liest nur den Anfang jeder Datei, so schnell wie möglich. **Deep scan (missing)**: liest alle Dateien vollständig, deren Deep Scan noch nicht abgeschlossen ist. **Deep scan (all)**: liest alle Dateien vollständig, auch die bereits eingelesenen. Siehe [Deep Scan von Dateien](#deep-scan-von-dateien). |
| Ziel-Schaltfläche                          | beide     | Scrollt die Liste so, dass der aktuelle Eintrag in der Mitte angezeigt wird.                                                                                                                                                                      |
| Filter entries                             | beide     | Zeigt nur die Einträge, die den eingegebenen Text in einer beliebigen Spalte enthalten (einschließlich der vollständigen Notiz), ohne Beachtung der Groß-/Kleinschreibung.                                                                        |
| Note                                       | beide     | Eine persönliche Notiz zum aktuellen Eintrag (max. 128 Zeichen), wird automatisch gespeichert. Die Liste zeigt die ersten Zeichen der Notiz.                                                                                                       |
| Remove 'No signals'                        | nur Datei | Entfernt Einträge, bei denen kein gültiges DAB-Signal gefunden wurde. Damit die Schaltfläche aktiv ist, muss der Filter-Chip „No signal“ aktiv sein.                                                                                              |
| Folder with files to add                   | nur Datei | Legt den Ordnerpfad fest, dessen Dateien der Datenbank hinzugefügt werden.                                                                                                                                                                        |
| Add files in folder to list                | nur Datei | Fügt alle Dateien des gewählten Ordners der Datenbank hinzu. Auch Nicht-Sample-Dateien werden angenommen und beim Suchlauf als ungültig markiert. Höchstens 10 000 Dateien, um das System nicht auszubremsen.                                   |
| Minimum file size (Sample / ETI, MB)       | nur Datei | Sample-Dateien und ETI-Dateien unterhalb dieser Schwellwerte (Standard 100 MB bzw. 4 MB) werden beim Hinzufügen zur Datenbank übersprungen. Das feste Minimum liegt bei 4 MB.                                                                   |
| Add a single file and play                 | nur Datei | Fügt eine einzelne Aufnahme der Datenbank hinzu und startet sofort die Wiedergabe. Ist die Datei bereits in der Datenbank, wird sie ausgewählt und abgespielt. Die Mindestgrößen gelten hier nicht (nur das feste Minimum von 4 MB).            |

Dateien und Ordner können auch auf die Liste gezogen werden, siehe [Drag and Drop](#drag-and-drop).

### Favoriten und Notizen

Klicken Sie auf den Stern in der Spalte **Fav**, um ein Ensemble (oder eine Datei) als Favorit zu markieren. Zusammen mit der Notiz bleibt der Favoritenstatus erhalten,
wenn die Datenbank zurückgesetzt oder der Eintrag erneut durchsucht wird. Durch Klick auf einen Spaltenkopf wird die Liste sortiert (die Sortierrichtung wird mit einem Pfeil im Spaltenkopf angezeigt).

### Farbcodierung in der Tabelle

Die Tabelle verwendet Hintergrundfarben für einen schnellen Statusüberblick:

| Farbe    | Bedeutung                                 |
|----------|-------------------------------------------|
| Grünlich | Kanal / Datei noch nicht durchsucht       |
| Gräulich | Erfolgreich durchsuchter Eintrag          |
| Rötlich  | Kein Signal erkannt (fehlgeschlagen)      |

### Filter-Chips

Drei Filter-Chips steuern, welche Einträge in der Tabelle sichtbar sind. Jeder Chip zeigt die Anzahl seiner Einträge.
Ihr Zustand kann sich automatisch ändern, wenn eine bestimmte Suchlaufsituation eintritt.
Die Beschriftung „Shown: x / total“ zeigt, wie viele Einträge bei Anwendung aller Filter sichtbar sind.

| Chip      | Zeigt                                                       |
|-----------|-------------------------------------------------------------|
| New       | Einträge, die noch nicht durchsucht wurden                  |
| Valid     | Einträge mit einem gültigen DAB-Signal                      |
| No signal | Einträge, bei denen kein gültiges DAB-Signal gefunden wurde |

### Gespeicherte Daten pro Ensemble

Die SQLite-Datenbank speichert für jeden Eintrag die folgenden Informationen (die genauen Felder unterscheiden sich zwischen Geräte- und Dateimodus):

| Feld                 | Beschreibung                                                                                     |
|----------------------|--------------------------------------------------------------------------------------------------|
| Kanal / Dateipfad    | Name des DAB-Kanals (Gerätemodus) oder vollständiger Dateipfad (Dateimodus)                      |
| FId                  | Eindeutige Dateikennung – Hash über einen Teil des Dateiinhalts (nur Dateimodus)                 |
| Ensemblename & EId   | Lesbarer Name des Ensembles und seine numerische Ensemble-ID                                     |
| ITU-Ländercode       | Herkunftsland, kodiert nach ITU-Standard                                                         |
| Frequenz             | Nennfrequenz (falls bekannt)                                                                     |
| Offset               | Der gemessene Basisband-Offset                                                                   |
| Audio DAB / DAB+     | Anzahl der Audiodienste im Format DAB (MP2) und DAB+ (AAC)                                       |
| Fehlerschutz         | Fehlerschutzstufe und Parameter des Schutzverfahrens                                             |
| DSCTy / AppType      | Informationen zum Diensttyp, z. B. Journaline, EPG                                               |
| SNR / MER            | Signal-Rausch-Verhältnis (Signal-to-Noise Ratio) und Modulation Error Ratio                      |
| Last SId             | Zuletzt gespielte Service-ID – dient dazu, nach einem Ensemblewechsel denselben Dienst fortzusetzen |
| Start                | Startdatum und -zeit (UTC) der Aufnahme, berechnet aus der DAB-Zeit. Nur das Datum, wenn die Zeit nicht bekannt ist |
| Scan                 | Wie die Datei durchsucht wurde: „Quick“ oder „Deep“ (abgeschlossener Deep Scan), leer, wenn noch nicht durchsucht oder ohne Signal (nur Dateimodus) |
| Length               | Spieldauer der Aufnahme                                                                          |
| Slides / Logos / EPG Progr. | Anzahl der verschiedenen Slides, der Dienste mit Logo und der EPG-Sendungen (Deep Scan)   |
| Journaline / DL+ / DRC | Anzahl der Dienste mit Journaline, mit DL Plus und mit DRC-Daten (Deep Scan). Bei DAB+-Diensten wird DRC nur in den ersten 10 Sekunden und nur mit dem FDK-AAC-Decoder gesucht |
| TII / Strongest Transmitter | Anzahl der empfangenen Sender und Name des stärksten Senders (Deep Scan, nicht bei ETI-Dateien) |
| FIC err. / Audio err. | Anteil fehlerhafter FIBs und Audio-Frames (aller Dienste, nach der Fehlerkorrektur) in der gesamten Datei, bei IQ-Sample-Dateien ab dem ersten gültigen Empfang (Deep Scan)                     |
| Dienstdetails        | Programmtyp, Sprache, Bitrate, Fehlerschutz und Anzahl der Slides pro Dienst (Deep Scan, wird noch nicht in der Liste angezeigt) |
| Favorit / Notiz      | Favoritenstatus und persönliche Notiz (bleiben beim Zurücksetzen der Datenbank und bei erneuten Suchläufen erhalten) |

---

## Dienstliste

Die Dienstliste auf der linken Seite des Hauptfensters wird in der SQLite-Datenbank `dabstar08.db` im
Ordner `~/.config/dabstar` gespeichert.

![](./res/for_readme/service-selector.png)

Jede Zeile zeigt das Senderlogo (über SPI empfangen, sonst einen farbigen Platzhalter mit den Initialen), den Dienstnamen und,
bei Diensten des aktuellen Kanals, die gerade laufende Sendung aus dem EPG. Weitere Spalten sind der Kanal
(im Dateimodus die FId der Datei) und der Favoritenstern.

Der aktuell gewählte Dienst ist hervorgehoben. In den dunkelblau gefärbten Einträgen finden Sie weitere Dienste desselben Kanals.
Beim Anklicken solcher Dienste ist die Umschaltzeit recht kurz.

Die Dienste mit grauem Hintergrund stammen von einem anderen Kanal.
Wählt man einen davon, dauert es etwas länger (ca. 3 Sekunden), bis Audio zu hören ist.

### Filter-Chips und Filtertext

Oberhalb der Liste können Sie die angezeigten Dienste einschränken:

| Element         | Funktion                                                                                                         |
|-----------------|------------------------------------------------------------------------------------------------------------------|
| All *N*         | Zeigt alle Dienste                                                                                               |
| ★ *N*           | Zeigt nur die Favoriten                                                                                          |
| Kanal-Chip      | Zeigt nur die Dienste des aktuellen Kanals (wie „Service list: current only“ in der [Ensemble-Liste](#ensemble-liste)) |
| Filter services | Zeigt nur Dienste, deren Name den eingegebenen Text enthält (ohne Beachtung der Groß-/Kleinschreibung)          |

### Favoriten

Klicken Sie auf den Stern am Ende einer Zeile, um den Favoritenstatus dieses Dienstes umzuschalten (der Dienst wird dadurch nicht ausgewählt).
Die Favoriten werden getrennt mit der Dienstliste gespeichert, sodass ein erneuter Suchlauf sie nicht löscht.

### Sortierung

Durch Klick auf einen Spaltenkopf können Sie die Sortierung ändern (die Richtung wird mit einem Pfeil im Spaltenkopf angezeigt). Bei Auswahl der Spalte „Fav“ stehen
die Favoriten immer oben, während die Dienstspalte (auf- oder absteigend) sortiert wird.

### Ziel-Schaltfläche

Wenn Sie den aktuell gewählten Dienst in der Liste „aus den Augen verloren“ haben, klicken Sie auf die Ziel-Schaltfläche <img src="res/icons/target.svg" width="20"/> rechts neben dem Filtertext.
Der aktuelle Dienst wird dann (wenn möglich) in der Mitte der Liste angezeigt. Die Ensemble-Liste hat dieselbe Schaltfläche.

### Aktion am Dateiende (Stop / Loop / ANS)

Dies ist nur im Dateimodus aktiv. Mit dem Auswahlfeld in der Dateiplayer-Leiste des Hauptfensters legen Sie fest, was beim Erreichen des Dateiendes geschieht:

| Aktion | Beschreibung                                                                                                  |
|--------|---------------------------------------------------------------------------------------------------------------|
| Stop   | Die Wiedergabe wird am Anfang der Datei angehalten. Drücken Sie die Play-Schaltfläche, um sie erneut abzuspielen. |
| Loop   | Die Datei wird von vorn wiedergegeben, der aktuelle Dienst bleibt erhalten (Standard).                        |
| ANS    | Automatic Next Service: Die Datei wird von vorn wiedergegeben und der nächste Dienst in der Dienstliste gewählt. |

Mit ANS können Sie jeden Dienst nacheinander in einem durchgehenden Strom anhören.
Zusätzlich lassen sich so alle Slideshow-Bilder der Dienste in den Dateien erfassen.
Zusammen mit der [schnellen Dateiwiedergabe](#schnelle-dateiwiedergabe) geht das in wesentlich kürzerer Zeit.

### Schnelle Dateiwiedergabe

Klicken Sie in der Dateiplayer-Leiste auf die Schnell-Schaltfläche (Doppelpfeil), um eine aufgezeichnete Datei so schnell abzuspielen, wie der Rechner sie dekodieren kann.
Damit lassen sich Daten wie Slides, EPG oder Journaline sammeln, ohne die gesamte Aufnahmezeit abzuwarten. Das funktioniert mit allen unterstützten Dateitypen.
ETI-Dateien werden wesentlich schneller abgespielt als IQ-Sample-Dateien, da keine OFDM- und Viterbi-Dekodierung nötig ist.

- Während der schnellen Wiedergabe gibt es keine Tonausgabe, und der Ton (WAV, AAC, MP2) kann nicht aufgenommen werden. Klicken Sie erneut auf die Schaltfläche, um mit Ton in Echtzeit fortzufahren.
- Nach der Auswahl einer Datei wird sie in Echtzeit abgespielt, bis die Dienste gefunden sind. Dann beginnt die schnelle Wiedergabe.
- Der Zustand der Schaltfläche bleibt beim Wechsel der Datei erhalten, wird aber nicht für den nächsten Programmstart gespeichert.
- Beim Durchsuchen (Scan) von Dateien hat sie keine Wirkung.
- Um die Daten aller Dienste vieler Dateien zu sammeln, verwenden Sie besser den [Deep Scan](#deep-scan-von-dateien).

### Deep Scan von Dateien

Wählen Sie in der Ensembleliste (Dateimodus) **Deep scan (missing)** oder **Deep scan (all)** und klicken Sie auf **Start scan**, um die sichtbaren Dateien vollständig einzulesen. Jede Datei wird nur einmal gelesen, so schnell der Rechner sie dekodieren kann.
Dabei werden alle Dienste einer Datei gleichzeitig und ohne Ton dekodiert. Slides, Logos und EPG-Daten werden gesammelt und weitere Spalten der Liste gefüllt.
ETI-Dateien werden wesentlich schneller gelesen als IQ-Sample-Dateien.

- Ein vorheriger Quick Scan ist nicht nötig.
- **Deep scan (missing)** überspringt Dateien mit abgeschlossenem Deep Scan, ein abgebrochener Deep Scan lässt sich also später fortsetzen. **Deep scan (all)** liest sie erneut ein.
- Die Spalte **Scan** zeigt „Deep“ für Dateien mit abgeschlossenem Deep Scan. Geben Sie „deep“ oder „quick“ in den Textfilter ein, um nur diese Dateien anzuzeigen.
- Um nur eine Datei einzulesen, klicken Sie mit der rechten Maustaste auf ihren Eintrag in der Liste und wählen Sie **Deep scan this file**. Sie wird auch dann erneut gelesen, wenn ihr Deep Scan bereits abgeschlossen war.
- Slides, MOT-Objekte und das EPG als XMLTV werden so gespeichert, wie es in der Konfiguration ausgewählt ist. Ist das Speichern der Slides ausgeschaltet, werden sie nur gezählt.
- Eine nicht bis zum Ende gelesene Datei behält ihre bisherigen Daten in der Liste. Bereits gespeicherte Slides bleiben erhalten.
- Das Ergebnis bleibt bei einem Quick Scan und beim Abspielen der Datei erhalten. **Reset database** löscht es.


### Hinweise zum Suchlauf

Für einen erfolgreichen Empfang ist eine gute Pegeleinstellung des Geräts notwendig.
Klicken Sie auf **SDR**, um das Gerätefenster zu öffnen (es unterscheidet sich je nach Gerät).
Die beste Rückmeldung zur Signalqualität liefert der **Spectrum Scope**, den Sie mit **SIG** öffnen.
Die Details dort ausführlich zu erklären, würde hier zu weit führen. Weitere Hilfe bieten die dortigen Tooltips.

Auch die Uhr in der Kopfzeile kann als Indikator dienen. Die Uhrzeit wird nur angezeigt, wenn die DAB-Zeitinformation empfangen werden kann.


## EPG (Elektronischer Programmführer)

Viele Ensembles enthalten einen EPG-Dienst mit den Programmplänen und weiteren Informationen zu ihren Diensten.
In den aktuellen ETSI-Standards heißt der EPG SPI (Service and Programme Information; ETSI TS 102 818 für das Datenmodell und ETSI TS 102 371 für die in DAB verwendete Binärkodierung).
DABstar verwendet in seiner Oberfläche den geläufigeren Begriff „EPG“.
DABstar empfängt ihn **im Hintergrund**, unabhängig vom gewählten Audiodienst. Der EPG-Dienst selbst muss also nicht ausgewählt werden.

Dies ist immer aktiv (während eines Suchlaufs wird kein EPG empfangen). Die SPI wird aus Datendiensten und auch aus dem X-PAD von Audiodiensten empfangen.

- Die Anzeigen **EPG**, **SI** und **LOGO** in der Kopfzeile flackern, während Programminformationen, Dienstinformationen oder Senderlogos empfangen werden.
- Die Schaltfläche **EPG** im Hauptfenster wird aktiv, sobald Programmdaten des Ensembles (oder zwischengespeicherte anderer Ensembles) verfügbar sind. Ihr Tooltip zeigt den Zeitraum der empfangenen Sendungen.
  Liegen nur veraltete Programmdaten vor (z. B. bei einer alten Aufnahme), ist die Schaltfläche rot, und das EPG-Fenster zeigt sie mit einem Hinweis an.
- Klicken Sie auf **EPG**, um das EPG-Fenster zu öffnen (oder zu schließen):

| Bereich        | Beschreibung                                                                                                                        |
|----------------|-------------------------------------------------------------------------------------------------------------------------------------|
| Dienstliste    | Alle Audiodienste der Dienstliste (mit Logos, sofern übertragen, sonst ein Platzhalter mit den Initialen), nach Ensembles gruppiert und nach den Ensemblenamen sortiert (die Überschrift des aktuellen Ensembles ist blau hervorgehoben, die Blöcke behalten ihre Position, wenn ein anderes Ensemble gewählt wird). Nach einem Kanalwechsel ist das Fenster gesperrt, bis alle Dienste des neuen Ensembles empfangen sind (höchstens 10 s). Dienste ohne Programmdaten sind ausgegraut, die Sendungsliste bleibt für sie leer. Dienste von Ensembles ohne EPG-Dienst (laut letztem Empfang) werden dunkelgrau und kursiv angezeigt, ihre Ensemble-Überschrift ist mit „(no EPG)“ markiert, und der Detailbereich zeigt einen Hinweis. Der Chip **EPG only** über der Liste zeigt nur die Dienste mit Programmdaten. Der Ziel-Chip wählt den gerade gespielten Dienst aus und scrollt die Liste zu ihm. Das geschieht auch, wenn ein anderer Dienst gespielt wird. Der gerade gespielte Dienst ist vorausgewählt. Ein Doppelklick auf einen Dienst wählt ihn aus (und spielt ihn ab), ein Dienst eines anderen Ensembles wechselt den Kanal. |
| Tages-Tabs     | Wahl des Tages der angezeigten Sendungen („Today“ und „Tomorrow“ beziehen sich auf das Systemdatum).                               |
| Sendungsliste  | Startzeit, Dauer und Titel jeder Sendung. Die gerade laufende Sendung ist hervorgehoben, vergangene Sendungen sind abgeblendet.     |
| Details        | Zeiten, Kurz- und Langbeschreibung der gewählten Sendung.                                                                           |

Die gerade laufende Sendung eines Dienstes wird auch in der [Karte „Läuft gerade“](#karte-läuft-gerade) und in der Dienstliste angezeigt.

Die Zeiten werden in der Ortszeit des Ensembles angezeigt (da die Sendungen in dieser Zeit angekündigt werden) bzw. in UTC, wenn „Use UTC time“ gewählt ist.

Die empfangenen EPG-Daten werden zwischengespeichert, sodass der zuletzt bekannte EPG eines Ensembles (oder einer abgespielten Datei) bei erneuter Auswahl sofort angezeigt wird,
auch nach einem Neustart. Zwischengespeicherte Daten, die 14 Tage lang nicht erneut empfangen wurden, werden gelöscht.
Der Cache liegt in `~/.cache/dabstar/epg_cache/` (Senderlogos in `~/.cache/dabstar/station_logos/`).
Das EPG-Fenster zeigt auch die anderen Ensembles der Dienstliste mit ihrem zwischengespeicherten EPG. Beim Abspielen von Dateien werden nur die anderen Dateien mit zwischengespeichertem EPG und nur deren Dienste mit Sendungen angezeigt
(der Chip „EPG only“ ist dann ausgeblendet); da ihre Sendungen meist veraltet sind, werden sie mit dem Hinweis angezeigt. Ihre Dienstnamen stammen aus der Dienstliste,
daher werden Ensembles, die nicht mehr in der Dienstliste stehen, nicht angezeigt.

Optional kann der EPG jedes Ensembles als [XMLTV](https://github.com/XMLTV/xmltv/blob/master/xmltv.dtd)-Datei im Ordner `XMLTV/`
unterhalb des [Basispfads für SLS/MOT/EPG](#speichern-von-slides-mot-objekten-und-epg) gespeichert werden (siehe „Save EPG as XMLTV file per ensemble“ im Konfigurationsfenster), z. B. zur Verwendung in Kodi oder Tvheadend.
Der Dateiname enthält den Ensemblenamen und ECC/EId des Ensembles (z. B. `DR-Deutschland_e0_10bc.xml`) bzw. die FId einer abgespielten Datei.
Die Datei wird aktualisiert, wenn neue EPG-Daten empfangen werden.

## Speichern von Slides, MOT-Objekten und EPG

Die Dateien werden unterhalb des in der Konfiguration eingestellten Basispfads gespeichert („Base path for SLS/MOT/EPG“, Standard `~/DABstar7/`).
Alle Optionen sind standardmäßig ausgeschaltet:

| Option                                           | Beschreibung                                                                                                                      |
|--------------------------------------------------|-----------------------------------------------------------------------------------------------------------------------------------|
| Save slides (SLS)                                | Jeder empfangene Slide wird einmal in `SLS/by_ensemble_service/<ensemble>/<service>/` gespeichert. Der Dateiname enthält Ensemble, Dienst und einen Hash über den Inhalt, sodass wiederholte Slides nicht erneut gespeichert werden |
| Additionally link slides in SLS/flat_hardlinked/ | Alle Slides aller Ensembles und Dienste werden zusätzlich in dem einzelnen Ordner `SLS/flat_hardlinked/` abgelegt. Es handelt sich um Hardlinks, die Bilddaten liegen also nur einmal auf dem Datenträger, und das Löschen einer Datei in einem Ordner lässt sie im anderen bestehen. Auf Dateisystemen ohne Hardlinks (z. B. FAT32, exFAT) werden Kopien angelegt. Beim Einschalten dieser Option bietet DABstar an, die fehlenden Einträge für bereits gespeicherte Slides anzulegen |
| Save other MOT objects (no slides)               | Andere MOT-Objekte (z. B. Text- oder Transportobjekte) werden in `MOT/` gespeichert. Der Dateiname enthält Ensemble und Dienst, die Dateiendung wird anhand des Inhalts erkannt |
| Save EPG as XMLTV file per ensemble              | Siehe [EPG](#epg-elektronischer-programmführer), die Dateien werden in `XMLTV/` gespeichert                                       |

Die Schaltfläche **SLS** im Hauptfenster öffnet den Slide-Ordner: den Ordner des gerade angezeigten Slides (mit ausgewähltem Slide) oder den Basisordner `SLS/`.

## ETI-Dateiwiedergabe

Neben IQ-Sample-Dateien lassen sich auch aufgezeichnete ETI(NI)-Dateien (z. B. mit der Dump-Schaltfläche **ETI** erstellt) wie jede andere Datei öffnen.
Der Dateityp wird anhand des Dateiinhalts erkannt.

Da eine ETI-Datei die bereits dekodierten Daten des Ensembles enthält (keine IQ-Samples), sind die Fenster, die IQ-Samples benötigen,
in diesem Modus nicht verfügbar: Spectrum Scope (**SIG**), **CIR**, **TII**, die Karte (**MAP**) und die SNR/MER-Balkenanzeige (der Umschalter **A/Q** ist deaktiviert). Auch die Dump-Schaltflächen ETI und RAW sind deaktiviert.
Bereits geöffnete Fenster dieser Art werden während der Wiedergabe einer ETI-Datei ausgeblendet und danach wieder angezeigt.

In der [Ensemble-Liste](#ensemble-liste) haben ETI-Dateien eine eigene Mindestdateigröße (Standard 4 MB).

## Drag and Drop

Dateien und Ordner können aus einem Dateimanager auf das Hauptfenster oder die [Ensemble-Liste](#ensemble-liste) gezogen werden.
DABstar wechselt bei Bedarf in den Dateimodus, fügt die Dateien der Ensemble-Liste hinzu (abgelegte Ordner werden nach Dateien durchsucht)
und spielt die erste gültige Datei ab. Während eines Suchlaufs werden abgelegte Dateien ignoriert.

## Kohärente Demodulation

Neben der klassischen differentiellen Demodulation (DQPSK) bietet DABstar eine **kohärente Demodulation**, die weniger SNR braucht, auch bei langen Echos.
Sie wurde in V7.1.0 deutlich verbessert und war in fast allen Testfällen besser als die differentielle Demodulation, deshalb ist sie jetzt voreingestellt. Umgeschaltet wird sie mit dem Kontrollkästchen „Coherent demodulation“ im Konfigurationsfenster oder mit der kleinen Schaltfläche **C**/**D** links neben den Ampelanzeigen im Hauptfenster.
Die Ampel **COH** zeigt, ob die Kanalschätzung bereit ist.
Die kohärente Demodulation braucht spürbar mehr Rechenleistung; auf einem kleinen Einplatinenrechner kann die differentielle Demodulation die bessere Wahl sein.

Wie sie funktioniert, welche Erweiterungen sie gegenüber welle.io hat und wie die Mittelung des Kanals (Kalman-Gewicht) arbeitet, steht in
[Kohärente Demodulation](docs/user/coherent-demodulation.de.md).

## Iterative Viterbi- und Reed-Solomon-Dekodierung (DAB+)

DAB+-Audio ist durch einen Faltungscode (Viterbi-Dekodierung) und zusätzlich durch einen Reed-Solomon-Code (RS) über jeden Superframe geschützt.
Können einige RS-Codewörter eines Superframes nicht korrigiert werden, dekodiert DABstar den Superframe erneut mit dem Viterbi-Decoder,
diesmal mit den Bytes der korrekt dekodierten Codewörter als bekannten Bits. Das verbessert die Dekodierung der verbleibenden Codewörter.
Es werden bis zu 3 Durchläufe gemacht. Dies geschieht automatisch, es gibt keine Einstellung dafür.

Die Anzeige **RS / IT** in der [unteren Zeile](#messinstrumente) zeigt den Gewinn: **RS** ist die Rate nicht korrigierbarer Codewörter nach der ersten Dekodierung,
**IT** die Rate nach der iterativen Dekodierung.

Die iterative Dekodierung wurde von [welle.io](https://github.com/AlbrechtL/welle.io) übernommen, vielen Dank!

## Automatische Lautstärkeanpassung

Verschiedene Dienste (und Sendungen) werden oft mit recht unterschiedlicher Lautheit ausgestrahlt. Die automatische Lautstärkeanpassung passt die Lautstärke so an,
dass die Lautheit nahe einem Zielwert bleibt (Standard −14 LUFS). Eingeschaltet wird sie mit „Automatic volume leveling“ im Konfigurationsfenster oder mit der Schaltfläche **L**
im Hauptfenster. Im aktiven Zustand zeigt die Lautheitsanzeige die angewandte Verstärkung in ΔLU (cyan).

Die Einstellungen und Details stehen in [Audioverarbeitung](docs/user/audio-processing.de.md#automatische-lautstärkeanpassung).

## Audio-Effekte

Die Audio-Effekte verändern den Klang der Audioausgabe: Dynamik (Kompression oder Expansion mit Threshold, Attack und Release), Bässe, Höhen, Stereobreite und Hall.
Vorbild war der „Nachtmodus“ älterer Surround-Verstärker. Eingeschaltet werden sie mit „Audio effects“ im Konfigurationsfenster oder mit der Schaltfläche **E** im Hauptfenster.

- Fertige Presets: **Neutral**, **Night**, **Mono**, **Speech**, **Far** und **Punch**.
- Sechs User-Presets speichern eigene Einstellungen (Rechtsklick auf **User 1** … **User 6** zum Speichern).
- Das Preset, das den aktuellen Einstellungen entspricht, ist hervorgehoben. Ein Rechtsklick auf die Schaltfläche **E** öffnet ein Menü zur Wahl eines Presets.

Alle Einstellungen, die Presets und Tipps stehen in [Audioverarbeitung](docs/user/audio-processing.de.md#audio-effekte).

## Konfigurations- und Datendateien

DABstar speichert seine Konfiguration und Datenbanken im Verzeichnis `~/.config/dabstar`:

- `settings03.ini`: Programmkonfiguration, Fensterlayouts, SDR-Einstellungen, Koordinaten und Farbschemata.
- `dabstar08.db`: SQLite-Datenbank mit der Ensemble-Liste (Kanal- und Dateisuchlauf-Einträge, Notizen), den durchsuchten Diensten und den Favoriten.
  Die früheren Dateien `servicelist04.db` und `ensemblelist04.db` werden nicht übernommen und können gelöscht werden.
Daten, die erneut geholt werden können, liegen im Cache-Verzeichnis `~/.cache/dabstar`:

- `station_logos/`: empfangene Senderlogos
- `epg_cache/`: empfangene EPG-Daten pro Ensemble und pro abgespielter Datei (siehe [EPG](#epg-elektronischer-programmführer))
- `map_tiles/`: geladene Kartenkacheln aller Kartenhintergründe
- `fftwf_wisdom.txt`: FFTW-Wisdom-Datei. Sie speichert die Ergebnisse der FFT-Planung (FFTW_MEASURE), sodass das (langsame) Ausmessen nur einmal erfolgt.
  Daher dauert der allererste Start von DABstar (oder der erste Start nach einem FFTW-Update) etwas länger.
  Frühere Versionen legten diese Datei in `~/.config/dabstar` ab, dort wird sie automatisch gelöscht.

Dieser Ordner kann mit dem Dialog [Set to Defaults](#set-to-defaults) gelöscht werden.

Gespeicherte Slides, MOT-Objekte und XMLTV-Dateien liegen unterhalb des Basispfads (Standard `~/DABstar7/`), siehe [Speichern von Slides, MOT-Objekten und EPG](#speichern-von-slides-mot-objekten-und-epg).

Diagnosemeldungen werden über Qt-Logging-Kategorien ausgegeben (z. B. `DabRadio`, `Mp4Processor`, `PadHandler`, `EpgMot`, `TiiManager`).
Weitere Details lassen sich mit der üblichen Qt-Umgebungsvariable einschalten, z. B.
```bash
QT_LOGGING_RULES="Mp4Processor.debug=true" ./dabstar
```

## Installation unter Linux aus dem aktuellen Mainline-Stand

Wie man die Abhängigkeiten installiert (VOLK, FDK-AAC, Qt 6, …), DABstar mit CMake oder qmake baut (einschließlich der Build-Optionen)
und die SDR-Treiber installiert (RTL-SDR, USRP UHD, AirSpy), steht in [Bauen und Installieren](docs/building.de.md).

## Lizenzen

Die Rechte an Qt-DAB, AbracaDABra, welle.io (kohärente Demodulation, iterative Viterbi-/Reed-Solomon-Dekodierung), Qt, FFTW, VOLK, FDK-AAC, libfaad und libsndfile werden dankbar anerkannt.

Die Rechte der Entwickler der RTLSDR-Bibliothek, der SDRplay-Bibliotheken, der AIRspy-Bibliothek und weiterer werden dankbar anerkannt.

Die Rechte von old-dab und weiteren Mitwirkenden werden dankbar anerkannt.

### OpenStreetMap

Kartendaten © [OpenStreetMap](https://www.openstreetmap.org/copyright)-Mitwirkende, verfügbar unter der Open Database License (ODbL).
Die Kartenkacheln werden von der OpenStreetMap Foundation bereitgestellt und gemäß deren [Tile Usage Policy](https://operations.osmfoundation.org/policies/tiles/) verwendet.

Die weiteren Kartenhintergründe der [Kartenansicht](#kartenansicht-der-empfangenen-sender):

- [OpenTopoMap](https://opentopomap.org): Kartendaten © OpenStreetMap-Mitwirkende, SRTM; Kartenstil © OpenTopoMap (CC-BY-SA)
- [Sentinel-2 cloudless](https://s2maps.eu) von EOX IT Services GmbH (enthält modifizierte Copernicus-Sentinel-Daten 2020)

### Landesflaggen

Die in der Ensemble-Liste angezeigten Landesflaggen stammen von [Flagpedia.net](https://flagpedia.net) (bezogen über [flagcdn.com](https://flagcdn.com)) und sind gemeinfrei (Public Domain).

### Journaline

Features NewsService Journaline(R) decoder technology by
Fraunhofer IIS, Erlangen, Germany.
For more information visit http://www.iis.fhg.de/dab

(Enthält die Decodertechnologie NewsService Journaline(R) des Fraunhofer IIS, Erlangen. Weitere Informationen unter http://www.iis.fhg.de/dab)
