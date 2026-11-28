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
        const attrs = Object.create(null);   // names from the file are never prototype keys (QA T-094)
        let nattrs = 0;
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
          if (nattrs < 64 && !(an in attrs)) { attrs[an] = decodeEntities(text.slice(k + 1, e)); nattrs++; }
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
    // older exports declare Latin-1 / Windows-1252 (QA T-094: accented titles came out as U+FFFD)
    const head = String.fromCharCode.apply(null, b.subarray(0, 200));
    const enc = /^\s*<\?xml[^>]*encoding\s*=\s*["']([A-Za-z0-9_.:-]+)["']/.exec(head);
    if (enc && /^(iso-8859-1|iso_8859-1|latin-?1|windows-1252|cp1252|us-ascii)$/i.test(enc[1])) return new TextDecoder("windows-1252").decode(b);
    return new TextDecoder("utf-8").decode(b);
  }

  const isZip = (b) => b.length >= 4 && b[0] === 0x50 && b[1] === 0x4b && b[2] === 3 && b[3] === 4;

  // Inflates in 16 KB slices and stops as soon as the output passes the limit. (Chromium inflates a
  // whole written chunk before the reader sees any of it, so writing everything at once let a 4 MB
  // zip bomb grow to 4 GB before the check: QA T-094.)
  async function inflateRaw(data, limit) {
    if (typeof DecompressionStream !== "function") throw new Error("can't unzip here");
    const ds = new DecompressionStream("deflate-raw");
    const writer = ds.writable.getWriter();
    const reader = ds.readable.getReader();
    let stop = false;
    (async () => {
      try {
        for (let o = 0; o < data.length && !stop; o += 16384) {
          await writer.ready;
          if (stop) break;
          await writer.write(data.subarray(o, o + 16384));
        }
        if (!stop) await writer.close();
      } catch (e) { /* the reader stopped, or the data is broken: the read loop reports it */ }
    })();
    const parts = [];
    let total = 0;
    for (;;) {
      const { value, done } = await reader.read();
      if (done) break;
      total += value.length;
      if (total > limit) {
        stop = true;
        reader.cancel().catch(() => {});
        writer.abort().catch(() => {});
        throw new Error("too big");
      }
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
      if (f.usize > MAX_TEXT) throw new Error("too big");   // what the zip says; inflating checks again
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
    grandClefs: () => "The two staves are shown with treble and bass clefs; the notes are as written.",
    staves: () => "Only the first two staves were opened.",
    tab: () => "Tab isn't shown yet: the notes are on the staff.",
    voices: (n) => `${n} note${n > 1 ? "s" : ""} in a second voice on the same staff ${n > 1 ? "were" : "was"} left out (one rhythm per staff).`,
    rhythm: (n) => `${n} note${n > 1 ? "s" : ""} in rhythms the Score can't write (such as quintuplets) ${n > 1 ? "were" : "was"} left out.`,
    overfull: (n) => `${n} note${n > 1 ? "s" : ""} past the end of a bar ${n > 1 ? "were" : "was"} left out.`,
    grace: (n) => `${n} grace note${n > 1 ? "s were" : " was"} left out.`,
    cue: (n) => `${n} cue note${n > 1 ? "s were" : " was"} left out.`,
    unpitched: (n) => `${n} drum note${n > 1 ? "s were" : " was"} left out.`,
    microtone: (n) => `${n} quarter-tone note${n > 1 ? "s were" : " was"} rounded to the nearest semitone.`,
    range: (n) => `${n} note${n > 1 ? "s" : ""} out of range ${n > 1 ? "were" : "was"} left out.`,
    lyrics: () => "Lyrics aren't shown.",
    dynamics: () => "Dynamics and other markings (accents, fermatas, pedal, 8va, text) aren't shown.",
    harmony: () => "Chord symbols aren't shown yet.",
    repeats: () => "Repeat signs, endings, D.C., D.S. and codas aren't shown: the music plays straight through once.",
    pickup: () => "The pickup bar is shown as a full bar, with rests before the notes.",
    clefChange: () => "Clef changes aren't shown: each staff keeps its first clef.",
    octaveClef: () => "The octave-down treble clef (guitar) is shown as a plain treble clef for now; the notes are as written.",
    transposing: () => "This part is for a transposing instrument: it's shown and played at written pitch.",
    chordLength: (n) => `${n} chord note${n > 1 ? "s" : ""} of a different length than the rest of the chord ${n > 1 ? "were" : "was"} given the chord's length.`,
    chordTie: (n) => `${n} chord${n > 1 ? "s" : ""} with only some notes tied ${n > 1 ? "are" : "is"} tied on every note held over.`,
    chordSize: (n) => `${n} chord note${n > 1 ? "s" : ""} beyond ${S.LIMITS.pitches} in one chord ${n > 1 ? "were" : "was"} left out.`,
    slurs: (n) => `${n} slur${n > 1 ? "s" : ""} on notes that were left out (or past the Score's ${S.LIMITS.slurs}) ${n > 1 ? "were" : "was"} left out too.`,
  };

  // a written length in ticks from <type> and <dot> (for triplets, whose <duration> is often rounded)
  const TYPE_TICKS = { whole: 1920, half: 960, quarter: 480, eighth: 240, "16th": 120, "32nd": 60 };
  // quarter notes per beat unit, for tempo marks in other units
  const UNIT_QUARTERS = { whole: 4, half: 2, quarter: 1, eighth: 0.5, "16th": 0.25 };

  // The first tempo in the piece: a metronome mark or <sound tempo>, in any part (the mark is
  // usually only in the top part, QA T-094), as quarter notes a minute.
  function findTempo(parts) {
    for (const part of parts) {
      for (const m of kids(part, "measure")) {
        for (const el of m.c) {
          const snds = el.n === "sound" ? [el] : el.n === "direction" ? kids(el, "sound") : [];
          if (el.n === "direction") {
            for (const dt of kids(el, "direction-type")) {
              const mt = kid(dt, "metronome");
              const unit = mt && UNIT_QUARTERS[txt(mt, "beat-unit")];
              const pm = mt ? num(mt, "per-minute") : NaN;
              if (unit && pm > 0) return pm * unit * (kid(mt, "beat-unit-dot") ? 1.5 : 1);
            }
          }
          for (const s of snds) if (s.a.tempo && Number(s.a.tempo) > 0) return Number(s.a.tempo);
        }
      }
    }
    return null;
  }

  // opts.part: which part to open, an index into `parts` (the parts with notes); the first by default.
  // The result lists `parts` ({name}) so the page can offer a choice.
  function fromMusicXML(text, opts = {}) {
    let root;
    try { root = parseXml(text); } catch (e) { return { ok: false, error: e.message === "too big" ? "That file is too big to be a score." : "That file isn't valid MusicXML." }; }
    if (root.n === "score-timewise") return { ok: false, error: "This MusicXML is laid out bar by bar (timewise). Export it from your notation program again as ordinary (partwise) MusicXML." };
    if (root.n !== "score-partwise") return { ok: false, error: "That file isn't a MusicXML score." };

    // every map keyed by something from the file has no prototype (QA T-094: id="constructor")
    const map = () => Object.create(null);
    const counts = map();
    const extra = {};
    const note = (k, n = 1) => { counts[k] = (counts[k] || 0) + n; };

    // the part: the first that has a pitched note, or the one asked for
    const parts = kids(root, "part");
    if (!parts.length) return { ok: false, error: "That MusicXML has no music in it." };
    const names = map(), programs = map(), sounds = map();
    for (const sp of kids(kid(root, "part-list"), "score-part")) {
      names[sp.a.id] = txt(sp, "part-name") || txt(sp, "part-abbreviation");
      const mp = num(kid(sp, "midi-instrument"), "midi-program");
      if (Number.isInteger(mp)) programs[sp.a.id] = mp;
      sounds[sp.a.id] = txt(kid(sp, "score-instrument"), "instrument-sound");
    }
    const hasPitch = (p) => kids(p, "measure").some((m) => kids(m, "note").some((n) => kid(n, "pitch")));
    const pitched = parts.filter(hasPitch);
    if (!pitched.length) return { ok: false, error: "That MusicXML has no pitched notes (drums only?)." };
    const choice = Number.isInteger(opts.part) && opts.part >= 0 && opts.part < pitched.length ? opts.part : 0;
    const part = pitched[choice];
    const nameOf = (p) => String(names[p.a.id] || "").trim();
    const partList = pitched.map((p, i) => ({ name: nameOf(p).slice(0, 60) || "Part " + (i + 1) }));
    if (parts.length > 1) { note("parts", parts.length - 1); extra.name = partList[choice].name; }

    const measuresXml = kids(part, "measure");
    if (measuresXml.length > S.LIMITS.measures) return { ok: false, error: `That piece has ${measuresXml.length} bars; the Score holds up to ${S.LIMITS.measures}.` };
    if (!measuresXml.length) return { ok: false, error: "That MusicXML has no bars in it." };

    // first pass: which staves hold notation (not tab or drums), their clefs, and each staff's main
    // voice (the one with the most notes; QA T-094: not just the first one heard)
    const clefOf = map();   // staff number -> sign
    let staffCount = 1, octaveClef = false;
    const voiceCount = map();   // staff number -> voice -> notes
    for (const m of measuresXml) {
      for (const el of m.c) {
        if (el.n === "attributes") {
          if (kid(el, "staves")) staffCount = Math.max(staffCount, num(el, "staves") || 1);
          for (const c of kids(el, "clef")) {
            const nb = String(Number(c.a.number || 1));
            const sign = txt(c, "sign").toUpperCase();
            if (!(nb in clefOf)) clefOf[nb] = sign;
            else if (clefOf[nb] !== sign) note("clefChange");
            if (Number(txt(c, "clef-octave-change")) === -1 && sign === "G") octaveClef = true;
          }
        } else if (el.n === "note" && kid(el, "pitch") && !kid(el, "grace") && !kid(el, "cue")) {
          const nb = String(Number(txt(el, "staff") || 1));
          const v = txt(el, "voice") || "1";
          const vc = voiceCount[nb] || (voiceCount[nb] = map());
          vc[v] = (vc[v] || 0) + 1;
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
    const staffMap = map();   // MusicXML staff number -> 0 or 1
    notation.slice(0, 2).forEach((nb, i) => { staffMap[nb] = i; });
    const two = notation.length >= 2;
    if (two) {
      const a = clefOf[notation[0]] || "G", b = clefOf[notation[1]] || "G";
      if (a !== "G" || b !== "F") note(a === "C" || b === "C" ? "cClef" : "grandClefs");
    } else if (clefOf[notation[0]] === "C") note("cClef");
    const clef = two ? "piano" : (clefOf[notation[0]] === "F" ? "bass" : "treble");
    if (octaveClef) note("octaveClef");
    const mainVoice = map();   // our staff -> MusicXML voice
    notation.slice(0, 2).forEach((nb, i) => {
      const vc = voiceCount[nb];
      if (!vc) return;
      mainVoice[i] = Object.keys(vc).sort((x, y) => vc[y] - vc[x] || (Number(x) - Number(y)) || (x < y ? -1 : 1))[0];
    });
    // the sound: General MIDI program if the file gives one, else the instrument or part name
    // (QA T-094: a choir's "Bass" isn't a bass guitar)
    const prog = programs[part.a.id], snd = String(sounds[part.a.id] || ""), pname = nameOf(part).toLowerCase();
    const instrument = Number.isInteger(prog) ? (prog >= 33 && prog <= 40 ? "bass" : prog >= 25 && prog <= 32 ? "guitar" : "piano")
      : /^pluck\.bass/.test(snd) ? "bass" : /^pluck\.guitar/.test(snd) ? "guitar"
      : /\b(bass guitar|electric bass|acoustic bass|fretless bass)\b/.test(pname) ? "bass" : /guitar/.test(pname) ? "guitar" : "piano";

    // second pass: the notes. Positions are in ticks, converted with the divisions in force at each
    // element (QA T-094: divisions can change inside a bar).
    let divisions = 1, time = [4, 4], key = 0, transposing = false;
    const fileMeasures = [];
    const slurOpen = map();    // number + staff -> {at, dropped, placement}
    const slurs = [];
    let totalNotes = 0;
    let lastTime = null, lastKey = null;
    const ticksOf = (dv) => (dv * PPQ) / divisions;
    const near = (x, tol) => { const r = Math.round(x / 20) * 20; return Math.abs(r - x) <= tol ? r : null; };

    for (let mi = 0; mi < measuresXml.length; mi++) {
      const mx = measuresXml[mi];
      let pos = 0, maxPos = 0;   // ticks
      const raw = [];   // {s, t, d, p: [], tie, tieAll, st, slurStart: [], slurStop: [], tol}
      const lastChordHead = map();   // voice -> the note a <chord/> joins (raw null when it was left out)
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
          pos = Math.max(0, pos - ticksOf(Math.max(0, num(el, "duration") || 0)));
        } else if (el.n === "forward") {
          pos += ticksOf(Math.max(0, num(el, "duration") || 0));
          maxPos = Math.max(maxPos, pos);
        } else if (el.n === "direction") {
          for (const dt of kids(el, "direction-type")) {
            if (["dynamics", "words", "wedge", "octave-shift", "pedal", "rehearsal", "bracket", "dashes"].some((x) => kid(dt, x))) note("dynamics");
            if (kid(dt, "segno") || kid(dt, "coda")) note("repeats");
          }
          for (const s of kids(el, "sound")) if (s.a.dacapo || s.a.dalsegno || s.a.tocoda || s.a.segno || s.a.coda || s.a.fine) note("repeats");
        } else if (el.n === "sound") {
          if (el.a.dacapo || el.a.dalsegno || el.a.tocoda || el.a.segno || el.a.coda || el.a.fine) note("repeats");
        } else if (el.n === "harmony") {
          note("harmony");
        } else if (el.n === "figured-bass") {
          note("dynamics");
        } else if (el.n === "barline") {
          if (kid(el, "repeat") || kid(el, "ending") || kid(el, "segno") || kid(el, "coda")) note("repeats");
        } else if (el.n === "note") {
          const isChord = !!kid(el, "chord");
          const durDiv = Math.max(0, num(el, "duration") || 0);
          const dur = ticksOf(durDiv);
          const voice = txt(el, "voice") || "1";
          const staffNo = String(Number(txt(el, "staff") || 1));
          const head = isChord ? lastChordHead[voice] : null;
          const start = head ? head.start : pos;
          if (!isChord) {
            pos += dur;
            maxPos = Math.max(maxPos, pos);
            // until it's kept, a note's chord members have nothing to join (QA T-094: a left-out head
            // made its chord join the note before)
            lastChordHead[voice] = { start, dur, s: -1, raw: null };
          }
          if (kid(el, "grace")) { note("grace"); continue; }
          if (kid(el, "cue")) { note("cue"); continue; }
          if (kids(el, "lyric").length) note("lyrics");
          const nots = kids(el, "notations");
          for (const n of nots) {
            if (kids(n, "ornaments").length || kids(n, "fermata").length || kids(n, "dynamics").length || kids(n, "technical").length || kids(n, "arpeggiate").length || kids(n, "glissando").length) note("dynamics");
            for (const ar of kids(n, "articulations")) if (ar.c.some((x) => x.n !== "staccato")) note("dynamics");
          }
          if (kid(el, "rest")) continue;
          if (kid(el, "unpitched")) { note("unpitched"); continue; }
          const pt = kid(el, "pitch");
          if (!pt) continue;
          if (!(staffNo in staffMap)) continue;   // a tab staff, or a third staff
          const s = staffMap[staffNo];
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
            const no = String(sl.a.number || "1");
            if (sl.a.type === "start") slurSt.push({ no, placement: sl.a.placement || "" });
            else if (sl.a.type === "stop") slurSp.push({ no });
          }
          if (isChord) {
            // a chord note joins the note it belongs to; if that one was left out, so is this one
            if (!head || !head.raw || head.s !== s) continue;
            if (durDiv && Math.abs(dur - head.dur) > 1e-6) note("chordLength");
            if (head.raw.p.length >= S.LIMITS.pitches) { note("chordSize"); continue; }
            if (!head.raw.p.some((q) => S.midiOf(q) === S.midiOf(p))) head.raw.p.push(p);
            if (tieStart) head.raw.tie = true; else head.raw.tieAll = false;
            head.raw.slurStart.push(...slurSt);
            head.raw.slurStop.push(...slurSp);
            continue;
          }
          // tuplets: only triplets (3 in the time of 2), whatever their length happens to be in ticks
          // (a quintuplet 16th can be exactly as long as a triplet 16th at some divisions). A
          // triplet's length comes from its written type when there is one, since exporters round
          // its <duration> (QA T-094: 85/85/86 at 256 divisions).
          const tm = kid(el, "time-modification");
          const badTuplet = !!tm && !(num(tm, "actual-notes") === 3 && num(tm, "normal-notes") === 2);
          let d = dur;
          const tt = TYPE_TICKS[txt(el, "type")];
          if (tm && !badTuplet && tt) d = (tt * 2) / 3 * (kids(el, "dot").length === 1 ? 1.5 : 1);
          const r = { s, t: start, d, p: [p], tie: tieStart, tieAll: tieStart, st, slurStart: slurSt, slurStop: slurSp, badTuplet, tol: Math.max(1e-6, PPQ / divisions) };
          raw.push(r);
          lastChordHead[voice] = { start, dur, s, raw: r };
        }
      }

      const len = S.measureTicks(time);
      // a pickup (the first bar, marked implicit and shorter than the time signature): its notes go
      // at the end of a full bar
      let shift = 0;
      if (mi === 0 && mx.a.implicit === "yes" && maxPos > 0 && maxPos < len - 1e-6 && raw.length) {
        shift = len - maxPos;
        note("pickup");
      }
      // this bar's time and key (stored only when they change)
      const fm = {
        time: lastTime && lastTime[0] === time[0] && lastTime[1] === time[1] ? null : time.slice(),
        key: lastKey === key ? null : key,
        notes: [],
      };
      lastTime = time.slice(); lastKey = key;

      for (const r of raw) {
        if (r.tie && !r.tieAll && r.p.length > 1) note("chordTie");
        // positions and lengths on the Score's grid (20 ticks), allowing one division of rounding;
        // anything else is a rhythm it can't write
        const t = near(r.t + shift, r.tol), d = near(r.d, r.tol);
        if (r.badTuplet || t === null || d === null || d <= 0) { note("rhythm"); r.dropped = true; continue; }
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
          if (!(open.at[0] < r.endAt[0] || open.at[1] < r.endAt[1])) continue;   // starts and ends on one note
          if (slurs.length >= S.LIMITS.slurs) { note("slurs"); continue; }
          slurs.push({ a: open.at, b: r.endAt, h: 0, side, o: [] });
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
    let tempo = findTempo([part].concat(parts.filter((p) => p !== part)));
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
