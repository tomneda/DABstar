# Installation unter Linux aus dem aktuellen Mainline-Stand

[English](building.md) | **Deutsch**

*Dies ist die deutsche Übersetzung der [englischen Fassung](building.md). Im Zweifelsfall ist die englische Fassung maßgeblich.
Die Bezeichnungen der Bedienelemente sind wie in der (englischsprachigen) Oberfläche angegeben.*

Zurück zur [README](../README.de.md) · [Dokumentationsübersicht](README.de.md)

## Inhaltsverzeichnis
<!-- TOC -->
* [VOLK installieren](#volk-installieren)
* [FDK-AAC installieren](#fdk-aac-installieren)
* [DABstar bauen](#dabstar-bauen)
    * [CMake-Build-Optionen](#cmake-build-optionen)
        * [Unterstützte SDR-Hardware](#unterstützte-sdr-hardware)
        * [DSP-, SIMD- und Dekodier-Optionen](#dsp--simd--und-dekodier-optionen)
        * [Empfohlene Minimalkonfiguration (RTL-SDR auf x86_64)](#empfohlene-minimalkonfiguration-rtl-sdr-auf-x86_64)
    * [Bauen mit qmake](#bauen-mit-qmake)
* [DABstar unter macOS bauen](#dabstar-unter-macos-bauen)
* [Installation des RTL-SDR-Treibers](#installation-des-rtl-sdr-treibers)
* [USRP UHD installieren](#usrp-uhd-installieren)
* [AirSpy installieren](#airspy-installieren)
<!-- TOC -->

Folgendes wird benötigt, um DABstar unter Ubuntu zu installieren (getestet unter Ubuntu 24.04).
Ein C++20-fähiger Compiler ist erforderlich (z. B. GCC ≥ 11; der Standard-GCC 13 von Ubuntu 24.04 passt).

```bash
sudo apt-get update
sudo apt-get install -y \
    git cmake build-essential g++ \
    libsndfile1-dev libfftw3-dev zlib1g-dev libusb-1.0-0-dev \
    qt6-base-dev qt6-multimedia-dev qt6-charts-dev \
    qt6-tools-dev qt6-l10n-tools
```

`qt6-tools-dev` und `qt6-l10n-tools` sind optional. Ohne sie enthält DABstar nur englische Tooltips (CMake zeigt eine Warnung).

## VOLK installieren

Mehrere Teile (u. a. der OFDM-Decoder und die Frequenzkorrektur) verwenden die Bibliothek [VOLK](https://www.libvolk.org/)
(Vector-Optimized Library of Kernels) für SIMD-vektorisierte Signalverarbeitungsoperationen.
Das senkt die CPU-Last spürbar, besonders auf Rechnern mit SSE/AVX-fähigen Prozessoren.
Empfohlen wird VOLK in Version 3.3.0 oder neuer.

Ubuntu 24.04 liefert VOLK 3.1 aus; installieren Sie die paketierte Version oder bauen Sie für ≥ 3.3.0 aus den Quellen:
```bash
sudo apt-get install libvolk-dev
```
oder aus den Quellen bauen:
```bash
git clone --recursive https://github.com/gnuradio/volk.git
cd volk
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j4
sudo make install
sudo ldconfig
```
Aktivieren Sie VOLK im DABstar-Build, indem Sie dem `cmake`-Aufruf `-DSSE_OR_AVX=ON` hinzufügen (siehe unten).

## FDK-AAC installieren

Da libfaad Probleme mit Diensten niedriger Bitrate hatte, verwendet DABstar Fraunhofer FDK-AAC. FDK-AAC bietet außerdem eine gut funktionierende Verschleierung von Audioaussetzern.
Da die Paketversion mancher Linux-Distributionen Fehler bei PS-Diensten (Parametric Stereo) hat, wird empfohlen, aus den Quellen zu bauen.
Ich habe die neueste getaggte Version v2.0.3 verwendet (enthält die AAC-Decoder-Bibliothek v3.2.0):
```bash
git clone https://github.com/mstorsjo/fdk-aac.git
cd fdk-aac
git checkout v2.0.3
mkdir build && cd build
cmake ..
make -j4
sudo make install
sudo ldconfig
```

## DABstar bauen
```bash
git clone https://github.com/tomneda/DABstar.git
cd DABstar
mkdir build && cd build
cmake .. -DAIRSPY=ON -DSPYSERVER=ON -DSDRPLAY=ON -DHACKRF=ON -DLIMESDR=ON -DRTL_TCP=ON -DPLUTO=ON -DUHD=ON -DRTLSDR=ON -DSOAPY=ON -DVITERBI_AVX2=ON -DFDK_AAC=ON -DSSE_OR_AVX=ON
make -j4
```

### CMake-Build-Optionen

Über CMake-Flags können Sie den Build anpassen und nur die SDR-Hardware und Optimierungen aktivieren, die Sie benötigen:

#### Unterstützte SDR-Hardware

| CMake-Option | Standard | Beschreibung |
|---|---|---|
| `-DRTLSDR=ON` | ON | RTL-SDR-USB-Sticks |
| `-DRTL_TCP=ON` | OFF | RTL-TCP-Client für SDR im Netzwerk |
| `-DAIRSPY=ON` | OFF | AirSpy SDR |
| `-DSPYSERVER=ON` | OFF | SpyServer-Client für SDR im Netzwerk |
| `-DHACKRF=ON` | OFF | Great Scott Gadgets HackRF One |
| `-DSDRPLAY=ON` | OFF | SDRplay-RSP-Geräte (RSP1, RSP1A, RSP2, RSPduo, RSPdx) |
| `-DPLUTO=ON` | OFF | Analog Devices ADALM-PLUTO SDR |
| `-DLIMESDR=ON` | OFF | Lime Microsystems LimeSDR |
| `-DUHD=ON` | OFF | Ettus Research USRP UHD |
| `-DSOAPY=ON` | OFF | SoapySDR, generischer Geräte-Wrapper |

#### DSP-, SIMD- und Dekodier-Optionen

| CMake-Option | Standard | Beschreibung |
|---|---|---|
| `-DVITERBI_AVX2=ON` | OFF | 16-fach-AVX2-SIMD-Viterbi-Decoder (am schnellsten auf modernen x86_64-CPUs) |
| `-DVITERBI_SSE2=ON` | OFF | SSE2-SIMD-Viterbi-Decoder (für ältere x86_64-CPUs) |
| `-DVITERBI_NEON=ON` | OFF | ARM-NEON-SIMD-Viterbi-Decoder (für ARM / Raspberry Pi) |
| `-DSSE_OR_AVX=ON` | OFF | Vektorisierte OFDM-Dekodierung und Frequenzkorrektur (benötigt VOLK) |
| `-DFDK_AAC=ON` | ON | Hochwertiger Fraunhofer-FDK-AAC-Audiodecoder |
| `-DUSE_LIQUID=ON` | OFF | Liquid DSP für Halbbandfilter und Resampler (benötigt liquid-dsp) |
| `-DDATA_STREAMER=ON` | OFF | Streamer für Rohdaten über TCP |

#### Empfohlene Minimalkonfiguration (RTL-SDR auf x86_64)

```bash
cmake .. -DRTLSDR=ON -DVITERBI_AVX2=ON -DSSE_OR_AVX=ON
```
*(Verwenden Sie `-DVITERBI_SSE2=ON` statt `-DVITERBI_AVX2=ON`, wenn Ihr Prozessor kein AVX2 unterstützt.)*

Um das Kompilieren zu beschleunigen, können Sie dem `make`-Befehl das Argument `-j<n>` mit `<n>` als Anzahl der Threads mitgeben, z. B. `make -j4`.
Wählen Sie keine zu hohe Zahl, da dem System sonst der Speicher ausgehen kann!

Optional können Sie im Build-Ordner die Unit-Tests ausführen mit
```bash
ctest
```
(das Bauen der Tests lässt sich mit `-DBUILD_TESTING=OFF` abschalten).

Schließlich finden Sie im Build-Ordner die Programmdatei, die Sie starten können mit
```bash
./dabstar
```

Sie können versuchen, die Software im System zu installieren mit
```bash
sudo make install
sudo ldconfig
```
Um DABstar wieder zu deinstallieren:
```bash
sudo make uninstall
```

### Bauen mit qmake

Alternativ lässt sich DABstar mit qmake über `dabstar.pro` bauen. Unter Windows werden die Bibliotheken aus `../dabstar-libs` verwendet.
Unter Linux werden die Bibliotheken per pkg-config aus dem System genommen (dieselben Pakete wie beim CMake-Build).
Die Optionen werden über die Zeilen `CONFIG += ...` am Anfang von `dabstar.pro` gewählt. Unter Linux wird eine Option
automatisch (mit einer Meldung) deaktiviert, wenn ihre Bibliothek oder ihr Header nicht installiert ist. Ohne FDK-AAC wird stattdessen libfaad verwendet.

```bash
mkdir build-qmake && cd build-qmake
qmake6 ../dabstar.pro
make -j4
```

**TLS unter Windows:** Manche Kachelserver (z.B. die Sentinel-2-Ebene der TII-Karte) akzeptieren nur TLS 1.3, das vom
Schannel-Backend unter Windows 10 (Qts Standard unter Windows) nicht unterstützt wird. DABstar bevorzugt Qts OpenSSL-Backend,
wenn es verfügbar ist. Dazu `tls/qopensslbackend.dll` (aus Qts `plugins/tls`) zusammen mit `libssl-3-x64.dll` und
`libcrypto-3-x64.dll` neben `dabstar.exe` ausliefern. Das verwendete TLS-Backend wird beim Start protokolliert.

## DABstar unter macOS bauen

> **Hinweis:** Der macOS-Build ist bisher ungetestet, da kein Mac zur Verfügung stand. Rückmeldungen sind willkommen.

Die Bibliotheken werden mit [Homebrew](https://brew.sh) installiert. Für den Compiler werden die Xcode-Kommandozeilenwerkzeuge (`xcode-select --install`) benötigt.
```bash
brew install cmake pkg-config qt fftw libsndfile volk libusb
```
Homebrew stellt FDK-AAC nicht mehr bereit (wegen der Lizenz deaktiviert), daher wie unter
[FDK-AAC installieren](#fdk-aac-installieren) beschrieben aus den Quellen bauen, ohne `sudo ldconfig` (unter macOS weder vorhanden noch nötig).

Für RTL-SDR-Sticks wird (wie unter Linux) die Bibliothek von [old-dab](https://github.com/old-dab/rtlsdr) empfohlen.
Benötigt wird nur die Bibliothek (nicht die `rtl_*`-Werkzeuge), sie wird nach `/usr/local` installiert:
```bash
git clone https://github.com/old-dab/rtlsdr.git
cd rtlsdr
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$(brew --prefix)"
make rtlsdr_shared
sudo mkdir -p /usr/local/lib /usr/local/include
sudo cp src/librtlsdr.dylib /usr/local/lib/
sudo cp ../include/rtl-sdr.h ../include/rtl-sdr_export.h /usr/local/include/
```
Alternativ lässt sich das Homebrew-Paket mit `brew install librtlsdr` verwenden.
Weitere SDR-Bibliotheken nach Bedarf, z.B. `brew install hackrf airspy libiio soapysdr uhd`.
Die SDRplay-API lässt sich mit dem Installer von der SDRplay-Webseite installieren.

Auf Apple Silicon (M1 und neuer) sind die x86-Optionen `-DVITERBI_AVX2=ON` und `-DVITERBI_SSE2=ON` nicht verfügbar
(CMake bricht mit einer Fehlermeldung ab), stattdessen `-DVITERBI_NEON=ON` verwenden:
```bash
git clone https://github.com/tomneda/DABstar.git
cd DABstar
mkdir build && cd build
cmake .. -DCMAKE_PREFIX_PATH="$(brew --prefix)" -DRTLSDR=ON -DFDK_AAC=ON -DVITERBI_NEON=ON -DSSE_OR_AVX=ON
make -j4
```
Auf einem Intel-Mac `-DVITERBI_AVX2=ON` (oder `-DVITERBI_SSE2=ON`) statt `-DVITERBI_NEON=ON` verwenden.

Der Build erzeugt das App-Bundle `DABstar.app`, das sich mit
```bash
open DABstar.app
```
starten oder mit `sudo make install` nach `/Applications` installieren lässt.

Die Bibliotheken der SDR-Geräte werden zur Laufzeit geladen. DABstar sucht sie in dieser Reihenfolge im App-Bundle (`DABstar.app/Contents/Frameworks`),
in `/usr/local/lib`, `/opt/homebrew/lib`, `/opt/local/lib` (MacPorts) und in `/Library/Frameworks`.

Um die App an andere weiterzugeben, eine eigenständige `.dmg`-Datei erzeugen. Dafür muss DABstar mit dem offiziellen Qt gebaut sein
(aus dem Qt-Online-Installer oder mit [aqtinstall](https://github.com/miurahr/aqtinstall)), da `macdeployqt` nicht alle Frameworks
der aufgeteilten Homebrew-Qt-Pakete findet (z.B. QtSvg für die SVG-Symbole):
```bash
aqt install-qt mac desktop 6.12.1 clang_64 -m qtmultimedia qtcharts --outputdir ~/Qt
cmake .. -DCMAKE_PREFIX_PATH="$HOME/Qt/6.12.1/macos;$(brew --prefix)" ...   # Optionen wie oben
make -j4
MACDEPLOYQT=~/Qt/6.12.1/macos/bin/macdeployqt bash ../scripts/create-dmg-macos.sh DABstar.app .
```
Das Skript kopiert Qt, alle weiteren benötigten Bibliotheken sowie die RTL-SDR-, HackRF- und AirSpy-Bibliotheken (falls installiert, aus `/usr/local/lib` oder sonst von Homebrew)
in die App, signiert sie ad-hoc und erzeugt `DABstar-<Version>-macos-<Architektur>.dmg`. Es zeigt außerdem die minimale macOS-Version an,
die die mitgelieferten Bibliotheken benötigen. Der GitHub-Workflow `.github/workflows/macos.yml` macht dasselbe und stellt die `.dmg`-Datei als Artefakt bereit.

Da die App nicht mit einer Apple-Developer-ID signiert ist, verweigert macOS nach einem Download den ersten Start.
Er lässt sich einmalig unter **Systemeinstellungen → Datenschutz & Sicherheit → Trotzdem öffnen** erlauben
(oder mit `xattr -dr com.apple.quarantine DABstar.app`).

## Installation des RTL-SDR-Treibers

Es wird empfohlen, die RTL-SDR-Bibliothek aus dem Repository von old-dab aus den Quellen zu bauen. Siehe https://github.com/old-dab/rtlsdr.

Es wird dann außerdem empfohlen, den Standardtreiber zu entfernen, falls er installiert ist.

Wenn Sie beim Betrieb von DABstar den Standardtreiber verwenden, erhalten Sie ein Hinweisfenster dazu; DABstar funktioniert aber trotzdem einigermaßen damit.

Der Treiber von old-dab sollte weiterhin kompatibel mit anderen Anwendungen sein, die diesen Treiber verwenden.

Den Standardtreiber entfernen Sie mit:
```bash
sudo apt remove rtl-sdr librtlsdr-dev
sudo ldconfig
```

Wenn Sie dennoch die Standardversion von Ubuntu verwenden möchten (was nicht empfohlen wird, da der Treiber von old-dab einige Verbesserungen enthält):
```bash
sudo apt install rtl-sdr librtlsdr-dev
sudo ldconfig
```

## USRP UHD installieren

Am besten funktioniert hat bei mir UHD aus dem Repository von Ettus Research.

```bash
sudo add-apt-repository ppa:ettusresearch/uhd
sudo apt-get update
sudo apt-get install libuhd-dev uhd-host
```

## AirSpy installieren

Details siehe https://github.com/airspy/airspyone_host

```bash
git clone https://github.com/airspy/airspyone_host.git
cd airspyone_host
mkdir build && cd build
cmake ../ -DINSTALL_UDEV_RULES=ON
make -j4
sudo make install
sudo ldconfig
```
