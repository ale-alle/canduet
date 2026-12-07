# Shared score (T-080, Phase A)

One staff of music that everyone in the lesson writes in together, played on each computer at the metronome's tempo. Owner's plan and decisions (2026-11-17): Phase A score → B notes/tab toggle and chords with guitar diagrams → C recording from the keyboard to the click → D play-along scoring.

## What you see
- **Score** on the lesson bar (key **S**), in lessons and in Practice mode. It opens the Score window. Closing the window only hides it; the score stays until the lesson or practice ends. **Save it to keep it.**
- When someone else starts writing and your window isn't open, a notice says "*Name* is writing in the score. Press Score to see it."
- **Writing:**
  - Click the staff to write a note at the spot nearest the pointer. Notes snap to the length being written. A ghost note shows where it will go.
  - **Shift+click** adds a note to the chord there. Clicking a note selects it.
  - Keys work like MuseScore:
    - **A–G** write at the blue cursor; **Shift+A–G** adds to the last chord.
    - **3 4 5 6 7** pick 16th, 8th, quarter, half, whole; **.** dots the note; **0** writes a rest.
    - **↑ ↓** move the selected note a semitone (**Ctrl**: an octave). **← →** step through the notes.
    - **+** ties the note to the next one. **Ctrl+Z / Ctrl+Y** undo and redo.
    - **Backspace** deletes the note here (the selected one, or the last one before the cursor) and steps back to the note before it, so pressing it again deletes notes one at a time going backwards.
    - **Delete** deletes the selection, or the note at the cursor; the cursor stays where it is.
    - **Ctrl+C / Ctrl+X / Ctrl+V** (or Copy and Paste): copy or cut the selected notes, and paste them at the cursor with the same rhythm and spacing, across bar lines (tied where needed). Notes from one staff paste onto the cursor's staff; from both staves, each stays on its own.
  - **Write from keys** (**N**): notes and chords you play on the MIDI keyboard go in at the cursor. Keys pressed within 60 ms count as one chord.
  - **Rest** mode makes clicks and letters write silence. Gaps between notes always show as rests.
- **Staff** (Treble, Bass, or **Piano (both)**):
  - Piano is a grand staff: treble above bass, joined by a brace and bar lines. Each staff has its own rhythm (a whole note in the left hand under quarters in the right).
  - Click a staff to write on it. With nothing selected, **↑ ↓** move the cursor between the staves. Letters pick the octave nearest the last note on the cursor's staff.
  - Back to one staff: everything shows on it, and notes that overlap are hidden, not lost. Choosing Piano again brings them back.
  - The sound picker is gone for now (owner, 2026-11-17): the score plays with a piano sound.
- **Bars:**
  - Time signature and key from the selected bar onwards.
  - **+ Bar** adds a bar after the selected one; **− Bar** removes the selected bar. Writing past the last bar adds one.
