// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios
// Opening MusicXML (T-094): our own exports come back exactly; a MuseScore-style file opens with
// notices for what the Score can't show; malformed, hostile and huge files are refused safely.
// Run: node --test score-page/tests/score-import.test.js
"use strict";

const test = require("node:test");
const assert = require("node:assert/strict");
const zlib = require("node:zlib");
const S = require("../score-model.js");
const I = require("../score-import.js");

// --- helpers ----------------------------------------------------------------------------------

function score(clef) {
  // the export tests' score: 3/4 in F, F# and F-natural, staccato, a tie over the bar line,
  // triplet 8ths, a slur; piano adds a left-hand chord
  const st = S.emptyState();
  const me = S.createSession(st, "Ms Lee");
  const m1 = me.addMeasure(S.posBetween("", ""), [3, 4], -1);
  const m2 = me.addMeasure(S.posBetween(m1.pos, ""), null, null);
  for (const op of [m1, m2, me.setMeta({ clef, title: "A & B" })]) S.applyOp(st, op);
  const n = (m, t, d, p, more = {}) => S.applyOp(st, me.setNote(null, { m: m.id, t, d, p, tie: false, ...more }));
  n(m1, 0, 480, [[0, 5, 0]]);
  n(m1, 480, 240, [[3, 4, 1]], { st: true });
  n(m1, 720, 240, [[3, 4, 0]]);
  n(m1, 960, 480, [[6, 4, -1]], { tie: true });
  n(m2, 0, 480, [[6, 4, -1]]);
  for (const t of [480, 640, 800]) n(m2, t, 160, [[5, 4, 0]]);
  if (clef === "piano") n(m1, 0, 1440, [[3, 2, 0], [0, 3, 0]], { s: 1 });
  S.applyOp(st, me.addSlur([m1.id, 0], [m1.id, 960], 0));
  return st;
}

// open a score file into a fresh state, as the page does
function open(file) {
  const st = S.emptyState();
  const ops = S.opsFromFile(S.createSession(st, "Me"), file);
  assert.ok(ops, "the imported file must be a valid score");
  for (const op of ops) S.applyOp(st, op);
  return st;
}
const sortNotes = (f) => f.measures.map((m) => ({ time: m.time, key: m.key, notes: m.notes.slice().sort((a, b) => a.t - b.t || (a.s || 0) - (b.s || 0)) }));
const ends = (f) => f.slurs.map((s) => [s.a, s.b]);

function xmlDoc(measures, { parts = "", attrs = "<divisions>1</divisions><key><fifths>0</fifths></key><time><beats>4</beats><beat-type>4</beat-type></time><clef><sign>G</sign><line>2</line></clef>", partName = "Music" } = {}) {
  const ms = measures.map((m, i) => `<measure number="${i + 1}"${m.implicit ? ' implicit="yes"' : ""}>${i === 0 ? `<attributes>${attrs}</attributes>` : ""}${m.body || m}</measure>`).join("");
  return `<?xml version="1.0" encoding="UTF-8"?><!DOCTYPE score-partwise PUBLIC "-//Recordare//DTD MusicXML 4.0 Partwise//EN" "http://www.musicxml.org/dtds/partwise.dtd">` +
    `<score-partwise version="4.0"><part-list><score-part id="P1"><part-name>${partName}</part-name></score-part>${parts ? '<score-part id="P2"><part-name>Other</part-name></score-part>' : ""}</part-list>` +
    `<part id="P1">${ms}</part>${parts}</score-partwise>`;
}
const N = (step, oct, dur, more = "") => `<note><pitch><step>${step}</step><octave>${oct}</octave></pitch><duration>${dur}</duration>${more}</note>`;
const R = (dur) => `<note><rest/><duration>${dur}</duration></note>`;

