// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios
//
// Opening MusicXML in the shared score (T-094, D-033). MusicXML is the standard file MuseScore,
// Sibelius, Dorico, Finale and Guitar Pro save, and what the school library (T-095) will hold.
//
// fromMusicXML(text) turns a MusicXML document into CanDuet's own score file ({format:
// "canduet-score", ...}, see toFile in score-model.js), which the page then opens the usual way
// (opsFromFile), so everything goes through the same checks as a saved score. What the Score can't
// show is left out and listed in `notices`, never dropped silently:
// - one part (the first with notes), one or two staves (two = the piano grand staff), one rhythm
//   per staff (the first voice on it);
// - lengths the Score writes: whole to 32nd, dotted, triplets of quarter/8th/16th; other lengths
//   are written as tied notes when they can be, and left out when they can't (quintuplets, ...);
// - no grace notes, lyrics, dynamics, chord symbols, repeats or tab (yet).
// unzipMxl(bytes) reads a compressed .mxl file. decodeText(bytes) reads UTF-8 or UTF-16.
//
// The XML reader here is small and strict on purpose: it reads elements, attributes and text, skips
// the DOCTYPE without reading it (so no entity tricks), and has limits on size and depth. Classic
// script (not an ES module) so it also loads from file:// pages; CommonJS for tests.

