# Changelog

OpenSkiPro Connect uses version numbers 0.x while it is being tried on real races
(minor version = a batch of features, patch version = fixes). It needs OpenSkiPro2 with
its API; the version of OpenSkiPro2 needed by a feature is given in brackets.

## 0.10.1 – 2026-12-13

* LED panel (JSON): the running time keeps spaces in place of the missing digits
  (`"29.8 "` at 10 fps, `"29.  "` at 1 fps), so on a right-aligned time area the digits
  do not jump when the finish time `"1:11.07"` comes. The panel has to draw a space as
  wide as a digit (and must not trim the text).

## 0.10.0 – 2026-12-13

* Scoreboard: new board type **LED panel (JSON)** (`dispLedPanelJson`) for the LedPanel
  application of a Colorlight LED board. TCP client (default port 5002), one JSON object
  per line in UTF-8: `{"v":1,"program":"timing","fields":{"bib":"12","name":"ŠLACHTA Martin","time":"1:02.3"}}`.
  Connect decides what is shown, the panel decides where and how (font, colours,
  alignment, scrolling by pixels).
* Rules of a LED panel name a **slot** (bib, name, time, rank, status, club, clock, …, any
  name) instead of line/characters/alignment. The text goes out unchanged: prefix + content
  + suffix, full diacritics, no padding or cutting, running time `1:02` (1 fps) / `1:02.3`
  (10 fps) - changed in 0.10.1. Every frame has all slots of the active program (an inactive rule gives `""`),
  of several active rules of a slot the last one wins. A frame is sent when it changes and
  again at least once a second; deactivating sends `"fields":{}` and disconnects.
* A new LED panel starts with a minimal program (on course bib, name and running time;
  after a finish bib, name, time and rank; after a DNF/DNS the status; outside timing the
  clock and the date). A board changed to a LED panel gets slots from the content of its
  rules.
* Scoreboard: new field of the competitor **Name (LAST First)** (`name` of the
  OpenSkiPro2 API) for every board type.

## 0.9.3 – 2026-12-03

* Scoreboard HL960: the text of every line is always exactly **6 characters**
  (`" 10235"` finish 1:02.35, `" 102  "` running at 1 fps, `" 1021 "` at 10 fps,
  `"  123 "` for 12.3); fields past character 6 are clipped. A new HL960 display starts
  with the running time on line 1 (characters 1-6, right) and the time of day `HHmmss`
  outside timing.

## 0.9.2 – 2026-12-03

* Scoreboard HL960: the separators are removed **before** the text is aligned and fitted
  to the field, so the field width is the number of digits of the board (5 digits for
  m ss hh: finish `1:02.35` -> `10235`, running time `102  ` at 1 fps and `1021 ` at
  10 fps - the digits stay under the fixed separators). The preview in Edit lines shows
  the digits too. Before, a 5-character field cut the minutes off the running time.

## 0.9.1 – 2026-12-03

* Scoreboard HL960: the boards are 7-segment flip digits, so only `0`-`9` and space are
  sent: `:` `.` `,` are removed (the field is aligned again, a time `1:02.35` goes as
  `10235`), any other character (letters, brackets) becomes a space.

## 0.9.0 – 2026-12-03

* Scoreboard: new board type **HL960** (TAG Heuer HL960 / HL990 in the informatic mode,
  also Adon4Vola): `STX L0..L9 TAB text TAB CR LF`, board line 1 = `L0` (up to 10 lines),
  the text is as long as the rightmost character used on the line, diacritics removed.
  Over TCP like the other boards (a serial HL960 needs a serial-to-TCP converter).

## 0.8.1 – 2026-10-29

* Publish: on start and on course the rows have the ranks in the output groups after the
  runs before (`groups`), for the Categories view - Na trati showed the overall rank of
  run 1 next to its time.

## 0.8.0 – 2026-10-29

* Run 2+ of a total-of-runs race (OpenSkiPro2 0.10.0): on course the **total** counts.
  Screen runs the total in the Time column (the time of the run still runs in a run
  column without a Time column); the intermediates, Rank and Gap are the total at the
  last intermediate, the rank in the group in the group rank column. Publish sends
  `totalBeforeMs` and the totals at the intermediates (the page runs the total).