// a zip with the given files: {name: [bytes, method]} (method 0 stored, 8 deflate)
function zip(files) {
  const locals = [], centrals = [];
  let offset = 0;
  for (const [name, [data, method]] of Object.entries(files)) {
    const nameB = Buffer.from(name);
    const body = method === 8 ? zlib.deflateRawSync(data) : Buffer.from(data);
    const lh = Buffer.alloc(30);
    lh.writeUInt32LE(0x04034b50, 0); lh.writeUInt16LE(20, 4); lh.writeUInt16LE(method, 8);
    lh.writeUInt32LE(body.length, 18); lh.writeUInt32LE(data.length, 22); lh.writeUInt16LE(nameB.length, 26);
    locals.push(lh, nameB, body);
    const ch = Buffer.alloc(46);
    ch.writeUInt32LE(0x02014b50, 0); ch.writeUInt16LE(20, 4); ch.writeUInt16LE(20, 6); ch.writeUInt16LE(method, 10);
    ch.writeUInt32LE(body.length, 20); ch.writeUInt32LE(data.length, 24); ch.writeUInt16LE(nameB.length, 28); ch.writeUInt32LE(offset, 42);
    centrals.push(ch, nameB);
    offset += 30 + nameB.length + body.length;
  }
  const cd = Buffer.concat(centrals);
  const end = Buffer.alloc(22);
  end.writeUInt32LE(0x06054b50, 0); end.writeUInt16LE(Object.keys(files).length, 8); end.writeUInt16LE(Object.keys(files).length, 10);
  end.writeUInt32LE(cd.length, 12); end.writeUInt32LE(offset, 16);
  return new Uint8Array(Buffer.concat([...locals, cd, end]));
}
const CONTAINER = '<?xml version="1.0"?><container><rootfiles><rootfile full-path="score.musicxml" media-type="application/vnd.recordare.musicxml+xml"/></rootfiles></container>';

// --- round trip ---------------------------------------------------------------------------------

for (const clef of ["treble", "bass", "piano"]) {
  test(`our own export comes back exactly (${clef})`, () => {
    const st = score(clef);
    const before = S.toFile(st);
    const r = I.fromMusicXML(S.toMusicXML(st, { tempo: 88 }));
    assert.equal(r.ok, true);
    assert.deepEqual(r.notices, []);
    assert.equal(r.tempo, 88);
    const after = S.toFile(open(r.file));
    assert.equal(after.meta.clef, clef);
    assert.equal(after.meta.title, "A & B");
    assert.deepEqual(sortNotes(after), sortNotes(before));
    assert.deepEqual(ends(after), ends(before));
    // and exporting it again gives the same MusicXML
    assert.equal(S.toMusicXML(open(r.file)), S.toMusicXML(st));
  });
}

test("round trip of a longer score: key and time changes, rests, ties inside a bar, chords", () => {
  const st = S.emptyState();
  const me = S.createSession(st, "T");
  let pos = "";
  const ms = [];
  const plan = [[[4, 4], 2], [null, null], [[6, 8], -3], [null, null], [[2, 2], 0]];
  for (const [time, key] of plan) { pos = S.posBetween(pos, ""); const m = me.addMeasure(pos, time, key); S.applyOp(st, m); ms.push(m); }
  const n = (m, t, d, p, more = {}) => S.applyOp(st, me.setNote(null, { m: m.id, t, d, p, tie: false, ...more }));
  n(ms[0], 0, 720, [[0, 4, 0], [2, 4, 0], [4, 4, 0]]);
  n(ms[0], 720, 240, [[1, 4, 1]]);
  n(ms[0], 1440, 480, [[4, 4, 0]], { tie: true });
  n(ms[1], 0, 1920, [[4, 4, 0]]);
  n(ms[2], 0, 720, [[5, 3, -1]]);
  n(ms[2], 960, 120, [[6, 3, -1]]);
  n(ms[2], 1080, 120, [[0, 4, 0]]);
  n(ms[3], 240, 1200 - 720, [[1, 4, 0]]);
  n(ms[4], 0, 960, [[0, 5, 0]], { st: true });
  n(ms[4], 960, 320, [[1, 5, 0]]);
  n(ms[4], 1280, 320, [[2, 5, 0]]);
  n(ms[4], 1600, 320, [[3, 5, 0]]);
  const before = S.toFile(st);
  const r = I.fromMusicXML(S.toMusicXML(st));
  assert.equal(r.ok, true, r.error);
  assert.deepEqual(r.notices, []);
  assert.deepEqual(sortNotes(S.toFile(open(r.file))), sortNotes(before));
});

// --- a MuseScore-style file --------------------------------------------------------------------

