# AUSBLUTEN – Handbuch (v1.0)

AUSBLUTEN legt eine Tuschezeichnung auf nasses Papier. Die Tusche beginnt zu laufen, franst
in die Fasern aus, verdünnt sich zu Lavierungen und hinterlässt dunkle Ränder, wo sie stehen
bleibt. Eine Bank aus 24 Oszillatoren und Resonatoren hört dem Blatt dabei zu. Der Klang ist
nie zweimal gleich.

Technisch ist das eine Reaktions-Diffusions-Simulation (Gray-Scott), erweitert um drei
Papier-Felder: wie nass das Papier an jeder Stelle ist, welche Tusche schon eingezogen ist
(Flecken, Ränder) und die Zeichnung selbst, aus der laufend ein wenig Pigment nachsickert.

## Wie das Blatt klingt

Das Blatt ist in 24 waagrechte Bänder geteilt: unten tief, oben hoch. Jedes Band hat eine Stimme.

| auf dem Blatt | im Klang |
|---|---|
| Tuschemenge im Band | Lautstärke und Helligkeit des Oszillators |
| Wachstumsfronten (Tusche bewegt sich) | der Resonator des Bandes wird angeschlagen: feine Körnchen, Tropfen, Knistern |
| wo die Tusche sitzt (links/rechts) | Stereoposition |
| nasses Papier | Tusche läuft, wird heller (Lavierung), etwas leiser |
| trockenes Papier | die Tusche bleibt stehen, der Fleck bleibt |

Rechts neben dem Blatt zeigt eine Leiste, welche Bänder gerade klingen.

## Spielen

- **Mit MIDI:** Die tiefste gehaltene Note ist der Grundton der Bank. Gehaltene Noten öffnen den
  Klang (Attack), loslassen schließt ihn (Release). Pitch-Bend ±2 Halbtöne, Modulationsrad = mehr
  *Anregung*, Haltepedal wird unterstützt.
- **DRONE:** klingt ohne MIDI, auf dem *Grundton*. Eine gespielte Note setzt einen neuen Grundton,
  bis der Grundton-Regler bewegt wird.
- **TROPFEN PER NOTE:** Jede Note lässt zusätzlich einen Tropfen aufs Blatt fallen. Hohe Noten
  landen oben, tiefe unten; der Anschlag bestimmt die Größe. So „spielt“ man das Bild mit.

## Das Blatt

- **Klick:** ein Tropfen Tusche. **Ziehen:** eine Spur aus Tropfen.
- **Shift + Klick** oder **Rechtsklick:** klares Wasser. Es macht das Papier nass (dort läuft die
  Tusche wieder) und hebt alte Flecken ein Stück weit ab.
- **Bild aufs Blatt ziehen** (Drag & Drop) lädt es als neue Zeichnung.
- Dunkle Ränder sind eingezogene Tusche, die langsam verblasst. Ein grüner Schimmer an den Rändern
  zeigt frische, wachsende Tusche.

## Oben

- **Presets** mit `<` `>` oder über das Menü: 20 Presets „by trockenmoos“ in drei Gruppen
  (Spielbar, Drones, Texturen). Die meisten bringen ihre eigene Zeichnung mit.
- Ein Presetwechsel setzt das Blatt auf die Zeichnung zurück.

## Papier

- **Nässe:** wie schnell und wie weit die Tusche läuft. Mehr Nässe = größere, weichere Formen,
  hellere Lavierungen.
- **Saugfähigkeit:** wie stark das Papier die Tusche bremst und festhält. Hoch = das Papier trocknet
  schnell, Flecken bleiben stehen (Löschblatt). Niedrig = die Tusche bleibt lange beweglich.
- **Pigment:** Dichte und Kontrast; außerdem, wie viel neue Tusche nachkommt: Tropfen, die von
  selbst fallen, und Pigment, das aus der Zeichnung nachsickert.
- **Form:** wie die Tusche wächst – *Tropfen* (Punkte, die sich teilen), *Korallen*, *Fasern*,
  *Labyrinth*, *Wellen* (Fronten, die nie zur Ruhe kommen).
