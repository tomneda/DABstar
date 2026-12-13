# Audio processing: volume leveling and audio effects

**English** | [Deutsch](audio-processing.de.md)

Back to the [README](../../README.md) · [Documentation index](../README.md)

## Table of Content
<!-- TOC -->
* [Overview](#overview)
* [Automatic volume leveling](#automatic-volume-leveling)
* [Audio effects](#audio-effects)
    * [Switching on and off](#switching-on-and-off)
    * [Presets](#presets)
    * [User presets](#user-presets)
    * [Which preset is active?](#which-preset-is-active)
    * [Settings](#settings)
    * [Dynamics: compression and expansion](#dynamics-compression-and-expansion)
    * [Stereo width](#stereo-width)
    * [Reverb](#reverb)
    * [Tips](#tips)
* [Technical notes](#technical-notes)
<!-- TOC -->

## Overview

DABstar can process the decoded audio in two stages, which can be used separately or together:

1. **Automatic volume leveling** keeps different services and programmes at about the same loudness.
2. **Audio effects** change the sound: dynamics (compression or expansion), bass, treble, stereo width and reverb.
   Prepared presets cover typical uses like a night mode, a mono switch or better speech intelligibility.

The signal runs through these steps:

```
decoded audio → volume leveling → bass/treble → stereo width → dynamics → reverb → peak limiter → output
                                  └──────────────────── audio effects ─────────────────────────┘
```

Both stages are set in the **Audio** group of the configuration window.
In the main window, the small **L** button switches the volume leveling and the **E** button the audio effects on and off (bottom row, right of the level meter).
All controls have tooltips with further explanations and their default values.

## Automatic volume leveling

Different services (and programmes) are often broadcast with quite different loudness. The automatic volume leveling adapts the volume
so that the loudness stays near a target value. Switch it on with "Automatic volume leveling" in the configuration window or with the **L** button
in the main window.

- The short-term loudness (EBU R128 / ITU-R BS.1770) is measured and the gain is slowly adapted towards the target loudness.
- Turning down is faster than turning up, and after a service change the gain adapts quickly.
- The gain is held during silence and speech pauses, so pauses are not boosted.
- A peak limiter prevents clipping of boosted audio.
- While active, the loudness meter shows the applied gain in ΔLU (cyan), and the level meter shows the leveled audio.

| Setting    | Default  | Range     | Description                                |
|------------|----------|-----------|--------------------------------------------|
| Target     | −14 LUFS | −30 … −10 | The loudness the audio is leveled to       |
| Reaction   | 5 s      | 1 … 30    | How fast the gain follows loudness changes |
| Max. cut   | 15 dB    | 0 … 30    | Maximum attenuation for loud audio         |
| Max. boost | 10 dB    | 0 … 20    | Maximum gain for quiet audio               |

The volume leveling works on longer time spans (seconds) and evens out differences between services and programmes.
The dynamics of the audio effects work on short time spans (milliseconds) and even out loud and quiet passages within the music or speech.

## Audio effects

The audio effects were inspired by the "night mode" of older surround amplifiers: loud passages are lowered and quiet passages lifted,
so the volume needs no adjusting at night, and the sound gets duller and narrower, as if the music were heard from further away.
They can do more than that, e.g. switch to mono, improve speech intelligibility or add a subtle reverb.

### Switching on and off

- Configuration window: checkbox **Audio effects**.
- Main window: **left click** on the **E** button switches on and off (violet: on, gray: off).
- Main window: **right click** on the **E** button opens a menu with all presets.
  The preset matching the current settings is checked, and choosing a preset also switches the audio effects on.

Switching is done with a short crossfade (100 ms), so there are no clicks.
When switched off, the audio passes unchanged.

### Presets

The buttons below the **Audio effects** checkbox set all effect parameters at once.
Afterwards each parameter can be changed by hand.

| Button  | Purpose | Dynamics | Threshold | Attack | Release | Bass | Treble | Width | Reverb |
|---------|---------|:--------:|:---------:|:------:|:-------:|:----:|:------:|:-----:|:------:|
| Reset   | All effects neutral, the sound is unchanged | Off | −30 dB | 5 ms | 250 ms | 0 dB | 0 dB | 100 % | 0 % |
| Night   | Night mode: even volume, softer bass, slightly duller and narrower with a touch of room | 3:1 | −30 dB | 5 ms | 250 ms | −7 dB | −5 dB | 70 % | 30 % |
| Mono    | Both channels get the same signal, nothing else changes | Off | −30 dB | 5 ms | 250 ms | 0 dB | 0 dB | 0 % | 0 % |
| Speech  | Clear speech (talk, news) in noisy surroundings or at low volume | 5:1 | −36 dB | 5 ms | 250 ms | −8 dB | +2 dB | 100 % | 0 % |
| Distant | "Behind the house": music from far away, dull, without punch, with reverb | Off | −30 dB | 5 ms | 250 ms | −10 dB | −8 dB | 70 % | 75 % |
| Punch   | Gives some liveliness back to strongly compressed broadcasts | 1:1.25 | −6 dB | 5 ms | 250 ms | +2 dB | +2 dB | 100 % | 0 % |

### User presets

The six buttons **User 1** … **User 6** below the presets store your own settings:

- **Right click** on a user button: **Save current settings to User n** stores all effect parameters in this button.
  **Clear User n** empties it again.
- **Left click** loads the stored settings.
- An empty user button is shown with grayed text, clicking it does nothing.
- Stored user presets also appear in the preset menu of the **E** button in the main window (below a separator).

The user presets are stored in the settings file `~/.config/dabstar/settings03.ini` (group `[AudioEffectsUserPresets]`).
**Set to Defaults…** keeps them, unless the option **Clear audio effects user presets** is selected.

### Which preset is active?

The button of the preset whose values match the current settings exactly is shown in violet, all other buttons in gray.
If no button is violet, your own settings are active.
This is derived from the current values only: if you change a value by hand, the highlight disappears, and if you set the values of a preset again, it comes back.
The preset menu of the **E** button shows the same state with a checkmark.

### Settings

| Setting   | Default | Range                 | Description |
|-----------|---------|-----------------------|-------------|
| Dynamics  | Off     | 1:2 … Off … 20:1      | Compression (2:1 … 20:1) or expansion (1:1.25 … 1:2), see [below](#dynamics-compression-and-expansion) |
| Threshold | −30 dB  | −60 … 0 dB            | Level where the dynamic processing starts. Only adjustable if Dynamics is not Off |
| Attack    | 5 ms    | 1 … 200 ms            | How fast the dynamics react to a rising level. Only adjustable if Dynamics is not Off |
| Release   | 250 ms  | 10 … 2000 ms          | How fast the dynamics follow a falling level. Only adjustable if Dynamics is not Off |
| Bass      | 0 dB    | −20 … +6 dB           | Shelving filter below about 150 Hz. Negative values avoid booming bass and give a more distant sound |
| Treble    | 0 dB    | −20 … +6 dB           | Shelving filter above about 4.5 kHz. Negative values give a duller, more distant sound |
| Width     | 100 %   | 0 … 200 %             | Stereo width: 100 % unchanged, smaller values narrow the stereo image, 0 % gives mono, larger values widen it, see [below](#stereo-width) |
| Reverb    | 0 %     | 0 … 100 %             | Amount of a dark, diffuse reverb, see [below](#reverb) |

### Dynamics: compression and expansion

The ratio tells how many dB the input level must change to change the output level by 1 dB.

**Compression** (2:1, 3:1, 5:1, 8:1, 20:1): levels above the threshold are lowered. At 3:1, a passage 9 dB above the threshold comes out only 3 dB above it.
A makeup gain then lifts everything so that a level of −12 dBFS keeps its loudness: loud passages get quieter, quiet passages louder.
If the threshold is above −12 dBFS, there is no makeup gain and only the loudest peaks are lowered.
Silence and noise below about −55 dBFS are not lifted (noise expander).

| Ratio | Effect |
|-------|--------|
| 2:1   | Gentle compression |
| 3:1   | Noticeable compression, good for night listening |
| 5:1   | Heavy compression |
| 8:1   | Very heavy compression |
| 20:1  | Nearly a limiter, all passages are about equally loud |

Above 5:1 the dynamics change only a little more, but the side effects grow: audible "pumping" after loud passages, lifted noise in quiet passages
and a flat, tiring sound. The higher ratios are useful for very low listening levels or noisy surroundings.

**Expansion** (1:1.25, 1:1.5, 1:2): the opposite. Levels above the threshold stay unchanged, quieter passages are lowered (by at most 24 dB), so the dynamics get larger.
A mild expansion (1:1.25) gives some punch back to strongly compressed broadcasts. Strong expansion sounds unnatural:
speech gets jumpy, quiet passages nearly vanish and the audio gets quieter overall.

**Threshold, attack and release:**

- **Threshold**: the lower it is, the more passages are compressed (or the fewer are expanded).
- **Attack**: short times catch loud passages quickly. Long times let short transients (e.g. drum hits) pass, which keeps more punch.
  Peaks are always caught by the peak limiter after the dynamics.
- **Release**: short times lift quiet passages quickly after loud ones, but may cause audible pumping and distortion of low tones.
  Long times sound smoother, but quiet passages after loud ones stay too quiet for a while.

### Stereo width

The stereo width changes the side signal (the difference between left and right), the mid signal (e.g. a voice in the center) stays unchanged.

- **Below 100 %** the stereo image gets narrower, 0 % gives mono.
- **Above 100 %** it gets wider, at 200 % the side signal is doubled (+6 dB). Widely produced music then sounds more spacious,
  especially with headphones or closely placed loudspeakers. About 120 … 150 % is usually useful, above it the sound often gets artificial.

Widening has no effect on mono broadcasts (many talk programmes), as they have no side signal.
DAB+ services with low bit rates (below about 64 kbit/s) often use HE-AAC v2 with "parametric stereo", where the stereo impression is generated in the receiver.
Widening emphasizes its artifacts and the noise in the side signal, which sounds washed out rather than wide.
With strong widening the stereo correlation in the main window may fall below 0 and the center (voice) gets thin.

The reverb is not changed by the stereo width.

### Reverb

The reverb is dark and diffuse (short pre-delay, strongly damped highs) and in stereo, also with a mono input.
Together with lowered bass and treble it sounds as if the music is heard from behind a wall or a house.

With increasing value the direct sound is lowered and the reverb is raised, the loudness stays about the same.
The scale is finer at small values, so a subtle room impression is easy to set:

| Reverb | Reverb level | Direct sound |
|-------:|-------------:|-------------:|
| 0 %    | off          | 0 dB         |
| 10 %   | −36 dB       | 0 dB         |
| 30 %   | −17 dB       | −0.1 dB      |
| 50 %   | −8.5 dB      | −0.7 dB      |
| ~70 %  | −3 dB        | −3 dB        |
| 100 %  | 0 dB         | off (only reverb) |

### Tips

- **Night or low volume**: preset **Night**. If loud passages still stand out, try 5:1 or a lower threshold.
- **Mono**: preset **Mono**, e.g. for a weak stereo signal or a single loudspeaker.
- **Wider sound**: set Width to about 120 … 150 % (with stereo music at a good bit rate).
- **Talk and news**: preset **Speech**, also helpful in a noisy environment.
- **"Disco behind the house"**: preset **Distant**, more reverb gives more distance.
- **Strongly compressed pop stations**: preset **Punch** gives some liveliness back.
- The volume leveling (**L**) and the audio effects (**E**) can be used together: the leveling evens out services, the effects shape the sound.

## Technical notes

- The bass and treble filters are biquad shelving filters ("Audio EQ Cookbook", slope S = 1).
- The stereo width is changed in mid/side representation, changes of width and reverb are smoothed (50 ms).
- The dynamics use a stereo-linked peak envelope (both channels get the same gain, so the stereo image does not wander) with a soft knee of 6 dB.
- The reverb is a Freeverb-style reverb (8 comb filters and 4 allpass filters per channel, 25 ms pre-delay, about 1.5 s reverb time).
  It is fed with the mid signal, the left and right outputs are decorrelated.
  The direct sound and the reverb are crossfaded with equal power, using the squared reverb value.
- A peak limiter (ceiling −1 dBFS, 50 ms release) catches transients the dynamics cannot follow.