test("a file from another program: notices for what isn't shown, the rest opens", () => {
  const P2 = `<part id="P2"><measure number="1">${N("C", 3, 4)}</measure></part>`;
  const xml = xmlDoc([
    // pickup bar: one quarter (divisions 24)
    { implicit: true, body: `<direction><direction-type><dynamics><p/></dynamics></direction-type><sound tempo="72"/></direction>${N("G", 4, 24, "<voice>1</voice><lyric><text>la</text></lyric>")}` },
    // a grace note, a double-dotted quarter (split into tied notes), an 8th
    `<harmony><root><root-step>C</root-step></root><kind>major</kind></harmony>${'<note><grace/><pitch><step>D</step><octave>5</octave></pitch><voice>1</voice><type>eighth</type></note>'}` +
      `${N("C", 5, 42, "<voice>1</voice>")}${N("B", 4, 6, "<voice>1</voice>")}${N("A", 4, 48, "<voice>1</voice>")}` +
      // a second voice on the same staff
      `<backup><duration>96</duration></backup>${N("E", 4, 96, "<voice>2</voice>")}`,
    // quintuplet 16ths (5 in the time of 4): left out; then a half note
    `${[0, 1, 2, 3, 4].map(() => N("E", 5, 4, "<voice>1</voice><time-modification><actual-notes>5</actual-notes><normal-notes>4</normal-notes></time-modification>")).join("")}${R(4)}${R(24)}${N("D", 5, 48, "<voice>1</voice>")}` +
      `<barline location="right"><repeat direction="backward"/></barline>`,
    // a chord with a quarter-tone and a drum note, an overfull bar
    `${N("C", 4, 48, "<voice>1</voice>")}<note><chord/><pitch><step>E</step><alter>-0.5</alter><octave>4</octave></pitch><duration>48</duration><voice>1</voice></note>` +
      `<note><unpitched><display-step>C</display-step><display-octave>5</display-octave></unpitched><duration>24</duration><voice>1</voice></note>${N("F", 4, 48, "<voice>1</voice>")}`,
  ], { parts: P2, attrs: "<divisions>24</divisions><key><fifths>1</fifths></key><time><beats>4</beats><beat-type>4</beat-type></time><clef><sign>G</sign><line>2</line></clef>" });
  const r = I.fromMusicXML(xml);
  assert.equal(r.ok, true, r.error);
  const all = r.notices.join(" | ");
  for (const word of ["Opened one part", "second voice", "rhythms the Score can't write", "past the end of a bar", "grace note", "drum note", "quarter-tone", "Lyrics", "Dynamics", "Chord symbols", "Repeat signs", "pickup"])
    assert.ok(all.includes(word), "notice about: " + word + "\n" + all);
  assert.equal(r.tempo, 72);
  const f = r.file;
  assert.equal(f.meta.clef, "treble");
  assert.equal(f.measures.length, 4);
  assert.deepEqual(f.measures[0].key, 1);
  // pickup: the G sits on beat 4 of a full bar
  assert.deepEqual(f.measures[0].notes.map((n) => [n.t, n.d]), [[1440, 480]]);
  // C5 double-dotted quarter (840 ticks): written on the beat as the Score does (quarter, 8th and
  // 16th, tied); B 16th; A half
  const m2 = f.measures[1].notes.map((n) => [n.t, n.d, n.p[0][0], n.tie]);
  assert.deepEqual(m2, [[0, 480, 0, true], [480, 240, 0, true], [720, 120, 0, false], [840, 120, 6, false], [960, 960, 5, false]]);
  assert.deepEqual(f.measures[2].notes.map((n) => [n.t, n.d]), [[960, 960]]);
  // the chord: C and E (the quarter-tone rounded), the drum note skipped, the F past the bar left out
  const m4 = f.measures[3].notes;
  assert.equal(m4.length, 1);
  assert.deepEqual(m4[0].p.map(S.midiOf).sort(), [60, 64]);
  open(f);   // and it's a valid score
});

test("piano part: two staves, staff 2 on the bass staff; guitar part: octave clef notice, instrument", () => {
  const piano = xmlDoc([`${N("E", 5, 4, "<voice>1</voice><staff>1</staff>")}<backup><duration>4</duration></backup>${N("C", 3, 4, "<voice>5</voice><staff>2</staff>")}`],
    { attrs: '<divisions>1</divisions><key><fifths>0</fifths></key><time><beats>4</beats><beat-type>4</beat-type></time><staves>2</staves><clef number="1"><sign>G</sign><line>2</line></clef><clef number="2"><sign>F</sign><line>4</line></clef>', partName: "Piano" });
  const r = I.fromMusicXML(piano);
  assert.equal(r.ok, true, r.error);
  assert.equal(r.file.meta.clef, "piano");
  assert.deepEqual(r.file.measures[0].notes.map((n) => [n.s || 0, S.midiOf(n.p[0])]), [[0, 76], [1, 48]]);
  open(r.file);

  const guitar = xmlDoc([N("E", 4, 4)], { partName: "Classical Guitar",
    attrs: '<divisions>1</divisions><time><beats>4</beats><beat-type>4</beat-type></time><staves>2</staves><clef number="1"><sign>G</sign><line>2</line><clef-octave-change>-1</clef-octave-change></clef><clef number="2"><sign>TAB</sign><line>5</line></clef><transpose><diatonic>0</diatonic><chromatic>0</chromatic><octave-change>-1</octave-change></transpose>' });
  const g = I.fromMusicXML(guitar);
  assert.equal(g.ok, true, g.error);
  assert.equal(g.file.meta.clef, "treble");
  assert.equal(g.file.meta.instrument, "guitar");
  const all = g.notices.join(" ");
  assert.ok(all.includes("Tab isn't shown"));
  assert.ok(all.includes("octave-down treble clef"));
  assert.ok(all.includes("transposing"));
});