- **Tempo:** Geschwindigkeit der Simulation, von 0,05× (kaum sichtbar) bis 4×.
- **EINFRIEREN:** hält das Blatt an. Der Klang bleibt stehen; die Resonatoren werden fast still, weil sich
  nichts mehr bewegt. Tropfen kann man trotzdem setzen.
- **ZURÜCKSETZEN:** zurück auf die Zeichnung, das Blatt beginnt von vorn.
- **Zeichnung:** sechs Tuschezeichnungen von Christoph Campregher (Glück, Fingerabdruck, Synapse,
  Strudel, Molekül, Zufallsmuster) und vier im Code gezeichnete (Tuschestudie, Ensō, Regenfäden,
  Leeres Blatt), dazu „Eigenes Bild laden…“.
- **Bild laden:** eigenes Bild (PNG, JPG, GIF). Es wird im Projekt mitgespeichert.
- **fix:** Die Zeichnung bleibt beim Presetwechsel liegen; so lassen sich alle Presets auf dem eigenen Bild ausprobieren.
- **Auflösung:** *grob* (72×96 Zellen), *mittel* (120×160), *fein* (180×240). Gröber heißt auch:
  größere Flecken und weniger CPU. Feiner = feinere Strukturen.

## Stimmung

- **Grundton** (nur im Drone-Modus), **Umfang** (wie viele Oktaven die 24 Bänder überspannen),
  **Gleiten** (wie weich die Bank bei Grundtonwechsel gleitet).
- **Skala:** chromatisch, Dur, Moll, Dorisch, Pentatonik, Moll-Pentatonik, Ganzton, Quinten,
  Quarten, *Obertöne* (die Bänder sind Teiltöne der Obertonreihe) und *Akkord* (die gehaltenen
  Noten werden zur Skala der Bank).
  Wenn mehrere Bänder auf denselben Ton fallen, werden sie leicht gegeneinander verstimmt (Schwebung).

## Klang

- **Ton/Resonanz:** links gehaltene Töne (so laut wie die Tusche im Band), rechts Resonatoren,
  die von der Bewegung angeschlagen werden. Ganz rechts lebt der Klang von Bewegung: ein eingefrorenes
  Blatt klingt dann nur noch leise nach (die dichte Tusche „streicht“ die Resonatoren ganz sanft an).
- **Anregung:** wie stark die Bewegung die Resonatoren anschlägt.
- **Nachklang:** Ausklingzeit der Resonatoren (50 ms bis 8 s).
- **Helligkeit:** Obertöne der Oszillatoren; dichte Tusche und frische Fronten klingen heller.
- **Drift:** langsames Verstimmen und Atmen der Bänder.
- **Attack / Release:** Ein- und Ausblenden beim Spielen.
- **Filter, Resonanz, Raum, Dämpfung, Anteil, Pegel:** Tiefpass, Hall und Ausgang. Ein sanfter
  Begrenzer verhindert Übersteuern.

## Im Projekt

AUSBLUTEN speichert mit dem Projekt alle Regler, die Zeichnung (auch eigene Bilder) und das Blatt
so, wie es gerade war. Beim Öffnen läuft die Tusche dort weiter, wo sie aufgehört hat.

Hinweis: Die Simulation läuft in Echtzeit, unabhängig vom Audio. Beim Offline-Rendern (Bounce,
Freeze in der DAW) entwickelt sich das Blatt deshalb anders als beim Abspielen. Für ein genau
wiederholbares Ergebnis: das Ergebnis als Audio aufnehmen.

## CPU

Die Simulation läuft auf einem eigenen Thread mit niedriger Priorität, nie im Audio-Thread, und
nimmt sich höchstens etwa 40 % eines Kerns. Bei hohem Tempo und Auflösung *fein* wird sie
dann einfach langsamer statt den Rechner zu überlasten. Die Klangerzeugung selbst braucht
etwa 2 % eines Kerns.

## Lizenz und Hinweis

Gratis-Plugin von trockenmoos. Konzept, Tuschezeichnungen, Klanggestaltung und Tests:
Christoph Campregher. Der Code wurde vollständig von Claude (Anthropic) nach seinem Konzept
geschrieben – eine offen deklarierte Zusammenarbeit mit KI.
