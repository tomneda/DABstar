# DABstar-Dokumentation

[English](README.md) | **Deutsch**

*Dies ist die deutsche Übersetzung der [englischen Fassung](README.md). Im Zweifelsfall ist die englische Fassung maßgeblich.*

Zurück zur [README](../README.de.md)

Die [README](../README.de.md) gibt einen Überblick über DABstar und seine Fenster. Die Dokumente hier beschreiben einige Themen ausführlicher.

## Für Nutzer

| Dokument | Inhalt |
|----------|--------|
| [Audioverarbeitung](user/audio-processing.de.md) | Automatische Lautstärkeanpassung und Audio-Effekte (Dynamik, Bässe, Höhen, Stereobreite, Hall, Presets, User-Presets) |
| [Kohärente Demodulation](user/coherent-demodulation.de.md) | Kohärente und differentielle Demodulation, wie die Mittelung des Kanals funktioniert |
| [Bauen und Installieren](building.de.md) | Abhängigkeiten installieren und DABstar unter Linux bauen, CMake-Optionen, SDR-Treiber |
| [Versionshinweise](release-notes/README.md) | Änderungen der einzelnen DABstar-Versionen (englisch) |

## Für Entwickler

Die Entwickler-Dokumente gibt es nur auf Englisch.

| Dokument | Inhalt |
|----------|--------|
| [EPG data flow](developer/epg_data_flow.md) | Ablaufdiagramm des EPG-Empfangs (SPI) |
| [FIB decoder](developer/fib-decoder.png) ([PlantUML-Quelle](developer/fib-decoder.puml)) | Aufbau des FIB-Decoders |
| [File player](developer/file-player.puml) | PlantUML-Diagramm des Dateiplayers |
| [MOT object hierarchy](developer/mot-object-hierarchy.puml) | PlantUML-Diagramm der MOT-Objektklassen |
| [Traffic lights data flow](developer/traffic_lights_data_flow.png) | Datenfluss der Ampelanzeigen |
| [FIG overview](developer/FIG-Overview/) | Übersichtsbilder der FIG-Typen |
| [GDB setup](developer/setup_gdb.zip) | GDB-Konfiguration mit Qt-Pretty-Printern zum Debuggen |

## Standards

Die ETSI-Standards, auf denen DABstar beruht, liegen in [standards/ETSI](standards/ETSI/).