test("slurs from another file land on their notes; a slur on a left-out note is reported", () => {
  const xml = xmlDoc([
    `${N("C", 5, 1, '<notations><slur type="start" number="1" placement="above"/></notations>')}${N("D", 5, 1)}${N("E", 5, 2, '<notations><slur type="stop" number="1"/></notations>')}`,
    `${N("C", 5, 1, '<notations><slur type="start" number="1"/></notations>')}<note><grace/><pitch><step>D</step><octave>5</octave></pitch><notations><slur type="stop" number="1"/></notations></note>${N("E", 5, 3)}`,
  ]);
  const r = I.fromMusicXML(xml);
  assert.equal(r.ok, true, r.error);
  assert.deepEqual(r.file.slurs.map((s) => [s.a, s.b, s.side]), [[[0, 0], [0, 960], -1]]);
  assert.ok(r.notices.some((x) => x.includes("1 slur on notes that were left out")), r.notices.join(" | "));
  const st = open(r.file);
  assert.equal(Object.keys(st.slurs).length, 1);
});

test("several parts: the first with notes by default, any other by its number; alto clef notice", () => {
  const P2 = '<part id="P2"><measure number="1"><attributes><divisions>1</divisions><time><beats>4</beats><beat-type>4</beat-type></time><clef><sign>C</sign><line>3</line></clef></attributes>' + N("C", 4, 4) + "</measure></part>";
  const xml = xmlDoc([N("G", 4, 4)], { parts: P2, partName: "Violin" });
  const a = I.fromMusicXML(xml);
  assert.deepEqual(a.parts.map((p) => p.name), ["Violin", "Other"]);
  assert.equal(a.part, 0);
  assert.equal(S.midiOf(a.file.measures[0].notes[0].p[0]), 67);
  assert.ok(a.notices[0].includes("(Violin)"));
  const b = I.fromMusicXML(xml, { part: 1 });
  assert.equal(b.part, 1);
  assert.equal(S.midiOf(b.file.measures[0].notes[0].p[0]), 60);
  assert.ok(b.notices.join(" ").includes("Alto and tenor clefs"));
  assert.equal(I.fromMusicXML(xml, { part: 7 }).part, 0);   // out of range: the first
});

// --- refused safely ----------------------------------------------------------------------------

test("malformed and unsupported files give a message, not a crash", () => {
  const bad = [
    ["", "isn't valid MusicXML"],
    ["hello", "isn't valid MusicXML"],
    ["<score-partwise><part>", "isn't valid MusicXML"],
    ["<score-partwise></part></score-partwise>", "isn't valid MusicXML"],
    ['<score-partwise><part id="P1" x=1></part></score-partwise>', "isn't valid MusicXML"],
    ["<html><body>hi</body></html>", "isn't a MusicXML score"],
    ['<score-timewise version="4.0"></score-timewise>', "timewise"],
    ['<score-partwise version="4.0"><part-list/></score-partwise>', "no music"],
    [xmlDoc([R(4)]), "no pitched notes"],
    [xmlDoc([N("C", 4, 4)], { attrs: "<divisions>1</divisions><time><senza-misura/></time>" }), "senza misura"],
    [xmlDoc([N("C", 4, 4)], { attrs: "<divisions>1</divisions><time><beats>7</beats><beat-type>3</beat-type></time>" }), "7/3"],
    [xmlDoc([N("C", 4, 4)], { attrs: "<divisions>1</divisions><clef><sign>TAB</sign></clef>" }), "only tab"],
  ];
  for (const [text, want] of bad) {
    const r = I.fromMusicXML(text);
    assert.equal(r.ok, false, "should refuse: " + text.slice(0, 60));
    assert.ok(r.error.includes(want), `"${r.error}" should mention "${want}"`);
  }
});

