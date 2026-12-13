# DABstar documentation

**English** | [Deutsch](README.de.md)

Back to the [README](../README.md)

The [README](../README.md) gives an overview of DABstar and its windows. The documents here describe some topics in more detail.

## For users

| Document | Content |
|----------|---------|
| [Audio processing](user/audio-processing.md) | Automatic volume leveling and audio effects (dynamics, bass, treble, stereo width, reverb, presets, user presets) |
| [Coherent demodulation](user/coherent-demodulation.md) | Coherent and differential demodulation, how the channel averaging works |
| [Building and installing](building.md) | Installing the dependencies and building DABstar on Linux, CMake options, SDR drivers |
| [Release notes](release-notes/README.md) | Changes of each DABstar version |

## For developers

| Document | Content |
|----------|---------|
| [EPG data flow](developer/epg_data_flow.md) | Message sequence chart of the EPG (SPI) reception |
| [FIB decoder](developer/fib-decoder.png) ([PlantUML source](developer/fib-decoder.puml)) | Structure of the FIB decoder |
| [File player](developer/file-player.puml) | PlantUML diagram of the file player |
| [MOT object hierarchy](developer/mot-object-hierarchy.puml) | PlantUML diagram of the MOT object classes |
| [Traffic lights data flow](developer/traffic_lights_data_flow.png) | Data flow of the traffic light indicators |
| [FIG overview](developer/FIG-Overview/) | Overview images of the FIG types |
| [GDB setup](developer/setup_gdb.zip) | GDB configuration with Qt pretty printers for debugging |

## Standards

The ETSI standards DABstar is based on are collected in [standards/ETSI](standards/ETSI/).