* Screen: on course Rank and the group rank are the ranks at the last intermediate.
* Scoreboard: the time stopped at an intermediate is printed like a finish time (the
  precision of the event, e.g. 21.50); *Total* shows the total at the intermediate.

## 0.7.0 – 2026-10-29

* Scoreboard, Screen: after an intermediate the running time stops at the time of the
  intermediate for a moment, then runs on. *Stop at intermediate* on the connection page,
  3 s by default, 0 = never; one setting for every scoreboard and screen.
* Publish: on course the rank and the gap of the last intermediate inside each output
  group (`inter.groups`), for the Categories view (OpenSkiPro2 0.9.3).

## 0.6.4 – 2026-10-27

* Publish: a ranking after (or of) a run is sent only once that run was raced (a
  classified competitor or a status of that run). Before, a DNF of run 1 alone made the
  pages switch to an empty ranking after run 2.

## 0.6.3 – 2026-10-25

* The rank inside every output group comes from the API (`groupRanks`, OpenSkiPro2
  0.7.1): Scoreboard, Screen and Publish show the rank in the category; with an older
  OpenSkiPro2 Connect still computes it itself.

## 0.6.2 – 2026-10-25

* Publish: the rank within the group in each run, for the Categories view of the pages.

## 0.6.1 – 2026-10-25

* Publish: the competitors not processed yet (still to start) are not sent as a status
  group.

## 0.6.0 – 2026-10-25

* Public competitor fields (OpenSkiPro2 0.7: column *Public* of the competitor fields):
  Publish sends only them, Screen offers only them with the labels of OpenSkiPro2; the
  web pages arrange the columns themselves (publish protocol 2, no screen configuration
  for Publish any more).

## 0.5.0 – 2026-10-24

* New module **Publish**: the race live on the internet through an OpenSkiPro Publish
  server (start lists, live, results of every run), with the publish token of the event
  (OpenSkiPro2 0.6). Changes only, debounced, retried after network errors.

## 0.4.0 – 2026-10-24

* Screen simplified ("less is more"): one configuration per kind of race chosen by hand,
  one list of columns for every list and for the TV and the speaker page alike; `/board`
  for every TV, `/speaker` with a fixed light look. Configurations of 0.3 are converted
  at the first start (backup in `screens/0.3-backup`).

## 0.3.0 – 0.3.7 – 2026-10-22

* New module **Screen**: a web server in Connect (port 8090) with the TV boards and the
  speaker page, configurations (`screens/*.oscreen`) with zones and columns, editor with
  live previews, message on the screens, fullscreen in Edge / Chrome kiosk mode on a
  chosen monitor, flags from a folder.
* Pages reload themselves after an update of Connect; time and rank of the current run;
  on course and next to start in the order of the finish.
* FIS Live: the finish and the intermediates of run 2 and later are sent as the total
  (time, diff, rank), as FIS expects; the message can be cleared.

## 0.2.0 – 0.2.2 – 2026-10-22

* New module **FIS Live**: the race to the FIS Live server (FIS Live XML v53) with
  sequence numbers, acknowledgements, a queue kept across connection drops and restarts,
  keepalive, corrections and an XML log with the password hidden.
* As automatic as possible: the codex comes from the event (OpenSkiPro2 0.5), the server
  and the timekeeper's password are set once in *Settings...*, the timed run, *in
  progress* and *end of run* follow the timing.

## 0.1.0 – 2026-10-21

* Core: connection to the OpenSkiPro2 API (WebSocket + REST, reconnection), race model,
  profiles (`--profile`, one instance per profile), log.
* Module **Scoreboard**: results boards (VolaScoreBoard-Pro, TH DIS08 over TCP), line
  programs for timing and outside timing, result hold, rank overall or in the output
  group, import of `SkiAlpBridgeDisplay.ini`.
* `apiserver-replay`: a recording of OpenSkiPro2's `osp-apicheck` served as a fake
  OpenSkiPro2, for trying Connect without a race.
