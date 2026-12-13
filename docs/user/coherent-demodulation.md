# Coherent demodulation

**English** | [Deutsch](coherent-demodulation.de.md)

Back to the [README](../../README.md) · [Documentation index](../README.md)

Besides the classical differential demodulation (DQPSK, the previous OFDM symbol is the phase reference), DABstar offers a **coherent demodulation**.
It was improved considerably in V7.1.0 and was better than the differential demodulation in almost all test cases, therefore it is the default now. Switch it with the "Coherent demodulation" checkbox in the configuration window or with the small **C**/**D** button left of the traffic lights in the main window:

| Mode                           | Description                                                                                                                       |
|--------------------------------|-----------------------------------------------------------------------------------------------------------------------------------|
| C: Coherent (default)          | Uses a channel estimate as phase reference instead of the previous symbol. Needs less SNR, also with long echoes.                 |
| D: Differential                | Classical differential demodulation (DQPSK), the previous symbol is the phase reference                                           |

The soft bit generation of the differential demodulation is based on "Optimal 3" from the paper "Soft decisions for DQPSK demodulation for the Viterbi decoding of the convolutional codes", which compares the conventional soft decision with three optimal ones ("Optimal 1" to "Optimal 3").
The exact "Optimal 3" needs Bessel and exponential functions for every carrier, which were too slow (even faster approximations of them were still too slow).
Therefore it is not implemented exactly, DABstar uses a compromise: the phase difference of each carrier is weighted with its level, its noise and the SNR.

With coherent demodulation, the channel estimate of the phase reference symbol is averaged over several frames, and the phase and timing drift is tracked within the frame.
Until the channel estimate is ready, the differential demodulation is used. The **COH** traffic light in the main window shows the current state.

The coherent demodulation needs noticeably more computing power than the differential one.
On a current PC this does not matter, but if you suspect a too high processor load (e.g. on a small single-board computer), switch back to the differential demodulation.

The coherent demodulation is based on the one of [welle.io](https://github.com/AlbrechtL/welle.io).
Many thanks to the welle.io developers for this great work, which was the starting point!
In DABstar it was extended considerably, so that it also works in difficult reception situations:

- The averaging of the channel estimate follows how fast the channel changes from frame to frame (e.g. transmitters of a single frequency network that are not exactly on the same frequency).
- The impulse response window covers all paths, also long pre-echoes.
- The correction at the band edges follows the strongest path, so an FFT window that starts before the main path does no harm.
- The noise estimate has a lower limit, so noise-free (artificially generated) recordings are decoded too.
- The timing tracking within the frame also follows a large error of the sample clock of the receiver (e.g. 65 ppm) and stays stable at a low SNR.

## How the channel averaging works (Kalman gain)

Each frame, the phase reference symbol (PRS) gives a new, noisy measurement of the channel (amplitude and phase of every carrier).
The averaged estimate is updated with it:

```
average = average + alpha * (measurement - average)
```

The weight `alpha` decides how much the new measurement is trusted.
A small `alpha` averages over many frames and removes the noise, but follows changes of the channel only slowly.
A large `alpha` follows changes at once, but keeps more noise.
The best value depends on which of both is larger, and the Kalman filter gives exactly this trade-off:

- The difference between the new measurement and the average (the "innovation") contains two parts:
  the noise of the measurement (`r`) and the real change of the channel since the last frames.
  Its power `s` is the sum of both.
- If the channel does not change, `s` is about `r`: the difference is only noise, the new measurement is trusted little.
- If the channel changes a lot (e.g. drifting transmitters of a single frequency network), `s` is much larger than `r`: the new measurement is trusted more.
- The Kalman gain is then `alpha = 1 - r / s`.

Both powers are measured in the impulse response (time domain) of the channel:
`r` from the taps outside the impulse response window, which contain only noise,
and `s` from the taps of the difference inside the window, smoothed over a few frames.
`alpha` is limited to 0.15 .. 1, and the first frames are averaged with equal weights until the estimate is built up.
