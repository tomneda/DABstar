# DABstar

**English** | [Deutsch](README.de.md)

## Table of Content
<!-- TOC -->
* [Pictures from DABstar](#pictures-from-dabstar)
    * [Main window](#main-window)
        * [Header](#header)
        * [Now playing card](#now-playing-card)
        * [Dynamic label and Dynamic Label Plus](#dynamic-label-and-dynamic-label-plus)
        * [Tool buttons in the main window](#tool-buttons-in-the-main-window)
        * [Bottom row: indicators and meters](#bottom-row-indicators-and-meters)
            * [Traffic Light indicators](#traffic-light-indicators)
            * [Meters](#meters)
        * [File player in the main window](#file-player-in-the-main-window)
    * [Ensemble List window (device mode)](#ensemble-list-window-device-mode)
    * [Ensemble List window (file mode)](#ensemble-list-window-file-mode)
    * [Configuration window](#configuration-window)
        * [Tooltip language](#tooltip-language)
        * [Set to Defaults](#set-to-defaults)
    * [Scope Spectrum Correlation Statistic window](#scope-spectrum-correlation-statistic-window)
    * [FIB content window](#fib-content-window)
    * [Journaline window](#journaline-window)
    * [EPG window](#epg-window)
    * [TII-list window which shows received transmitter details](#tii-list-window-which-shows-received-transmitter-details)
    * [Map view of received transmitters](#map-view-of-received-transmitters)
    * [Application update dialog](#application-update-dialog)
    * [Version and Copyright Information window](#version-and-copyright-information-window)
    * [Audio Service Details window of the selected service](#audio-service-details-window-of-the-selected-service)
    * [The PRS correlation window of a whole DAB frame (CIR)](#the-prs-correlation-window-of-a-whole-dab-frame-cir)
    * [Some of the device windows](#some-of-the-device-windows)
* [Releases](#releases)
* [Introduction and history](#introduction-and-history)
* [Ensemble List](#ensemble-list)
    * [Two operation modes](#two-operation-modes)
    * [Controls](#controls)
    * [Favorites and notes](#favorites-and-notes)
    * [Color coding in the table](#color-coding-in-the-table)
    * [Filter chips](#filter-chips)
    * [Stored data per ensemble](#stored-data-per-ensemble)
* [Service List](#service-list)
    * [Filter chips and filter text](#filter-chips-and-filter-text)
    * [Favorites](#favorites)
    * [Sorting](#sorting)
    * [Target Button](#target-button)
    * [File end action (Stop / Loop / ANS)](#file-end-action-stop--loop--ans)
    * [Fast file playback](#fast-file-playback)
    * [Deep scan of files](#deep-scan-of-files)
    * [Some help for scanning](#some-help-for-scanning)
* [EPG (Electronic Programme Guide)](#epg-electronic-programme-guide)
* [Saving slides, MOT objects and EPG](#saving-slides-mot-objects-and-epg)
* [ETI file playback](#eti-file-playback)
* [Drag and drop](#drag-and-drop)
* [Coherent demodulation](#coherent-demodulation)
* [Iterative Viterbi and Reed-Solomon decoding (DAB+)](#iterative-viterbi-and-reed-solomon-decoding-dab)
* [Automatic volume leveling](#automatic-volume-leveling)
* [Audio effects](#audio-effects)
* [Configuration and Data Files](#configuration-and-data-files)
* [Installing on Linux from current mainline](#installing-on-linux-from-current-mainline)
* [Licences](#licences)
    * [OpenStreetMap](#openstreetmap)
    * [Country flags](#country-flags)
    * [Journaline](#journaline)
<!-- TOC -->

More detailed documents (audio processing, coherent demodulation, building) are listed in the [documentation index](docs/README.md).
The changes of each version are listed in the [release notes](docs/release-notes/README.md).

---

## Pictures from DABstar

### Main window

![](res/for_readme/mainwidget.png)

(move over the elements to get tooltip information)

The main window is divided into a header, the service list on the left, the "now playing" card with the slide, the tool dock
and the dynamic label area on the right, and a bottom row with indicators, meters and the volume control.
The main window has no fixed minimum size anymore, the slide scales with the window.

#### Header

| Element             | Meaning                                                                                                                       |
|---------------------|-------------------------------------------------------------------------------------------------------------------------------|
| Logo and version    | Click to show the [version and copyright information](#version-and-copyright-information-window)                              |
| Ensemble name       | Name of the received ensemble (the tooltip shows the EId). Below: channel · frequency · country                               |
| Signal bars         | Reception quality derived from the SNR (5 bars at 4 / 7 / 10 / 14 / 18 dB)                                                    |
| Transmitter         | Name of the selected received transmitter (TII) and a line with distance, direction, TII main/sub ID and its index *i/N*. With "Auto. iterate over TII entries" all received transmitters are shown one after the other |
| EWS                 | The ensemble participates in the Emergency Warning System (ASA in Germany)                                                    |
| EPG / SI / LOGO     | SPI activity of the ensemble: programme information, service information and station logos. Steady: received, flickering: being received. The EPG tooltip shows the time range of the received programmes |
| Clock               | DAB time with the date below (with "UTC" suffix if "Use UTC time" is selected). It shows `--:--:--` as long as no DAB time is received |

#### Now playing card

The card above the slide shows the station logo (received via SPI, otherwise a colored placeholder with the initials of the service),
the service name (the tooltip shows the SId), the programme type, and the currently running programme from the [EPG](#epg-electronic-programme-guide)
with its start time, remaining minutes and a progress bar (the tooltip also shows the next programme).

The status indicators below the service name are arranged in two lines; each column holds indicators that belong together
(sub-channel, audio codec, stereo, audio output, traffic, PAD data, Journaline). Inactive indicators are shown in gray:

| Indicator | Meaning                                                                                                                                                                                     |
|-----------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| 72 kbps   | AAC decoder input bit rate (including MOT data)                                                                                                                                             |
| EEP 3-A   | The current (Viterbi) protection mode                                                                                                                                                       |
| HE-AAC    | The used audio decoder (DAB+: HE-AAC, DAB: MP2)                                                                                                                                             |
| SBR       | Whether Spectral Band Replication mode is active                                                                                                                                            |
| Stereo    | Whether stereo mode is active                                                                                                                                                               |
| PS        | Whether Parametric Stereo mode is active                                                                                                                                                    |
| 48 kSps   | The sample rate to the audio signal                                                                                                                                                         |
| DRC       | Dynamic Range Control: the broadcaster sends DRC data (DAB+: in the AAC stream, only detectable with the FDK-AAC decoder and if a reference level or presentation mode is sent too; DAB: in the F-PAD). The DRC data are not applied to the audio yet |
| TP        | Traffic Programme: the service supports road traffic announcements (FIG 0/18)                                                                                                               |
| ANN       | Whether an announcement is currently being broadcast (FIG 0/19). Its type (e.g. Road Traffic Flash) is shown instead of the programme type                                                  |
| SLS       | Slideshow: steady if signalled by the service, flickering while MOT slideshow data are received                                                                                             |
| DL+       | Dynamic Label Plus: steady while DL Plus tags (e.g. artist, title) are present, flickering when new DL Plus data are received                                                               |
| JRN       | [Journaline](#journaline-window): steady while Journaline data are present, flickering when new Journaline data are received                                                                |
| ALT       | Alternatives: the service is transmitted on FM (FIG 0/6 and FIG 0/21) or in other DAB ensembles (FIG 0/24 and FIG 0/21) too, sent only by some ensembles. The tooltip shows the FM frequencies and the DAB channels |

#### Dynamic label and Dynamic Label Plus

Below the slide the dynamic label is shown in labeled rows. If the service sends Dynamic Label Plus (DL Plus) tags, they are evaluated:

| Row                  | Content                                                                                                                                  |
|----------------------|------------------------------------------------------------------------------------------------------------------------------------------|
| Text                 | The dynamic label text                                                                                                                   |
| Artist / Title       | Artist and title of the running song. Without a running song but with programme tags, these rows show **Programme** and **Host** instead |
| Homepage             | Clickable link from the DL Plus tags (programme homepage or info URL). Without such tags, the first URL in the text is used if "Homepage from dyn. label" is selected in the configuration |
| More                 | Further DL Plus tags (e.g. album, composer, news, weather, phone, e-mail, …) as "Key: text", changing every 5 seconds                    |

Empty fields are shown with a dimmed "–", long texts scroll. Scan progress, warnings and error messages (e.g. device problems) are temporarily shown in this area instead.

#### Tool buttons in the main window

The tool buttons on the right side of the slide are grouped and labeled with short texts (move over them to get tooltip information):

| Group        | Button | Function                                                                                                                                    |
|--------------|--------|---------------------------------------------------------------------------------------------------------------------------------------------|
| SERVICE DATA | EPG    | Open the programme guide (see [EPG](#epg-electronic-programme-guide)). Enabled if programme data of the current or of other ensembles are available, red if only outdated data of the current ensemble are available |
|              | JRN    | Open the [Journaline](#journaline-window) window, enabled if Journaline data are received                                                   |
|              | SLS    | Open the folder with the saved slides (see [Saving slides, MOT objects and EPG](#saving-slides-mot-objects-and-epg)). If a slide is shown, its folder is opened and the slide is selected |
| RECORDING    | AAC    | Save the audio frames (AAC or MP2) to a file                                                                                                |
|              | WAV    | Save the audio output as uncompressed PCM file                                                                                              |
|              | DYL    | Save the dynamic label text to a file                                                                                                       |
|              | ETI    | Save the ensemble content as ETI file (can be played again, see [ETI file playback](#eti-file-playback))                                    |
|              | RAW    | Save the raw input signal (IQ samples) to a file                                                                                            |
| ANALYSIS     | AUD    | Show the [details of the selected audio service](#audio-service-details-window-of-the-selected-service)                                     |
|              | FIB    | Show the [FIB content](#fib-content-window) list                                                                                            |
|              | CIR    | Show the [Channel Impulse Response](#the-prs-correlation-window-of-a-whole-dab-frame-cir) of a whole DAB frame                              |
|              | TII    | Show the detailed [TII list](#tii-list-window-which-shows-received-transmitter-details) (needs the receiver coordinates in the configuration) |
|              | MAP    | Show the [map](#map-view-of-received-transmitters) of the received transmitters                                                             |
|              | SIG    | Show the [spectrum, constellation and other DAB signal views](#scope-spectrum-correlation-statistic-window)                                 |
|              | SDR    | Show the control widget of the [SDR device](#some-of-the-device-windows)                                                                    |

Below the service list you select the source with **Play files** or **Play on** (with the device selection), and the **ENS** button opens
the [Ensemble List](#ensemble-list) to scan live channels or sample/ETI files.

Buttons whose function is not usable in the current state (e.g. no running channel, a scan in progress or ETI file playback) are disabled.

#### Bottom row: indicators and meters

![](res/for_readme/mainwidget_snr_mer.png)

From left to right: the **C**/**D** button (switches between [coherent and differential demodulation](#coherent-demodulation)), traffic light indicators, the Reed-Solomon decoding meter, the **A/Q** toggle, the level meter, the **L** and **E** buttons,
the loudness/correlation meter, mute, volume and the configuration button.

##### Traffic Light indicators

The traffic light indicators provide real-time diagnostic information on signal quality, synchronization, error correction, and audio decoding:

| Indicator | Meaning | Details / Thresholds |
|-----------|---------|----------------------|
| **COH**   | Coherent demodulation state indicator *(only active if the coherent demodulation is selected)* | **Green**: Channel estimate ready, coherent demodulation in use<br>**Red-Yellow**: Channel estimate not ready yet, differential demodulation in use<br>**Off**: Differential demodulation selected |
| **FIC**   | FIC/FIB (Fast Information Channel/Block) quality indicator | **Green**: ≥ 95% FIB CRC success<br>**Yellow-Green**: ≥ 85% FIB CRC success<br>**Yellow**: ≥ 65% FIB CRC success<br>**Red-Yellow**: ≥ 45% FIB CRC success<br>**Red**: < 45% FIB CRC success *(if not green, reception is very unlikely)* |
| **FRM**   | Frame / superframe synchronization and Fire Code header quality indicator | **Green**: 0 frame / superframe errors<br>**Yellow-Green**: 1 error<br>**Yellow**: 2–3 errors<br>**Red-Yellow**: 4–5 errors<br>**Red**: > 5 errors |
| **RSC**   | Reed-Solomon / CRC error indicator *(DAB+ only)* | **Green**: Error-free reception (no RS or CRC errors)<br>**Yellow**: Errors detected but successfully repaired by Reed-Solomon<br>**Red**: Uncorrectable errors (audible audio drops will occur) |
| **AAC**   | AAC core decoding syntax / bitstream quality indicator *(DAB+ only)* | **Green**: 0 AAC decoding errors<br>**Yellow-Green**: 1 error<br>**Yellow**: 2–3 errors<br>**Red-Yellow**: 4–5 errors<br>**Red**: > 5 errors |
| **ABS**   | Audio buffer state indicator (Audio Bit Stream) | **Green**: Buffer fill level normal<br>**Red**: Buffer fill level critical (too low or too high)<br>**Yellow-Green** / **Red-Yellow**: Audio rate adaptation active (~1% audio speed adjustment) |

##### Meters

| Element                   | Meaning                                                                                                                                         |
|---------------------------|-------------------------------------------------------------------------------------------------------------------------------------------------|
| RS / IT                   | DAB+ Reed-Solomon codeword error rate over about 3 seconds. **RS**: uncorrectable codewords after the first Viterbi decoding, **IT**: codewords still uncorrectable after the [iterative decoding](#iterative-viterbi-and-reed-solomon-decoding-dab) |
| A/Q                       | Toggles the level meter between audio level (**A**, left/right in dBFS) and signal quality (**Q**, SNR and MER bar graph). Disabled during ETI file playback |
| L                         | Switches the [automatic volume leveling](#automatic-volume-leveling) on (cyan) or off (gray)                                                    |
| E                         | Switches the [audio effects](#audio-effects) on (violet) or off (gray), a right click opens the preset menu                                     |
| Loudness / correlation    | Top: short-term loudness (3 s, EBU R128 / ITU-R BS.1770) in LUFS; with active volume leveling the applied gain in ΔLU (cyan). Bottom: stereo correlation from −1 to +1 (+1: mono, 0 to +1: normal stereo, around 0: very wide, below 0: phase problems) |

#### File player in the main window

![](res/for_readme/mainwidget_fileplayer.png)

(an ETI file is played here, so some buttons are disabled)

When a recorded IQ sample file (RAW, WAV/SDR or XML) or an ETI file (see [ETI file playback](#eti-file-playback)) is played, a file player bar is shown
below the bottom row of the main window (it is hidden in device mode). It shows:

| Element            | Meaning                                                                                                          |
|--------------------|------------------------------------------------------------------------------------------------------------------|
| File name          | The path of the played file (shortened in the middle if too long, the tooltip shows the full path)               |
| Play/Pause button  | Pauses or resumes the playback of the file                                                                       |
| Fast button        | Plays the file as fast as possible without audio (see [Fast file playback](#fast-file-playback))                 |
| Time               | Elapsed time / total time of the file                                                                            |
| Position slider    | Shows the current position within the file. Grab the handle (or click on the groove) to jump to another position |
| File end action    | What to do when the file end is reached: **Stop**, **Loop** or **ANS** (see [File end action](#file-end-action-stop--loop--ans)) |

While files are scanned, the bar only shows the progress and its controls are disabled.

Files and folders can also be dropped onto the main window or the Ensemble List, see [Drag and drop](#drag-and-drop).

### Ensemble List window (device mode)

The Ensemble List in device/channel scan mode. The table shows all known DAB channels with their
scan status, ensemble name, ensemble ID, ITU country code, signal quality (SNR/MER) and more.
Color coding gives a quick overview: not-yet-scanned channels appear greenish, successfully scanned
ones in a neutral gray, and channels with no detectable signal are highlighted in red.

![](res/for_readme/ensemble-list-device.png)

### Ensemble List window (file mode)

The Ensemble List in file playback mode. Here you can add recorded DAB IQ sample files,
have them scanned automatically and keep track of which files contain usable DAB signals.
The "Remove 'No signals'" button helps clean up the list of invalid recordings. Favorites and personal notes can be set for each entry.

![](res/for_readme/ensemble-list-file.png)

### Configuration window

![](res/for_readme/configuration.png)


(Use tooltips for detailed explanations, each tooltip also shows the default value)

The settings are grouped into:

| Group             | Settings                                                                                                                         |
|-------------------|----------------------------------------------------------------------------------------------------------------------------------|
| Audio             | Sound output, peak level delay, test tone, audio dropout concealing, the [automatic volume leveling](#automatic-volume-leveling) and the [audio effects](#audio-effects) with their parameters and presets |
| Updates           | Automatic check for updates and manual check                                                                                     |
| General           | Always on top, close without asking, UTC time, homepage from dynamic label, native file dialogs, [tooltip language](#tooltip-language) |
| File Saving       | Base path and the options for [saving slides, MOT objects and EPG](#saving-slides-mot-objects-and-epg), native IQ format for RAW dumps |
| Signal Processing | [Demodulation](#coherent-demodulation) and DC/IQ correction options                                                              |
| TII Settings      | TII iteration, TII collisions for a sub ID, TII threshold and loading the TII table                                              |
| Home Location     | Latitude and longitude of the receiver (needed for TII distances and the map)                                                    |

#### Tooltip language

The tooltips are available in English and German. All other texts of the user interface are always in English, as longer words could break the layout.
**Tooltip language** in the group *General* offers *System* (default, uses the language of the operating system), *English* and *Deutsch*.
A change takes effect the next time the program starts.

#### Set to Defaults

**Set to Defaults…** opens a dialog where you select what should be reset. With **Reset and restart** DABstar does the selected actions and restarts.

![](res/for_readme/set-defaults.png)

| Option                                                       | Preselected |
|--------------------------------------------------------------|:-----------:|
| Reset window sizes and positions                             |     no      |
| Reset home location position                                 |     no      |
| Clear audio effects user presets                             |     no      |
| Delete the FFTW wisdom file (`fftwf_wisdom.txt`, generated anew) |  yes    |
| Set default settings (except peak level, home location and user presets) | yes |
| Delete ensemble/service database (including favorites)       |     no      |
| Delete the cache folder (station logos, EPG data, map tiles, FFTW wisdom) | no |

### Scope Spectrum Correlation Statistic window

![](res/for_readme/scope-spec-corr.png)

Shows the spectrum scope, IQ constellation, impulse response/correlation and carrier related components with interactive horizontal and vertical zooming/panning. 

### FIB content window

![](res/for_readme/fib-content.png)

Shows the content of the FIC (Fast Information Channel) of the current ensemble. For the audio services it also lists the supported announcement types,
the applications in the X-PAD, the FM frequencies (**Also on FM**) and the other DAB ensembles which carry the same service (**Also on DAB**), as far as sent by the broadcaster.
**Also on FM** and **Also on DAB** are also shown in the [Audio Service Details window](#audio-service-details-window-of-the-selected-service).

The row of the currently played service is marked. Double-click an audio service to select (play) it, the other rows do not react to clicks.
The content can be saved to a CSV file with **Save to CSV**, **Open save folder** opens the storage folder and selects the last saved file.

### Journaline window

![](res/for_readme/journaline.png)

Journaline is supported as a separate data service and also when it is transmitted within the X-PAD of an audio service (signaled via FIG 0/13).

### EPG window

![](res/for_readme/epg.png)

Shows the programme guide of the current ensemble and the cached programme guides of the other ensembles of the service list, see [EPG](#epg-electronic-programme-guide).

### TII-list window which shows received transmitter details

![](res/for_readme/TII-list.png)

Displays detected Transmitter Identification Information (TII), including main/sub ID, transmitter location, distance, azimuth, and signal strength. The transmitter list can be exported directly to CSV or KML format for external mapping and propagation analysis.

### Map view of received transmitters

![](res/for_readme/map.png)

The map is rendered directly in its own DABstar window (map tiles are loaded from the internet and cached locally).
Drag to pan, use the mouse wheel or double-click to zoom, and click a transmitter to show its details.

The panel on the right lists the received transmitters and offers these controls:

| Element                           | Function                                                                                                                                                                                                                                                                   |
|-----------------------------------|----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| Map                               | Map background: **OpenStreetMap** (street map), **OpenTopoMap** (topographic map with contour lines and hill shading) or **Sentinel-2 (satellite)** (cloudless satellite image with 10 m per pixel, not available on Windows 10 and older, as the server requires TLS 1.3) |
| Google Earth                      | Exports the shown transmitters, the home position and the estimated receiver position to a KML file and opens it in Google Earth Pro (if not installed, in the application registered for KML files)                                                                       |
| Google Earth Web                  | Exports the same data (without the uncertainty area) to a KML file in the download folder and opens the Google Earth website. The file has to be opened there with *File > Open local KML file*, no login is needed                                                        |
| Estimate receiver position (exp.) | Estimates the receiver position from the levels and delays of at least 3 received transmitters and marks it with a blue cross, e.g. for recordings with an unknown location. **This is experimental:** the result is at best a rough region and can be totally wrong       |
| Show uncertainty area             | Shows a blue area where the receiver could be according to the model: the more intense, the more probable                                                                                                                                                                  |

The same view with the topographic map (OpenTopoMap):

![](res/for_readme/map_topo.png)

### Application update dialog

![](res/for_readme/update.png)

### Version and Copyright Information window

![](res/for_readme/copyright-information.png)

### Audio Service Details window of the selected service

![](res/for_readme/tech-details.png)
![](res/for_readme/tech-details2.png)

The window shows the audio, reception and multiplex details of the service (codec, bit rate, Reed-Solomon corrected bytes and uncorrectable
codewords, lost audio frames, capacity units, …).
The audio display supports multiple visualization modes (FFT spectrum unfilled/filled, 8 log bands, or off) with interactive horizontal and vertical zooming/panning.

### The PRS correlation window of a whole DAB frame (CIR)

![](res/for_readme/corr-over-frame.png)

### Some of the device windows

![](res/for_readme/device-rtlsdr.png)
![](res/for_readme/device-rtltcp.png)
![](res/for_readme/device-hackrf.png)
![](res/for_readme/device-sdrplay.png)

Device configuration windows provide hardware-specific controls (gain, AGC, PPM correction, bandwidth). Supported RTL-SDR and RTL-TCP devices also display detected tuner chip types (e.g. R820T, R828D, E4000, FC0012/13, FC2580) and library/firmware information.

---

## Releases
For the latest AppImage versions see the
[Linux Release Page](https://github.com/tomneda/DABstar/releases/).

**Note for older hardware:** The released binaries (the Linux AppImage and probably also the Windows version) are built with Qt 6.12.1.
Qt versions newer than 6.9.3 need a CPU with SSE4.2, so these binaries no longer run on older CPUs like the Core 2 Duo.
On such hardware, build DABstar yourself with Qt 6.9.3 or older (see [Building and installing](docs/building.md)).

[old-dab](https://github.com/old-dab) also provides Windows versions, see the
[Windows Release Page](https://github.com/old-dab/DABstar/releases).
The feature-set could be a bit different between Linux and Windows, even with same version number.

For Macs with Apple Silicon (M1 and newer), the release page may also provide a `DABstar-<version>-macos-arm64.dmg`.
This version is experimental, as it is built automatically and not tested on a real Mac by the author.
Open the `.dmg` file and drag `DABstar.app` into `Applications`. As the app is not signed with an Apple Developer ID,
macOS refuses the first start. Allow it once in **System Settings → Privacy & Security → Open Anyway**.
The RTL-SDR, HackRF and AirSpy drivers are included.

## Introduction and history
The predecessor of [DABstar](https://github.com/tomneda/DABstar) was originally forked in June 2023 from Jan van Katwijk's great work of [Qt-DAB](https://github.com/JvanKatwijk/qt-dab)
from [commit](https://github.com/JvanKatwijk/qt-dab/commits/b083a8e169ca2b7dd47167a07b92fa5a1970b249) ([tree](https://github.com/JvanKatwijk/qt-dab/tree/b083a8e169ca2b7dd47167a07b92fa5a1970b249)) from 2023-05-30. Some fixes and adaptations from Qt-DAB made afterwards are included.

With what now amounts to (not just perceived) hundreds to thousands of hours of work, there are huge changes and additions (but also reductions) made and there will be bigger changes in the future,
I decided to give it the new name **DABstar**.

I noticed that since Qt-DAB 6.x, Qt-DAB also uses new code parts and ideas from here. I very much appreciate this :smiley:.
It is very gratifying that my work can give something back.

I will try to maintain always a working state on the head of the `main` branch, so use this for building the software for yourself.
**Please do not try any other branch besides `main` branch.**
They are intended for development, backups and tests and will not always work in their current state.

Recommended is to checkout a [Tag](https://github.com/tomneda/DABstar/tags) of a released version, these are better tested.

Since autumn 2024 [old-dab](https://github.com/old-dab) contributes significantly to DABstar, especially to synchronization, decoding and performance – many thanks for that!


## Ensemble List

The **Ensemble List** is a dedicated window for cataloging and scanning DAB ensembles (groups of radio stations) either from a live SDR
device or from pre-recorded IQ sample files.

**How to open it:** Click the blue **ENS** (Ensemble List) button in the main window.

### Two operation modes
(Select them on the main window with **Play files** or **Play on**, left from the **ENS** button)

| Mode                  | Description                                                                                                     |
|-----------------------|-----------------------------------------------------------------------------------------------------------------|
| Device / Channel scan | Scans all standard DAB channels via the connected SDR device and stores the result for each channel.            |
| File scan             | Scans a folder (or several folders) of recorded DAB IQ or ETI files and catalogs which ones contain valid signal data. |

### Controls

| Control                                    | Mode      | Description                                                                                                                                                                                                                                       |
|--------------------------------------------|:----------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| Reset database                             | both      | Clears the database for the current mode. Use this to force a complete rescan. Favorites and notes are kept. *Note: rescanning a large set of files takes time.*                                                                                  |
| Service list: current only                 | both      | Filters the **Service List** in the main window to show the current selected ensemble only (same as the channel chip in the service list).                                                                                                        |
| Start scan                                 | both      | Scans the entries currently visible in the list. While scanning the button shows the progress ("Stop scan 42%") and stops the scan when clicked. After the scan the channel/file and service played before are selected again. Individual rows can also be scanned by clicking them directly. |
| Scan type (left of "Start scan")           | file only | **Quick scan**: reads only the beginning of each file, as fast as possible. **Deep scan (missing)**: reads all files completely which have no completed deep scan yet. **Deep scan (all)**: reads all files completely, also those already deep scanned. See [Deep scan of files](#deep-scan-of-files). |
| Target button                              | both      | Scrolls the list to show the current entry in the center.                                                                                                                                                                                         |
| Filter entries                             | both      | Shows only the entries containing the entered text in any column (including the full note), case-insensitive.                                                                                                                                     |
| Note                                       | both      | A personal note for the current entry (max. 128 characters), saved automatically. The list shows the first characters of the note.                                                                                                                |
| Remove 'No signals'                        | file only | Removes entries identified as containing no valid DAB signal. The "No signal" filter chip must be active to enable this button.                                                                                                                   |
| Folder with files to add                   | file only | Specifies the folder path whose files will be added to the database.                                                                                                                                                                              |
| Add files in folder to list                | file only | Adds all files from the selected folder to the database. Non-sample files are accepted and will be flagged as invalid during scanning. Maximum 10 000 files to avoid system slowdown.                                                             |
| Minimum file size (Sample / ETI, MB)       | file only | Sample files and ETI files smaller than these thresholds (default 100 MB and 4 MB) are skipped when adding files to the database. The hard minimum is 4 MB.                                                                                      |
| Add a single file and play                 | file only | Adds one recording to the database and starts playback immediately. If the file is already in the database it is selected and played. The minimum size thresholds do not apply (only the hard 4 MB minimum).                                    |

Files and folders can also be dropped onto the list, see [Drag and drop](#drag-and-drop).

### Favorites and notes

Click the star in the **Fav** column to mark an ensemble (or file) as favorite. Together with the note, the favorite state is kept when the
database is reset or the entry is scanned again. Click on a column header to sort the list (the sort direction is shown with an arrow in the header).

### Color coding in the table

The table uses background colors to give a quick status overview:

| Color    | Meaning                        |
|----------|--------------------------------|
| Greenish | Channel / file not yet scanned |
| Grayish  | Successfully scanned entry     |
| Reddish  | No signal detected (failed)    |

### Filter chips

Three filter chips control which entries are visible in the table. Each chip shows the number of its entries.
Their state may be changed automatically when a certain scan situation arises.
The label "Shown: x / total" shows how many entries are visible with all filters applied.

| Chip      | Shows                                       |
|-----------|---------------------------------------------|
| New       | Entries that have not been scanned yet      |
| Valid     | Entries with a valid DAB signal             |
| No signal | Entries where no valid DAB signal was found |

### Stored data per ensemble

The SQLite database stores the following information for each entry (exact fields differ between device and file mode):

| Field               | Description                                                                        |
|---------------------|------------------------------------------------------------------------------------|
| Channel / file path | DAB channel name (device mode) or full file path (file mode)                       |
| FId                 | Unique file identifier — hash of part of the file content (file mode only)         |
| Ensemble name & EId | Human-readable ensemble name and its numeric ensemble ID                           |
| ITU country code    | Country of origin encoded per ITU standard                                         |
| Frequency           | Nominal frequency (if known)                                                       |
| Offset              | The measured baseband offset                                                       |
| Audio DAB / DAB+    | Number of audio services in DAB (MP2) and in DAB+ (AAC) format                     |
| Error protection    | Error protection level and scheme parameters                                       |
| DSCTy / AppType     | Service type information, e.g., Journaline, EPG                                    |
| SNR / MER           | Signal-to-Noise Ratio and Modulation Error Ratio                                   |
| Last SId            | Last played Service ID — used to resume the same service after switching ensembles |
| Start               | Start date and time (UTC) of the recording, calculated from the DAB time. Only the date if the time is not known |
| Scan                | How the file was scanned: "Quick" or "Deep" (completed [deep scan](#deep-scan-of-files)), empty if not yet scanned or without signal (file mode only) |
| Length              | Play time of the recording                                                         |
| Slides / Logos / EPG Progr. | Number of different slides, services with a logo, and EPG programmes (deep scan) |
| Journaline / DL+ / DRC | Number of services with Journaline, with DL Plus and with DRC data (deep scan). For DAB+ services, DRC is only searched in the first 10 seconds and only with the FDK-AAC decoder |
| TII / Strongest Transmitter | Number of received transmitters and the name of the strongest one (deep scan, not with ETI files) |
| FIC err. / Audio err. | Share of faulty FIBs and audio frames (of all services, after the error correction) in the whole file, with IQ sample files counted from the first valid reception (deep scan)              |
| Service details     | Programme type, language, bit rate, protection level and number of slides per service (deep scan, not shown in the list yet) |
| Favorite / Note     | Favorite state and personal note (kept on database reset and rescans)              |

---

## Service List

The service list on the left side of the main window is stored in the SQLite database `dabstar08.db` in the
folder `~/.config/dabstar`.

![](./res/for_readme/service-selector.png)

Each row shows the station logo (received via SPI, otherwise a colored placeholder with the initials), the service name and,
for services of the current channel, the currently running programme from the EPG. Further columns are the channel
(the FId of the file in file mode) and the favorite star.

The current selected service is highlighted. With the dark blue colored entries, you will find other services from the same channel.
When you click on such services the switching time is quite short.

The services with a gray background are from another channel.
Selecting this will take a bit longer time (about 3 seconds) till audio comes up.

### Filter chips and filter text

Above the list you can restrict the shown services:

| Element         | Function                                                                                                         |
|-----------------|------------------------------------------------------------------------------------------------------------------|
| All *N*         | Show all services                                                                                                |
| ★ *N*           | Show only the favorite services                                                                                  |
| Channel chip    | Show only the services of the current channel (same as "Service list: current only" in the [Ensemble List](#ensemble-list)) |
| Filter services | Show only services containing the entered text in their name (case-insensitive)                                 |

### Favorites

Click the star at the end of a row to toggle the favorite state of this service (this does not select the service).
The favorites are stored separately with the service list, so a re-scan would not delete them.

### Sorting

When you click on a column header you can change the sorting (the direction is shown with an arrow in the header). Selecting the "Fav" column behaves such that
the favorites are always placed at the top while the service column is sorted (ascending or descending).

### Target Button

If you "lose" the current service selection you can click the target button <img src="res/icons/target.svg" width="20"/> right of the filter text.
The current service will be shown in the list center (if possible). The Ensemble List has the same button.

### File end action (Stop / Loop / ANS)

This is only active in file mode. With the combo box in the file player bar of the main window you select what happens when the file runs to its end:

| Action | Description                                                                                                   |
|--------|---------------------------------------------------------------------------------------------------------------|
| Stop   | The playback is paused at the beginning of the file. Press the play button to replay it.                      |
| Loop   | The file is replayed from its beginning, the current service is kept (default).                               |
| ANS    | Automatic Next Service: the file is replayed from its beginning and the next service in the service list is selected. |

With ANS you can listen to each service in a continuous stream.
Additionally, all slideshow pictures of the services within the files can be captured.
Together with the [fast file playback](#fast-file-playback) this is done in a much shorter time.

### Fast file playback

Click the fast button (double arrow) in the file player bar to play a recorded file as fast as the computer can decode it.
This is useful to collect data like slides, EPG or Journaline without waiting for the whole recording time. It works with all supported file types. ETI files are played
much faster than IQ sample files, as no OFDM and Viterbi decoding is needed.

- There is no audio output while the fast playback is active, and the audio (WAV, AAC, MP2) cannot be recorded. Click the button again to continue with audio in real time.
- After the selection of a file it is played in real time until the services are found, then the fast playback begins.
- The button state is kept when another file is selected, but it is not stored for the next program start.
- It has no effect while scanning files.
- To collect the data of all services of many files, use the [deep scan](#deep-scan-of-files) instead.

### Deep scan of files

Select **Deep scan (missing)** or **Deep scan (all)** in the [Ensemble List](#ensemble-list) (file mode) and click **Start scan** to read the visible files completely, each one only once, as fast as the computer can decode them.
All services of a file are decoded at the same time without audio. The slides, logos and EPG data are collected and further columns of the list are filled.
ETI files are read much faster than IQ sample files.

- A quick scan is not needed before.
- **Deep scan (missing)** skips files with a completed deep scan, so a stopped deep scan can be continued later. **Deep scan (all)** reads them again.
- The **Scan** column shows "Deep" for files with a completed deep scan. Enter "deep" or "quick" in the text filter to show only these files.
- To scan only one file, right-click its entry in the list and select **Deep scan this file**. It is also read again if its deep scan was already done.
- Slides, MOT objects and the EPG as XMLTV are saved as selected in the configuration. If saving slides is switched off, the slides are only counted.
- A file which was not read to its end keeps its former data in the list. Slides already saved are kept.
- The result is kept with a quick scan or when the file is played. It is deleted with **Reset database**.


### Some help for scanning

For a successful reception a good leveling of the device is necessary.
Click **SDR** to open the device widget (it differs for the different devices).
The best feedback regarding signal quality can be seen on the **Spectrum Scope** with **SIG**.
There, many explanations would be necessary for the details. Look at the tooltips for further help there.

Also, the clock in the header can be used as indicator. Its time is only shown if the DAB time information can be received.


## EPG (Electronic Programme Guide)

Many ensembles carry an EPG service with the programme schedules and further information of their services.
In current ETSI standards the EPG is called SPI (Service and Programme Information, ETSI TS 102 818 for the data model and ETSI TS 102 371 for the binary encoding used in DAB).
DABstar uses the more familiar term "EPG" in its user interface.
DABstar receives it **in the background**, independent of the selected audio service. So there is no need to select the EPG service itself.

This is always active (the EPG is not received while scanning). The SPI is received from data services and also from the X-PAD of audio services.

- The **EPG**, **SI** and **LOGO** indicators in the header flicker while programme information, service information or station logos are received.
- The **EPG** button in the main window gets enabled as soon as programme data of the ensemble (or cached ones of other ensembles) are available. Its tooltip shows the time range of the received programmes.
  If only outdated programme data are available (e.g. with an old recording), the button is red and the EPG window shows them with a hint.
- Click **EPG** to open (or close) the EPG window:

| Area           | Description                                                                                                                         |
|----------------|-------------------------------------------------------------------------------------------------------------------------------------|
| Service list   | All audio services of the service list (with logos, if transmitted, otherwise a placeholder with the initials), grouped by ensemble and sorted by the ensemble names (the header of the current ensemble is highlighted in blue, the blocks keep their positions when another ensemble is selected). After a channel change the window is shown disabled until all services of the new ensemble are received (at most 10 s). Services without programme data are greyed, the programme list stays empty for them. Services of ensembles without EPG service (according to the last reception) are shown in dark grey italic, their ensemble header is marked with "(no EPG)" and the details area shows a hint. The **EPG only** chip above the list shows only the services with programme data. The target chip selects the currently played service and scrolls the list to it. This is also done when another service is played. The currently played service is preselected. Double-click a service to select (play) it, a service of another ensemble switches the channel. |
| Day tabs       | Select the day of the shown programmes ("Today" and "Tomorrow" refer to the system date).                                          |
| Programme list | Start time, duration and title of each programme. The currently running programme is highlighted, past programmes are dimmed.      |
| Details        | Times, short and long description of the selected programme.                                                                       |

The currently running programme of a service is also shown in the [now playing card](#now-playing-card) and in the service list.

The times are shown in the local time of the ensemble (as the programmes are billed in this time) or in UTC if "Use UTC time" is selected.

The received EPG data are cached, so the last known EPG of an ensemble (or of a played file) is shown directly when it is selected again,
also after a restart. Cached data not received again within 14 days are deleted.
The cache is stored in `~/.cache/dabstar/epg_cache/` (station logos in `~/.cache/dabstar/station_logos/`).
The EPG window also shows the other ensembles of the service list with their cached EPG. While playing files, only the other files with cached EPG and only their services with programmes are shown
(the "EPG only" chip is hidden then); as their programmes are usually outdated, they are shown with the hint. Their service names are taken from the service list,
so ensembles which are no longer in the service list are not shown.

Optionally, the EPG of each ensemble can be saved as [XMLTV](https://github.com/XMLTV/xmltv/blob/master/xmltv.dtd) file to the `XMLTV/` folder
below the [base path for SLS/MOT/EPG](#saving-slides-mot-objects-and-epg) (see "Save EPG as XMLTV file per ensemble" in the configuration window), e.g. to use it in Kodi or Tvheadend.
The file name contains the ensemble name and the ECC/EId of the ensemble (e.g. `DR-Deutschland_e0_10bc.xml`) or the FId of a played file.
The file is updated when new EPG data are received.

## Saving slides, MOT objects and EPG

The files are saved below the base path set in the configuration ("Base path for SLS/MOT/EPG", default `~/DABstar7/`).
All options are off by default:

| Option                                           | Description                                                                                                                       |
|--------------------------------------------------|-----------------------------------------------------------------------------------------------------------------------------------|
| Save slides (SLS)                                | Each received slide is saved once to `SLS/by_ensemble_service/<ensemble>/<service>/`. The file name contains ensemble, service and a hash of the content, so repeated slides are not stored again |
| Additionally link slides in SLS/flat_hardlinked/ | All slides of all ensembles and services are additionally placed in the single folder `SLS/flat_hardlinked/`. These are hard links, so the picture data are stored only once on disk, and deleting a file in one folder keeps it in the other. On file systems without hard links (e.g. FAT32, exFAT) copies are made. When this option is switched on, DABstar offers to create the missing entries for already saved slides |
| Save other MOT objects (no slides)               | Other MOT objects (e.g. text or transport objects) are saved to `MOT/`. The file name contains ensemble and service, the file extension is detected from the content |
| Save EPG as XMLTV file per ensemble              | See [EPG](#epg-electronic-programme-guide), the files are saved to `XMLTV/`                                                        |

The **SLS** button in the main window opens the slide folder: the folder of the currently shown slide (with the slide selected) or the base folder `SLS/`.

## ETI file playback

Besides IQ sample files, recorded ETI(NI) files (e.g. made with the **ETI** dump button) can be opened like any other file.
The file type is detected from the file content.

As an ETI file contains the already decoded data of the ensemble (no IQ samples), the windows which need IQ samples are
not available in this mode: Spectrum Scope (**SIG**), **CIR**, **TII**, the **MAP** and the SNR/MER bar graph (the **A/Q** toggle is disabled). The ETI and RAW dump buttons are disabled, too.
Windows of these kinds which were open are hidden while an ETI file is played and shown again afterwards.

In the [Ensemble List](#ensemble-list) ETI files have their own minimum file size (default 4 MB).

## Drag and drop

Files and folders can be dragged from a file manager and dropped onto the main window or the [Ensemble List](#ensemble-list).
DABstar switches to file mode if necessary, adds the files to the Ensemble List (dropped folders are searched for files)
and plays the first valid file. Drops are ignored while a scan is running.

## Coherent demodulation

Besides the classical differential demodulation (DQPSK), DABstar offers a **coherent demodulation**, which needs less SNR, also with long echoes.
It was improved considerably in V7.1.0 and was better than the differential demodulation in almost all test cases, therefore it is the default now. Switch it with the "Coherent demodulation" checkbox in the configuration window or with the small **C**/**D** button left of the traffic lights in the main window.
The **COH** traffic light shows whether the channel estimate is ready.
The coherent demodulation needs noticeably more computing power; on a small single-board computer the differential demodulation may be the better choice.

How it works, its extensions compared to welle.io and how the channel averaging (Kalman gain) works is described in
[Coherent demodulation](docs/user/coherent-demodulation.md).

## Iterative Viterbi and Reed-Solomon decoding (DAB+)

DAB+ audio is protected by a convolutional code (Viterbi decoding) and additionally by a Reed-Solomon (RS) code over each superframe.
If some RS codewords of a superframe cannot be corrected, DABstar decodes the superframe again with the Viterbi decoder,
this time using the bytes of the correctly decoded codewords as known bits. This improves the decoding of the remaining codewords.
Up to 3 passes are done. This works automatically, there is no setting for it.

The **RS / IT** meter in the [bottom row](#meters) shows the gain: **RS** is the rate of uncorrectable codewords after the first decoding,
**IT** the rate after the iterative decoding.

The iterative decoding was taken from [welle.io](https://github.com/AlbrechtL/welle.io), many thanks!

## Automatic volume leveling

Different services (and programmes) are often broadcast with quite different loudness. The automatic volume leveling adapts the volume
so that the loudness stays near a target value (default −14 LUFS). Switch it on with "Automatic volume leveling" in the configuration window or with the **L** button
in the main window. While active, the loudness meter shows the applied gain in ΔLU (cyan).

The settings and details are described in [Audio processing](docs/user/audio-processing.md#automatic-volume-leveling).

## Audio effects

The audio effects change the sound of the audio output: dynamics (compression or expansion with threshold, attack and release), bass, treble, stereo width and reverb.
They were inspired by the "night mode" of older surround amplifiers. Switch them on with "Audio effects" in the configuration window or with the **E** button in the main window.

- Prepared presets: **Neutral**, **Night**, **Mono**, **Speech**, **Far** and **Punch**.
- Six user presets store your own settings (right click on **User 1** … **User 6** to save).
- The preset matching the current settings is highlighted. A right click on the **E** button opens a menu to choose a preset.

All settings, the presets and tips are described in [Audio processing](docs/user/audio-processing.md#audio-effects).

## Configuration and Data Files

DABstar stores its configuration and databases in the `~/.config/dabstar` directory:

- `settings03.ini`: Application configuration, window layouts, SDR settings, coordinates, and color schemes.
- `dabstar08.db`: SQLite database containing the Ensemble List (channel and file scan records, notes), the scanned services, and the favorites.
  The former files `servicelist04.db` and `ensemblelist04.db` are not imported and can be deleted.
Data which can be fetched again are stored in the cache directory `~/.cache/dabstar`:

- `station_logos/`: received station logos
- `epg_cache/`: received EPG data per ensemble and per played file (see [EPG](#epg-electronic-programme-guide))
- `map_tiles/`: loaded map tiles of all map backgrounds
- `fftwf_wisdom.txt`: FFTW wisdom file. It stores the results of the FFT planning (FFTW_MEASURE), so the (slow) measuring is done only once.
  Therefore, the very first start of DABstar (or the first start after an FFTW update) takes a bit longer.
  Former versions stored this file in `~/.config/dabstar`, it is deleted there automatically.

This folder can be deleted with the [Set to Defaults](#set-to-defaults) dialog.

Saved slides, MOT objects and XMLTV files are placed below the base path (default `~/DABstar7/`), see [Saving slides, MOT objects and EPG](#saving-slides-mot-objects-and-epg).

Diagnostic messages are written with Qt logging categories (e.g. `DabRadio`, `Mp4Processor`, `PadHandler`, `EpgMot`, `TiiManager`).
More details can be enabled with the standard Qt environment variable, e.g.
```bash
QT_LOGGING_RULES="Mp4Processor.debug=true" ./dabstar
```

## Installing on Linux from current mainline

How to install the dependencies (VOLK, FDK-AAC, Qt 6, …), build DABstar with CMake or qmake (including the build options)
and install the SDR drivers (RTL-SDR, USRP UHD, AirSpy) is described in [Building and installing](docs/building.md).

## Licences

Rights of Qt-DAB, AbracaDABra, welle.io (coherent demodulation, iterative Viterbi/Reed-Solomon decoding), Qt, FFTW, VOLK, FDK-AAC, libfaad, and libsndfile gratefully acknowledged.

Rights of developers of RTLSDR library, SDRplay libraries, AIRspy library and others gratefully acknowledged.

Rights of old-dab and other contributors gratefully acknowledged.

### OpenStreetMap

Map data © [OpenStreetMap](https://www.openstreetmap.org/copyright) contributors, available under the Open Database License (ODbL).
Map tiles are provided by the OpenStreetMap Foundation and used according to their [tile usage policy](https://operations.osmfoundation.org/policies/tiles/).

The other map backgrounds of the [map view](#map-view-of-received-transmitters):

- [OpenTopoMap](https://opentopomap.org): map data © OpenStreetMap contributors, SRTM; map style © OpenTopoMap (CC-BY-SA)
- [Sentinel-2 cloudless](https://s2maps.eu) by EOX IT Services GmbH (contains modified Copernicus Sentinel data 2020)

### Country flags

The country flags shown in the ensemble list are taken from [Flagpedia.net](https://flagpedia.net) (delivered via [flagcdn.com](https://flagcdn.com)) and are in the public domain.

### Journaline

Features NewsService Journaline(R) decoder technology by
Fraunhofer IIS, Erlangen, Germany.
For more information visit http://www.iis.fhg.de/dab