(function (root, factory) {
  if (typeof module === "object" && module.exports) module.exports = factory(require("./score-model.js"));
  else root.CanDuetScoreImport = factory(root.CanDuetScore);
})(typeof self !== "undefined" ? self : this, function (S) {
  "use strict";

  const MAX_TEXT = 20 * 1024 * 1024;   // a MusicXML file larger than this isn't a lesson piece
  const MAX_ELEMENTS = 1000000;
  const MAX_DEPTH = 64;
  const PPQ = S.PPQ;

  // ---------------------------------------------------------------------------
  // a small XML reader: {n: name, a: {attributes}, c: [child elements], t: text}
  // ---------------------------------------------------------------------------

  const ENT = { lt: "<", gt: ">", amp: "&", quot: '"', apos: "'" };
  function decodeEntities(s) {
    if (s.indexOf("&") < 0) return s;
    return s.replace(/&(#x[0-9a-fA-F]{1,6}|#[0-9]{1,7}|[a-zA-Z]{2,4});/g, (m, e) => {
      if (e[0] === "#") {
        const code = e[1] === "x" ? parseInt(e.slice(2), 16) : parseInt(e.slice(1), 10);
        return code > 0 && code <= 0x10ffff ? String.fromCodePoint(code) : "";
      }
      return ENT[e] !== undefined ? ENT[e] : m;
    });
  }

  function parseXml(text) {
    if (typeof text !== "string") throw new Error("not text");
    if (text.length > MAX_TEXT) throw new Error("too big");
    if (text.charCodeAt(0) === 0xfeff) text = text.slice(1);
    const rootHolder = { n: "", a: {}, c: [], t: "" };
    const stack = [rootHolder];
    let i = 0, count = 0;
    const len = text.length;
    const fail = (why) => { throw new Error("bad xml: " + why); };
    while (i < len) {
      const lt = text.indexOf("<", i);
      const top = stack[stack.length - 1];
      if (lt < 0) { if (stack.length > 1) fail("unclosed"); break; }
      if (lt > i && stack.length > 1) top.t += decodeEntities(text.slice(i, lt));
      if (text.startsWith("<!--", lt)) {
        const e = text.indexOf("-->", lt + 4);
        if (e < 0) fail("comment");
        i = e + 3;
      } else if (text.startsWith("<![CDATA[", lt)) {
        const e = text.indexOf("]]>", lt + 9);
        if (e < 0) fail("cdata");
        if (stack.length > 1) top.t += text.slice(lt + 9, e);
        i = e + 3;
      } else if (text.startsWith("<?", lt)) {
        const e = text.indexOf("?>", lt + 2);
        if (e < 0) fail("pi");
        i = e + 2;
      } else if (text.startsWith("<!", lt)) {
        // DOCTYPE: skipped, internal subset and all (its entities are never used)
        let j = lt + 2, depth = 0;
        for (; j < len; j++) {
          const ch = text[j];
          if (ch === "[") depth++;
          else if (ch === "]") depth--;
          else if (ch === ">" && depth <= 0) break;
        }
        if (j >= len) fail("doctype");
        i = j + 1;
      } else if (text[lt + 1] === "/") {
        const e = text.indexOf(">", lt + 2);
        if (e < 0) fail("close");
        const name = text.slice(lt + 2, e).trim();
        if (stack.length < 2 || top.n !== name) fail("mismatched </" + name.slice(0, 40) + ">");
        stack.pop();
        i = e + 1;
      } else {
        // a start tag; attribute values may hold '>' so walk them
        let j = lt + 1;
        while (j < len && !/[\s/>]/.test(text[j])) j++;
        const name = text.slice(lt + 1, j);
        if (!name) fail("tag");
        const attrs = {};
        let selfClose = false;
        for (;;) {
          while (j < len && /\s/.test(text[j])) j++;
          if (j >= len) fail("tag end");
          if (text[j] === ">") { j++; break; }
          if (text[j] === "/" && text[j + 1] === ">") { selfClose = true; j += 2; break; }
          let k = j;
          while (k < len && !/[\s=/>]/.test(text[k])) k++;
          const an = text.slice(j, k);
          while (k < len && /\s/.test(text[k])) k++;
          if (text[k] !== "=" || !an) fail("attribute");
          k++;
          while (k < len && /\s/.test(text[k])) k++;
          const q = text[k];
          if (q !== '"' && q !== "'") fail("attribute quote");
          const e = text.indexOf(q, k + 1);
          if (e < 0) fail("attribute value");
          if (Object.keys(attrs).length < 64) attrs[an] = decodeEntities(text.slice(k + 1, e));
          j = e + 1;
        }
        if (++count > MAX_ELEMENTS) fail("too many elements");
        const el = { n: name, a: attrs, c: [], t: "" };
        top.c.push(el);
        if (!selfClose) {
          if (stack.length > MAX_DEPTH) fail("too deep");
          stack.push(el);
        }
        i = j;
      }
    }
    if (stack.length > 1) fail("unclosed <" + stack[stack.length - 1].n + ">");
    const roots = rootHolder.c;
    if (roots.length !== 1) fail("one root element");
    return roots[0];
  }

  const kid = (el, name) => (el ? el.c.find((x) => x.n === name) : undefined);
  const kids = (el, name) => (el ? el.c.filter((x) => x.n === name) : []);
  const txt = (el, name) => { const k = kid(el, name); return k ? k.t.trim() : ""; };
  const num = (el, name) => { const s = txt(el, name); return s === "" ? NaN : Number(s); };

  // ---------------------------------------------------------------------------
  // text and .mxl (a zip holding the MusicXML)
  // ---------------------------------------------------------------------------

  function decodeText(bytes) {
    const b = bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes);
    if (b[0] === 0xff && b[1] === 0xfe) return new TextDecoder("utf-16le").decode(b.subarray(2));
    if (b[0] === 0xfe && b[1] === 0xff) return new TextDecoder("utf-16be").decode(b.subarray(2));
    return new TextDecoder("utf-8").decode(b);
  }

  const isZip = (bytes) => { const b = new Uint8Array(bytes.buffer || bytes, bytes.byteOffset || 0, 4); return b[0] === 0x50 && b[1] === 0x4b && b[2] === 3 && b[3] === 4; };

  async function inflateRaw(data, limit) {
    if (typeof DecompressionStream !== "function") throw new Error("can't unzip here");
    const ds = new DecompressionStream("deflate-raw");
    const writer = ds.writable.getWriter();
    writer.write(data).catch(() => {});
    writer.close().catch(() => {});
    const reader = ds.readable.getReader();
    const parts = [];
    let total = 0;
    for (;;) {
      const { value, done } = await reader.read();
      if (done) break;
      total += value.length;
      if (total > limit) { reader.cancel().catch(() => {}); throw new Error("too big"); }
      parts.push(value);
    }
    const out = new Uint8Array(total);
    let o = 0;
    for (const p of parts) { out.set(p, o); o += p.length; }
    return out;
  }

  // The MusicXML inside an .mxl file, as text. Follows META-INF/container.xml to the main file.
  async function unzipMxl(bytes) {
    const b = bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes);
    const dv = new DataView(b.buffer, b.byteOffset, b.byteLength);
    // end of central directory: the last 22 bytes, or up to 64 KB earlier with a comment
    let eocd = -1;
    for (let p = b.length - 22; p >= Math.max(0, b.length - 22 - 65535); p--) {
      if (dv.getUint32(p, true) === 0x06054b50) { eocd = p; break; }
    }
    if (eocd < 0) throw new Error("not a zip");
    const entries = dv.getUint16(eocd + 10, true);
    let p = dv.getUint32(eocd + 16, true);
    if (entries > 2000) throw new Error("too many files");
    const files = new Map();
    for (let k = 0; k < entries; k++) {
      if (p + 46 > b.length || dv.getUint32(p, true) !== 0x02014b50) throw new Error("bad zip");
      const method = dv.getUint16(p + 10, true), csize = dv.getUint32(p + 20, true), usize = dv.getUint32(p + 24, true);
      const nlen = dv.getUint16(p + 28, true), xlen = dv.getUint16(p + 30, true), clen = dv.getUint16(p + 32, true);
      const local = dv.getUint32(p + 42, true);
      const name = new TextDecoder().decode(b.subarray(p + 46, p + 46 + nlen));
      files.set(name, { method, csize, usize, local });
      p += 46 + nlen + xlen + clen;
    }
    const read = async (name) => {
      const f = files.get(name);
      if (!f) throw new Error("missing " + name);
      const q = f.local;
      if (q + 30 > b.length || dv.getUint32(q, true) !== 0x04034b50) throw new Error("bad zip");
      const start = q + 30 + dv.getUint16(q + 26, true) + dv.getUint16(q + 28, true);
      if (start + f.csize > b.length) throw new Error("bad zip");
      const data = b.subarray(start, start + f.csize);
      if (f.method === 0) return data;
      if (f.method === 8) return inflateRaw(data, MAX_TEXT);
      throw new Error("unsupported compression");
    };
    let main = null;
    if (files.has("META-INF/container.xml")) {
      try {
        const c = parseXml(decodeText(await read("META-INF/container.xml")));
        const rf = kid(kid(c, "rootfiles"), "rootfile");
        if (rf && rf.a["full-path"]) main = rf.a["full-path"];
      } catch (e) { main = null; }
    }
    if (!main || !files.has(main)) {
      main = [...files.keys()].find((n) => !n.startsWith("META-INF/") && /\.(musicxml|xml)$/i.test(n)) || null;
    }
    if (!main) throw new Error("no MusicXML inside");
    return decodeText(await read(main));
  }

  // ---------------------------------------------------------------------------
  // MusicXML -> CanDuet score file
  // ---------------------------------------------------------------------------

  const STEPS = { C: 0, D: 1, E: 2, F: 3, G: 4, A: 5, B: 6 };
  const TIME_DENS = [1, 2, 4, 8, 16];

  // what's left out, counted, for one notice each
  const NOTICE_TEXT = {
    parts: (n, x) => `Opened one part${x.name ? ` (${x.name})` : ""}; the other ${n > 1 ? n + " parts weren't" : "part wasn't"}. Pick another in the Part list above.`,
    cClef: () => "Alto and tenor clefs are shown as treble clef; the notes are as written.",
    staves: () => "Only the first two staves were opened.",
    tab: () => "Tab isn't shown yet: the notes are on the staff.",
    voices: (n) => `${n} note${n > 1 ? "s" : ""} in a second voice on the same staff ${n > 1 ? "were" : "was"} left out (one rhythm per staff).`,
    rhythm: (n) => `${n} note${n > 1 ? "s" : ""} in rhythms the Score can't write (such as quintuplets) ${n > 1 ? "were" : "was"} left out.`,
    overfull: (n) => `${n} note${n > 1 ? "s" : ""} past the end of a bar ${n > 1 ? "were" : "was"} left out.`,
    grace: (n) => `${n} grace note${n > 1 ? "s were" : " was"} left out.`,
    unpitched: (n) => `${n} drum note${n > 1 ? "s were" : " was"} left out.`,
    microtone: (n) => `${n} quarter-tone note${n > 1 ? "s were" : " was"} rounded to the nearest semitone.`,
    range: (n) => `${n} note${n > 1 ? "s" : ""} out of range ${n > 1 ? "were" : "was"} left out.`,
    lyrics: () => "Lyrics aren't shown.",
    dynamics: () => "Dynamics and other markings (accents, fermatas, text) aren't shown.",
    harmony: () => "Chord symbols aren't shown yet.",
    repeats: () => "Repeat signs and endings aren't shown: the music plays straight through once.",
    pickup: () => "The pickup bar is shown as a full bar, with rests before the notes.",
    clefChange: () => "Clef changes aren't shown: each staff keeps its first clef.",
    octaveClef: () => "The octave-down treble clef (guitar) is shown as a plain treble clef for now; the notes are as written.",
    transposing: () => "This part is for a transposing instrument: it's shown and played at written pitch.",
    chordLength: (n) => `${n} chord note${n > 1 ? "s" : ""} of a different length than the rest of the chord ${n > 1 ? "were" : "was"} given the chord's length.`,
    chordSize: (n) => `${n} chord note${n > 1 ? "s" : ""} beyond ${S.LIMITS.pitches} in one chord ${n > 1 ? "were" : "was"} left out.`,
    slurs: (n) => `${n} slur${n > 1 ? "s" : ""} on notes that were left out ${n > 1 ? "were" : "was"} left out too.`,
  };

  // opts.part: which part to open, an index into `parts` (the parts with notes); the first by default.
  // The result lists `parts` ({name}) so the page can offer a choice.
  function fromMusicXML(text, opts = {}) {
    let root;
    try { root = parseXml(text); } catch (e) { return { ok: false, error: e.message === "too big" ? "That file is too big to be a score." : "That file isn't valid MusicXML." }; }
    if (root.n === "score-timewise") return { ok: false, error: "This MusicXML is laid out bar by bar (timewise). Export it from your notation program again as ordinary (partwise) MusicXML." };
    if (root.n !== "score-partwise") return { ok: false, error: "That file isn't a MusicXML score." };

    const counts = {};
    const extra = {};
    const note = (k, n = 1) => { counts[k] = (counts[k] || 0) + n; };

    // the part: the first that has a pitched note
    const parts = kids(root, "part");
    if (!parts.length) return { ok: false, error: "That MusicXML has no music in it." };
    const names = {};
    for (const sp of kids(kid(root, "part-list"), "score-part")) names[sp.a.id] = txt(sp, "part-name") || txt(sp, "part-abbreviation");
    const hasPitch = (p) => kids(p, "measure").some((m) => kids(m, "note").some((n) => kid(n, "pitch")));
    const pitched = parts.filter(hasPitch);
    if (!pitched.length) return { ok: false, error: "That MusicXML has no pitched notes (drums only?)." };
    const choice = Number.isInteger(opts.part) && opts.part >= 0 && opts.part < pitched.length ? opts.part : 0;
    const part = pitched[choice];
    const partList = pitched.map((p, i) => ({ name: (names[p.a.id] || "").trim().slice(0, 60) || "Part " + (i + 1) }));
    if (parts.length > 1) { note("parts", parts.length - 1); extra.name = partList[choice].name; }
    const partName = (names[part.a.id] || "").toLowerCase();

    const measuresXml = kids(part, "measure");
    if (measuresXml.length > S.LIMITS.measures) return { ok: false, error: `That piece has ${measuresXml.length} bars; the Score holds up to ${S.LIMITS.measures}.` };
    if (!measuresXml.length) return { ok: false, error: "That MusicXML has no bars in it." };

    // first pass over the attributes: which staves hold notation (not tab or drums), and their clefs
    const clefOf = {};   // staff number -> sign
    let staffCount = 1, octaveClef = false;
    for (const m of measuresXml) {
      for (const at of kids(m, "attributes")) {
        if (kid(at, "staves")) staffCount = Math.max(staffCount, num(at, "staves") || 1);
        for (const c of kids(at, "clef")) {
          const nb = Number(c.a.number || 1);
          if (!(nb in clefOf)) clefOf[nb] = txt(c, "sign").toUpperCase();
          else if (clefOf[nb] !== txt(c, "sign").toUpperCase()) note("clefChange");
          if (Number(txt(c, "clef-octave-change")) === -1 && txt(c, "sign").toUpperCase() === "G") octaveClef = true;
        }
      }
    }
    const notation = [];
    for (let nb = 1; nb <= Math.min(staffCount, 16); nb++) {
      const sign = clefOf[nb] || "G";
      if (sign === "TAB") { note("tab"); continue; }
      if (sign === "PERCUSSION" || sign === "NONE") continue;
      notation.push(nb);
    }
    if (!notation.length) return { ok: false, error: "That part has no staff with notes (only tab or drums). Export it with standard notation." };
    if (notation.length > 2) note("staves");
    const staffMap = {};   // MusicXML staff number -> 0 or 1
    notation.slice(0, 2).forEach((nb, i) => { staffMap[nb] = i; });
    const two = notation.length >= 2;
    if (notation.slice(0, 2).some((nb) => clefOf[nb] === "C")) note("cClef");
    const clef = two ? "piano" : (clefOf[notation[0]] === "F" ? "bass" : "treble");
    if (octaveClef) note("octaveClef");
    const instrument = /bass/.test(partName) && !/piano|clarinet|trombone|voice|tuba/.test(partName) ? "bass"
      : /guitar/.test(partName) ? "guitar" : "piano";

    // second pass: the notes
    let divisions = 1, time = [4, 4], key = 0, tempo = null, transposing = false;
    const fileMeasures = [];
    const mainVoice = {};   // our staff -> MusicXML voice
    const slurOpen = {};    // number + staff -> {mi, t, s, placement}
    const slurs = [];
    let totalNotes = 0;
    let lastTime = null, lastKey = null;

    for (let mi = 0; mi < measuresXml.length; mi++) {
      const mx = measuresXml[mi];
      let pos = 0, maxPos = 0;
      const raw = [];        // {s, t, d, p: [], tie, st, slurStart: [], slurStop: []}
      let lastChordHead = {};   // voice -> the note a <chord/> joins
      for (const el of mx.c) {
        if (el.n === "attributes") {
          const dv = num(el, "divisions");
          if (dv > 0 && dv <= 1e6) divisions = dv;
          const k = kid(el, "key");
          if (k && kid(k, "fifths")) { const f = num(k, "fifths"); if (Number.isInteger(f) && f >= -7 && f <= 7) key = f; }
          const tm = kid(el, "time");
          if (tm) {
            if (kid(tm, "senza-misura")) return { ok: false, error: "That piece has no time signature (senza misura); the Score needs bars." };
            const beats = txt(tm, "beats").split("+").reduce((a, x) => a + Number(x), 0), bt = num(tm, "beat-type");
            if (!(Number.isInteger(beats) && beats >= 1 && beats <= 16 && TIME_DENS.includes(bt)))
              return { ok: false, error: `The time signature ${txt(tm, "beats")}/${txt(tm, "beat-type")} isn't one the Score can write.` };
            time = [beats, bt];
          }
          if (kid(el, "transpose")) transposing = true;
        } else if (el.n === "backup") {
          pos -= Math.max(0, num(el, "duration") || 0);
          if (pos < 0) pos = 0;
        } else if (el.n === "forward") {
          pos += Math.max(0, num(el, "duration") || 0);
          maxPos = Math.max(maxPos, pos);
        } else if (el.n === "direction") {
          for (const dt of kids(el, "direction-type")) {
            if (kid(dt, "dynamics") || kid(dt, "words") || kid(dt, "wedge")) note("dynamics");
            const mt = kid(dt, "metronome");
            if (mt && tempo === null && txt(mt, "beat-unit") === "quarter" && !kid(mt, "beat-unit-dot")) {
              const pm = num(mt, "per-minute");
              if (pm > 0) tempo = pm;
            }
          }
          const snd = kid(el, "sound");
          if (snd && snd.a.tempo && tempo === null) tempo = Number(snd.a.tempo);
        } else if (el.n === "sound") {
          if (el.a.tempo && tempo === null) tempo = Number(el.a.tempo);
        } else if (el.n === "harmony") {
          note("harmony");
        } else if (el.n === "barline") {
          if (kid(el, "repeat") || kid(el, "ending")) note("repeats");
        } else if (el.n === "note") {
          const isChord = !!kid(el, "chord");
          const dur = Math.max(0, num(el, "duration") || 0);
          const voice = txt(el, "voice") || "1";
          const staffNo = Number(txt(el, "staff") || 1);
          const start = isChord && lastChordHead[voice] ? lastChordHead[voice].startDiv : pos;
          if (!isChord) { pos += dur; maxPos = Math.max(maxPos, pos); }
          if (kid(el, "grace")) { note("grace"); continue; }
          if (kid(el, "cue")) continue;
          if (kids(el, "lyric").length) note("lyrics");
          const nots = kids(el, "notations");
          for (const n of nots) {
            if (kids(n, "ornaments").length || kids(n, "fermata").length || kids(n, "dynamics").length || kids(n, "technical").length) note("dynamics");
            for (const ar of kids(n, "articulations")) if (ar.c.some((x) => x.n !== "staccato")) note("dynamics");
          }
          if (kid(el, "rest")) continue;
          if (kid(el, "unpitched")) { note("unpitched"); continue; }
          const pt = kid(el, "pitch");
          if (!pt) continue;
          if (!(staffNo in staffMap)) continue;   // a tab staff, or a third staff
          const s = staffMap[staffNo];
          if (!(s in mainVoice)) mainVoice[s] = voice;
          if (mainVoice[s] !== voice) { note("voices"); continue; }
          // the pitch
          const step = STEPS[txt(pt, "step").toUpperCase()];
          let alter = kid(pt, "alter") ? num(pt, "alter") : 0;
          const octave = num(pt, "octave");
          if (step === undefined || !Number.isInteger(octave) || !Number.isFinite(alter)) { note("range"); continue; }
          if (!Number.isInteger(alter)) { note("microtone"); alter = Math.round(alter); }
          const p = [step, octave, alter];
          if (!S.validPitch(p) || S.midiOf(p) < 0 || S.midiOf(p) > 127) { note("range"); continue; }
          const tieStart = kids(el, "tie").some((x) => x.a.type === "start") || nots.some((n) => kids(n, "tied").some((x) => x.a.type === "start"));
          const st = nots.some((n) => kids(n, "articulations").some((ar) => !!kid(ar, "staccato")));
          const slurSt = [], slurSp = [];
          for (const n of nots) for (const sl of kids(n, "slur")) {
            const no = sl.a.number || "1";
            if (sl.a.type === "start") slurSt.push({ no, placement: sl.a.placement || "" });
            else if (sl.a.type === "stop") slurSp.push({ no });
          }
          if (isChord && lastChordHead[voice] && lastChordHead[voice].s === s) {
            const head = lastChordHead[voice];
            if (head.raw) {
              if (dur !== head.durDiv) note("chordLength");
              if (head.raw.p.length >= S.LIMITS.pitches) { note("chordSize"); continue; }
              if (!head.raw.p.some((q) => S.midiOf(q) === S.midiOf(p))) head.raw.p.push(p);
              if (tieStart) head.raw.tie = true;
              head.raw.slurStart.push(...slurSt);
              head.raw.slurStop.push(...slurSp);
            }
            continue;
          }
          // tuplets: only triplets (3 in the time of 2), whatever their length happens to be in ticks
          // (a quintuplet 16th can be exactly as long as a triplet 16th at some divisions)
          const tm = kid(el, "time-modification");
          const badTuplet = !!tm && !(num(tm, "actual-notes") === 3 && num(tm, "normal-notes") === 2);
          const r = { s, startDiv: start, durDiv: dur, p: [p], tie: tieStart, st, slurStart: slurSt, slurStop: slurSp, badTuplet };
          raw.push(r);
          lastChordHead[voice] = { startDiv: start, durDiv: dur, s, raw: r };
        }
      }

      // this bar's time and key (stored only when they change)
      const len = S.measureTicks(time);
      const toTicks = (dv) => (dv * PPQ) / divisions;
      // a pickup (first bar, shorter than the time signature): its notes go at the end of a full bar
      let shift = 0;
      const contentTicks = toTicks(maxPos);
      if (mi === 0 && (mx.a.implicit === "yes" || contentTicks < len - 1e-6) && contentTicks > 0 && raw.length) {
        shift = len - contentTicks;
        note("pickup");
      }
      const fm = {
        time: lastTime && lastTime[0] === time[0] && lastTime[1] === time[1] ? null : time.slice(),
        key: lastKey === key ? null : key,
        notes: [],
      };
      lastTime = time.slice(); lastKey = key;

      for (const r of raw) {
        const t0 = toTicks(r.startDiv) + shift, d0 = toTicks(r.durDiv);
        const t = Math.round(t0), d = Math.round(d0);
        // positions and lengths on the Score's grid (20 ticks); anything finer is a rhythm it can't write
        if (r.badTuplet || Math.abs(t - t0) > 1e-6 || Math.abs(d - d0) > 1e-6 || t % 20 !== 0 || d % 20 !== 0 || d <= 0) { note("rhythm"); r.dropped = true; continue; }
        if (t >= len || t + d > len) { note("overfull"); r.dropped = true; continue; }
        let pieces;
        if (S.DURS.includes(d) && (!S.isTriplet(d) || S.tripletStart(t, d) !== null)) pieces = [{ t, d }];
        else if (S.isTriplet(d)) pieces = null;
        else {
          pieces = S.notePieces(t, d, len, time).pieces;
          if (!pieces.length || pieces.some((x) => !S.DURS.includes(x.d) || S.isTriplet(x.d))) pieces = null;
        }
        if (!pieces) { note("rhythm"); r.dropped = true; continue; }
        const p = r.p.slice(0, S.LIMITS.pitches);
        pieces.forEach((pc, k) => {
          const fn = { t: pc.t, d: pc.d, p, tie: k < pieces.length - 1 ? true : !!r.tie };
          if (r.st && k === 0) fn.st = true;
          if (r.s === 1) fn.s = 1;
          fm.notes.push(fn);
        });
        totalNotes += pieces.length;
        if (totalNotes > S.LIMITS.notes) return { ok: false, error: `That piece has more than ${S.LIMITS.notes} notes; the Score holds up to ${S.LIMITS.notes}.` };
        r.at = [mi, t].concat(r.s === 1 ? [1] : []);
        r.endAt = [mi, pieces[pieces.length - 1].t].concat(r.s === 1 ? [1] : []);
      }
      // slurs: start on one note, stop on a later one (the same number, on the same staff)
      for (const r of raw) {
        for (const sp of r.slurStop) {
          const k = sp.no + "/" + r.s;
          const open = slurOpen[k];
          if (!open) continue;
          delete slurOpen[k];
          if (open.dropped || r.dropped || !r.endAt) { note("slurs"); continue; }
          const side = open.placement === "above" ? -1 : open.placement === "below" ? 1 : 0;
          if (slurs.length < S.LIMITS.slurs && (open.at[0] < r.endAt[0] || open.at[1] < r.endAt[1])) slurs.push({ a: open.at, b: r.endAt, h: 0, side, o: [] });
        }
        for (const ss of r.slurStart) {
          // a slur still open with the same number never ended on a note that was kept
          if (slurOpen[ss.no + "/" + r.s]) note("slurs");
          slurOpen[ss.no + "/" + r.s] = { at: r.at, dropped: !!r.dropped, placement: ss.placement };
        }
      }
      fileMeasures.push(fm);
    }
    // slurs that never ended (on a grace note, or another left-out note) are left out too
    const unclosed = Object.keys(slurOpen).length;
    if (unclosed) note("slurs", unclosed);
    if (transposing) note("transposing");

    let title = "";
    const work = kid(root, "work");
    title = (work && txt(work, "work-title")) || txt(root, "movement-title") || "";
    title = title.replace(/\s+/g, " ").trim().slice(0, S.LIMITS.title);

    const file = { format: "canduet-score", version: 1, meta: { clef, instrument, title }, measures: fileMeasures, slurs };
    const notices = Object.keys(NOTICE_TEXT).filter((k) => counts[k]).map((k) => NOTICE_TEXT[k](counts[k], extra));
    if (tempo !== null && !(tempo >= 20 && tempo <= 300)) tempo = null;
    return { ok: true, file, notices, tempo: tempo === null ? null : Math.round(tempo), counts, parts: partList, part: choice };
  }

  // A file's bytes -> {ok, file, notices, tempo} or {ok: false, error}: .mxl (zip), MusicXML text,
  // or CanDuet's own .score.json.
  async function readScoreFile(bytes, name) {
    const b = bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes);
    if (b.length > MAX_TEXT) return { ok: false, error: "That file is too big to be a score." };
    let text;
    try {
      text = isZip(b) ? await unzipMxl(b) : decodeText(b);
    } catch (e) {
      return { ok: false, error: e.message === "too big" ? "That file is too big to be a score." : "That compressed MusicXML (.mxl) file couldn't be read." };
    }
    const head = text.replace(/^﻿/, "").trimStart();
    if (head.startsWith("<")) { const r = fromMusicXML(text); if (r.ok) r.text = text; return r; }
    try {
      const json = JSON.parse(text);
      return { ok: true, file: json, notices: [], tempo: null };
    } catch (e) {
      return { ok: false, error: /\.(musicxml|xml|mxl)$/i.test(name || "") ? "That file isn't valid MusicXML." : "That file isn't a CanDuet score or MusicXML." };
    }
  }

  return { parseXml, decodeText, unzipMxl, fromMusicXML, readScoreFile };
});