- **Sound:** played by each computer for itself (owner decision 2026-11-17). Nothing goes to the others.
  - **Plays with** (Playback tab, T-098): the **built-in piano**, or one of the mixer's **Instrument strips**. Choosing a strip gives the score its own copy of that strip's VST, with the strip's sound settings, copied again at Play when the strip's plugin was changed or its window opened since (or is open), not otherwise: saving a big sampler's settings on every Play was slow (QA T-098). A follower's Play never copies (it must start at once). If the strip was emptied, a notice says the built-in piano plays. The copy plays only on this computer; what you play live on the strip still goes to the others. An empty strip can't be chosen; a strip that's removed or emptied falls back to the built-in piano. (This replaces T-086's separate VST loader in the Score.)
  - **Playing together** (T-098, owner 2026-11-29): in a lesson, **Play or Stop from either person** plays or stops the same bars (and Loop) on both computers, each on its own sound. The other side starts the moment the first one's music reaches its first beat (after any count-in), so it hears the first person's live playing in time with its own copy; the status says "Playing along with *name*". A running metronome on that side goes quiet and comes back on the music's next bar line. Nothing is sent as audio. If both press Play at once, one leads (each Play carries a random number; the higher leads, both sides decide the same way). Loop pressed by the one following restarts the same bars with Loop changed, and they now lead. If the follower's copy of the score hasn't got those bars yet, it says so instead of playing.
  - **Never different music** (owner 2026-12-07, after a lesson where the two sides played different pieces): each Play carries a fingerprint of the notes it plays, its tempo, and the beat the music had reached when it was sent. The follower plays only if its own notes for those bars give the same fingerprint; otherwise it says its copy is different, both send their whole score at once, and it joins in (at the beat the leader's music has reached by then) as soon as the copies match, for up to 30 s. The follower's metronome takes the leader's tempo first, and the follower starts at the leader's beat instead of from the top, so a late message doesn't put it behind. The notes are taken from the score itself at Play, not from the last drawing: drawing waits for the next frame, which never comes while the Score is hidden, so a hidden Score used to play an old copy.
- **Recording** (**● Rec** or **R**; R, Space or ■ Stop ends it):
  - Recording starts at the selected bar, after a count-in of **1 or 2 bars** of clicks (your choice by the button). Play your MIDI keyboard in time.
  - Each key's press and release are moved to the nearest **8th or 16th** (your choice, "shortest note"). Keys pressed together become a chord, as long as its longest note. A note lasts at most until the next one starts.
  - Notes longer than what's left of a bar are tied into the next. In a piano score, notes below middle C go on the bass staff.
  - The bars you recorded over are replaced. One Ctrl+Z takes the whole recording back.
  - Timing: the app stamps each key with its beat on the audio thread, on the same clock as the metronome. So the notes don't depend on how fast the window updates.- **Tempo:**
  - The box shows the metronome's tempo, and changing it changes the metronome.
  - **Anyone in the lesson can change the tempo, and everyone's metronome follows.** This works from the Metronome tab too.
- **Tabs** (T-098, owner 2026-11-29): **Writing**, **Playback & recording** and **Saving & exporting** are tabs; the last one used is remembered. Keys work whichever tab is open. The Select tool is on the Playback tab too (owner 2026-11-30), next to the Bars tool.
- **Play** (**Space**):
  - Plays from the selected bar. With **Click** on, the metronome starts with its count-in and the music starts after it. If the metronome is already going, the music starts at the next bar.
  - Playback follows the metronome's tempo as it changes. It stops at the end, and switches the metronome off again if Play switched it on.
  - **The metronome and the Score** (owner 2026-11-30, T-098): the metronome works on its own (the lesson bar's button), and the Score's **Click** option ties it to playback: Play starts it with its count-in, Stop or the end of the music stops it, whoever started it. With Click off the Score leaves the metronome alone, and Play with a metronome already running starts the music on its next bar. During playback the lesson bar's button can turn it off and on again at any time; switched on, it always waits for the next bar line. When following someone else's Play, your own Click setting decides: on, your metronome comes in on the next bar and their Stop stops it; off, it's left alone.
  - **The metronome switched on during playback** (T-098) waits for the music's next bar line and starts on it, then the score follows its clock, so they stay together. The score's bar length is kept apart from the metronome's own beats-per-bar setting (which only changes when Play starts the metronome); in 5/8, 7/8 and other bars that aren't whole quarter notes, the metronome starts straight away instead. Never while a new Play is still being handed over (QA T-098).
- **Choosing bars and looping them** (T-093, owner 2026-11-28):
  - **Bars** tool (**M**): click a bar to choose it; drag across bars, or Shift+click another bar, to choose the bars between. From the keyboard: **← →** pick the bar before or after, **Shift+← →** choose more. They show tinted purple, and the bar shows "Bar 2" or "Bars 2–5". **✕**, or **Esc** with nothing selected, forgets them.
  - With bars chosen, **Play** plays only those bars and stops at the end of the last one (a note held past it stops at its bar line). With none chosen, Play works as before: from the selected bar to the end.
  - **Loop** (**L**): the bars play over and over, with a **1-bar break** between repeats, until Stop. The count-in comes only before the first pass; the metronome keeps clicking through the break, so you come back in on time. The break is one bar of the bars' time signature, so looped bars must share one (otherwise a message asks for fewer bars). Switching Loop on or off while playing starts the bars again with the new choice (if Loop is refused, it stays off and playback carries on). A loop needs at least one beat to repeat. The status says "On repeat" or "Break: in again next bar". The loop plays the notes as they were when it started: edits inside the bars are heard on the next Play, and if someone removes a chosen bar, playback stops.
  - Timing: the repeats are scheduled on the audio thread on the metronome's clock (`ScoreSchedule` with a loop gap), so every pass starts on the exact sample, however long it loops.
  - Each computer plays its own sound, as before: one person can loop bars 5–8 while the other listens.
- **Playback lights the instruments** (T-093): while the Tools keyboard or fretboards are open, the notes the score plays light up in **purple** (`NoteSource::Score`), with "Score" in the legend. Playing along on the right key shows your colour with a purple band at the bottom. Score notes stay on this computer: they're never shared with Share my keys, never written into the score by Write from keys, and don't change the "last note" label.
- **New**, **Open…**, **Save…** (Ctrl+S): New and Open replace the score for everyone (Undo brings it back). Save writes `<title>.score.json`, CanDuet's own file, to open again here.
- **MusicXML…** exports `<title>.musicxml`, the standard file that MuseScore, Sibelius, Dorico, Finale and Guitar Pro open.
  - MusicXML 4.0, one part. A piano score is one part with two staves.
  - Carries:
    - title and tempo; key, time and clef, with changes
    - notes, chords and rests; dots and triplets (with brackets)
    - ties, including over bar lines
    - accidentals exactly as shown on the page
    - beams by beat
    - slurs (with their side, and the stems of their notes turned away)
    - staccato
  - Not carried: each slur's hand-shaped points. Other programs draw slurs their own way.
  - `S.toMusicXML(state, {tempo, date})` in `score-model.js`.
  - Checked when written: validated against the MusicXML 4.0 schema (W3C), and read back with music21. Every pitch, length, tie, triplet, slur and both staves matched.
- **Opening MusicXML** (T-094, D-033): **Open…** also takes `.musicxml`, `.xml` and compressed `.mxl` files from MuseScore, Sibelius, Dorico, Finale or Guitar Pro (and the school library later, T-095). Like Open, it replaces the score for everyone (Undo brings the old one back), and the piece's tempo becomes the metronome's (the first tempo mark in any part, in quarter notes a minute whatever its beat unit).
  - Opened: title; key and time signatures and their changes; notes, chords, rests; ties; triplets; slurs (with their side); staccato; one or two staves (two = the piano grand staff, staff 2 on the bass staff). Lengths the Score doesn't write as one note (double dots, a note longer than its written lengths) become tied notes, placed on the beat as the Score writes them. A pickup bar (a first bar marked `implicit`) becomes a full bar with rests before the notes. Triplet lengths come from the written note type, so the rounded durations some programs write (85/85/86) still open as triplets; positions within one division of the Score's grid are snapped to it. The sound follows the part's General MIDI program when the file has one.
  - A file with several parts opens its first part with notes; the box that appears has a **Part** list to open another one (a quartet's cello, a choir's alto). On a staff with two voices, the voice with the most notes is kept. Esc or OK closes the box.
  - Left out, and listed in that box, never dropped silently: other parts; a second voice on a staff (one rhythm per staff); tuplets other than triplets and anything off the Score's grid; notes past the end of a bar; grace and cue notes; drum notes; lyrics; dynamics, accents, fermatas, pedal, 8va and text; chord symbols; repeat signs, endings, D.C., D.S. and codas (played straight through); clef changes; a grand staff whose clefs aren't treble and bass; a chord tied on only some notes (tied on every note held over); tab staves (the notes are on the staff); alto/tenor and octave-down treble clefs (shown as treble, notes as written); transposing parts (written pitch); slurs whose notes were left out.
  - Refused with a message: not MusicXML, broken XML, timewise MusicXML, no pitched notes, no time signature (senza misura), a time signature the Score can't write, more than 400 bars or 6000 notes, files over 20 MB (also once unzipped: a zip bomb stops there).
  - Safety: `score-import.js` reads XML itself (strict, size and depth limits) and skips the DOCTYPE without reading it, so entities are never expanded. `.mxl` files are unzipped with the browser's own `DecompressionStream`, no library, fed 16 KB at a time so the 20 MB limit stops a zip bomb straight away (checked in headless Edge, the WebView2 engine: a 4 MB file holding 4 GB is refused in 28 ms at a 209 MB peak; before this fix it took 2.2 s and 4 GB). Names from the file never become object keys with a meaning (`Object.create(null)` maps).

## Tools (toolbar, left)
| Tool | Key | What it does |
|---|---|---|
| **Write** | W | Click the staff to write the note length you picked. Clicking a note writes over it: a different length or pitch replaces it. The same length and pitch selects it. |
| **Select** | V or Esc | Click notes (Shift adds or removes), or drag a box. Click a slur to select it. Delete removes the selection. ↑ ↓ move every selected note. Shift+S sets staccato on all of them. |
| **Eraser** | X | Click or drag over noteheads to remove them (one note of a chord at a time). Click a slur to remove it. One drag is one Undo. |
| **Tie** | T | Drag from a note to the very next note of the same pitch, in the same bar or the next. Clicking a tied note unties it. |
| **Slur** | S | Drag from one note to another. Then, in Select or Slur, the selected slur shows a handle over every note: drag any of them up or down; drag an end to another note (and up or down); drag the middle handle to raise or flatten the arc, or pull it right through to the other side of the notes; or drag the slur itself to slide it along. |

- **Staccato** (Shift+S, or the button by the accidentals): toggles staccato on the selected notes. The dot sits on the notehead side, and the note plays half as long.
- **Slurs:**
  - A slur belongs to two notes, not to a place on the page. So it stays with its notes when the page reflows or someone else's window is a different size.
  - It goes above the notes when they sit in the top half of the staff, below otherwise, until someone pulls it to the other side. **The notes under a slur turn their stems away from it** (owner's rule), so the slur always meets noteheads.
  - Pulling the middle handle through the notes moves the slur to that side: its notes' stems turn, and its points start fresh there.
  - It passes over every note under it, high enough to clear them, and each point can be moved up or down on its own. It splits in two across a line break.
  - Slurred notes play legato (full length). Other notes play slightly detached, so the difference is heard.
  - Slurs are shared, saved in the file, and undone like everything else.

## How the music is written down
- **Ties:**
  - A note longer than what's left of the bar goes on into the next bar as tied notes. Bars are added at the end if needed.
  - **+** straight after writing a note writes the same note again, tied. Otherwise **+** ties the selected note to the next one.
  - Changing the pitch or accidental of a tied note changes the whole tie.
  - Ties are drawn across bar lines and line breaks, as two half-ties.
- **Shortening:** writing over part of a note cuts the note back, as tied notes when the shorter length isn't one written length.
- **Triplets** (Ctrl+3 or the ³ button; quarter, 8th or 16th):
  - Groups of three, with a "3", and a bracket when the group isn't one beam.
  - Triplet 8ths and 16ths start on their own length. Triplet quarters can start on any beat.
  - Gaps inside a group are triplet rests. A plain note written over a group clears the group.
- **Rests:**
  - Each rest starts on a multiple of its own length, so the beats show.
  - In 4/4 a half rest only covers beats 1–2 or 3–4.
  - In 6/8, 9/8 and 12/8 a silent beat is a dotted-quarter rest, and rests never cross a beat.
  - In 5/8 and 7/8, nothing longer than a quarter rest. A silent bar is one whole rest.
- **Beams:**
  - Notes shorter than a quarter are joined within a beat: a dotted quarter in compound time, a half in 2/2, a triplet within its group.
  - Rests and longer notes break beams.
- **Accidentals:**
  - A sign shows when a note differs from what's in force on that line and octave: the key signature, or an earlier sign in the bar.
  - A note tied over the bar line shows no sign, and the next note on that line shows its sign again.
- **Key and time changes:** a new key cancels the old one with naturals. Just before a line break, the coming key and time are shown at the end of the line.
- **Spacing:** each line of music grows to fit its highest and lowest notes.
- **Test sheet:** `score.html#demo=2` in a browser draws 12 bars covering all of the above, in either clef.

**Not in Phase A:** tab, chord symbols and diagrams (Phase B), scoring (D), two voices on one staff, tuplets other than triplets, grace notes, lyrics, dynamics, articulations other than staccato, and saving to an assignment or the school library (T-095).

## How it's built
| Part | Where |
|---|---|
| Model | `score-page/score-model.js`. No DOM, CommonJS for tests. |
| MusicXML import | `score-page/score-import.js` (T-094): XML reader, `.mxl` unzip, `fromMusicXML` → a CanDuet score file, `readScoreFile`. No DOM, CommonJS for tests. |
| Page | `score-page/score.html` and `score-ui.js`. Drawn with VexFlow 4.2.5 (`vexflow-bravura.js`, MIT, unchanged from npm). |
| Window | `Source/TinCanScore.{h,cpp}`: `TinCan::ScoreWindow`, WebView2. The page files are in the app (BinaryData), written to `%APPDATA%\CanDuet\score\`. `TINCAN_SCORE_PAGE=<folder>` loads them from a folder instead. |
| Sound | `Source/TinCanScorePlayer.{h,cpp}`: TinySoundFont (`deps/tsf/tsf.h`, MIT) and GeneralUser GS 2.0.3 (`sounds\GeneralUser-GS.sf2` next to the exe; licence in `deps/tsf/`). |
| Timing, tempo messages | `Source/TinCanScoreCore.{h,cpp}`. No JUCE, tested in `TinCanTests`. |
| Wiring | Editor: `showScore`, `getTempoShare`, `handleScoreMessages`. Processor: `getScorePlayer()`, mixed in after the metronome. Lesson page: Score button, `{"t":"score"}`, `docks.score`. |

**The model:**
- A score is a list of bars, ordered by fractional position keys. Notes are placed by tick in their bar (480 a quarter note).
- Rests are never stored, so two people writing in different places never clash.
- Every change is an operation. Changes win by Lamport time, then by author. Removals leave tombstones, and *reset* clears everything written before it.
- Two notes written over each other at the same moment: the later one shows and the other is hidden. Both sides do the same, so they agree.
- Operations are checked before use, whoever sent them: fields, ranges, size limits (400 bars, 6000 notes, 10 notes per chord).

**Sharing:**
- Uses the lesson's encrypted peer channel, tag `canduet-score-1`.
- Each message is under 3000 bytes. New changes go out every 50 ms, at most 2 messages each time (about 115 KB/s): a big piece sent all at once lost many messages, and the copies could stay different (owner 2026-12-07).
- Every 2 s each side sends a fingerprint of its copy. If they differ, both send their whole score (the newest 1500 removals), unless one is still being sent. The resend waits longer each time the copies still differ, up to every 15 s. `{k:"resync"}` (a Play that didn't match) skips the wait.
- Applying anything twice is harmless, so lost messages repair themselves. A score window opened late gets the whole score the same way.

**Tempo:**
- Tag `canduet-tempo-1`, `{"bpm","seq"}`. A change here gets the next counter. The highest counter wins, ties go to the higher name. The newest change is repeated every 5 s.

**Playback:**
- The page sends the notes in beats. The audio thread plays them on the metronome's own beat count: after the count-in, or at the next bar line.
- A note belongs to the audio block that holds its nearest sample, the same rule as the metronome's clicks.
- TinySoundFont's voices are made before playing, so the audio thread never allocates. Its output goes to this computer's speakers only, never to the others.

## School library (T-095, D-033)

The school's MusicXML scales, arpeggios, chord studies and pieces live behind the website's sign-in
(Supabase Storage bucket `library`, rules in the site's `supabase/migrations/20261201000000_library.sql`).
The Score never signs in itself:

1. The Score's **Library** icon (next to Open, only inside the app) sends `{t:"library"}`; the editor opens
   Homework & Recordings on its third section, **Library**, which shows `<site>/library?app=canduet`.
2. **Open** there (or *Open in the Score* on an assignment in Homework) asks Storage for a 60-second signed
   link and posts `{t:"piece", url, name, from?, to?, bpm?}`. `HomeworkPanel::Browser` accepts it only from
   the site's own pages and passes it through `checkLibraryPiece` (link must pass `isLibraryPieceLink`:
   https, `*.supabase.co`, `/storage/v1/object/sign/library/…​.musicxml|.mxl?token=…`; bars 1–400, tempo
   20–300). The editor shows the Score and calls `ScoreWindow::openPiece` (kept until the page is ready).
3. The page checks the link again, downloads it at once (20 MB limit, 30 s), opens it like Open… does (for
   everyone, Undo brings the old score back), chooses the bars (counted as the Score shows them: a pickup
   is bar 1) and sets the metronome to the tempo.

## Tests
- `node --test score-page/tests/score-import.test.js` (T-094): our own exports come back exactly (treble, bass, piano, and a longer score with key/time changes, rests, chords, ties, triplets) and export again to the same MusicXML; a file from another program (pickup, grace note, double dot, second voice, quintuplets, quarter-tone, drum note, lyrics, dynamics, chord symbol, repeat, overfull bar, second part) opens with a notice for each; piano and guitar (tab, octave clef, transposing) parts; picking a part; slurs; malformed and unsupported files; limits (401 bars, 6000+ notes, over 20 MB, deep nesting); DOCTYPE entities never expanded; `.mxl` deflated/stored, with or without container.xml, zip bomb and broken zips; UTF-16; `.score.json` still opens.
- Checked by hand against public scores from the music21 corpus (Bach chorales, a Beethoven and a Mozart quartet, Joplin, Schoenberg, a Schumann trio, a lead sheet): all open in 1-77 ms, every part of each, with the notices expected.
- `node --test score-page/tests/score-notation.test.js`: rests for each time signature, tied pieces, where triplet groups start, triplet rests and playback.
- `node --test score-page/tests/score-model.test.js`: 14 tests. Convergence in any order over 30 shuffles, tombstones, last writer wins, reset, repair by snapshot, hostile input, limits, rests, playback events with ties, files.
- `TinCanTests`, loop checks (T-093): 100 passes of one 4/4 bar with a 1-bar break at 113 bpm / 44.1 kHz in blocks of 64, 333, 512 and 4096: every pass within one sample of k × 8 beats, all blocks agree, nothing sounds in the breaks, a loop never finishes by itself; one-sample blocks after a count-in; a note held to the end stops before it starts again; no loop for a missing, negative or sub-beat pass; the position within the pass.
- `TinCanTests`, new score checks:
  - timing at sample accuracy, the same in any block size
  - a repeated note restarting, and the count-in
  - bad notes skipped, release
  - the start point against the metronome
  - tempo message parsing and the newest-wins rule
- Headless Edge, two copies of the page joined by a test relay that drops 40% of messages: same score afterwards, no script errors.
- In the app (build with `TINCAN_DATA_FOLDER=CanDuet-Score`):
  - Practice: Score button → window, write notes, tempo 150 set in the page → playback measured at 150.1 bpm, stops by itself.
  - MIDI chord entry, by sending the app's notes message.
  - Two copies in one lesson (mock join server): edits on both sides arrive and match, and a tempo change from the learner reaches the teacher's metronome.
- **Needs a person:** listening to the sound, a real MIDI keyboard, the Save dialog, and two homes.

## To ship
- **Website:** copy `video-page/lesson.html` to the site's `public/app/video/` so real lessons show the Score button. Practice already uses the app's copy.
- **Installer:** `release/build-installer.ps1` now copies `sounds\`, about 32 MB more before compression.
- **Sound bank:** CMake downloads it once at configure time from a fixed commit and checks its SHA-256, so it isn't kept in git.
