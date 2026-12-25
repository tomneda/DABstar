# Installing on Linux from current mainline

**English** | [Deutsch](building.de.md)

Back to the [README](../README.md) · [Documentation index](README.md)

## Table of Content
<!-- TOC -->
* [Installing VOLK](#installing-volk)
* [Installing FDK-AAC](#installing-fdk-aac)
* [Building DABstar](#building-dabstar)
    * [CMake Build Options](#cmake-build-options)
        * [Supported SDR Hardware](#supported-sdr-hardware)
        * [DSP, SIMD & Decoding Options](#dsp-simd--decoding-options)
        * [Recommended Minimum Configuration (RTL-SDR on x86_64)](#recommended-minimum-configuration-rtl-sdr-on-x86_64)
    * [Building with qmake](#building-with-qmake)
* [Building on macOS](#building-on-macos)
* [RTL-SDR driver installation](#rtl-sdr-driver-installation)
* [Installing USRP UHD](#installing-usrp-uhd)
* [Installing AirSpy](#installing-airspy)
<!-- TOC -->

This is what is needed to install DABstar on Ubuntu (tested on Ubuntu 24.04).
A C++20 capable compiler is required (e.g. GCC ≥ 11, the default GCC 13 of Ubuntu 24.04 is fine).

```bash
sudo apt-get update
sudo apt-get install -y \
    git cmake build-essential g++ \
    libsndfile1-dev libfftw3-dev zlib1g-dev libusb-1.0-0-dev \
    qt6-base-dev qt6-multimedia-dev qt6-charts-dev \
    qt6-tools-dev qt6-l10n-tools
```

`qt6-tools-dev` and `qt6-l10n-tools` are optional. Without them DABstar is built with English tooltips only (CMake shows a warning).

## Installing VOLK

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

## Installing FDK-AAC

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

## Building DABstar
```bash
git clone https://github.com/tomneda/DABstar.git
cd DABstar
mkdir build && cd build
cmake .. -DAIRSPY=ON -DSPYSERVER=ON -DSDRPLAY=ON -DHACKRF=ON -DLIMESDR=ON -DRTL_TCP=ON -DPLUTO=ON -DUHD=ON -DRTLSDR=ON -DSOAPY=ON -DVITERBI_AVX2=ON -DFDK_AAC=ON -DSSE_OR_AVX=ON
make -j4
```

### CMake Build Options

You can customize the build using CMake flags to enable only the SDR hardware and optimizations you need:

#### Supported SDR Hardware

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

#### DSP, SIMD & Decoding Options

| CMake Option | Default | Description |
|---|---|---|
| `-DVITERBI_AVX2=ON` | OFF | 16-way AVX2 SIMD Viterbi decoder (fastest for modern x86_64 CPUs) |
| `-DVITERBI_SSE2=ON` | OFF | SSE2 SIMD Viterbi decoder (for older x86_64 CPUs) |
| `-DVITERBI_NEON=ON` | OFF | ARM NEON SIMD Viterbi decoder (for ARM / Raspberry Pi) |
| `-DSSE_OR_AVX=ON` | OFF | Vectorized OFDM decoding and frequency correction (requires VOLK) |
| `-DFDK_AAC=ON` | ON | High-quality Fraunhofer FDK-AAC audio decoder |
| `-DUSE_LIQUID=ON` | OFF | Liquid DSP for half-band filter and resampler (requires liquid-dsp) |
| `-DDATA_STREAMER=ON` | OFF | Raw data streamer over TCP |

#### Recommended Minimum Configuration (RTL-SDR on x86_64)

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

### Building with qmake

Alternatively, DABstar can be built with qmake using `dabstar.pro`. On Windows, it uses the libraries from `../dabstar-libs`.
On Linux, the libraries are taken from the system via pkg-config (the same packages as for the CMake build).
The options are selected by the `CONFIG += ...` lines at the top of `dabstar.pro`. On Linux, an option is disabled
automatically (with a message) if its library or header is not installed. Without FDK-AAC, libfaad is used instead.

```bash
mkdir build-qmake && cd build-qmake
qmake6 ../dabstar.pro
make -j4
```

**TLS on Windows:** Some map tile servers (e.g. the Sentinel-2 layer of the TII map) accept only TLS 1.3, which the Windows 10
Schannel backend (Qt's default on Windows) does not support. DABstar prefers Qt's OpenSSL backend if it is available, so ship
`tls/qopensslbackend.dll` (from Qt's `plugins/tls`) together with `libssl-3-x64.dll` and `libcrypto-3-x64.dll` next to `dabstar.exe`.
The used TLS backend is logged at startup.

## Building on macOS

> **Note:** The macOS build is untested so far, as no Mac was available. Feedback is welcome.

The libraries are installed with [Homebrew](https://brew.sh). The Xcode command line tools (`xcode-select --install`) are needed for the compiler.
```bash
brew install cmake pkg-config qt fftw libsndfile volk libusb
```
Homebrew no longer provides FDK-AAC (disabled due to its license), so build it from source as described in
[Installing FDK-AAC](#installing-fdk-aac), without the `sudo ldconfig` (not available and not needed on macOS).

For RTL-SDR sticks, the library from [old-dab](https://github.com/old-dab/rtlsdr) is recommended (as on Linux).
Only the library is needed (not the `rtl_*` tools), it is installed to `/usr/local`:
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
Alternatively, the Homebrew package can be used with `brew install librtlsdr`.
Further SDR libraries as needed, e.g. `brew install hackrf airspy libiio soapysdr uhd`.
The SDRplay API can be installed with the installer from the SDRplay website.

On Apple Silicon (M1 and newer), the x86 options `-DVITERBI_AVX2=ON` and `-DVITERBI_SSE2=ON` are not available
(CMake stops with an error), use `-DVITERBI_NEON=ON` instead:
```bash
git clone https://github.com/tomneda/DABstar.git
cd DABstar
mkdir build && cd build
cmake .. -DCMAKE_PREFIX_PATH="$(brew --prefix)" -DRTLSDR=ON -DFDK_AAC=ON -DVITERBI_NEON=ON -DSSE_OR_AVX=ON
make -j4
```
On an Intel Mac use `-DVITERBI_AVX2=ON` (or `-DVITERBI_SSE2=ON`) instead of `-DVITERBI_NEON=ON`.

The build creates the app bundle `DABstar.app`, which can be started with
```bash
open DABstar.app
```
or installed into `/Applications` with `sudo make install`.

The SDR device libraries are loaded at runtime. DABstar searches them in this order in the app bundle (`DABstar.app/Contents/Frameworks`),
in `/usr/local/lib`, `/opt/homebrew/lib`, `/opt/local/lib` (MacPorts) and in `/Library/Frameworks`.

To pass the app to other users, create a self-contained `.dmg` file. This needs DABstar built with the official Qt
(from the Qt online installer or with [aqtinstall](https://github.com/miurahr/aqtinstall)), as `macdeployqt` does not find
all frameworks of the split Homebrew Qt packages (e.g. QtSvg for the SVG icons):
```bash
aqt install-qt mac desktop 6.12.1 clang_64 -m qtmultimedia qtcharts --outputdir ~/Qt
cmake .. -DCMAKE_PREFIX_PATH="$HOME/Qt/6.12.1/macos;$(brew --prefix)" ...   # options as above
make -j4
MACDEPLOYQT=~/Qt/6.12.1/macos/bin/macdeployqt bash ../scripts/create-dmg-macos.sh DABstar.app .
```
It copies Qt, all other needed libraries and the RTL-SDR, HackRF and AirSpy libraries (if installed, taken from `/usr/local/lib` or else from Homebrew) into the app,
signs it ad-hoc and creates `DABstar-<version>-macos-<arch>.dmg`. It also shows the minimum macOS version the bundled
libraries need. The GitHub workflow `.github/workflows/macos.yml` does the same and provides the `.dmg` file as artifact.

As the app is not signed with an Apple Developer ID, macOS refuses the first start after a download.
It can be allowed once in **System Settings → Privacy & Security → Open Anyway**
(or with `xattr -dr com.apple.quarantine DABstar.app`).

## RTL-SDR driver installation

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

## Installing USRP UHD

Best worked for me was building UHD from the repository of Ettus Research.

```bash
sudo add-apt-repository ppa:ettusresearch/uhd
sudo apt-get update
sudo apt-get install libuhd-dev uhd-host
```

## Installing AirSpy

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
