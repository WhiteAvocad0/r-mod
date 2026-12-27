<!-- en: 445ed321 -->

# Videowerkzeuge: Benutzerhandbuch

[English](user-guide.md) · [简体中文](user-guide.zh_CN.md) · [Español](user-guide.es.md) · **Deutsch** · [Français](user-guide.fr.md) | [Überblick über das Modul (Englisch)](../README.md)

Waveform, RGB-Parade, Vektorskop, Histogramm, CIE-Diagramm, Falschfarben und Markierungen über dem Livebild der EOS R5. Die Diagramme gibt es auch bei der Wiedergabe. Alles ist nur auf dem Bildschirm und im Sucher der Kamera zu sehen, nie in der Aufnahme und nie am HDMI-Ausgang.

| Kapitel | Inhalt |
| --- | --- |
| [1. Die Werkzeuge im Überblick](#1-die-werkzeuge-im-überblick) | Welches Werkzeug welche Frage beantwortet |
| [2. Werkzeuge ein- und ausschalten](#2-werkzeuge-ein--und-ausschalten) | Menüeintrag, Bildschirm und Sucher, Optionen des Images |
| [2.1 Erste Einstellungen](#21-erste-einstellungen) | Vom Movie-Modus zum ersten Diagramm |
| [2.2 Bildschirm und Sucher](#22-bildschirm-und-sucher) | Worin sich die beiden unterscheiden |
| [2.3 Optionen beim Erstellen des Images](#23-optionen-beim-erstellen-des-images) | Welche Option ein Image für jedes Werkzeug braucht |
| [3. Waveform](#3-waveform) | Helligkeit quer über das Bild |
| [3.1 Was gemessen wird](#31-was-gemessen-wird) | Signal, Punkte, Auflösung |
| [3.2 Skala und Referenzpegel](#32-skala-und-referenzpegel) | Graukarte, eine Blende darüber und Clipping für jede Kurve |
| [3.3 Belichtung beurteilen](#33-belichtung-beurteilen) | Unterbelichtet, wie gemessen, überbelichtet |
| [3.4 Canon Log beurteilen](#34-canon-log-beurteilen) | Graukarte, Schwarz und Reserve in Canon Log 3 |
| [3.5 Select Line](#35-select-line) | Die Waveform einer einzelnen Bildzeile |
| [3.6 Skala in Nits für HDR PQ](#36-skala-in-nits-für-hdr-pq) | Helligkeit auf einem HDR-Bildschirm in cd/m² |
| [3.7 Zebrapegel in der Waveform](#37-zebrapegel-in-der-waveform) | Wie viel Reserve bis zu den Streifen bleibt |
| [4. RGB-Parade und YPbPr](#4-rgb-parade-und-ypbpr) | Weißabgleich und Clipping in jedem Kanal |
| [5. Vektorskop](#5-vektorskop) | Farbton, Sättigung, Kästchen für 75 %, Hauttonlinie |
| [6. Histogramm](#6-histogramm) | Verteilung der Pegel, Helligkeit oder RGB |
| [7. CIE-Diagramm](#7-cie-diagramm) | Farben außerhalb von Rec. 709 und BT.2020 |
| [8. Falschfarben](#8-falschfarben) | Die sechs Farben, ihre Pegel und Anzeigen |
| [9. Spot](#9-spot) | Einen Teil des Bildes messen |
| [10. Markierungen](#10-markierungen) | Linien, Rahmen und Masken für die Bildgestaltung |
| [10.1 Linien für die Bildgestaltung](#101-linien-für-die-bildgestaltung) | Mitte, Horizont, Drittel |
| [10.2 Seitenverhältnisse und Masken](#102-seitenverhältnisse-und-masken) | Was ein anderes Format vom Bild behält |
| [10.3 Sicherer Bereich](#103-sicherer-bereich) | Platz für Titel und Logos |
| [10.4 Eigene Rahmen](#104-eigene-rahmen) | Mehrere Formate zugleich, jede Größe und Position |
| [11. Einstellungen der Diagramme](#11-einstellungen-der-diagramme) | Aussehen eines Diagramms und welche Einstellung worauf wirkt |
| [11.1 Größe und Position](#111-größe-und-position) | Bildpunkte und Anteil am Bild für Bildschirm und Sucher |
| [11.2 Deckkraft](#112-deckkraft) | Wie viel vom Bild sichtbar bleibt |
| [11.3 Gain und Y Position der Waveform](#113-gain-und-y-position-der-waveform) | Ein kleinerer Bereich, in feineren Schritten gemessen |
| [11.4 Gain des Vektorskops](#114-gain-des-vektorskops) | Vergrößerte Mitte bei gleicher Messauflösung |
| [11.5 Attack und Persistence](#115-attack-und-persistence) | Kleine Spitzlichter, Flackern und Spitzen |
| [11.6 Scale](#116-scale) | Linien und Zahlen ein- und ausschalten |
| [12. Diagramme bei der Wiedergabe](#12-diagramme-bei-der-wiedergabe) | Fotos und Clips am Drehort prüfen |
| [13. Arbeitsabläufe](#13-arbeitsabläufe) | Schritt für Schritt durch häufige Aufgaben |
| [13.1 Canon Log und Canon Log 3 belichten](#131-canon-log-und-canon-log-3-belichten) | Graukarte, Lichter, Versatz |
| [13.2 HDR PQ belichten](#132-hdr-pq-belichten) | Graukarte und Clipping |
| [13.3 Verhältnis von Führungslicht zu Aufhellung](#133-verhältnis-von-führungslicht-zu-aufhellung) | Zwei Messungen mit dem Spot |
| [13.4 Weißabgleich mit Parade und Vektorskop](#134-weißabgleich-mit-parade-und-vektorskop) | Neutrale Karte in zwei Diagrammen |
| [13.5 Kameras angleichen](#135-kameras-angleichen) | Erst der Pegel, dann die Farbe |
| [13.6 Gleichmäßigkeit eines Greenscreens](#136-gleichmäßigkeit-eines-greenscreens) | Lichtabfall quer und von oben nach unten |
| [13.7 Clipping in einem Kanal](#137-clipping-in-einem-kanal) | Licht und Kleidung in gesättigten Farben |
| [13.8 Bildausschnitt für mehrere Formate zugleich](#138-bildausschnitt-für-mehrere-formate-zugleich) | 16:9, 4:5 und 9:16 in einer Einstellung |
| [13.9 Gesättigtes Licht für eine Auslieferung in Rec. 709](#139-gesättigtes-licht-für-eine-auslieferung-in-rec-709) | Farben finden, die eine Auslieferung nicht enthalten kann |
| [14. Menüseiten](#14-menüseiten) | Alle Zeilen und ihre Werte |
| [14.1 Assistance Functions](#141-assistance-functions) | Bildschirm und Sucher, Deckkraft, Art des Diagramms |
| [14.2 Waveform Settings](#142-waveform-settings) | Größe, Typ, Verstärkung, Zeile |
| [14.3 Vectorscope Settings](#143-vectorscope-settings) | Typ, Verstärkung, Skala |
| [14.4 Extended Settings](#144-extended-settings) | Zebrapegel, Histogramm, Seiten für Falschfarben und Markierungen, Zurücksetzen |
| [14.5 Trace and Lines](#145-trace-and-lines) | Attack und Persistence |
| [14.6 Button and Touch](#146-button-and-touch) | Taste der Schnellleiste, Hinweis, Tippen auf das Diagramm |
| [14.7 False Color](#147-false-color) | Anzeigen, Pegel, Legende |
| [14.8 Markers](#148-markers) | Anzeigen, Mittelmarkierung, Linien |
| [14.9 Frames and Masks](#149-frames-and-masks) | Seitenverhältnis, Maske, sicherer Bereich |
| [14.10 User Markers](#1410-user-markers) | Größe und Position eigener Rahmen |
| [14.11 Zahlen](#1411-zahlen) | Eine Zeile, eine Größe oder ein Verhältnis eingeben |
| [15. Schnellleiste](#15-schnellleiste) | Tasten über dem Livebild |
| [15.1 Bildschirm](#151-bildschirm) | Die Tasten und ihre Wirkung |
| [15.2 Tastenreihe für Select Line](#152-tastenreihe-für-select-line) | Die Linie über dem Livebild verschieben |
| [15.3 Ein Diagramm verschieben](#153-ein-diagramm-verschieben) | Mit dem Finger ziehen |
| [15.4 Auf ein Diagramm tippen](#154-auf-ein-diagramm-tippen) | Die Größe mit dem Finger ändern |
| [15.5 Sucher](#155-sucher) | Die Bedienelemente, die Wahl der Taste, der Hinweis |
| [15.6 Bedienfeld während der Aufnahme](#156-bedienfeld-während-der-aufnahme) | Alle Einstellungen während eines Clips |
| [16. Grenzen](#16-grenzen) | Was nicht verfügbar ist und was die Messung auflöst |
| [16.1 Wann ein Werkzeug nicht verfügbar ist](#161-wann-ein-werkzeug-nicht-verfügbar-ist) | Movie-Modi und Situationen |
| [16.2 Waveform: von der Hardware gemessen, nicht vom Prozessor](#162-waveform-von-der-hardware-gemessen-nicht-vom-prozessor) | Messwerte, Schritte und Last beider Verfahren |
| [16.3 Vektorskop: von der Hardware gemessen, nicht vom Prozessor](#163-vektorskop-von-der-hardware-gemessen-nicht-vom-prozessor) | Derselbe Vergleich für die Farbe |
| [16.4 Histogramm, CIE-Diagramm und Wiedergabe: vom Prozessor gezählt](#164-histogramm-cie-diagramm-und-wiedergabe-vom-prozessor-gezählt) | Was gezählt wird und wie oft |
| [16.5 8K MP4 und 4K mit 100p und 120p](#165-8k-mp4-und-4k-mit-100p-und-120p) | Was in diesen Modi anders ist |
| [17. Fehlersuche](#17-fehlersuche) | Beobachtungen und ihre Ursachen |
| [17.1 Kein Diagramm](#171-kein-diagramm) | Was der Reihe nach zu prüfen ist |
| [17.2 Das Diagramm verschwindet während der Aufnahme](#172-das-diagramm-verschwindet-während-der-aufnahme) | Puffer oder Wärme |
| [17.3 Unerwartete Messwerte](#173-unerwartete-messwerte) | Skala, Schwarz, Weiß, schwache Signalspur |
| [17.4 Keine Falschfarben oder Farben beim falschen Pegel](#174-keine-falschfarben-oder-farben-beim-falschen-pegel) | Zebra, Anzeigen, Pegel |
| [17.5 Graue Zeilen und fehlende Einträge](#175-graue-zeilen-und-fehlende-einträge) | Gründe, die die Kamera anzeigt |
| [17.6 Einstellungen wurden nicht gespeichert](#176-einstellungen-wurden-nicht-gespeichert) | Wann sie geschrieben werden |
| [17.7 SET oder die Vergrößerungstaste reagiert später](#177-set-oder-die-vergrößerungstaste-reagiert-später) | Die Taste der Schnellleiste |

![Livebild mit Waveform, Hilfslinien und der Taste der Schnellleiste](images/overview.jpg)

**Abbildung 1.** Livebild mit **1** einer Waveform, **2** Hilfslinien, **3** der Taste der Schnellleiste.[^scenes]

Die Abbildungen der Menüs in diesem Handbuch sind schematisch. Die Namen auf dem Kamerabildschirm sind englisch; ihre Bedeutung steht beim ersten Mal in Klammern.

Die Werkzeuge benötigen die Firmware `1.8.1` oder neuer. An einer Kamera wurde bisher nur `2.2.1` verwendet. Ein automatischer Test an einer Kamera hat außerdem das Histogramm, das CIE-Diagramm, die Diagramme bei der Wiedergabe über Fotos und angehaltenen Clips sowie die in 8K MP4 und in 4K mit 120p gezeigt. Nur am PC und noch nicht an einer Kamera getestet sind die Skala in Nits, die Zebrapegel in der Waveform, die Menüseiten für Falschfarben und Markierungen, das Tippen auf ein Diagramm, der Hinweis auf die Taste der Schnellleiste sowie die Diagramme in 4K mit 100p. Ein Image enthält die Werkzeuge, die [beim Erstellen gewählt](#23-optionen-beim-erstellen-des-images) wurden. Wie es erstellt wird und welche Werkzeuge an einer Kamera getestet wurden, steht in der [ausführlichen Anleitung (Englisch)](../../../../docs/usage.md#extras-without-xpan---profile-extras).

<!-- en: 3a0d3280 -->

## 1. Die Werkzeuge im Überblick

| Frage | Werkzeug |
| --- | --- |
| Wo liegen Lichter und Schatten, und in welchem Teil des Bildes? | [Waveform](#3-waveform) |
| Clippt ein einzelner Kanal? Ist Weiß neutral? | [RGB-Parade](#4-rgb-parade-und-ypbpr) |
| Farbton und Sättigung, Hauttöne, Kameras angleichen | [Vektorskop](#5-vektorskop) |
| Wie verteilen sich die Pegel über das ganze Bild? | [Histogramm](#6-histogramm) |
| Welche Farben liegen außerhalb von Rec. 709? | [CIE-Diagramm](#7-cie-diagramm) |
| Liegen Graukarte, Haut und Clipping auf dem geplanten Pegel, direkt im Bild gesehen? | [Falschfarben](#8-falschfarben) |
| Welchen Pegel hat dieses Gesicht, diese Karte, diese Wand? | [Spot](#9-spot) |
| Wie viele Nits hat diese Stelle später auf einem HDR-Bildschirm? | [Skala in Nits](#36-skala-in-nits-für-hdr-pq) |
| Wie viel Reserve bleibt, bevor das Zebra erscheint? | [Zebrapegel in der Waveform](#37-zebrapegel-in-der-waveform) |
| Ist der Hintergrund gleichmäßig ausgeleuchtet? | [Waveform mit Verstärkung](#136-gleichmäßigkeit-eines-greenscreens) |
| Was bleibt bei 2,39:1 oder 9:16 im Bild, und was liegt im sicheren Bereich? | [Markierungen](#10-markierungen) |
| War die letzte Einstellung richtig belichtet? | [Diagramme bei der Wiedergabe](#12-diagramme-bei-der-wiedergabe) |

Es ist immer nur ein Diagramm zu sehen. Falschfarben und Markierungen können gleichzeitig mit dem Diagramm eingeschaltet sein.

<!-- en: 2ef53d00 -->

## 2. Werkzeuge ein- und ausschalten

### 2.1 Erste Einstellungen

1. Schalten Sie die Kamera in den Movie-Modus. Diagramme und Falschfarben arbeiten nur dort.
2. Öffnen Sie im Setup-Menü der Kamera `Assistance Functions` (Assistenzfunktionen). Das ist der Eintrag, der bei Canon **Battery info.** (Info Akkuladung) heißt.
3. `WFM: LCD` schaltet das Diagramm auf dem Bildschirm ein und aus, `WFM: VF` das im Sucher. Beim ersten Start ist es auf dem Bildschirm eingeschaltet und im Sucher ausgeschaltet.
4. `WFM Function` (Art des Diagramms) wählt das Diagramm: `Waveform Monitor` (Waveform), `Vectorscope` (Vektorskop), `Histogram` (Histogramm) oder `CIE Diagram` (CIE-Diagramm).

„WFM“ steht in diesen Namen für das Diagramm, gleich welches gewählt ist. Eine Änderung ist zu sehen, sobald Sie das Menü schließen. Alle Einstellungen bleiben nach dem Ausschalten erhalten.

Falschfarben erscheinen und verschwinden mit Canons eigenem Menüpunkt Zebra-Einstellungen, siehe [Falschfarben](#8-falschfarben). Markierungen schalten Sie auf ihrer [eigenen Seite](#148-markers).

### 2.2 Bildschirm und Sucher

Beide zeigen dasselbe Diagramm mit denselben Einstellungen. Sie unterscheiden sich in diesen Punkten:

| | Bildschirm | Sucher |
| --- | --- | --- |
| Bildpunkte insgesamt | 1024 x 682 | 1600 x 1200 |
| Davon für das Livebild | 1024 x 576 | 1408 x 792 |
| Diagramm beim ersten Start | Ein | Aus |
| Geschaltet mit | `WFM: LCD` | `WFM: VF` |
| Anteil des Bildes, den ein Diagramm verdeckt | [Größer](#111-größe-und-position) | [Kleiner](#111-größe-und-position) |
| Position des Diagramms | Rechts, links oder [mit dem Finger verschoben](#153-ein-diagramm-verschieben). `Fullscreen`: in der Mitte | Rechts oder links. `Fullscreen`: in der Mitte |
| Canons INFO-Taste | Die Seite ohne Anzeigen blendet das Diagramm und die Schnellleiste aus | Blendet das Diagramm nicht aus |
| Schnellleiste | Wird mit einer Taste auf dem Bildschirm oder einer [Kamerataste](#155-sucher) geöffnet und mit dem Finger bedient | Wird mit einer [Kamerataste](#155-sucher) geöffnet und mit Wahlrad, Multi-Controller und SET bedient |
| Tippen auf das Diagramm | Kann [seine Größe ändern](#154-auf-ein-diagramm-tippen) | Ohne Wirkung |
| Falschfarben, Markierungen | Werden auf ihren Menüseiten in `Show on` gewählt | Werden auf ihren Menüseiten in `Show on` gewählt |

Der Rahmen des [Spots](#9-spot), die Linie von [Select Line](#35-select-line) und die [Markierungen](#10-markierungen) kennzeichnen auf beiden dieselbe Stelle der Szene. Rahmen und Linie erscheinen auf dem Bildschirm oder im Sucher nur, wenn dort auch das Diagramm zu sehen ist.

### 2.3 Optionen beim Erstellen des Images

| Werkzeug | Option | Benötigt außerdem |
| --- | --- | --- |
| Waveform, RGB-Parade, Vektorskop | `--scopes` | |
| [Menüseiten](#14-menüseiten) mit allen Einstellungen, YPbPr, Spot, Select Line, Skala in Nits, Zebrapegel | `--video-menu` | `--scopes` |
| [Schnellleiste](#15-schnellleiste), Verschieben und Antippen eines Diagramms, Bedienfeld während der Aufnahme | `--quick-row` | `--video-menu` |
| [Histogramm](#6-histogramm) | `--histogram` | `--video-menu` |
| [CIE-Diagramm](#7-cie-diagramm) | `--cie-diagram` | `--video-menu` |
| [Diagramme bei der Wiedergabe](#12-diagramme-bei-der-wiedergabe) | `--playback-scopes` | `--video-menu` |
| [Diagramme in 8K MP4 und 4K mit 100p und 120p](#165-8k-mp4-und-4k-mit-100p-und-120p) | `--scopes-fast-modes` | `--video-menu` |
| [Falschfarben](#8-falschfarben) | `--false-color` | |
| Legende der Falschfarben | `--false-color-key` | `--false-color` |
| [Markierungen](#10-markierungen) | `--marker-lines` oder `--marker-frame` | |

`--scopes-fast-modes` lässt sich wie die übrigen Werkzeuge für die Firmware `1.8.1` oder neuer erstellen. An einer Kamera lief die Option mit `2.2.1`; für die älteren Versionen ist sie vorbereitet, lief dort aber noch an keiner Kamera.

Menüzeilen und Tasten eines Werkzeugs, das nicht im Image ist, fehlen. Falschfarben und Markierungen funktionieren auch ohne die Menüseiten, behalten dann aber die Anzeigen und Linien, die beim Erstellen gewählt wurden. Dieses Handbuch beschreibt ein Image mit allen Optionen. Die Befehle stehen in der [ausführlichen Anleitung (Englisch)](../../../../docs/usage.md#extras-without-xpan---profile-extras).

<!-- en: 70b4682f -->

## 3. Waveform

![Ein Bild und darunter seine Waveform, mit vier markierten Stellen](images/waveform.jpg)

**Abbildung 2.** Ein Bild und seine Waveform. Jeder Punkt unten zeigt den Pegel des Punktes darüber: **A** Graukarte bei 40 %, **B** Stirn bei 62 %, **C** Lichtquelle im Bild (Practical), die bei 100 % clippt, **D** dunkler Hintergrund bei 4 %.[^scenes]

### 3.1 Was gemessen wird

- **Signal:** das Livebild, wie die Kamera es für ihre Anzeigen aufbereitet, in 10 Bit und mit der Kurve des Bildes: Bildstil, Canon Log, Canon Log 3 oder HDR PQ. Die aufgenommene Datei wird nicht gelesen.
- **Jeder Punkt zählt.** Die Waveform-Einheit der Kamera zählt alle 2048 x 1080 Punkte des Livebilds, oder 4096 x 2160, wenn es diese Größe hat. In 8K MP4 und in 4K mit 100p und 120p ist es eine [kleine Kopie mit weniger Spalten](#165-8k-mp4-und-4k-mit-100p-und-120p).
- **Waagerechte Achse:** die Position im Bild von links nach rechts, in 512 Spalten.
- **Senkrechte Achse:** Luma (Y') in 128 Zeilen. Eine Zeile entspricht 8 Codewerten bei 10 Bit, also 0,8 %.
- **Helligkeit der Signalspur:** die Zahl der Punkte mit diesem Pegel in dieser Spalte.

### 3.2 Skala und Referenzpegel

Die Linien liegen bei 0, 25, 50, 75 und 100 %. Bei einem normalen Bild und bei HDR PQ sind das die Codewerte 0 bis 1023. Bei Canon Log und Canon Log 3 sind es die Codewerte 64 bis 940; die Signalspur kann dort unter 0 % und bis 109 % reichen. Bei HDR PQ kann die Skala stattdessen [Pegel in Nits](#36-skala-in-nits-für-hdr-pq) zeigen.

| Bild | Graukarte (18 %) | Eine Blende darüber | Clipping |
| --- | --- | --- | --- |
| Bildstil | 40 % | 58 % | 100 % |
| Canon Log | 33 % | 45 % | bis 109 % |
| Canon Log 3 | 33 % | 43 % | 71 bis 109 %, je nach ISO-Empfindlichkeit |
| HDR PQ | 38 % | 46 % | etwa 72 % |

- **Canon Log, Canon Log 3:** nach den von Canon veröffentlichten Kurven.
- **HDR PQ:** 38 % und 46 % sind die Belichtungsreferenzen dieser Werkzeuge, nach SMPTE ST 2084 etwa 26 und 61 cd/m². Die Norm legt nicht fest, wo eine Kamera die Graukarte platziert. Üblich ist ein Clipping bei etwa 72 %; prüfen Sie es mit Ihren Einstellungen.
- **Bildstil:** Canon veröffentlicht die Kurve nicht. Das sind Referenzwerte, nicht mit einer Graukarte überprüft.

### 3.3 Belichtung beurteilen

![Dieselbe Szene zwei Blenden unter der gemessenen Belichtung, wie gemessen und zwei Blenden darüber](images/waveform-exposure.jpg)

**Abbildung 3.** Dieselbe Szene: **A** zwei Blenden unterbelichtet, **B** wie gemessen, **C** zwei Blenden überbelichtet.[^scenes]

- **A:** Die Karte fällt von 40 auf etwa 17 %. Der Hintergrund liegt auf der Linie bei 0 %: Seine Zeichnung in den Schatten ist verloren.
- **B:** Die Karte liegt bei 40 %, die vom Führungslicht beleuchtete Gesichtshälfte erreicht etwa 75 %. Nur die Lichtquelle im Bild clippt.
- **C:** Das Signal der Stirn ist bei 100 % flach abgeschnitten.

Eine flache Oberkante ist ein Zeichen für Clipping, aber eine gleichmäßig beleuchtete Fläche sieht genauso aus. Um ein Spitzlicht zu prüfen, verringern Sie die Belichtung etwas. Erscheint Zeichnung, wo die Signalspur flach war, dann war die Stelle geclippt.

### 3.4 Canon Log beurteilen

![Dieselbe Belichtung als normales Bild und in Canon Log 3](images/waveform-log.jpg)

**Abbildung 4.** Dieselbe Belichtung: **A** normales Bild, **B** Canon Log 3.[^scenes]

In Log liegt die Karte bei 33 % statt bei 40 %. Schwarz ist auf etwa 7 % angehoben. Die Lichtquelle, die in A clippt, liegt bei etwa 75 % und hat darüber noch Reserve.

Bei niedriger ISO-Empfindlichkeit clippt Canon Log 3 deutlich unter 100 %. Beurteilen Sie Clipping nach der Form der Oberkante, nicht nach der Linie bei 100 %.

### 3.5 Select Line

![Zwei Bildzeilen, durch die Stirn und durch die Graukarte, und die Waveform jeder Zeile](images/select-line.jpg)

**Abbildung 5.** Die Waveform einer einzelnen Zeile: **A** Zeile 374, durch die Stirn, **B** Zeile 880, durch die Karte, das T-Shirt und den Hals.[^scenes]

Mit dem Typ `Select Line` (Zeile wählen) zeigt die Waveform nur eine Zeile des Bildes. Eine orangefarbene Linie markiert sie im Livebild. In A fällt der Pegel von der Gesichtshälfte im Führungslicht zur Schattenseite ab.

- Damit verfolgen Sie den Pegel quer über ein Gesicht oder entlang einer Wand, ohne den Rest des Bildes.
- Gezählt wird von oben: 0 bis 1079 in Full HD, 0 bis 719 in HD. Bei 4K und 8K lassen sich nur gerade Nummern wählen, bis 2158 und 4318. Zu Beginn ist es die mittlere Zeile.
- [Geben Sie die Nummer](#1411-zahlen) in der Zeile `Select Line` der Seite `Waveform Settings` (Einstellungen der Waveform) ein, oder [verschieben Sie die Linie](#152-tastenreihe-für-select-line) mit der Schnellleiste, während Sie das Bild sehen. Wenn Sie die Movie-Aufnahmegröße ändern, bleibt die Linie auf derselben Bildhöhe, und ihre Nummer ändert sich.
- Eine Zeile liefert für jede Spalte nur wenige Punkte, die Signalspur ist deshalb schwach. `Attack` (Anhebung) auf `High` (hoch) oder `Max` (maximal) macht sie besser lesbar. Abbildung 5 verwendet `Max`.

### 3.6 Skala in Nits für HDR PQ

![Dasselbe Bild in HDR PQ mit einer Skala in Prozent und in Nits](images/hdr-nits.jpg)

**Abbildung 6.** Dasselbe Bild in HDR PQ: **A** Skala in Prozent, **B** in Nits. Die Signalspur ist dieselbe.[^scenes]

HDR PQ speichert absolute Helligkeiten. Die Skala kann deshalb angeben, für wie viele Nits (cd/m²) auf einem HDR-Bildschirm eine Stelle des Bildes aufgenommen wird: ob das Gesicht in der Nähe des geplanten Pegels bleibt und wie weit eine Lampe über 100 Nits hinausgeht. Ein Bildschirm, der einen Pegel nicht erreicht, komprimiert ihn. Stellen Sie `Vertical Scale for HDR` (Skala für HDR) auf der Seite `Waveform Settings` auf `PQ/HLG`. Bei `IRE` steht die Skala in Prozent.

| `Gain` | Linien, in Nits |
| --- | --- |
| `1x` | 0, 10, 100, 1000, 10000 |
| `2x` | 1, 5, 20, 100, 400, 1000, 4000 |
| `4x` | 1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000 |

Bei `2x` und `4x` zeigt das Diagramm die Linien, die im Bereich von `Y Position` liegen. Einige Pegel in beiden Skalen:

| Pegel | Prozent | Nits |
| --- | --- | --- |
| Graukarte, die Referenz dieser Werkzeuge | 38 % | 26 |
| Eine Blende darüber | 46 % | 61 |
| Diffuses Weiß nach ITU-R BT.2408 | 58 % | 203 |
| Übliches Clipping | etwa 72 % | etwa 700 |

- Die Linien folgen SMPTE ST 2084; das volle Signal entspricht dort 10.000 Nits. Für Grau sind sie genau, für gesättigte Farben eine Näherung. Mit einer bekannten Helligkeit wurden sie an einer Kamera noch nicht verglichen.
- Die Einstellung wirkt nur bei HDR PQ. Jedes andere Bild behält die Skala in Prozent. HLG hat keine eigene Skala, obwohl der Name des Werts es enthält.
- Bei `YPbPr` hat nur die Helligkeit diese Linien.

### 3.7 Zebrapegel in der Waveform

![Eine Waveform mit zwei durchgezogenen Linien, die Z1 und Z2 heißen](images/zebra-lines.jpg)

**Abbildung 7.** Die Pegel des Zebras als durchgezogene Linien: `Z1` bei 60 %, `Z2` bei 95 %.[^scenes]

Zebra 1 markiert einen Bereich um seinen Pegel, Zebra 2 alles über seinem Pegel. Die Waveform zeigt, wie viel vom Bild in der Nähe liegt. Stellen Sie `Waveform Lines` (Linien der Waveform) auf der Seite `Extended Settings` auf `Zebra`. Die Waveform hat dann an jedem Zebrapegel im gezeigten Bereich eine durchgezogene Linie mit dem Namen `Z1` oder `Z2`, und Sie sehen, wie viel Reserve bleibt, bevor die Streifen erscheinen.

- **Pegel:** die aus Canons Menüpunkt Zebra-Einstellungen, für das dort gewählte Muster. Die Linien folgen einer Änderung in Canons Menü.
- **Zebra ein oder aus:** Die Linien sind in beiden Fällen da. `Scale` schaltet sie nicht.
- **Parade:** Bei `RGB` gehen die Linien durch alle drei Kanäle, bei `YPbPr` nur durch die Helligkeit.
- Vergleichen Sie beim ersten Einsatz die Linien mit den Streifen. An einer Kamera wurde das noch nicht geprüft.

<!-- en: 317c4ce8 -->

## 4. RGB-Parade und YPbPr

Wählen Sie `RGB` oder `YPbPr` in der Zeile `Type` (Typ) der Seite `Waveform Settings`.

![Eine neutrale Wand mit richtigem, warmem und kaltem Weißabgleich](images/parade-cast.jpg)

**Abbildung 8.** Eine neutrale Wand mit drei Einstellungen des Weißabgleichs: **A** richtig, **B** zu warm, **C** zu kalt.[^drawings]

In A haben alle drei Kanäle dieselbe Höhe. In B liegt Rot über und Blau unter Grün, in C umgekehrt. Die abfallende Signalspur in allen drei Beispielen zeigt, dass das Licht von links nach rechts schwächer wird.

- **RGB** zeigt R', G' und B' nebeneinander, jeden Kanal über die volle Bildbreite in 128 Spalten und mit der Skala der Waveform.
- Clipping in einem Kanal ist hier früher zu sehen als in der Waveform: Gesättigtes Rot oder Blau trägt wenig zur Helligkeit bei.
- In Canon Log, Canon Log 3 und HDR PQ wird die Parade mit BT.709-Koeffizienten berechnet, das Signal ist aber BT.2020. Neutrale Flächen werden richtig angezeigt. Betrachten Sie die Anzeige gesättigter Farben nur als Warnung und prüfen Sie kritische Farben in der Aufnahme.
- **YPbPr** zeigt Luma, dann die Farbdifferenzsignale für Blau und Rot. Bei diesen beiden bedeuten 50 % keine Farbe.

<!-- en: 2aa3b294 -->

## 5. Vektorskop

![Farbbalken mit 75 % und ihre Anzeige im Vektorskop](images/vectorscope-boxes.jpg)

**Abbildung 9.** Farbbalken mit 75 % und ihre Anzeige im Vektorskop.[^drawings]

- Die **Richtung** ist der Farbton, der **Abstand von der Mitte** die Sättigung. Waagerecht liegt Cb, senkrecht Cr. Weiß, Grau und Schwarz liegen in der Mitte.
- **Auflösung:** 256 x 256 Zellen zu je 4 Codewerten bei 10 Bit, etwa 0,4 % des vollen Bereichs von Cb oder Cr. Das Livebild hat einen Farbwert für zwei benachbarte Punkte; bei 2048 x 1080 werden also 1.105.920 Werte gezählt.
- **Kästchen:** die Zielfelder für die Farben eines Farbbalkensignals mit 75 %: `R`, `Mg`, `B`, `Cy`, `G`, `Yl`. Sie sind bei einem normalen Bild für BT.709 berechnet, bei Canon Log, Canon Log 3 und HDR PQ für BT.2020.
- **Hauttonlinie:** 33 Grad links von der oberen senkrechten Achse, zwischen `R` und `Yl`, bei jeder Art von Bild gleich. Sie ist eine Referenz für den Farbton. Haut muss nicht genau darauf liegen.

![Vektorskop mit Verstärkung 4x: neutrale Wand, warme Wand, drei Hauttöne](images/vectorscope-use.jpg)

**Abbildung 10.** Vektorskop mit `Gain` (Verstärkung) `4x`: **A** neutrale Wand, **B** dieselbe Wand mit warmem Weißabgleich, **C** drei Personen mit heller, mittlerer und dunkler Haut.[^scenes]

In A liegt die Signalspur in der Mitte, in B ist sie Richtung Orange gewandert. In C liegen die Spuren der drei Hauttöne auf derselben Linie und unterscheiden sich in der Sättigung. Graue Kleidung und der graue Hintergrund bleiben in der Mitte.

`Gain` vergrößert die Mitte des Diagramms für schwach gesättigte Farben, misst aber nicht feiner, siehe [11.4](#114-gain-des-vektorskops). Die Helligkeit ist nicht Teil des Diagramms: Dunkles und helles Grau liegen an derselben Stelle.

<!-- en: 2ff80fb9 -->

## 6. Histogramm

![Das Bild aus Kapitel 3 und sein Histogramm für Helligkeit und für Rot, Grün und Blau](images/histogram.jpg)

**Abbildung 11.** Das Bild aus Abbildung 2 und sein Histogramm: **A** Helligkeit, **B** Rot, Grün und Blau.[^scenes]

Das Histogramm zeigt, wie viele Punkte des Bildes jeden Pegel haben, links dunkel, rechts hell. Wo im Bild sie liegen, zeigt es nicht. Verwenden Sie es für einen schnellen Blick auf die Verteilung: Eine hohe Säule am linken Rand kann abgesoffene Schatten bedeuten, eine am rechten Rand ausgefressene Lichter. Gegenüber Canons eigenem Histogramm ist es größer, lässt sich verschieben und hat auf dem Bildschirm und im Sucher dieselben Einstellungen.

- **Auswählen:** mit `Histogram` in der Zeile `WFM Function` oder in der [Schnellleiste](#151-bildschirm).
- **Helligkeit oder Farben:** Das entscheidet Canons Menüpunkt für die Histogrammanzeige. Bei RGB stehen Rot, Grün und Blau nebeneinander, jeweils von dunkel nach hell.
- **Waagerechte Achse:** das Signal von 0 bis 100 % seines vollen Bereichs, in 256 Spalten für die Helligkeit und 128 für jede Farbe. Die senkrechten Linien stehen an jedem Viertel; bei RGB trennen sie die Kanäle. Schwarz von Canon Log und Canon Log 3 liegt daher nicht am linken Rand.
- **Höhe:** Eine Säule reicht bis oben, wenn ein Pegel 1/32 aller Punkte hat, etwa 3 %. Eine einfarbige Wand ist deshalb oben abgeschnitten, und kleine Anteile bleiben sichtbar.
- **Aktualisierung:** etwa 12 Diagramme pro Sekunde. Es entsteht aus den Werten, die Canon für sein eigenes Histogramm zählt, auch wenn dieses ausgeschaltet ist.

Für den Pegel einer Graukarte oder eines Gesichts verwenden Sie die [Waveform](#3-waveform) oder den [Spot](#9-spot).

<!-- en: 6c405439 -->

## 7. CIE-Diagramm

![Drei Hauttöne und eine Tafel mit gesättigten Farben, jeweils mit ihrem CIE-Diagramm](images/cie.jpg)

**Abbildung 12.** CIE-Diagramm: **A** drei Personen in einem normalen Bild, **B** eine Tafel mit gesättigten Farben in Canon Log 3. Deren äußere Farben liegen außerhalb des Dreiecks von BT.709.[^scenes]

Das Diagramm nach CIE 1931 zeigt, welche Farben das Bild enthält, unabhängig von ihrer Helligkeit. Das Hufeisen umfasst alle Farben, die das Auge sieht. Die beiden Dreiecke sind BT.709, der Farbraum üblicher Bildschirme, und der größere BT.2020 für HDR. Jeder helle Punkt ist eine Farbe des Bildes. Liegt er außerhalb eines Dreiecks, lässt sich die Farbe dort nicht unverändert zeigen.

Es hilft bei gesättigtem Licht und gesättigten Stoffen: LED-Wände, Neon, Bühnenlicht, Blumen. Bei Canon Log, Canon Log 3 und HDR PQ zeigt es vor der Aufnahme, welche Farben für eine Auslieferung in Rec. 709 eine Gamut-Kompression oder Korrektur brauchen. Ein normales Bild wird in BT.709 aufgezeichnet, seine Farben liegen also nie außerhalb des kleineren Dreiecks.

1. Richten Sie das Bild ein und halten Sie die Kamera ruhig.
2. Wählen Sie `CIE Diagram` in der Zeile `WFM Function`, oder drücken Sie `CIE` in der [Schnellleiste](#151-bildschirm).
3. Die Taste zeigt einen Moment lang `Measuring` (Messung läuft), dann erscheint das Diagramm. Es ist eine einzelne Messung und folgt dem Bild nicht.
4. Solange das Diagramm da ist, zeigt dieselbe Taste `Measure again` (neu messen): Drücken Sie sie für eine neue Messung. Das alte Diagramm bleibt, bis das neue fertig ist; ein Druck davor ändert nichts. Ohne Schnellleiste öffnen und schließen Sie die Menüseite.

- Es misst auch neu, wenn Sie den Movie-Modus oder das Gamma ändern oder zwischen Bildschirm und Sucher wechseln.
- Die Kurve von Canon Log, Canon Log 3 oder HDR PQ wird zuerst herausgerechnet; das Diagramm zeigt die Farben so, wie sie für die Aufnahme codiert sind. Bei HLG gibt es kein Diagramm, und auf der Taste steht weiter `CIE`.
- Fast schwarze Punkte bleiben weg, denn ihre Farbe ist Rauschen.
- `Scale` auf der Seite `Vectorscope Settings` schaltet das Hufeisen und die Dreiecke.
- Eine Messung dauerte an einer Kamera in Full HD und in 8K MP4 etwa 0,6 Sekunden in Bereitschaft und 1 Sekunde während der Aufnahme. In 4K mit 120p dauerte sie 1,6 Sekunden in Bereitschaft und 4,4 während der Aufnahme.

<!-- en: 7126fbd0 -->

## 8. Falschfarben

![Das Bild aus Kapitel 3 in Falschfarben, mit der Legende oben links](images/false-color.jpg)

**Abbildung 13.** Das Bild aus Abbildung 2 in Falschfarben, mit der Legende oben links.[^scenes]

Falschfarben zeigen sechs Helligkeitsbereiche des Livebilds in je einer festen Farbe. Alle anderen Pegel bleiben, wie sie sind.

| Farbe | Legende | Bedeutung | Bildstil | Canon Log | Canon Log 3 | HDR PQ |
| --- | --- | --- | --- | --- | --- | --- |
| Violett | `Black` | Zeichnung in den Schatten verloren oder gefährdet | unter 3 % | unter 8 % | unter 8 % | unter 1 % |
| Blau | `Low` | Knapp über Schwarz | bei 3 % | 8 bis 9 % | 7 bis 9 % | 1 bis 2 % |
| Grün | `18%` | Graukarte | 38 bis 42 % | 32 bis 34 % | 32 bis 34 % | 37 bis 39 % |
| Rosa | `+1` | Eine Blende über der Karte, helle Haut | 56 bis 59 % | 43 bis 46 % | 42 bis 44 % | 45 bis 47 % |
| Gelb | `High` | Knapp unter Clipping | 95 bis 98 % | 104 bis 107 % | unter Rot | 67 bis 70 % |
| Rot | `Clip` | Zeichnung in den Lichtern verloren oder gefährdet | ab 98 % | ab 107 % | ab einem Pegel zwischen 69 und 107 %, je nach ISO | ab 70 % |

Rot beginnt knapp unter dem Clipping-Pegel. Es ist also eine Warnung, kein Beweis. Die oberen Grenzen von Canon Log, Canon Log 3 und HDR PQ folgen dem Clipping-Pegel, den die Kamera meldet; die Tabelle zeigt die üblichen Werte. Bei Canon Log 3 hängen sie von der ISO-Empfindlichkeit ab. Die Grenzen für die Bildstile sind Referenzwerte, nicht mit einer Graukarte überprüft.

- **Ein- und ausschalten:** Die Option [Zebra] in Canons Menüpunkt Zebra-Einstellungen muss eingeschaltet sein. Das Zebramuster liegt über den Farben. Am wenigsten verdeckt es, wenn nur Zebra 2 mit 100 % eingeschaltet ist.
- **Anzeigen:** `Show on` (Anzeigen auf) auf der Seite [`False Color`](#147-false-color) wählt den Bildschirm, den Sucher, beide oder keinen von beiden.
- **Legende:** Die Zeile `Color Key` (Legende der Farben) blendet die kleine Legende ein oder aus.

![Ein Bild in Canon Log 3 mit den Pegeln für Canon Log 3 und mit denen für ein normales Bild](images/false-color-levels.jpg)

**Abbildung 14.** Ein Bild in Canon Log 3: **A** `Levels` auf `Auto` oder `Canon Log 3`, **B** auf `Standard`. In B ist die Graukarte nicht mehr grün.[^scenes]

**Pegel:** `Auto` nimmt die Pegel des angezeigten Bildes und ist für fast jeden Film richtig. `Standard`, `Canon Log 3` und `HDR PQ` nehmen immer die Pegel dieser Art von Bild. Das hilft, wenn Sie ein anderes Bild sehen als das, für das Sie belichten, zum Beispiel mit View Assist, oder wenn Sie zwei Kameras vergleichen. Passt die Wahl nicht zum Bild, bedeuten die Farben nicht, was in der Tabelle steht. HLG hat keine eigenen Pegel: `Auto` nimmt dort die von `Standard`, und die passen nicht.

<!-- en: 03d51983 -->

## 9. Spot

![Ein Quadrat auf dem Gesicht; sein Teil der Waveform ist rot](images/spot.jpg)

**Abbildung 15.** Der Spot (Messfeld) auf einem Gesicht. Die Signalspur dieser Fläche ist in der Waveform rot.[^scenes]

Der Spot misst ein Quadrat in der Bildmitte, 216 x 216 der 2048 x 1080 Punkte. Ein orangefarbener Rahmen markiert es im Livebild. Das Diagramm zeigt die Signalspur dieser Fläche in Rot über der des ganzen Bildes.

- Wählen Sie `Line+Spot` (Waveform mit Spot) in der Zeile `Type` der Waveform oder `Spot` in der des Vektorskops.
- Die rote Spur enthält alle Pegel im Quadrat. Füllen Sie für eine Messung den orangefarbenen Rahmen mit der Karte oder einer gleichmäßigen Hautfläche, vermeiden Sie Reflexe und lesen Sie den dichten Teil der Spur ab, nicht ihren höchsten Punkt.
- Im Vektorskop lesen Sie die Richtung der roten Spur und ihren Abstand von der Mitte ab.
- Das Quadrat hat einen festen Platz und eine feste Größe. Richten Sie die Kamera auf das Motiv, lesen Sie ab und stellen Sie den Bildausschnitt wieder her.
- Solange der Spot eingeschaltet ist, hat die Skala die Farbe der Signalspur. `Persistence` (Nachleuchten) wirkt nicht auf die rote Spur.

<!-- en: 7d3f146e -->

## 10. Markierungen

![Mittelkreuz, Drittelraster, 2,39:1 und 9:16](images/framing-lines.jpg)

**Abbildung 16.** **A** Mittelkreuz, **B** Drittelraster, **C** 2,39:1, **D** 9:16.[^scenes]

Markierungen sind Linien, Rahmen und Masken für die Bildgestaltung. Sie beziehen sich auf den aufgenommenen Teil des Bildes, funktionieren auch für Fotos und sind nie im Foto oder im Film. Die [beim Erstellen des Images gewählten (Englisch)](../../../../docs/usage.md#framing-lines-over-the-live-picture---marker-lines---marker-frame) sind am Anfang eingeschaltet, in Gelb. Alle anderen sind aus.

Sie stellen sie auf der Seite [`Markers`](#148-markers) (Markierungen) in `Extended Settings` ein. `Show on` wählt Bildschirm und Sucher. Jede Markierung hat ihre eigene Farbe: Gelb, Blau, Grün, Rot, Schwarz, Grau oder Weiß. Die Taste `Marks` der [Schnellleiste](#151-bildschirm) schaltet alle zusammen auf dem Bildschirm oder im Sucher.

### 10.1 Linien für die Bildgestaltung

![Vier Arten der Mittelmarkierung](images/center-marker.jpg)

**Abbildung 17.** Arten von `Center Marker`: **A** `Cross 1`, **B** `Cross 2`, **C** `Dot 1`, **D** `Dot 2`.[^scenes]

- **`Center Marker` (Mittelmarkierung):** die Bildmitte. `Cross 2` ist in der Mitte offen, damit das Motiv dort sichtbar bleibt.
- **`Horizontal Marker`, `Vertical Marker` (waagerechte und senkrechte Linie):** durch die Mitte über die ganze Breite oder Höhe, für einen Horizont oder eine Wand.
- **`Grid Marker` (Raster):** zwei senkrechte und zwei waagerechte Linien an den Dritteln.

### 10.2 Seitenverhältnisse und Masken

![2,39:1 mit einer Maske von 50 % und 9:16 mit einer Maske von 100 %](images/masks.jpg)

**Abbildung 18.** **A** 2,39:1 mit `Mask 50%`, **B** 9:16 mit `Mask 100%`.[^scenes]

`Aspect Marker` (Formatmarkierung) auf der Seite [`Frames and Masks`](#149-frames-and-masks) (Rahmen und Masken) zeigt, was ein anderes Format vom Bild behält. In einer Farbe zieht sie zwei Linien an den Rändern dieses Teils. Als Maske dunkelt sie ab, was außerhalb liegt: `Mask 100%` ist schwarz, `Mask 25%` lässt das meiste sichtbar, zum Beispiel damit Sie eine Tonangel sehen, bevor sie ins Bild ragt.

`Marker Aspect Ratio` (Seitenverhältnis) hat 15 Verhältnisse von 9:16 bis 2,39:1 und mit `Custom` ein eigenes, von 0,01 bis 9,99 für jede Seite. Hat das Bild dieses Verhältnis bereits, wird nichts gezeichnet.

### 10.3 Sicherer Bereich

![Ein sicherer Bereich des ganzen Bildes und einer innerhalb von 2,39:1](images/safe-area.jpg)

**Abbildung 19.** Sicherer Bereich: **A** 90 % der Seite, vom ganzen Bild, **B** derselbe innerhalb von 2,39:1.[^scenes]

`Safe Area Marker` (sicherer Bereich) zeichnet einen Rahmen innerhalb der Ränder, für Titel, Logos und Bildschirme, die den Rand abschneiden. Er kann eine Linie oder eine Maske sein.

- `Marker Safe Area %` zählt `of Side` (Breite und Höhe je für sich) oder `of Area` (Fläche). In EBU R 95 und SMPTE ST 2046-1 sind 93 % der Seite der Bereich für Handlung und 90 % der für Titel.
- `Safe Area Basis` (Bezug) auf `Aspect Marker` legt ihn in das gewählte Seitenverhältnis statt in das ganze Bild, solange die Formatmarkierung eingeschaltet ist.

### 10.4 Eigene Rahmen

![Zwei Rahmen für 9:16 und 4:5 zugleich und ein Rahmen für ein Logo](images/user-markers.jpg)

**Abbildung 20.** Eigene Markierungen: **A** 9:16 und 4:5 gleichzeitig, **B** der Platz eines Logos.[^scenes]

Drei [eigene Markierungen](#1410-user-markers) zeichnen je einen Rahmen in beliebiger Größe an beliebiger Stelle: ein zweites und drittes Format, den Platz eines Logos oder einer Bauchbinde, ein Fenster für eine Grafik.

- **Größe:** Breite und Höhe in Punkten, der größte Teil einer Fläche mit einem bestimmten Seitenverhältnis oder 50 bis 150 % der Breite und Höhe einer Fläche.
- **Position:** von der Mitte aus, von der linken oberen Ecke aus oder mittig auf einer anderen eigenen Markierung.
- **Punkte** zählen in einem Bild, das immer 1080 hoch ist. Es ist 2048 breit bei 17:9, 1920 bei 16:9, 1620 bei 3:2, 1440 bei 4:3 und 1080 bei 1:1. Ein Rahmen markiert deshalb in jeder Movie-Auflösung und auf Bildschirm wie Sucher denselben Teil des Bildes.

<!-- en: 9bb93950 -->

## 11. Einstellungen der Diagramme

Nicht jede Einstellung wirkt auf jedes Diagramm:

| Einstellung | Waveform, RGB, YPbPr | Vektorskop | Histogramm | CIE-Diagramm |
| --- | --- | --- | --- | --- |
| Größe, Position, `Scale` | Seite `Waveform Settings` | Seite `Vectorscope Settings` | Wie die Waveform | Wie das Vektorskop |
| Deckkraft | Ja | Ja | Ja | Ja |
| `Gain` | Ja | Ja | Nein | Nein |
| `Y Position` | Ja | Nein | Nein | Nein |
| `Attack`, `Persistence` | Ja | Ja | Nein | Nein |

### 11.1 Größe und Position

![Bildschirm der Kamera mit einer Waveform in den Größen Normal, 2x und Fullscreen](images/sizes.jpg)

**Abbildung 21.** Größen auf dem Bildschirm: **A** `Normal`, **B** `2x`, **C** `Fullscreen` (Vollbild).[^scenes]

![Sucher mit einer Waveform in den Größen Normal, 2x und Fullscreen](images/sizes-finder.jpg)

**Abbildung 22.** Dieselben Größen im Sucher.[^scenes]

| Diagramm | Größe | Bildpunkte | Anteil am Bild auf dem Bildschirm | Anteil am Bild im Sucher |
| --- | --- | --- | --- | --- |
| Waveform | `Normal` | 256 x 128 | 25 x 22 % | 18 x 16 % |
| Waveform | `2x` | 512 x 256 | 50 x 44 % | 36 x 32 % |
| Waveform | `Fullscreen` | 1024 x 512 | 100 x 89 % | 73 x 65 % |
| RGB, YPbPr | `Normal` | 192 x 128 | 19 x 22 % | 14 x 16 % |
| RGB, YPbPr | `2x` | 384 x 256 | 38 x 44 % | 27 x 32 % |
| RGB, YPbPr | `Fullscreen` | 768 x 512 | 75 x 89 % | 55 x 65 % |
| Vektorskop | `Normal` | 256 x 256 | 25 x 44 % | 18 x 32 % |
| Vektorskop | `2x`, `Fullscreen` | 512 x 512 | 50 x 89 % | 36 x 65 % |

- `Size: LCD/VF` (Größe) ist eine gemeinsame Einstellung für Bildschirm und Sucher. Waveform und Vektorskop haben je eine eigene.
- Das Vektorskop hat bei `2x` und `Fullscreen` gleich viele Punkte: Bei `2x` steht es an der Seite, bei `Fullscreen` in der Bildmitte. Mit `Gain` `4x` hat es nur die Größe `Normal`.
- Ein Diagramm hat auf dem Bildschirm und im Sucher gleich viele Punkte. Der Sucher zeigt das Bild mit mehr Punkten, das Diagramm verdeckt dort also einen kleineren Teil.
- Eine Waveform in `Fullscreen` füllt nur auf dem Bildschirm die ganze Breite. Im Sucher nimmt sie etwa drei Viertel ein: Der Sucher vergrößert Diagramme in ganzen Stufen, und die nächste Stufe wäre breiter als das Bild.
- Die Größe ändert die Darstellung, nicht die Messung. Bei `Normal` teilen sich zwei Spalten der Waveform einen Punkt.
- `Position` stellt das Diagramm auf dem Bildschirm und im Sucher nach rechts (`Right`) oder links (`Left`). Eine [mit dem Finger gewählte](#153-ein-diagramm-verschieben) Position gilt nur für den Bildschirm.
- Das Histogramm hat so viele Bildpunkte wie die Waveform, bei RGB wie die Parade. Das CIE-Diagramm hat so viele wie das Vektorskop.

### 11.2 Deckkraft

![Deckkraft 100 %, 60 % und 20 %](images/opacity.jpg)

**Abbildung 23.** Deckkraft: **A** 100 %, **B** 60 % (`Standard`), **C** 20 %.[^scenes]

`WFM Opacity Level` (Deckkraft) bestimmt, wie stark das Diagramm das Bild verdeckt.

### 11.3 Gain und Y Position der Waveform

![Ein Greenscreen mit Verstärkung 1x, 2x und 4x](images/gain.jpg)

**Abbildung 24.** Ein Greenscreen: **A** `Gain` `1x`, **B** `2x` ab 15 %, **C** `4x` ab 30 %.[^scenes]

| `Gain` | Gezeigter Bereich | Eine Zeile | Skalenlinien |
| --- | --- | --- | --- |
| `1x` | 100 % | 0,8 % | alle 25 % |
| `2x` | 50 % | 0,4 % | alle 10 % |
| `4x` | 25 % | 0,2 % | alle 5 % |

`Y Position` (senkrechte Position) ist der Pegel am unteren Rand des Diagramms: `0%`, `15%`, `30%`, `45%` oder `50%`, bei `4x` auch `60%` und `75%`. Die Tabelle gilt für den vollen Signalbereich. In Canon Log und Canon Log 3 ist die Skala kürzer: `2x` zeigt etwa 58 % davon, `4x` etwa 29 %, und der unterste Pegel kann um bis zu 7 Prozentpunkte vom Wert von `Y Position` abweichen. Lesen Sie die Zahlen an den Linien ab.

Pegel außerhalb des Bereichs sind nicht zu sehen, Clipping kann also unbemerkt bleiben. Stellen Sie wieder `1x` ein, bevor Sie die Belichtung beurteilen.

Hier macht `Gain` die Messung feiner: Die 128 Zeilen verteilen sich auf einen kleineren Bereich. Um einen Pegel möglichst fein abzulesen, wählen Sie `4x` und stellen `Y Position` knapp darunter.

### 11.4 Gain des Vektorskops

| `Gain` | Gezeigte Zellen | Kästchen und Kreis |
| --- | --- | --- |
| `1x` | 256 x 256, alle | Sichtbar |
| `2x` | 128 x 128 in der Mitte | Außerhalb |
| `4x` | 64 x 64 in der Mitte | Außerhalb |

Hier vergrößert `Gain` nur die Darstellung der Mitte; die Zählung bleibt gleich. Schwach gesättigte Farben sind leichter abzulesen, die Messung ist aber nicht feiner. Das Kreuz und die Hauttonlinie bleiben sichtbar. Die Größe des Diagramms ändert sich nicht. `4x` gibt es nur bei der Größe `Normal`.

### 11.5 Attack und Persistence

![Eine Nachtszene mit Attack Normal, High und Max](images/attack.jpg)

**Abbildung 25.** Eine Nachtszene mit `Attack` auf **A** `Normal`, **B** `High`, **C** `Max`.[^scenes]

- **`Attack`** hebt die Helligkeit von Zellen mit wenigen Punkten an. Kleine Lichtquellen im Bild und Glanzlichter werden sichtbar. Die Pegel ändern sich nicht, aber die Signalspur zeigt nicht mehr, wie groß eine Fläche ist.
- **`Persistence`** lässt frühere Spuren langsam verblassen und macht so Flackern und kurze Spitzen sichtbar: `Short` (kurz) über höchstens 8 Diagramme, `Long` (lang) über höchstens 31. Schwache Spuren verschwinden früher.

### 11.6 Scale

`Scale` (Skala) schaltet die Linien und Zahlen der Waveform, die senkrechten Linien des Histogramms, Kreis, Kästchen, Kreuz und Hauttonlinie des Vektorskops oder Hufeisen und Dreiecke des CIE-Diagramms. Bei HDR PQ können die Zahlen [Nits](#36-skala-in-nits-für-hdr-pq) sein. Die [Zebrapegel](#37-zebrapegel-in-der-waveform) haben ihre eigene Zeile.

<!-- en: 656a96ed -->

## 12. Diagramme bei der Wiedergabe

![Ein Foto in der Wiedergabe mit seiner RGB-Parade](images/playback.jpg)

**Abbildung 26.** Ein Foto in der Wiedergabe mit seiner RGB-Parade. `Attack` steht auf `High`.[^scenes]

Das gewählte Diagramm erscheint auch über einem Foto oder Clip in der Wiedergabe. Damit prüfen Sie eine Aufnahme, bevor Sie den Drehort verlassen, oder vergleichen die Belichtung zweier Einstellungen.

1. Wählen Sie in `Assistance Functions` das Diagramm bei `WFM Function`, und schalten Sie `WFM: LCD` oder `WFM: VF` ein. Das geht auch im Fotomodus.
2. Öffnen Sie das Bild in der Wiedergabe. Das Diagramm erscheint einen Moment später.
3. Ein Clip hat das Diagramm, wenn er gerade geöffnet wurde und immer, wenn er angehalten ist. Während der Clip läuft, ist es ausgeblendet.
4. Wählen Sie mit der INFO-Taste eine Seite ohne Canons Histogramm. Die Seite mit Histogramm blendet das Diagramm aus.

- **Was gemessen wird:** das Bild, wie die Kamera es für die Anzeige zeichnet, ohne die schwarzen Ränder. Die Rohdaten eines RAW-Fotos werden nicht gelesen.
- **Einstellungen:** Größe, Position, Typ, Verstärkung, Skala, Deckkraft und `Attack` sind die des Livebilds. In der Wiedergabe gibt es keine Schnellleiste; ändern Sie sie im Menü.
- **`Line+Spot`, `Spot` und `Select Line`** messen hier das ganze Bild. `Persistence` hat keine Wirkung.
- **Skala:** immer in Prozent, ohne die Zebrapegel.
- **Ausgeblendet** in der Übersicht, bei vergrößertem Bild, solange eine Meldung ein Foto verdeckt, und mit HDMI in 4K.
- Fotos und Clips werden nicht verändert.

<!-- en: 252c7d23 -->

## 13. Arbeitsabläufe

### 13.1 Canon Log und Canon Log 3 belichten

1. Stellen Sie eine Graukarte ins Führungslicht, der Kamera zugewandt, und füllen Sie damit den Rahmen des Spots.
2. Stellen Sie die Belichtung so ein, dass die Karte 33 % zeigt. In Falschfarben ist sie grün.
3. Prüfen Sie die Lichter: keine flache Oberkante, wo Zeichnung nötig ist.
4. Um Lichter zu schützen, verringern Sie die Belichtung und notieren Sie den Versatz in Blenden für das Grading. Eine Blende unter dem mittleren Grau entspricht in Canon Log und Canon Log 3 etwa 9 Prozentpunkten.

### 13.2 HDR PQ belichten

1. Karte ins Führungslicht, sodass sie den Rahmen des Spots füllt. Belichten Sie sie auf 38 %, die Referenz dieser Werkzeuge.
2. Lichter clippen meist bei etwa 72 %, nicht bei 100 %. Achten Sie dort auf die flache Kante.
3. In Falschfarben markieren Gelb und Rot den letzten Bereich vor dem Clipping.

### 13.3 Verhältnis von Führungslicht zu Aufhellung

1. Halten Sie die Graukarte an die Stelle des Gesichts und lassen Sie ihren Winkel unverändert. Füllen Sie damit den Rahmen des Spots.
2. Schalten Sie das Aufhelllicht aus oder decken Sie es mit einer Fahne ab. Stellen Sie die Belichtung so ein, dass die Karte ihren Referenzpegel zeigt.
3. Messen Sie nun nur die Aufhellung. Öffnen Sie die Blende, bis die Karte wieder denselben Pegel zeigt, und zählen Sie die Blendenstufen.
4. Diese Differenz ist das Verhältnis von Führungslicht zu Aufhellung: Eine Blende ist 2:1, zwei Blenden sind 4:1.

Beide Messungen liegen auf demselben Pegel, die Form der Kurve spielt also keine Rolle. Überlagern sich Führungslicht und Aufhellung auf der hellen Gesichtshälfte, ist der sichtbare Kontrast zur Schattenseite höher: Bei 2:1 beträgt er 3:1.

### 13.4 Weißabgleich mit Parade und Vektorskop

1. Füllen Sie das Bild mit einer weißen oder grauen Karte im Licht der Szene. Vermeiden Sie Clipping.
2. RGB-Parade: Ändern Sie die Farbtemperatur, bis Rot und Blau gleich hoch sind, dann die Grün-Magenta-Korrektur, bis Grün auf derselben Höhe liegt.
3. Vektorskop mit `Gain` `4x`: Die Signalspur gehört in die Mitte. So sind kleinere Abweichungen zu sehen als in der Parade bei `1x`.

### 13.5 Kameras angleichen

1. Verwenden Sie an beiden Kameras gleiches Gamma, gleichen Farbraum, gleichen Signalbereich und die gleiche Vorschau-LUT, und filmen Sie dieselbe Testtafel im selben Licht.
2. Gleichen Sie die Kameras zuerst anhand der Graukarte an: den Pegel mit dem Spot, dann den Weißabgleich wie in 13.4.
3. Vergleichen Sie im Vektorskop Richtung und Abstand der Farben der Tafel bei gleichem `Gain`.
4. Vergleichen Sie Schwarz und Weiß der Tafel in der Waveform.

Wenn Sie das Signal der anderen Kamera auf einem anderen Monitor beurteilen, vergleichen Sie die Werte in Prozent und prüfen Sie, ob beide für Log denselben Bereich verwenden.

### 13.6 Gleichmäßigkeit eines Greenscreens

1. Füllen Sie das Bild mit dem Greenscreen, ohne das Motiv.
2. Waveform mit `Gain` `4x`. Stellen Sie `Y Position` knapp unter die Signalspur, zum Beispiel auf `30%`.
3. Richten Sie die Lampen ein, bis die Spur waagerecht und schmal ist. Eine Schräge bedeutet Lichtabfall quer über das Bild. Eine breite Spur kann von Lichtabfall von oben nach unten, von Falten oder von Bildrauschen kommen. [Select Line](#35-select-line) in verschiedenen Höhen zeigt den Unterschied.
4. Stellen Sie `Gain` wieder auf `1x`.
5. RGB-Parade: Grün soll deutlich über Rot und Blau liegen und darf nicht clippen.

In Abbildung 24 fällt der Pegel des Greenscreens von etwa 45 auf 36 %. Bei `1x` ist das leicht zu übersehen.

### 13.7 Clipping in einem Kanal

1. RGB-Parade mit `Gain` `1x`.
2. Achten Sie auf eine flache Oberkante in einem Kanal, typisch bei rotem Bühnenlicht, blauen LEDs oder Kleidung in stark gesättigten Farben.
3. Verringern Sie Belichtung oder Licht, bis an der Kante Zeichnung erscheint. Die Waveform allein kann noch unbedenklich aussehen.
4. In Log und HDR PQ gilt die Einschränkung der Parade aus [Kapitel 4](#4-rgb-parade-und-ypbpr).

### 13.8 Bildausschnitt für mehrere Formate zugleich

Für einen Master in 16:9, der auch in 4:5 und 9:16 ausgeliefert wird:

1. Seite `Markers`, `User Markers` (eigene Markierungen): Öffnen Sie `User Marker 1` und stellen Sie eine Farbe (`Color`) ein.
2. `Size` (Größe): Stellen Sie `Size Method` auf `Ref. Area & Ratio`. Lassen Sie `Reference Area` auf `Whole Picture` (ganzes Bild) und stellen Sie `Aspect Ratio` auf `9:16`.
3. Machen Sie dasselbe mit `User Marker 2` in einer anderen Farbe, mit `4:5`.
4. Lassen Sie `Position`, wie sie ist: Beide Rahmen stehen in der Mitte.
5. Halten Sie Gesichter und Titel im schmalen Rahmen. Der Teil zwischen den beiden Rahmen fehlt nur in 9:16.

Für ein einzelnes Format lässt sich der Ausschnitt mit `Aspect Marker` auf `Mask 50%` oder `Mask 75%` schneller beurteilen.

### 13.9 Gesättigtes Licht für eine Auslieferung in Rec. 709

1. Stellen Sie Canon Log 3 oder Canon Log ein, wählen Sie den Ausschnitt mit dem Licht oder der LED-Wand und messen Sie mit dem [CIE-Diagramm](#7-cie-diagramm).
2. Punkte außerhalb des Dreiecks von BT.709 werden abgeschnitten oder müssen im Grading komprimiert werden.
3. Ist das nicht gewünscht, machen Sie das Licht weniger gesättigt oder mischen Sie Weiß dazu. Drücken Sie `Measure again` und vergleichen Sie.
4. Prüfen Sie das Clipping getrennt mit der [RGB-Parade](#137-clipping-in-einem-kanal): Das CIE-Diagramm sagt nichts über die Helligkeit.

<!-- en: d92c495f -->

## 14. Menüseiten

Tasten, Wahlräder und Touchscreen bedienen Sie wie in Canons Menü. SET öffnet die Liste einer Zeile, das Wahlrad wählt, SET übernimmt den Wert, MENU lässt ihn unverändert. Das Hauptwahlrad oder ein Antippen wechselt zwischen `Assistance Functions` und `Extended Settings` (erweiterte Einstellungen). Eine graue Zeile hat im Moment keine Wirkung; SET zeigt den Grund.

![Eine geöffnete Liste von Werten](images/menu-list.png)

**Abbildung 27.** Die geöffnete Liste der Zeile `Type`.[^drawings]

### 14.1 Assistance Functions

![Seite Assistance Functions](images/menu-assistance-functions.png)

**Abbildung 28.** Seite `Assistance Functions`.[^drawings]

| Zeile | Werte | Wirkung |
| --- | --- | --- |
| `WFM: LCD` | On, Off | Diagramm auf dem Bildschirm (On: ein, Off: aus) |
| `WFM: VF` | On, Off | Diagramm im Sucher |
| `WFM Opacity Level` | Standard (60%), 100%, 80%, 60%, 40%, 20% | [Deckkraft](#112-deckkraft) |
| `WFM Function` | Waveform Monitor, Vectorscope, Histogram, CIE Diagram | Welches Diagramm |
| `Waveform Settings` | | Öffnet 14.2 |
| `Vectorscope Settings` | | Öffnet 14.3 (Einstellungen des Vektorskops) |

### 14.2 Waveform Settings

![Seite Waveform Settings](images/menu-waveform-settings.png)

**Abbildung 29.** Seite `Waveform Settings`.[^drawings]

| Zeile | Werte | Wirkung |
| --- | --- | --- |
| `Size: LCD/VF` | Normal, 2x, Fullscreen | [Größe](#111-größe-und-position) für Bildschirm und Sucher |
| `Position` | Right, Left | Grau bei Fullscreen |
| `Type` | Line, Line+Spot, Select Line, RGB, YPbPr | Waveform, Waveform mit [Spot](#9-spot), von [einer Zeile](#35-select-line), [Parade](#4-rgb-parade-und-ypbpr) |
| `Gain` | 1x, 2x, 4x | [Gezeigter Bereich](#113-gain-und-y-position-der-waveform) |
| `Vertical Scale for HDR` | IRE, PQ/HLG | Skala eines Bildes in HDR PQ in Prozent oder in [Nits](#36-skala-in-nits-für-hdr-pq) |
| `Y Position` | 0%, 15%, 30%, 45%, 50%, 60%, 75% | Unterster gezeigter Pegel. Grau bei 1x |
| `Select Line` | | Öffnet [14.11](#1411-zahlen). Zeigt die Nummer der Zeile. Grau bei den anderen Typen |
| `Scale` | On, Off | Linien und Zahlen |

Auf das Histogramm wirken nur Größe, Position und Skala dieser Seite.

### 14.3 Vectorscope Settings

![Seite Vectorscope Settings](images/menu-vectorscope-settings.png)

**Abbildung 30.** Seite `Vectorscope Settings`.[^drawings]

| Zeile | Werte | Wirkung |
| --- | --- | --- |
| `Size: LCD/VF` | Normal, 2x, Fullscreen | [Größe](#111-größe-und-position) für Bildschirm und Sucher. Grau bei Gain 4x |
| `Position` | Right, Left | Grau bei Fullscreen |
| `Type` | Normal, Spot | Ohne oder mit [Spot](#9-spot) |
| `Gain` | 1x, 2x, 4x | [Vergrößert die Mitte](#114-gain-des-vektorskops). 4x nur bei Size Normal |
| `Scale` | On, Off | Kreis, Kreuz, Kästchen und Hauttonlinie |

### 14.4 Extended Settings

![Seite Extended Settings](images/menu-extended-settings.png)

**Abbildung 31.** Seite `Extended Settings`.[^drawings]

| Zeile | Werte | Wirkung |
| --- | --- | --- |
| `Waveform Lines` | Off, Zebra | [Zebrapegel](#37-zebrapegel-in-der-waveform) in der Waveform. Grau bei jedem anderen Diagramm |
| `Trace and Lines` | | Öffnet 14.5 (Signalspur und Linien) |
| `Canon Histogram` | Hide with Scope, Show | Blendet Canons Histogramm aus, solange ein Diagramm zu sehen ist, oder überlässt es Canons eigener Einstellung |
| `False Color` | | Öffnet 14.7 (Falschfarben) |
| `Markers` | | Öffnet 14.8 (Markierungen) |
| `Button and Touch` | | Öffnet 14.6 (Taste und Touch-Bedienung) |
| `Menu Color` | Cine Orange, Red, Magenta, Blue, Purple, Yellow, Green | Farbe dieser Menüseiten. Sichtbar, sobald Sie die Registerkarte wechseln oder das Menü neu öffnen |
| `Reset Position` | | Position zurücksetzen. Nur vorhanden, wenn ein Diagramm mit dem Finger verschoben wurde: setzt alle Diagramme auf die eingestellte Seite zurück |

### 14.5 Trace and Lines

![Seite Trace and Lines](images/menu-trace-and-lines.png)

**Abbildung 32.** Seite `Trace and Lines`.[^drawings]

| Zeile | Werte | Wirkung |
| --- | --- | --- |
| `Attack` | Normal, High, Max | [Schwache Teile der Signalspur](#115-attack-und-persistence) |
| `Persistence` | Off, Short, Long | Verblassen früherer Spuren |

### 14.6 Button and Touch

![Seite Button and Touch](images/menu-button-and-touch.png)

**Abbildung 33.** Seite `Button and Touch`.[^drawings]

| Zeile | Werte | Wirkung |
| --- | --- | --- |
| `Quick Row Button` | DOF button, SET button, Magnify button | Die [Taste](#155-sucher), die beim Halten die Schnellleiste öffnet |
| `Viewfinder Hint` | On, Off | Ein kurzer Hinweis im Sucher, der diese Taste nennt |
| `Tap on Scope` | Off, 2x, 2x and Fullscreen | [Größen](#154-auf-ein-diagramm-tippen), die ein Tippen auf das Diagramm durchläuft |

### 14.7 False Color

![Seite False Color](images/menu-false-color.png)

**Abbildung 34.** Seite `False Color`.[^drawings]

| Zeile | Werte | Wirkung |
| --- | --- | --- |
| `Show on` | Off, LCD, VF, LCD+VF | Wo [Falschfarben](#8-falschfarben) zu sehen sind: LCD ist der Bildschirm, VF der Sucher. Canons Zebra muss eingeschaltet sein. Bei Off sind die Zeilen darunter grau |
| `Levels` | Auto, Standard, Canon Log 3, HDR PQ | Pegel des angezeigten Bildes oder immer dieselben |
| `Color Key` | On, Off | Legende der Farben |

### 14.8 Markers

![Menüseite Markers](images/menu-markers.png)

**Abbildung 35.** Seite `Markers`.[^drawings]

| Zeile | Werte | Wirkung |
| --- | --- | --- |
| `Show on` | Off, LCD, VF, LCD+VF | Wo [Markierungen](#10-markierungen) zu sehen sind |
| `Center Marker` | | Zeigt die Farbe. Öffnet die Seite mit `Color` und `Type` |
| `Horizontal Marker` | Off, Yellow, Blue, Green, Red, Black, Gray, White | Waagerechte Linie durch die Mitte |
| `Vertical Marker` | Off, Yellow, Blue, Green, Red, Black, Gray, White | Senkrechte Linie durch die Mitte |
| `Grid Marker` | Off, Yellow, Blue, Green, Red, Black, Gray, White | Drittelraster |
| `Frames and Masks` | | Öffnet 14.9 |
| `User Markers` | | Öffnet 14.10 |

![Seite Center Marker](images/menu-center-marker.png)

**Abbildung 36.** Seite `Center Marker`.[^drawings]

| Zeile | Werte | Wirkung |
| --- | --- | --- |
| `Color` | Off, Yellow, Blue, Green, Red, Black, Gray, White | Farbe der Markierung |
| `Type` | Cross 1, Cross 2, Dot 1, Dot 2 | [Form](#101-linien-für-die-bildgestaltung): Kreuze und Punkte. Grau, solange die Farbe auf Off steht |

### 14.9 Frames and Masks

![Seite Frames and Masks](images/menu-frames-and-masks.png)

**Abbildung 37.** Seite `Frames and Masks`.[^drawings]

| Zeile | Werte | Wirkung |
| --- | --- | --- |
| `Aspect Marker` | Off, Yellow, Blue, Green, Red, Black, Gray, White, Mask 100%, Mask 75%, Mask 50%, Mask 25% | Linien oder Maske für [ein anderes Format](#102-seitenverhältnisse-und-masken) |
| `Marker Aspect Ratio` | 4:3, 13:9, 14:9, 16:9, 1.375:1, 1.66:1, 1.75:1, 1.85:1, 1.90:1, 2.35:1, 2.39:1, 9:16, 4:5, 2:1, 1:1, Custom | Seitenverhältnis dieses Formats |
| `Custom Ratio W` | eine Zahl | Breite des eigenen Verhältnisses. Grau, solange nicht Custom gewählt ist |
| `Custom Ratio H` | eine Zahl | Seine Höhe |
| `Safe Area Marker` | Off, Yellow, Blue, Green, Red, Black, Gray, White, Mask 100%, Mask 75%, Mask 50%, Mask 25% | Rahmen oder Maske für den [sicheren Bereich](#103-sicherer-bereich) |
| `Safe Area Basis` | Whole Picture, Aspect Marker | Wovon der sichere Bereich ein Teil ist: ganzes Bild oder gewähltes Format |
| `Marker Safe Area %` | 80% of Side, 88% of Side, 90% of Side, 93% of Side, 95% of Side, 80% of Area, 90% of Area, 92.5% of Area, 95% of Area | Wie groß er ist |

![Seite mit den Werten von Marker Aspect Ratio](images/menu-more-values.png)

**Abbildung 38.** Eine lange Liste hat eine eigene Seite, hier für `Marker Aspect Ratio`.[^drawings]

Eine Liste mit mehr als acht Werten öffnet sich als Seite mit sechs davon. `Selected` (ausgewählt) kennzeichnet den aktuellen Wert, `More values` (weitere Werte) zeigt die nächsten. SET übernimmt einen Wert, MENU lässt ihn unverändert.

### 14.10 User Markers

![Seite User Markers](images/menu-user-markers.png)

**Abbildung 39.** Seite `User Markers`.[^drawings]

Die Seite `User Markers` führt die drei Rahmen mit ihren Farben auf. Jeder öffnet eine eigene Seite.

| Zeile | Werte | Wirkung |
| --- | --- | --- |
| `User Marker 1` | | Öffnet seine Seite |
| `User Marker 2` | | Dasselbe für den zweiten Rahmen |
| `User Marker 3` | | Dasselbe für den dritten Rahmen |

![Seite einer eigenen Markierung](images/menu-user-marker-1.png)

**Abbildung 40.** Seite `User Marker 1`.[^drawings]

| Zeile | Werte | Wirkung |
| --- | --- | --- |
| `Color` | Off, Yellow, Blue, Green, Red, Black, Gray, White | Farbe des Rahmens |
| `Size` | | Öffnet die Seite `Marker Size` (Größe) |
| `Position` | | Öffnet die Seite `Marker Position` |
| `Reference Area` | Whole Picture, User Marker 1, User Marker 2 | Bezugsfläche für die beiden Größenmethoden mit Ref. Area. Wählbar ist nur eine Markierung mit kleinerer Nummer; sie darf auf Off stehen |
| `Aspect Ratio` | 4:3, 13:9, 14:9, 16:9, 1.375:1, 1.66:1, 1.75:1, 1.85:1, 1.90:1, 2.35:1, 2.39:1, 9:16, 4:5, 2:1, 1:1, Custom | Seitenverhältnis für Ref. Area & Ratio |
| `Custom Ratio W` | eine Zahl | Breite des eigenen Verhältnisses |
| `Custom Ratio H` | eine Zahl | Seine Höhe |

![Seite Marker Size](images/menu-marker-size.png)

**Abbildung 41.** Seite `Marker Size`.[^drawings]

| Zeile | Werte | Wirkung |
| --- | --- | --- |
| `Size Method` | Pixel, Ref. Area & Ratio, Ref. Area & Magn. | Punkte, größter Teil der Bezugsfläche mit dem Seitenverhältnis oder Prozent der Bezugsfläche |
| `Width` | eine Zahl | Breite, für Pixel |
| `Height` | eine Zahl | Höhe, für Pixel |
| `Magnification (%)` | eine Zahl | Vergrößerung, für Ref. Area & Magn. |

![Seite Marker Position](images/menu-marker-position.png)

**Abbildung 42.** Seite `Marker Position`.[^drawings]

| Zeile | Werte | Wirkung |
| --- | --- | --- |
| `Position Method` | Center Coordinates, Upper-left Coordinates, Center on Marker 1, Center on Marker 2 | Von der Bildmitte aus, von der linken oberen Ecke aus oder mittig auf einer Markierung mit kleinerer Nummer |
| `Horizontal` | eine Zahl | Nach rechts |
| `Vertical` | eine Zahl | Von der Mitte aus nach oben, von der Ecke aus nach unten |

### 14.11 Zahlen

![Seite Select Line mit vier Ziffern](images/number-page.png)

**Abbildung 43.** Seite `Select Line`. Der Rahmen markiert die Ziffer, die geändert wird.[^drawings]

Die Zeile von `Select Line` und die Zahlen der Markierungen werden auf derselben Art von Seite eingegeben. `Available Range` (verfügbarer Bereich) nennt die möglichen Werte.

| Zahl | Bereich |
| --- | --- |
| `Select Line` | [Alle Zeilen](#35-select-line) der aktuellen Movie-Aufnahmegröße |
| `Custom Ratio W`, `Custom Ratio H` | 0,01 bis 9,99 |
| `Width`, `Height` | 2 bis 2048 und 2 bis 1080, gerade Zahlen |
| `Magnification (%)` | 50 bis 150 |
| `Horizontal`, `Vertical` von der Mitte aus | -1024 bis 1024 und -540 bis 540 |
| `Horizontal`, `Vertical` von der Ecke aus | 0 bis 2048 und 0 bis 1080 |

| Bedienung | Wirkung |
| --- | --- |
| Auf, ab, Wahlräder | Ändern die Ziffer im Rahmen. Unter 0 bekommt die Zahl ein Minuszeichen |
| Links, rechts | Verschieben den Rahmen |
| SET | Geht zur nächsten Ziffer oder drückt `OK` oder `Cancel` (Abbrechen) |
| Touchscreen | Wählt eine Ziffer, drückt die Pfeile und Schaltflächen |

Nur `OK` übernimmt die Zahl.

<!-- en: c64cf8d8 -->

## 15. Schnellleiste

Eine Reihe von Tasten über dem Livebild, im Standby und während der Aufnahme. Jede Taste ändert dieselbe Einstellung wie das Menü. Das Image benötigt die Option [quick row (Englisch)](../../../../docs/usage.md#quick-row---quick-row).

### 15.1 Bildschirm

![Die geöffnete Schnellleiste auf dem Bildschirm](images/quick-row.jpg)

**Abbildung 44.** Die geöffnete Schnellleiste auf dem Bildschirm.[^scenes]

Tippen Sie auf die Taste mit dem Histogramm unter dem Bild, um die Leiste zu öffnen, und auf das X, um sie zu schließen. Farbige Tasten sind eingeschaltet.

| Taste | Wirkung |
| --- | --- |
| `WFM Off` | Schaltet das Diagramm dort aus, wo Sie die Leiste bedienen, auf dem Bildschirm oder im Sucher; die Auswahl bleibt erhalten |
| `Waveform`, `Vectorscope` | Schaltet das Diagramm ein. Ist es bereits eingeschaltet, öffnet ein Druck die Auswahl von Typ und Verstärkung |
| `Histogram` | Zeigt das [Histogramm](#6-histogramm) |
| `CIE` | Zeigt das [CIE-Diagramm](#7-cie-diagramm). Danach zeigt die Taste `Measuring` und, sobald das Diagramm da ist, `Measure again`: Jeder Druck misst neu |
| `Marks` | [Markierungen](#10-markierungen) ein oder aus, dort, wo Sie die Leiste bedienen |
| `Place Locked`, `Place Free` | Position gesperrt oder frei. Frei: Sie verschieben das Diagramm mit dem Finger |
| `< Left`, `Right >` | Stellt das Diagramm auf die andere Seite |
| `Size` | Nächste Größe: `Normal`, `2x`, `Fullscreen`. Fehlt beim Vektorskop mit `Gain` `4x` |
| `Gain` | Neben den Typen von Waveform und Vektorskop. Nächste Verstärkung: `1x`, `2x`, `4x`. Bei einem größeren Vektorskop nur `1x` und `2x` |
| `Menu` | Öffnet die Menüseite, während der Aufnahme das [Bedienfeld](#156-bedienfeld-während-der-aufnahme) |

![Typen und Verstärkung von Waveform und Vektorskop](images/quick-row-types.jpg)

**Abbildung 45.** Die zweite Reihe: **A** der Waveform, **B** des Vektorskops.[^scenes]

Die Waveform hat `Line`, `Line +Spot`, `Select Line`, `RGB`, `YPbPr`. Ist `Select Line` bereits eingeschaltet, öffnet ein Druck darauf die [Tastenreihe zur Zeilenwahl](#152-tastenreihe-für-select-line). Das Vektorskop hat `Normal`, `Spot` und `Lines` für seine Skala. `Back` (zurück) führt zur ersten Reihe.

### 15.2 Tastenreihe für Select Line

![Die Tastenreihe zur Zeilenwahl, die orangefarbene Linie durch die Stirn und die Waveform dieser Zeile](images/quick-row-line.jpg)

**Abbildung 46.** Die Tastenreihe zur Zeilenwahl, hier bei Zeile 374. Die orangefarbene Linie markiert diese Zeile im Bild. `Attack` steht auf `Max`.[^scenes]

Drücken Sie `Select Line` in der Tastenreihe der Waveform. War dieser Typ noch nicht eingeschaltet, schaltet ihn der erste Druck ein, und der zweite öffnet die Tastenreihe zur Zeilenwahl.

| Taste | Wirkung |
| --- | --- |
| `Back` | Zurück zu den Typen der Waveform |
| `Up 10`, `Up 1` | Verschiebt die Linie um 10 bzw. 1 Zeile nach oben. Die Nummer wird kleiner, denn gezählt wird von oben |
| `Line` | Zeigt die Nummer der Zeile. Ein Druck setzt die Linie in die Bildmitte |
| `Down 1`, `Down 10` | Verschiebt die Linie um 1 bzw. 10 Zeilen nach unten |

- **Halten:** Halten Sie eine der Tasten `Up` oder `Down` gedrückt, auf dem Bildschirm mit dem Finger, im Sucher mit SET. Nach einer halben Sekunde läuft die Linie weiter, höchstens zehn Schritte pro Sekunde. Ein Druck auf den Multi-Controller verschiebt sie nur um einen Schritt.
- **Linie und Signalspur:** Die orangefarbene Linie folgt bei jedem Schritt, das Diagramm einen Moment später.
- **4K und 8K:** Hier lassen sich nur gerade Nummern wählen, deshalb verschieben `Up 1` und `Down 1` die Linie um zwei Zeilen.
- **Sucher:** Solange Sie SET gedrückt halten, ändert sich die Nummer auf der Taste nicht. Beim Loslassen wird sie aktualisiert.
- **Menü:** Die Tasten ändern dieselbe Nummer wie die [Seite `Select Line`](#1411-zahlen). Sie bleibt nach dem Ausschalten erhalten.

### 15.3 Ein Diagramm verschieben

Auf dem Bildschirm lässt sich ein Diagramm mit dem Finger an jede Stelle des Bildes ziehen, in Bereitschaft und während der Aufnahme. Eine Taste der Schnellleiste gibt es frei, damit eine versehentliche Berührung nichts verschiebt:

| Taste | Ein Finger auf dem Diagramm |
| --- | --- |
| `Place Locked` (Position gesperrt) | Verschiebt es nicht. Beim Öffnen der Leiste ist es immer gesperrt |
| `Place Free` (Position frei), farbig | Zieht es mit |

![Eine Waveform über einem Gesicht, und dieselbe Waveform, nachdem ein Finger sie auf das Shirt gezogen hat](images/quick-move.jpg)

**Abbildung 47.** **A** Die Waveform verdeckt ein Gesicht; die Leiste ist offen und zeigt `Place Free`. **B** Die Waveform wurde auf das Shirt gezogen, die Leiste ist geschlossen. Rahmen und Linie zeigen die alte Position und den Weg des Fingers; auf dem Bildschirm der Kamera sind sie nicht zu sehen.[^scenes]

1. Öffnen Sie die Leiste und tippen Sie auf `Place Locked`. Die Taste wechselt zu `Place Free`.
2. Legen Sie einen Finger auf das Diagramm und ziehen Sie es. Es bleibt innerhalb des Bildes.
3. Schließen Sie die Leiste. Das Diagramm ist wieder gesperrt, und seine Position bleibt nach dem Ausschalten erhalten.

**Beispiele**

- **Interview:** Ziehen Sie die Waveform vom Gesicht auf die Kleidung oder den Hintergrund, damit Augen und Schärfe sichtbar bleiben.
- **Bauchbinde oder Logo:** Halten Sie den Bereich der Grafik frei und legen Sie das Diagramm in eine Ecke auf der anderen Seite.
- **Zwei Diagramme im Wechsel:** Waveform, Parade und Histogramm teilen sich eine Position, Vektorskop und CIE-Diagramm eine andere. Legen Sie die Waveform nach unten und das Vektorskop nach oben: Beim Wechsel steht jedes wieder an seinem Platz.
- **Zurück an die Seite:** Tippen Sie auf `< Left` oder `Right >`. `Reset Position` auf der Seite `Extended Settings` erledigt das für alle Diagramme auf einmal.

`Fullscreen` lässt sich nicht verschieben, deshalb fehlen dort die Tasten für Position und Seite. Im Sucher steht ein Diagramm in einer anderen Größe immer rechts oder links.

### 15.4 Auf ein Diagramm tippen

Ein Tippen auf das Diagramm kann seine Größe ändern, ohne dass Sie die Leiste öffnen, auch während der Aufnahme. Welche Größen es durchläuft, wählen Sie in `Tap on Scope` auf der Seite [`Button and Touch`](#146-button-and-touch):

| Wert | Ein Tippen wechselt |
| --- | --- |
| `Off` | Nichts. Das ist der Anfangswert |
| `2x` | Von `Normal` zu `2x` und zurück |
| `2x and Fullscreen` | Von `Normal` zu `2x`, zu `Fullscreen` und zurück zu `Normal` |

- Auch ein im Menü gewähltes `Fullscreen` endet mit einem Tippen.
- Das Vektorskop mit `Gain` `4x` hat nur eine Größe, ein Tippen ändert also nichts. Auch das CIE-Diagramm behält seine Größe; verwenden Sie `Size` in der Schnellleiste.
- Solange `Tap on Scope` eingeschaltet ist, funktioniert Canons Touch-Fokus auf der Fläche des Diagramms nicht. Canons eigene Schaltflächen auf dem Bildschirm funktionieren wie zuvor.
- Bei `Place Free` zieht ein Finger, der sich bewegt, das Diagramm; einer, der sich nicht bewegt, zählt als Tippen.

### 15.5 Sucher

![Die Schnellleiste im Sucher](images/quick-row-finder.jpg)

**Abbildung 48.** Die Schnellleiste im Sucher. `< Left` ist angewählt; Waveform und Hilfslinien sind eingeschaltet.[^scenes]

| Bedienung | Wirkung |
| --- | --- |
| Gewählte Taste, eine Sekunde gehalten | Öffnet und schließt die Leiste |
| Wahlrad oder Multi-Controller zur Seite | Geht von Taste zu Taste |
| SET oder ein Druck auf den Multi-Controller | Drückt die Taste |

Die farbige Taste ist die angewählte. Ein gelber Balken markiert, was eingeschaltet ist. Die Leiste schließt sich nach 8 Sekunden ohne Eingabe. Im Sucher hat nur die erste Reihe `Menu`. `Histogram` und `CIE` stehen in der Reihe des Vektorskops: Drücken Sie `Vectorscope`, und noch einmal, wenn sich dessen Reihe nicht geöffnet hat. `Select Line` öffnet auch hier die [Tastenreihe zur Zeilenwahl](#152-tastenreihe-für-select-line). Die gewählte Taste öffnet die Leiste auch auf dem Bildschirm.

**Taste wählen:** `Quick Row Button` auf der Seite [`Button and Touch`](#146-button-and-touch) hat `DOF button` (Schärfentiefe-Prüftaste, der Anfangswert), `SET button` (SET) und `Magnify button` (Vergrößerungstaste). Nehmen Sie die, die Sie mit dem Auge am Sucher gut erreichen. Ein kurzer Druck behält Canons Funktion, aber über dem Livebild eines Films wirken SET und die Vergrößerungstaste beim Loslassen, nicht mehr beim Drücken. Im Fotomodus und mit HDMI ändert sich nichts. In der [Tastenreihe zur Zeilenwahl](#152-tastenreihe-für-select-line) verschiebt ein gehaltenes SET die Linie; gehen Sie dort zuerst auf `Back`.

![Der Hinweis im Sucher](images/quick-hint.jpg)

**Abbildung 49.** Der Hinweis im Sucher, hier für die Schärfentiefe-Prüftaste.[^scenes]

**Hinweis:** Eine Sekunde nachdem Sie in den Sucher blicken, nennt eine Zeile drei Sekunden lang diese Taste. Sie erscheint bei den ersten fünf Blicken nach dem Einschalten der Kamera, nie während der Aufnahme. Haben Sie die Leiste im Sucher einmal geöffnet, bleibt der Hinweis aus. `Viewfinder Hint` schaltet ihn wieder ein.

### 15.6 Bedienfeld während der Aufnahme

![Das Bedienfeld über dem Livebild, mit einer Seite und mit einer geöffneten Liste](images/panel.jpg)

**Abbildung 50.** Das Bedienfeld auf dem Bildschirm: **A** die erste Seite, **B** die Liste von `WFM Function`.[^scenes]

Während eines Clips öffnet Canon kein Menü. Die Taste `Menu` zeigt dann die Seiten aus [Kapitel 14](#14-menüseiten) als Bedienfeld über dem Livebild, mit denselben Zeilen und Werten. In der Aufnahme ist es nie zu sehen.

| | Bildschirm | Sucher |
| --- | --- | --- |
| Zeile wählen | Antippen | Wahlrad oder Multi-Controller, dann SET oder ein Druck auf den Multi-Controller |
| Zeilen mit bis zu drei Werten | Jedes Antippen nimmt den nächsten Wert | Jeder Druck nimmt den nächsten Wert |
| Längere Listen | Öffnen sich. Die gelbe Marke steht beim aktuellen Wert | Ebenso |
| Vorige Seite | `Back` | `Back`, über der ersten Zeile |
| Weitere Zeilen | `Up`, `Dn` (auf, ab) | Über die letzte Zeile hinausgehen |
| Schließen | X | X auf der ersten Seite oder die Taste, die die Leiste öffnet |

- Das Bedienfeld öffnet sich auf der Seite ohne Diagramm, damit Sie die Wirkung einer Änderung sehen. Von einem größeren Diagramm verdeckt es einen Teil.
- Eine graue Zeile zeigt zwei Sekunden lang, warum sie keine Wirkung hat.
- `Select Line` schließt das Bedienfeld und öffnet die [Tastenreihe zur Zeilenwahl](#152-tastenreihe-für-select-line). Eigene Markierungen und eingegebene Zahlen lassen sich hier nicht ändern: Stellen Sie sie vor dem Clip im Menü ein.
- Das Bedienfeld schließt sich nach 8 Sekunden ohne Eingabe von selbst.
- Auf dem Bildschirm behalten die Kameratasten und Berührungen neben dem Bedienfeld Canons Funktion, außer auf einem Diagramm, das [auf Tippen reagiert](#154-auf-ein-diagramm-tippen).

<!-- en: 94f16c2e -->

## 16. Grenzen

### 16.1 Wann ein Werkzeug nicht verfügbar ist

| Situation | Verhalten |
| --- | --- |
| Fotomodus | Kein Diagramm und keine Falschfarben über dem Livebild. Markierungen und die [Diagramme bei der Wiedergabe](#12-diagramme-bei-der-wiedergabe) funktionieren. |
| 8K MP4, 4K mit 100p und 120p | Waveform, Parade und Vektorskop nur mit der [Option für diese Modi](#165-8k-mp4-und-4k-mit-100p-und-120p). Alle anderen Movie-Modi haben sie ohne diese Option, auch 8K RAW. Histogramm und CIE-Diagramm funktionierten in Tests an einer Kamera in 8K MP4 und in 4K mit 120p, in Bereitschaft und während der Aufnahme. 4K mit 100p wurde nicht getestet. |
| HLG | Kein CIE-Diagramm, keine Skala in Nits. |
| Externer Monitor an HDMI | Kein Diagramm. Keine Falschfarben auf dem externen Monitor. |
| Kamera warnt vor Überhitzung | Das Diagramm setzt aus, bis die Kamera abgekühlt ist. |
| Aufnahmepuffer zu mehr als drei Vierteln voll | Das Diagramm setzt bis zum Ende des Clips aus. |
| Vergrößerte Ansicht | Das Diagramm ist ausgeblendet. Markierungen sind im Fotomodus ausgeblendet, bei Movies bleiben sie. |
| Schnelleinstellung, Menüs | Diagramm und Falschfarben sind ausgeblendet. |
| Wiedergabe | Nur das [gewählte Diagramm](#12-diagramme-bei-der-wiedergabe), über einem Foto oder einem angehaltenen Clip. |
| Canons Seite Battery info. | Nicht verfügbar, solange die Menüseiten verwendet werden. |
| XPan-Beschnitt, eigene Töne | Nicht im selben Image möglich. |
| Firmware vor `1.8.1` | Keines dieser Werkzeuge. |
| Firmware ab `1.8.1`, aber nicht `2.2.1` | Alle Werkzeuge. Sie sind vorbereitet, liefen aber noch an keiner Kamera. |
| Sprache | Die Namen, die die Kamera anzeigt, sind in jeder Menüsprache englisch. |

### 16.2 Waveform: von der Hardware gemessen, nicht vom Prozessor

Über dem Livebild übernimmt die Waveform-Einheit der Kamera das Zählen. Die Alternative wäre, dass der Prozessor die Punkte einer verkleinerten Kopie des Livebilds zählt. Diese Werkzeuge tun das für die Waveform nicht; der Vergleich zeigt, was die Wahl bedeutet. Die Angaben gelten für eine EOS R5 mit Firmware `2.2.1` in allen Movie-Modi außer 8K MP4 und 4K mit 100p und 120p: Dort zählt die Hardware eine [kleine Kopie](#165-8k-mp4-und-4k-mit-100p-und-120p).

| | Waveform-Einheit (diese Werkzeuge) | Prozessor |
| --- | --- | --- |
| Quelle | Livebild, 2048 x 1080 oder 4096 x 2160 | Kopie mit 1024 x 576 |
| Messwerte in einem Diagramm | 2.211.840 bei 2048 x 1080 | 147.456 |
| Spalten | 512 | 512 |
| Feinster Schritt in der Höhe | 0,8 % bei `1x`, 0,4 % bei `2x`, 0,2 % bei `4x` | 0,4 % |
| Last | Der Prozessor zählt nicht. Er startet die Einheit, zeichnet die Linien und berechnet `Attack` und `Persistence` | Etwa 14 ms je Diagramm, ein Drittel eines Kerns bei 24 Diagrammen pro Sekunde |
| Akku und Wärme | | Wegen der Last ist ein höherer Verbrauch zu erwarten. Nicht gemessen |

Mit der 15-fachen Zahl an Messwerten erfasst die Einheit auch kleine Spitzlichter und feine Linien, die in der Kopie verloren gehen oder gemittelt werden. Bei `1x` hat das Diagramm des Prozessors die höhere vertikale Auflösung. Bei `2x` ist die Einheit gleich fein, bei `4x` doppelt so fein, über die Hälfte oder ein Viertel des Bereichs. Um einen Pegel möglichst fein abzulesen, verwenden Sie `Gain` `4x` mit `Y Position`.

### 16.3 Vektorskop: von der Hardware gemessen, nicht vom Prozessor

| | Waveform-Einheit (diese Werkzeuge) | Prozessor |
| --- | --- | --- |
| Quelle | Livebild, 2048 x 1080 oder 4096 x 2160 | Kopie mit 1024 x 576 |
| Farbwerte in einem Diagramm | 1.105.920 bei 2048 x 1080 | Höchstens 294.912 |
| Zellen | 256 x 256 | 256 x 256 |
| Last | Der Prozessor zählt nicht | Mehr Rechenarbeit je Wert als bei der Waveform. Die Zeit wurde für das Vektorskop nicht einzeln gemessen |
| Akku und Wärme | | Wegen der Last ist ein höherer Verbrauch zu erwarten. Nicht gemessen |

Beide lösen gleich fein auf: Aus demselben Bild ergaben beide dasselbe Diagramm, Zelle für Zelle, bei drei an einer Kamera verglichenen Livebildern. Die Einheit erfasst etwa viermal so viele Farbwerte, kleine farbige Flächen erscheinen also zuverlässiger. Bei beiden vergrößert `Gain`, ohne feiner zu messen, und die Kästchen für 75 % liegen bei `2x` und `4x` außerhalb des Diagramms.

### 16.4 Histogramm, CIE-Diagramm und Wiedergabe: vom Prozessor gezählt

| Diagramm | Was gezählt wird | Wie oft |
| --- | --- | --- |
| Histogramm des Livebilds | Nichts. Der Prozessor zeichnet die Werte, die Canon für sein eigenes Histogramm zählt | Etwa 12 Mal pro Sekunde |
| CIE-Diagramm des Livebilds | Eine Kopie des Livebilds, auf dem Bildschirm 1024 Punkte breit, im Sucher 1408 oder 1600 | Einmal für jede Messung |
| Alle Diagramme bei der Wiedergabe | Das Bild, wie es angezeigt wird | Einmal für jedes Bild |

Der Prozessor arbeitet in kurzen Abschnitten von etwa 8 ms, während der Aufnahme 4 ms, damit die Tasten schnell reagieren und das Livebild flüssig bleibt. Er zählt höchstens 300 Zeilen, über das Bild verteilt. Die Waveform-Einheit ruht währenddessen. Bei der Wiedergabe haben die Diagramme dieselben Schritte in der Höhe wie über dem Livebild, aber es werden weniger Punkte gezählt; feine Linien und sehr kleine Spitzlichter sind daher weniger sicher zu erkennen. An einer Kamera brauchte ein Histogramm etwa 3 ms Prozessorzeit, eine CIE-Messung insgesamt etwa 0,2 Sekunden.

### 16.5 8K MP4 und 4K mit 100p und 120p

In diesen Modi läuft das Livebild nicht durch die Waveform-Einheit. Mit der [Option](#23-optionen-beim-erstellen-des-images) `--scopes-fast-modes` zählt die Kamera stattdessen eine kleine Kopie davon. Waveform, RGB-Parade, Vektorskop, Spot und `Select Line` funktionieren dann auch hier, in Bereitschaft und während der Aufnahme. Waveform, Parade und Vektorskop waren an einer Kamera in 8K MP4 und in 4K mit 120p zu sehen. Spot und `Select Line` in diesen Modi sowie 4K mit 100p wurden nur am PC getestet.

| | 8K MP4, 4K mit 100p und 120p | Alle anderen Movie-Modi |
| --- | --- | --- |
| Option beim Erstellen | `--scopes-fast-modes` | `--scopes` |
| Firmware | `1.8.1` oder neuer | `1.8.1` oder neuer |
| Quelle | Kopie mit 640 x 360 Punkten, bei 17:9 640 x 338, 8 Bit | Livebild, 2048 x 1080 oder 4096 x 2160, 10 Bit |
| Spalten der Waveform | 256, bei `Select Line` 512 | 512 |
| Neue Diagramme | Etwa 12 pro Sekunde | Bis zu etwa 25 pro Sekunde |

Neu einzustellen gibt es nichts. Größe, Position, Gain, Deckkraft, Skala und Schnellleiste funktionieren wie in den anderen Modi. In der Praxis ist Folgendes anders:

- **Bewegung:** Die Signalspur bewegt sich in kleinen Schritten und ist etwas gröber.
- **Kleine Spitzlichter:** Eine dünne helle Kante oder ein kleines Licht kann im Diagramm fehlen. Die Aufnahme ist davon nicht betroffen. Prüfen Sie solche Stellen zusätzlich mit Canons Zebra.
- **`Gain`:** `4x` zeigt die Signalspur doppelt so hoch wie `2x`, macht aber kaum feinere Pegel sichtbar, weil die Kopie nur 8 Bit hat.
- **`Select Line`:** Das Diagramm zeigt die Zeile der Kopie, die Ihrer am nächsten liegt. Benachbarte Nummern können dieselbe Spur ergeben.
- **`Persistence`:** Frühere Spuren bleiben länger sichtbar, mit `Long` bis zu etwa 2,5 Sekunden.
- **Pausen:** Livebild und Aufnahme haben Vorrang. Benötigt die Kamera eine der Einheiten selbst, zum Beispiel am Anfang eines Clips, steht das Diagramm eine Sekunde lang still und verschwindet dann. Es kommt von selbst zurück, meist innerhalb von etwa drei Sekunden, nachdem die Einheit wieder frei ist.
- **Weniger Spalten:** Dauert das Zählen zu lange, hat die Waveform nur 160 Spalten, bis das Livebild neu beginnt, zum Beispiel nach einem Aufruf des Menüs.

<!-- en: dd1387d7 -->

## 17. Fehlersuche

### 17.1 Kein Diagramm

Prüfen Sie in dieser Reihenfolge:

1. Die Kamera ist im Movie-Modus. Im Fotomodus gibt es Diagramme nur bei der Wiedergabe.
2. `WFM: LCD` ist eingeschaltet, wenn Sie den Bildschirm verwenden, `WFM: VF`, wenn Sie den Sucher verwenden.
3. Auf dem Bildschirm der Kamera: Mit der INFO-Taste ist eine Seite mit Anzeigen gewählt.
4. An der HDMI-Buchse steckt kein Kabel.
5. In 8K MP4 und in 4K mit 100p und 120p: Das Image enthält die [Option für diese Modi](#165-8k-mp4-und-4k-mit-100p-und-120p). Für das CIE-Diagramm darf HLG nicht eingestellt sein.
6. Das Bild ist nicht vergrößert, und die Schnelleinstellung ist geschlossen.
7. Es wird keine Überhitzungswarnung angezeigt.
8. Bei der [Wiedergabe](#12-diagramme-bei-der-wiedergabe): Der Clip ist angehalten, das Bild ist nicht vergrößert, und mit der INFO-Taste ist nicht die Seite mit dem Histogramm gewählt.
9. Nach einem Fehler versucht die Kamera von selbst, das Diagramm erneut zu starten, nach 2 Sekunden, dann nach 5, dann alle 10. Bei Histogramm und CIE-Diagramm versucht sie es alle 5 Sekunden.
10. In 8K MP4 und in 4K mit 100p und 120p: Fehlt das Diagramm nach etwa zehn Sekunden immer noch, beenden Sie die Aufnahme und schalten Sie die Kamera aus und wieder ein. Der [mögliche Grund](#175-graue-zeilen-und-fehlende-einträge).

### 17.2 Das Diagramm verschwindet während der Aufnahme

Der Aufnahmepuffer war zu mehr als drei Vierteln voll, oder die Kamera hat vor Überhitzung gewarnt. Die Aufnahme läuft weiter. War der Puffer der Grund, kommt das Diagramm nach dem Clip zurück. In 8K MP4 und in 4K mit 100p und 120p kann es außerdem für einige Sekunden [aussetzen](#165-8k-mp4-und-4k-mit-100p-und-120p), zum Beispiel am Anfang eines Clips. Es kommt dann noch während der Aufnahme zurück.

### 17.3 Unerwartete Messwerte

| Beobachtung | Ursache |
| --- | --- |
| Die Skala reicht nicht von 0 bis 100 | `Gain` steht auf `2x` oder `4x` |
| Schwarz liegt nicht bei 0 % | Canon Log und Canon Log 3 heben es auf etwa 7 % an |
| Weiß erreicht nicht 100 % | Canon Log 3 kann je nach ISO-Empfindlichkeit darunter clippen, HDR PQ in der Regel ebenfalls, siehe [3.2](#32-skala-und-referenzpegel) |
| Die Signalspur ist schlecht zu sehen | Erhöhen Sie die Deckkraft oder stellen Sie `Attack` auf `High` |
| Die Signalspur von `Select Line` ist schwach | Eine Zeile hat wenige Punkte. Stellen Sie `Attack` auf `High` oder `Max` |
| Keine Kästchen im Vektorskop | `Gain` steht auf `2x` oder `4x`, oder `Scale` ist aus |
| Die Zahlen gehen bis 10000 | `Vertical Scale for HDR` steht auf `PQ/HLG`: Die Skala ist in [Nits](#36-skala-in-nits-für-hdr-pq) |
| Durchgezogene Linien mit `Z1` oder `Z2` | `Waveform Lines` steht auf `Zebra` |
| Das Histogramm ist oben abgeschnitten | Eine große gleichmäßige Fläche. Eine Säule ist bei etwa 3 % aller Punkte voll |
| Das CIE-Diagramm folgt dem Bild nicht | Es wird [einmal gemessen](#7-cie-diagramm). Drücken Sie `Measure again` in der Schnellleiste |
| `Spot` oder `Select Line` zeigt das ganze Bild | Bei der Wiedergabe messen beide das ganze Bild |

### 17.4 Keine Falschfarben oder Farben beim falschen Pegel

- **Keine Farben:** Zebra ist in Canons Zebra-Einstellungen ausgeschaltet, die Kamera ist nicht im Movie-Modus, oder `Show on` auf der Seite [`False Color`](#147-false-color) schließt den Bildschirm oder den Sucher aus, den Sie verwenden.
- **Falscher Pegel:** `Levels` steht nicht auf `Auto` und passt nicht zum Bild.

### 17.5 Graue Zeilen und fehlende Einträge

- SET auf einer grauen Zeile zeigt den Grund. Die Zeile `Select Line` ist nur verfügbar, wenn bei `Type` der Typ `Select Line` gewählt ist. `Y Position` benötigt `Gain` `2x` oder `4x`. Die Größe des Vektorskops lässt sich nur bei `Gain` `1x` oder `2x` ändern. `Position` hat bei `Fullscreen` keine Wirkung. `Gain`, `Attack` und `Persistence` wirken nicht auf Histogramm und CIE-Diagramm. Die Zahlen einer eigenen Markierung hängen von ihrer `Size Method` und `Position Method` ab.
- In [8K MP4 und in 4K mit 100p und 120p](#165-8k-mp4-und-4k-mit-100p-und-120p) können die Zeilen `WFM: LCD` und `WFM: VF` grau sein und `Switch the camera off and on to use this function.` melden (Kamera aus- und wieder einschalten, um diese Funktion zu nutzen). Das kann vorkommen, wenn Waveform, Parade oder Vektorskop gewählt ist: Eine Einheit der Kamera hat dann drei Sekunden lang nicht geantwortet. Schalten Sie die Kamera aus und wieder ein. Bis dahin funktionieren die Diagramme in allen anderen Movie-Modi weiter. In einem Image mit den Diagrammen bei der Wiedergabe sind die Zeilen nicht grau und melden nichts; es fehlt nur das Diagramm. Bisher kam das nur in Tests am PC vor.
- Zeilen und Tasten eines Werkzeugs, das [nicht im Image](#23-optionen-beim-erstellen-des-images) ist, fehlen.
- Der Eintrag `Assistance Functions` erscheint einige Sekunden nach dem Start. Heißt der Eintrag weiterhin Battery info., hat das Image keine Menüseiten oder wurde nicht gestartet.

### 17.6 Einstellungen wurden nicht gespeichert

Einstellungen werden auf die SD-Karte geschrieben, wenn sich die Menüseite oder die Schnellleiste schließt, oder zwei Sekunden nach der letzten Änderung, solange sie offen bleibt, nie während einer Aufnahme. Was Sie während eines Clips ändern, wird danach geschrieben. Wird vorher ausgeschaltet, geht die Änderung verloren. Lässt sich die Karte nicht beschreiben, versucht es die Kamera später erneut; prüfen Sie, ob sie voll oder gesperrt ist. Eine andere Karte hat ihre eigenen Einstellungen.

### 17.7 SET oder die Vergrößerungstaste reagiert später

Diese Taste ist in `Quick Row Button` gewählt. Über dem Livebild eines Films wirkt ihr kurzer Druck beim Loslassen, denn die Kamera wartet ab, ob Sie sie [halten](#155-sucher). Wählen Sie `DOF button`, damit beide wie zuvor reagieren.

[^scenes]: Szene: KI-generiert, CC0 1.0. Diagramme und Zeichnung: GPL-2.0-or-later.
[^drawings]: Zeichnung: GPL-2.0-or-later, wie der Rest des Projekts.