test("limits: more bars or notes than the Score holds, and huge files", () => {
  const bars = Array.from({ length: S.LIMITS.measures + 1 }, () => N("C", 4, 4));
  assert.match(I.fromMusicXML(xmlDoc(bars)).error, /401 bars/);
  const many = Array.from({ length: 400 }, () => Array.from({ length: 16 }, () => N("C", 4, 1, "<type>16th</type>")).join(""));
  const r = I.fromMusicXML(xmlDoc(many, { attrs: "<divisions>4</divisions><time><beats>4</beats><beat-type>4</beat-type></time>" }));
  assert.equal(r.ok, false);
  assert.match(r.error, /more than 6000 notes/);
  assert.match(I.fromMusicXML("<a>" + "x".repeat(21 * 1024 * 1024) + "</a>").error, /too big/);
  // deeply nested elements are refused
  assert.equal(I.fromMusicXML("<a>".repeat(100) + "</a>".repeat(100)).ok, false);
});

test("entities in the DOCTYPE are never expanded (no 'billion laughs')", () => {
  const evil = '<?xml version="1.0"?><!DOCTYPE score-partwise [<!ENTITY lol "lol"><!ENTITY lol2 "&lol;&lol;&lol;&lol;&lol;&lol;&lol;&lol;&lol;&lol;"><!ENTITY lol3 "&lol2;&lol2;&lol2;&lol2;&lol2;&lol2;&lol2;&lol2;&lol2;&lol2;">]>' +
    "<score-partwise><work><work-title>&lol3;</work-title></work><part-list/></score-partwise>";
  const t0 = Date.now();
  const el = I.parseXml(evil);
  assert.ok(Date.now() - t0 < 200);
  assert.equal(el.c[0].c[0].t, "&lol3;");
  // standard entities and character references are read
  assert.equal(I.parseXml("<a>&lt;&amp;&#233;&#xE9;</a>").t, "<&éé");
  assert.equal(I.parseXml('<a b="x &gt; y" c=\'1\'/>').a.b, "x > y");
});

// --- files: .mxl, UTF-16, our own JSON ------------------------------------------------------------

test(".mxl files: deflated and stored, with and without container.xml", async () => {
  const xml = Buffer.from(S.toMusicXML(score("treble")));
  for (const files of [
    { "META-INF/container.xml": [Buffer.from(CONTAINER), 8], "score.musicxml": [xml, 8] },
    { "META-INF/container.xml": [Buffer.from(CONTAINER), 0], "score.musicxml": [xml, 0] },
    { "piece.xml": [xml, 8] },
  ]) {
    const r = await I.readScoreFile(zip(files), "piece.mxl");
    assert.equal(r.ok, true, r.error);
    assert.equal(r.file.measures.length, 2);
  }
});

test(".mxl zip bomb and broken zips are refused", async () => {
  const bomb = await I.readScoreFile(zip({ "score.xml": [Buffer.alloc(25 * 1024 * 1024, 32), 8] }), "x.mxl");
  assert.equal(bomb.ok, false);
  assert.match(bomb.error, /too big/);
  const z = zip({ "score.xml": [Buffer.from("<a/>"), 8] });
  const broken = await I.readScoreFile(z.slice(0, z.length - 30), "x.mxl");
  assert.equal(broken.ok, false);
  assert.match(broken.error, /couldn't be read/);
});

test("plain MusicXML in UTF-8 or UTF-16, and CanDuet's own .score.json, all open", async () => {
  const xml = S.toMusicXML(score("bass"));
  const utf16 = Buffer.concat([Buffer.from([0xff, 0xfe]), Buffer.from(xml.replace('encoding="UTF-8"', 'encoding="UTF-16"'), "utf16le")]);
  for (const bytes of [Buffer.from(xml), utf16]) {
    const r = await I.readScoreFile(new Uint8Array(bytes), "a.musicxml");
    assert.equal(r.ok, true, r.error);
    assert.equal(r.file.meta.clef, "bass");
  }
  const json = await I.readScoreFile(new Uint8Array(Buffer.from(JSON.stringify(S.toFile(score("piano"))))), "a.score.json");
  assert.equal(json.ok, true);
  assert.equal(json.file.format, "canduet-score");
  const junk = await I.readScoreFile(new Uint8Array(Buffer.from("not a score")), "a.musicxml");
  assert.equal(junk.ok, false);
});
