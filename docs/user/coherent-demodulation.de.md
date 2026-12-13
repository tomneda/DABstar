# Kohärente Demodulation

[English](coherent-demodulation.md) | **Deutsch**

*Dies ist die deutsche Übersetzung der [englischen Fassung](coherent-demodulation.md). Im Zweifelsfall ist die englische Fassung maßgeblich.
Die Bezeichnungen der Bedienelemente sind wie in der (englischsprachigen) Oberfläche angegeben.*

Zurück zur [README](../../README.de.md) · [Dokumentationsübersicht](../README.de.md)

Neben der klassischen differentiellen Demodulation (DQPSK, das vorherige OFDM-Symbol dient als Phasenreferenz) bietet DABstar eine **kohärente Demodulation**.
Sie wurde in V7.1.0 deutlich verbessert und war in fast allen Testfällen besser als die differentielle Demodulation, deshalb ist sie jetzt voreingestellt. Umgeschaltet wird sie mit dem Kontrollkästchen „Coherent demodulation“ im Konfigurationsfenster oder mit der kleinen Schaltfläche **C**/**D** links neben den Ampelanzeigen im Hauptfenster:

| Modus                          | Beschreibung                                                                                                                      |
|--------------------------------|-----------------------------------------------------------------------------------------------------------------------------------|
| C: Kohärent (Standard)         | Verwendet statt des vorherigen Symbols eine Kanalschätzung als Phasenreferenz. Benötigt weniger SNR, auch bei langen Echos.       |
| D: Differentiell               | Klassische differentielle Demodulation (DQPSK), das vorherige Symbol ist die Phasenreferenz                                       |

Die Soft-Bit-Erzeugung der differentiellen Demodulation basiert auf „Optimal 3“ aus der Veröffentlichung „Soft decisions for DQPSK demodulation for the Viterbi decoding of the convolutional codes“, die die herkömmliche Soft-Decision mit drei optimalen Verfahren („Optimal 1“ bis „Optimal 3“) vergleicht.
Das exakte „Optimal 3“ benötigt für jeden Träger Bessel- und Exponentialfunktionen, die zu langsam waren (auch schnellere Näherungen davon waren noch zu langsam).
Es ist deshalb nicht exakt umgesetzt, DABstar verwendet einen Kompromiss: Die Phasendifferenz jedes Trägers wird mit seinem Pegel, seinem Rauschen und dem SNR gewichtet.

Bei der kohärenten Demodulation wird die Kanalschätzung aus dem Phasenreferenzsymbol über mehrere Rahmen gemittelt, und die Phasen- und Zeitdrift wird innerhalb des Rahmens nachgeführt.
Solange die Kanalschätzung noch nicht bereit ist, wird die differentielle Demodulation verwendet. Die Ampelanzeige **COH** im Hauptfenster zeigt den aktuellen Zustand.

Die kohärente Demodulation benötigt spürbar mehr Rechenleistung als die differentielle.
Auf einem aktuellen PC spielt das keine Rolle; wenn Sie aber eine zu hohe Prozessorlast vermuten (z. B. auf einem kleinen Einplatinenrechner), schalten Sie auf die differentielle Demodulation zurück.

Die kohärente Demodulation basiert auf der von [welle.io](https://github.com/AlbrechtL/welle.io).
Vielen Dank an die Entwickler von welle.io für diese großartige Arbeit, die der Ausgangspunkt war!
In DABstar wurde sie deutlich erweitert, damit sie auch in schwierigen Empfangssituationen funktioniert:

- Die Mittelung der Kanalschätzung folgt, wie schnell sich der Kanal von Rahmen zu Rahmen ändert (z. B. Sender eines Gleichwellennetzes, die nicht exakt auf derselben Frequenz liegen).
- Das Fenster der Impulsantwort erfasst alle Pfade, auch lange Vorechos.
- Die Korrektur an den Bandrändern folgt dem stärksten Pfad, sodass ein FFT-Fenster, das vor dem Hauptpfad beginnt, nicht schadet.
- Die Rauschschätzung hat eine Untergrenze, sodass auch rauschfreie (künstlich erzeugte) Aufnahmen dekodiert werden.
- Die Zeitnachführung innerhalb des Rahmens folgt auch einem großen Fehler des Abtasttakts des Empfängers (z. B. 65 ppm) und bleibt bei niedrigem SNR stabil.

## So funktioniert die Mittelung des Kanals (Kalman-Gewicht)

In jedem Rahmen liefert das Phasenreferenzsymbol (PRS) eine neue, verrauschte Messung des Kanals (Amplitude und Phase jedes Trägers).
Damit wird die gemittelte Schätzung aktualisiert:

```
Mittelwert = Mittelwert + alpha * (Messung - Mittelwert)
```

Das Gewicht `alpha` bestimmt, wie sehr der neuen Messung vertraut wird.
Ein kleines `alpha` mittelt über viele Rahmen und entfernt das Rauschen, folgt Änderungen des Kanals aber nur langsam.
Ein großes `alpha` folgt Änderungen sofort, behält aber mehr Rauschen.
Der beste Wert hängt davon ab, was von beiden überwiegt, und genau diesen Kompromiss liefert der Kalman-Filter:

- Der Unterschied zwischen neuer Messung und Mittelwert (die „Innovation“) besteht aus zwei Teilen:
  dem Rauschen der Messung (`r`) und der echten Änderung des Kanals seit den letzten Rahmen.
  Seine Leistung `s` ist die Summe aus beidem.
- Ändert sich der Kanal nicht, ist `s` etwa gleich `r`: Der Unterschied ist nur Rauschen, der neuen Messung wird wenig vertraut.
- Ändert sich der Kanal stark (z. B. driftende Sender eines Gleichwellennetzes), ist `s` viel größer als `r`: Der neuen Messung wird mehr vertraut.
- Das Kalman-Gewicht ist dann `alpha = 1 - r / s`.

Beide Leistungen werden in der Impulsantwort (Zeitbereich) des Kanals gemessen:
`r` aus den Abgriffen außerhalb des Fensters der Impulsantwort, die nur Rauschen enthalten,
und `s` aus den Abgriffen des Unterschieds innerhalb des Fensters, über einige Rahmen geglättet.
`alpha` ist auf 0,15 .. 1 begrenzt, und die ersten Rahmen werden mit gleichen Gewichten gemittelt, bis die Schätzung aufgebaut ist.
