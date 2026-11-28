# DABstar

**English** | [Deutsch](README.de.md)

## Table of Content
<!-- TOC -->
* [Table of Content](#table-of-content)
* [Pictures from DABstar](#pictures-from-dabstar)
    * [Main window](#main-window)
        * [Buttons in the main window](#buttons-in-the-main-window)
        * [Traffic Light indicators in the main window](#traffic-light-indicators-in-the-main-window)
        * [SNR and MER bar graph in the main window](#snr-and-mer-bar-graph-in-the-main-window)
        * [File player in the main window](#file-player-in-the-main-window)
    * [Ensemble List window (device mode)](#ensemble-list-window-device-mode)
    * [Ensemble List window (file mode)](#ensemble-list-window-file-mode)
    * [Configuration window](#configuration-window)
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
    * [Color coding in the table](#color-coding-in-the-table)
    * [Filter checkboxes](#filter-checkboxes)
    * [Stored data per ensemble](#stored-data-per-ensemble)
* [Service List](#service-list)
    * [Favorites](#favorites)
    * [Sorting](#sorting)
    * [Channel Buttons](#channel-buttons)
    * [Target Button](#target-button)
    * [File end action (Stop / Loop / ANS)](#file-end-action-stop--loop--ans)
    * [Some help for scanning](#some-help-for-scanning)
* [EPG (Electronic Programme Guide)](#epg-electronic-programme-guide)
* [ETI file playback](#eti-file-playback)
* [Coherent demodulation](#coherent-demodulation)
* [Configuration and Data Files](#configuration-and-data-files)
* [Installing on Linux from current mainline](#installing-on-linux-from-current-mainline)
    * [Installing VOLK](#installing-volk)
    * [Installing FDK-AAC](#installing-fdk-aac)
    * [Building DABstar](#building-dabstar)
        * [CMake Build Options](#cmake-build-options)
            * [Supported SDR Hardware](#supported-sdr-hardware)
            * [DSP, SIMD & Decoding Options](#dsp-simd--decoding-options)
            * [Recommended Minimum Configuration (RTL-SDR on x86_64)](#recommended-minimum-configuration-rtl-sdr-on-x86_64)
        * [Building with qmake](#building-with-qmake)
    * [RTL-SDR driver installation](#rtl-sdr-driver-installation)
    * [Installing USRP UHD](#installing-usrp-uhd)
    * [Installing AirSpy](#installing-airspy)
* [Licences](#licences)
    * [OpenStreetMap](#openstreetmap)
    * [Journaline](#journaline)
<!-- TOC -->

---

## Pictures from DABstar

### Main window

![](res/for_readme/mainwidget.png)

(move over the status elements like **EEP 3-A**, **PS** or **SBR** to get tooltip information)

The status bar below the MOT picture shows:

| Indicator | Meaning                                                                            |
|-----------|------------------------------------------------------------------------------------|
| EEP 3-A   | The current (Viterbi) protection mode                                              |
| HE-AAC    | The used audio decoder (DAB+: HE-AAC, DAB: MP2)                                    |
| 72 kbps   | AAC decoder input bit rate (including MOT data)                                    |
| 48 kSps   | The sample rate to the audio signal                                                |
| Stereo    | Whether stereo mode is active                                                      |
| PS        | Whether Parametric Stereo mode is active                                           |
| SBR       | Whether Spectral Band Replication mode is active                                   |
| SLS       | Slideshow: steady if signalled by the service, flickering while MOT slideshow data are received |
| TP        | Traffic Programme: the service supports road traffic announcements (FIG 0/18)      |
| ANN       | Whether an announcement is currently being broadcast                               |
| EWS       | The ensemble participates in the Emergency Warning System (ASA in Germany)         |

#### Buttons in the main window

The tool buttons in the main window are labeled with short texts (move over them to get tooltip information):

| Left | Function                                                                                                | Right | Function                                                                                                    |
|------|---------------------------------------------------------------------------------------------------------|-------|-------------------------------------------------------------------------------------------------------------|
| INFO | Show the [details of the selected audio service](#audio-service-details-window-of-the-selected-service) | RAW   | Save the raw input signal (IQ samples) to a file                                                            |
| FIB  | Show the [FIB content](#fib-content-window) list                                                        | ETI   | Save the ensemble content as ETI file (can be played again, see [ETI file playback](#eti-file-playback))    |
| CIR  | Show the [Channel Impulse Response](#the-prs-correlation-window-of-a-whole-dab-frame-cir) of a whole DAB frame | AAC   | Save the audio frames (AAC or MP2) to a file                                                          |
| TII  | Show the detailed [TII list](#tii-list-window-which-shows-received-transmitter-details) (needs the receiver coordinates in the configuration) | WAV   | Save the audio output as uncompressed PCM file           |
| MAP  | Show the [map](#map-view-of-received-transmitters) of the received transmitters                         | DYL   | Save the dynamic label text to a file                                                                       |
| SIG  | Show the [spectrum, constellation and other DAB signal views](#scope-spectrum-correlation-statistic-window) | EPG   | Open the programme guide (see [EPG](#epg-electronic-programme-guide)), enabled if EPG data are available |
| SDR  | Show the control widget of the [SDR device](#some-of-the-device-windows)                                | JOUR  | Open the [Journaline](#journaline-window) window, enabled if Journaline data are received                   |

The **EL** button opens the [Ensemble List](#ensemble-list) to scan live channels or sample/ETI files.

Buttons whose function is not usable in the current state (e.g. no running channel, a scan in progress or ETI file playback) are disabled.

#### Traffic Light indicators in the main window

The traffic light indicators provide real-time diagnostic information on signal quality, synchronization, error correction, and audio decoding:

| Indicator | Meaning | Details / Thresholds |
|-----------|---------|----------------------|
| **FIC**   | FIC/FIB (Fast Information Channel/Block) quality indicator | **Green**: ≥ 95% FIB CRC success<br>**Yellow-Green**: ≥ 85% FIB CRC success<br>**Yellow**: ≥ 65% FIB CRC success<br>**Red-Yellow**: ≥ 45% FIB CRC success<br>**Red**: < 45% FIB CRC success *(if not green, reception is very unlikely)* |
| **FRM**   | Frame / superframe synchronization and Fire Code header quality indicator | **Green**: 0 frame / superframe errors<br>**Yellow-Green**: 1 error<br>**Yellow**: 2–3 errors<br>**Red-Yellow**: 4–5 errors<br>**Red**: > 5 errors |
| **AAC**   | AAC core decoding syntax / bitstream quality indicator *(DAB+ only)* | **Green**: 0 AAC decoding errors<br>**Yellow-Green**: 1 error<br>**Yellow**: 2–3 errors<br>**Red-Yellow**: 4–5 errors<br>**Red**: > 5 errors |
| **RSC**   | Reed-Solomon / CRC error indicator *(DAB+ only)* | **Green**: Error-free reception (no RS or CRC errors)<br>**Yellow**: Errors detected but successfully repaired by Reed-Solomon<br>**Red**: Uncorrectable errors (audible audio drops will occur) |
| **ABS**   | Audio buffer state indicator (Audio Bit Stream) | **Green**: Buffer fill level normal<br>**Red**: Buffer fill level critical (too low or too high)<br>**Yellow-Green** / **Red-Yellow**: Audio rate adaptation active (~1% audio speed adjustment) |
| **COH**   | Coherent demodulation state indicator *(only active if "Coherent" is selected in the "Demodulation" setting)* | **Green**: Channel estimate ready, coherent demodulation in use<br>**Red-Yellow**: Channel estimate not ready yet, differential demodulation ("Differential, Optimal 3") in use<br>**Off**: Differential demodulation selected |
                         
#### SNR and MER bar graph in the main window

With the toggle button **A/Q** you can switch between audio level and SNR/MER bar graph.

![](res/for_readme/mainwidget_snr_mer.png)

#### File player in the main window

![](res/for_readme/mainwidget_fileplayer.png)

(an ETI file is played here, so some buttons are disabled)

When a recorded IQ sample file (RAW, WAV/SDR or XML) or an ETI file (see [ETI file playback](#eti-file-playback)) is played, a file player bar is shown in the main window
(it is hidden in device mode). It shows:

| Element            | Meaning                                                                                       |
|--------------------|-----------------------------------------------------------------------------------------------|
| File name          | The full path of the played file                                            |
| Play/Pause button  | Pauses or resumes the playback of the file                                                    |
| Time               | Elapsed time / total time of the file                                                         |
| Position slider    | Shows the current position within the file. Grab the handle (or click on the groove) to jump to another position |
| File end action    | What to do when the file end is reached: **Stop**, **Loop** or **ANS** (see [File end action](#file-end-action-stop--loop--ans)) |

This replaces the former separate file reader windows.

### Ensemble List window (device mode)

The Ensemble List in device/channel scan mode. The table shows all known DAB channels with their
scan status, ensemble name, ensemble ID, ITU country code, signal quality (SNR/MER) and more.
Color coding gives a quick overview: not-yet-scanned channels appear greenish, successfully scanned
ones in a neutral gray, and channels with no detectable signal are highlighted in red.

![](res/for_readme/ensemble-list-device.png)

### Ensemble List window (file mode)

The Ensemble List in file playback mode. Here you can add recorded DAB IQ sample files,
have them scanned automatically and keep track of which files contain usable DAB signals.
The "Remove 'No signal' files" button helps clean up the list of invalid recordings.

![](res/for_readme/ensemble-list-file.png)

### Configuration window

![](res/for_readme/configuration.png)


(Use tooltips for detailed explanations)

With **Set to Defaults…** all settings (including the SDR device settings and the window positions) are reset to their default values
and DABstar restarts after a confirmation. The home coordinates, the peak level delay, the TII database file and the scanned service
and ensemble database entries are kept. The file `fftwf_wisdom.txt` is deleted and generated anew.

### Scope Spectrum Correlation Statistic window

![](res/for_readme/scope-spec-corr.png)

Shows the spectrum scope, IQ constellation, impulse response/correlation and carrier related components with interactive horizontal and vertical zooming/panning. 

### FIB content window

![](res/for_readme/fib-content.png)

### Journaline window

![](res/for_readme/journaline.png)

Journaline is supported as a separate data service and also when it is transmitted within the X-PAD of an audio service (signaled via FIG 0/13).

### EPG window

![](res/for_readme/epg.png)

Shows the programme guide of the current ensemble, see [EPG](#epg-electronic-programme-guide).

### TII-list window which shows received transmitter details

![](res/for_readme/TII-list.png)

Displays detected Transmitter Identification Information (TII), including main/sub ID, transmitter location, distance, azimuth, and signal strength. The transmitter list can be exported directly to CSV or KML format for external mapping and propagation analysis.

### Map view of received transmitters

![](res/for_readme/map.png)

The map is rendered directly in its own DABstar window (map tiles are loaded from OpenStreetMap and cached locally).
Drag to pan, use the mouse wheel or double-click to zoom, and click a transmitter to show its details.

### Application update dialog

![](res/for_readme/update.png)

### Version and Copyright Information window

![](res/for_readme/copyright-information.png)

### Audio Service Details window of the selected service

![](res/for_readme/tech-details.png)
![](res/for_readme/tech-details2.png)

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

[old-dab](https://github.com/old-dab) also provides Windows versions, see the
[Windows Release Page](https://github.com/old-dab/DABstar/releases).
The feature-set could be a bit different between Linux and Windows, even with same version number.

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

**How to open it:** Click the blue "EL" (Ensemble List) button in the main window toolbar.

### Two operation modes
(Select them on the main window, left from the "EL" button)

| Mode                  | Description                                                                                                     |
|-----------------------|-----------------------------------------------------------------------------------------------------------------|
| Device / Channel scan | Scans all standard DAB channels via the connected SDR device and stores the result for each channel.            |
| File scan             | Scans a folder (or several folders) of recorded DAB IQ files and catalogs which ones contain valid signal data. |

### Controls

| Control                                    | Mode      | Description                                                                                                                                                                                                                                       |
|--------------------------------------------|:----------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| Reset database                             | both      | Clears the entire database for the current mode. Use this to force a complete rescan. *Note: rescanning a large set of files takes time.*                                                                                                         |
| Service list: current only                 | both      | Filters the **Service List** in the main window to show the current selected ensemble only.                                                                                                                                                       |
| Auto Scan                                  | both      | Scans all entries currently visible in the list. Individual rows can also be scanned by clicking them directly.                                                                                                                                   |
| Remove 'No signal' files                   | file only | Removes entries identified as containing no valid DAB signal. The "No signal" filter checkbox must be active to enable this button.                                                                                                               |
| Folder with files to add                   | file only | Specifies the folder path whose files will be added to the database.                                                                                                                                                                              |
| Add files in folder to list                | file only | Adds all files from the selected folder to the database. Non-sample files are accepted and will be flagged as invalid during scanning. Minimum 4 MB per file; maximum 10 000 files to avoid system slowdown.                                      |
| Minimum file size (MB)                     | file only | Files smaller than this threshold are skipped when adding files to the database.                                                                                                                                                                  |
| Add a single file and play                 | file only | Adds one recording to the database and starts playback immediately. Replaces the former "Eject" button. If the file is already in the database it is selected and played. The minimum size threshold does not apply (only the hard 4 MB minimum). |

### Color coding in the table

The table uses background colors to give a quick status overview:

| Color    | Meaning                        |
|----------|--------------------------------|
| Greenish | Channel / file not yet scanned |
| Grayish  | Successfully scanned entry     |
| Reddish  | No signal detected (failed)    |

### Filter checkboxes

Three filter checkboxes control which entries are visible in the table.
Their state may be changed automatically when a certain scan situation arises.

| Checkbox    | Shows                                       |
|-------------|---------------------------------------------|
| Not scanned | Entries that have not been scanned yet      |
| Scanned     | Entries that already have scan data         |
| No signal   | Entries where no valid DAB signal was found |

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
| Error protection    | Error protection level and scheme parameters                                       |
| DSCTy / AppType     | Service type information, e.g., Journaline, EPG                                    |
| SNR / MER           | Signal-to-Noise Ratio and Modulation Error Ratio                                   |
| Last SId            | Last played Service ID — used to resume the same service after switching ensembles |
| Date                | The date (UTC) which is coded within the DAB signal                                |
| Scan level          | Highest scan level reached (not shown as a column in the list)                     |

---

## Service List

The service selector on the left side of the main window is stored as a SQLite database in the
folder `~/.config/dabstar`.

![](./res/for_readme/service-selector.png)

The current selected service is shown with a light blue background and bold yellow text.
With the dark blue colored entries, you will find other services from the same channel.
When you click on such services the switching time is quite short.

The services with a gray background are from another channel.
Selecting this will take a bit longer time (about 3 seconds) till audio comes up.

### Favorites

You can select a current running service as a favorite by clicking ![](./res/for_readme/favorite-button.png).
Click the same button again to deselect the favorite state.
On the left side of the service list you will see an active favorite state.
The favorites are stored separately with the service list, so a re-scan would not delete them.

### Sorting

When you click on a column header you can change the sorting. Selecting the "Fav" column behaves such that
the favorites are always placed at the top while the service column is sorted (ascending or descending).

### Channel Buttons

With the up/down-buttons ![](./res/for_readme/updown-buttons.png) you can step one service up or down in the list (with wrap-around).
Change the sorting of the list if you only want mainly to step within the favorites or within the same channel.

### Target Button

If you "lose" the current service selection you can click this button ![](./res/for_readme/target-button.png).
The current service will be shown in the list center (if possible).

### File end action (Stop / Loop / ANS)

This is only active in file mode. With the combo box in the file player bar of the main window you select what happens when the file runs to its end:

| Action | Description                                                                                                   |
|--------|---------------------------------------------------------------------------------------------------------------|
| Stop   | The playback is paused at the beginning of the file. Press the play button to replay it.                      |
| Loop   | The file is replayed from its beginning, the current service is kept (default).                               |
| ANS    | Automatic Next Service: the file is replayed from its beginning and the next service in the service list is selected. |

With ANS you can listen to each service in a continuous stream.
Additionally, all slideshow pictures of the services within the files can be captured.


### Some help for scanning

For a successful reception a good leveling of the device is necessary.
Click **SDR** to open the device widget (it differs for the different devices).
The best feedback regarding signal quality can be seen on the **Spectrum Scope** with **SIG**.
There, many explanations would be necessary for the details. Look at the tooltips for further help there.

Also, the clock on the top of the service list can be used as indicator. Its time is only shown (and the background lights up) if the DAB time information
can be received.


## EPG (Electronic Programme Guide)

Many ensembles carry an EPG service with the programme schedules and further information of their services.
In current ETSI standards the EPG is called SPI (Service and Programme Information, ETSI TS 102 818 for the data model and ETSI TS 102 371 for the binary encoding used in DAB).
DABstar uses the more familiar term "EPG" in its user interface.
DABstar receives it **in the background**, independent of the selected audio service. So there is no need to select the EPG service itself.

- Enable or disable this with "Receive EPG in background" in the configuration window (a change takes effect with the next channel selection).
  The EPG is not received while scanning.
- The **EPG** button in the main window gets enabled as soon as EPG data of the ensemble are available. It flickers while EPG data are received.
- Click **EPG** to open (or close) the EPG window:

| Area           | Description                                                                                                                         |
|----------------|-------------------------------------------------------------------------------------------------------------------------------------|
| Service list   | The services with programme data (with logos, if transmitted). The currently played service is preselected. Double-click a service to select (play) it. |
| Day tabs       | Select the day of the shown programmes.                                                                                             |
| Programme list | Start/stop time, duration and title of each programme. The currently running programme is highlighted, past programmes are dimmed. |
| Details        | Times, short and long description of the selected programme.                                                                       |

The times are shown in the local time of the ensemble (as the programmes are billed in this time) or in UTC if "Use UTC time" is selected.

The received EPG data are cached, so the last known EPG of an ensemble (or of a played file) is shown directly when it is selected again,
also after a restart. Cached data not received again within 14 days are deleted.

Optionally, the EPG of each ensemble can be saved as [XMLTV](https://github.com/XMLTV/xmltv/blob/master/xmltv.dtd) file to the `XMLTV/` folder
below the base path for SLS/MOT/EPG (see "Save EPG as XMLTV file per ensemble" in the configuration window), e.g. to use it in Kodi or Tvheadend.
The file name contains the ensemble name and the ECC/EId of the ensemble (e.g. `DR-Deutschland_e0_10bc.xml`) or the FId of a played file.
The file is updated when new EPG data are received.

## ETI file playback

Besides IQ sample files, recorded ETI(NI) files (e.g. made with the **ETI** dump button) can be opened like any other file.
The file type is detected from the file content.

As an ETI file contains the already decoded data of the ensemble (no IQ samples), the windows which need IQ samples are
not available in this mode: Spectrum Scope (**SIG**), **CIR**, **TII**, the **MAP** and the SNR/MER bar graph. The ETI and RAW dump buttons are disabled, too.
Windows of these kinds which were open are hidden while an ETI file is played and shown again afterwards.

## Coherent demodulation

Besides the classical differential demodulation (DQPSK, the previous OFDM symbol is the phase reference), DABstar offers a **coherent demodulation**.
Select it in the configuration window with the "Demodulation" setting:

| Setting                        | Description                                                                                                                       |
|--------------------------------|-----------------------------------------------------------------------------------------------------------------------------------|
| Coherent                       | Uses a channel estimate as phase reference instead of the previous symbol. Needs less SNR for weak, stationary signals.           |
| Differential, Optimal 1 to 3   | Differential demodulation with different soft bit generations (default is "Differential, Optimal 3")                              |

With coherent demodulation, the channel estimate of the phase reference symbol is averaged over several frames, and the phase and timing drift is tracked within the frame.
Until the channel estimate is ready, "Differential, Optimal 3" is used. The **COH** traffic light in the main window shows the current state.

The coherent demodulation was taken from [welle.io](https://github.com/AlbrechtL/welle.io).
Many thanks to the welle.io developers for this great work!

## Configuration and Data Files

DABstar stores its configuration and databases in the `~/.config/dabstar` directory:

- `settings03.ini`: Application configuration, window layouts, SDR settings, coordinates, and color schemes.
- `dabstar06.db`: SQLite database containing the Ensemble List (channel and file scan records), the scanned services, and the favorites.
  The former files `servicelist04.db` and `ensemblelist04.db` are no longer used and can be deleted.
- `fftwf_wisdom.txt`: FFTW wisdom file. It stores the results of the FFT planning (FFTW_MEASURE), so the (slow) measuring is done only once.
  Therefore, the very first start of DABstar (or the first start after an FFTW update) takes a bit longer.

## Installing on Linux from current mainline

This is what is needed to install DABstar on Ubuntu (tested on Ubuntu 24.04).
A C++20 capable compiler is required (e.g. GCC ≥ 11, the default GCC 13 of Ubuntu 24.04 is fine).

```bash
sudo apt-get update
sudo apt-get install -y \
    git cmake build-essential g++ \
    libsndfile1-dev libfftw3-dev zlib1g-dev libusb-1.0-0-dev \
    qt6-base-dev qt6-multimedia-dev qt6-charts-dev
```

### Installing VOLK

Several parts (including the OFDM decoder and frequency correction) use the [VOLK](https://www.libvolk.org/)
(Vector-Optimized Library of Kernels) library for SIMD vectorized signal-processing operations.
This noticeably reduces CPU load, especially on machines with SSE/AVX capable processors.
VOLK version 3.3.0 or newer is recommended.

Ubuntu 24.04 ships VOLK 3.1; install the packaged version or build from source for ≥ 3.3.0:
```bash
sudo apt-get install libvolk-dev
```
or build from source:
```bash
git clone --recursive https://github.com/gnuradio/volk.git
cd volk
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j4
sudo make install
sudo ldconfig
```
Enable VOLK in the DABstar build by adding `-DSSE_OR_AVX=ON` to the `cmake` command (see below).

### Installing FDK-AAC

As libfaad had issues with low-rate services, DABstar uses Fraunhofer FDK-AAC. FDK-AAC also supports a good working audio drop-out concealing.
Because the repository version in some Linux distributions has flaws with PS (Parametric Stereo) services, building from source is recommended. 
I used the latest tagged version which is v2.0.3 (contains AAC decoder library v3.2.0):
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

### Building DABstar
```bash
git clone https://github.com/tomneda/DABstar.git
cd DABstar
mkdir build && cd build
cmake .. -DAIRSPY=ON -DSPYSERVER=ON -DSDRPLAY=ON -DHACKRF=ON -DLIMESDR=ON -DRTL_TCP=ON -DPLUTO=ON -DUHD=ON -DRTLSDR=ON -DSOAPY=ON -DVITERBI_AVX2=ON -DFDK_AAC=ON -DSSE_OR_AVX=ON
make -j4
```

#### CMake Build Options

You can customize the build using CMake flags to enable only the SDR hardware and optimizations you need:

##### Supported SDR Hardware

| CMake Option | Default | Description |
|---|---|---|
| `-DRTLSDR=ON` | ON | RTL-SDR USB dongles |
| `-DRTL_TCP=ON` | OFF | RTL-TCP networked SDR client |
| `-DAIRSPY=ON` | OFF | AirSpy SDR |
| `-DSPYSERVER=ON` | OFF | SpyServer network SDR client |
| `-DHACKRF=ON` | OFF | Great Scott Gadgets HackRF One |
| `-DSDRPLAY=ON` | OFF | SDRplay RSP devices (RSP1, RSP1A, RSP2, RSPduo, RSPdx) |
| `-DPLUTO=ON` | OFF | Analog Devices ADALM-PLUTO SDR |
| `-DLIMESDR=ON` | OFF | Lime Microsystems LimeSDR |
| `-DUHD=ON` | OFF | Ettus Research USRP UHD |
| `-DSOAPY=ON` | OFF | SoapySDR generic device wrapper |

##### DSP, SIMD & Decoding Options

| CMake Option | Default | Description |
|---|---|---|
| `-DVITERBI_AVX2=ON` | OFF | 16-way AVX2 SIMD Viterbi decoder (fastest for modern x86_64 CPUs) |
| `-DVITERBI_SSE2=ON` | OFF | SSE2 SIMD Viterbi decoder (for older x86_64 CPUs) |
| `-DVITERBI_NEON=ON` | OFF | ARM NEON SIMD Viterbi decoder (for ARM / Raspberry Pi) |
| `-DSSE_OR_AVX=ON` | OFF | Vectorized OFDM decoding and frequency correction (requires VOLK) |
| `-DFDK_AAC=ON` | ON | High-quality Fraunhofer FDK-AAC audio decoder |
| `-DUSE_LIQUID=ON` | OFF | Liquid DSP for half-band filter and resampler (requires liquid-dsp) |
| `-DDATA_STREAMER=ON` | OFF | Raw data streamer over TCP |

##### Recommended Minimum Configuration (RTL-SDR on x86_64)

```bash
cmake .. -DRTLSDR=ON -DVITERBI_AVX2=ON -DSSE_OR_AVX=ON
```
*(Use `-DVITERBI_SSE2=ON` instead of `-DVITERBI_AVX2=ON` if your processor does not support AVX2).*

To speed up compilation you can provide `-j<n>` as argument with `<n>` number of threads after the `make` command. E.G. `make -j4`.
Do not choose a too high number, as the system can run out of memory!

Optionally, you can run the unit tests in the build folder with
```bash
ctest
```
(disable building them with `-DBUILD_TESTING=OFF`).

Finally, in the build folder you can find the program file which you can start with
```bash
./dabstar
```

You could try to install the software within your system with
```bash
sudo make install
sudo ldconfig
```
To uninstall DABstar again, do this:
```bash
sudo make uninstall
```

#### Building with qmake

Alternatively, DABstar can be built with qmake using `dabstar.pro`. On Windows, it uses the libraries from `../dabstar-libs`.
On Linux, the libraries are taken from the system via pkg-config (the same packages as for the CMake build).
The options are selected by the `CONFIG += ...` lines at the top of `dabstar.pro`. On Linux, an option is disabled
automatically (with a message) if its library or header is not installed. Without FDK-AAC, libfaad is used instead.

```bash
mkdir build-qmake && cd build-qmake
qmake6 ../dabstar.pro
make -j4
```

### RTL-SDR driver installation

It is recommended to build the RTL-SDR library from source from the repository of old-dab. See https://github.com/old-dab/rtlsdr.

It is also recommended then to remove the default driver, if installed.

If you are using the default driver while running DABStar you will get a message box hinting on that but DABstar will somehow work with that also.

The driver from old-dab should still be compatible with other applications using this driver.

Remove the default driver with:
```bash
sudo apt remove rtl-sdr librtlsdr-dev
sudo ldconfig
```


If you nevertheless want to use the default version from Ubuntu (but this is not recommended as the driver from old-dab has some improvements):
```bash
sudo apt install rtl-sdr librtlsdr-dev
sudo ldconfig
```

### Installing USRP UHD

Best worked for me was building UHD from the repository of Ettus Research.

```bash
sudo add-apt-repository ppa:ettusresearch/uhd
sudo apt-get update
sudo apt-get install libuhd-dev uhd-host
```

### Installing AirSpy

Details see https://github.com/airspy/airspyone_host

```bash
git clone https://github.com/airspy/airspyone_host.git
cd airspyone_host
mkdir build && cd build
cmake ../ -DINSTALL_UDEV_RULES=ON
make -j4
sudo make install
sudo ldconfig
```

## Licences

Rights of Qt-DAB, AbracaDABra, welle.io, Qt, FFTW, VOLK, FDK-AAC, libfaad, and libsndfile gratefully acknowledged.

Rights of developers of RTLSDR library, SDRplay libraries, AIRspy library and others gratefully acknowledged.

Rights of old-dab and other contributors gratefully acknowledged.

As I use some icons, I get them from [FlatIcon](https://www.flaticon.com/). The work of the icon authors is gratefully acknowledged:

| Icon set                                                   | Author        |
|------------------------------------------------------------|---------------|
| [Target icons](https://www.flaticon.com/free-icons/target) | Pixel perfect |
| [Folder icons](https://www.flaticon.com/free-icons/folder) | gariebaldy    |

### OpenStreetMap

Map data © [OpenStreetMap](https://www.openstreetmap.org/copyright) contributors, available under the Open Database License (ODbL).
Map tiles are provided by the OpenStreetMap Foundation and used according to their [tile usage policy](https://operations.osmfoundation.org/policies/tiles/).

### Journaline

Features NewsService Journaline(R) decoder technology by
Fraunhofer IIS, Erlangen, Germany.
For more information visit http://www.iis.fhg.de/dab
