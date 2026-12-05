// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios
//
// CanDuet Board sharing (T-103, owner 2026-12-05: "we should be able to both see and draw on it").
// Stage 2 of workspace-model.js: the same operations, sent to everyone in the lesson over the app's
// peer channel (the one the Score uses). No DOM; the page gives it a few callbacks.
//
// Wire: the app carries strings of at most PART characters. Each is JSON:
//   {k:"op", op, s?}             one operation (s: 1 when it's part of a snapshot)
//   {k:"hello"}                  "I just opened the Board": everyone answers with a snapshot
//   {k:"snap", snap}             what was removed, and the clock (the rest of a snapshot follows as "op"s)
//   {k:"dig", h, n}              fingerprint of what I see, every few seconds: if yours differs, send a snapshot
//   {k:"need", keys}             "I don't have these pictures": whoever has one sends it
//   {k:"file", key, data}        a picture (a data: URL, already made small by the page)
//   {k:"part", id, i, n, s}      a piece of a longer message (s = a slice of its JSON)
// Messages from the network are checked before use; the model checks every operation again.
(function (root, factory) {
  if (typeof module === "object" && module.exports) module.exports = factory();
  else root.CanDuetBoardSync = factory();
})(typeof self !== "undefined" ? self : this, function () {
  "use strict";

  const PART = 2600;                  // characters per message (the app's limit is 3000)
  const HOST = 2900;                  // and as the page hands it to the app, escaped once more (QA T-103)
  const MAX_FILE = 1024 * 1024;       // a picture as a data URL, at most
  const MAX_PARTS = Math.ceil((MAX_FILE + 400) / 600) + 2;
  const MAX_BUFFERED = 6 * 1024 * 1024;   // characters of unfinished messages kept, all senders
  // removals and clears a student can only make with their own name (QA T-103)
  const NEEDS_AUTHOR = { removeCard: 1, removeMark: 1, clearMarks: 1, reset: 1 };
  const fits = (s) => s.length <= PART && JSON.stringify({ t: "peer", d: s }).length <= HOST;
  const KEY_RE = /^[A-Za-z0-9_.:-]{1,64}$/;
  const DATA_RE = /^data:image\/(png|jpeg|webp|gif);base64,[A-Za-z0-9+/=]+$/;

  // a short fingerprint of the model's digest (FNV-1a, 32 bits, as hex)
  function hash(text) {
    let h = 0x811c9dc5;
    for (let i = 0; i < text.length; i++) { h ^= text.charCodeAt(i); h = Math.imul(h, 0x01000193) >>> 0; }
    return h.toString(16);
  }

  // a long JSON string in pieces that each fit one message
  function split(json, id) {
    if (fits(json)) return [json];
    // each piece measured as it reaches the app: escaped inside the part, and again when the page
    // wraps it for the app (a quote ends up four characters long)
    const size = PART - 120;   // room for the wrapper
    const pieces = [];
    for (let pos = 0; pos < json.length;) {
      let piece = json.slice(pos, pos + size);
      let len;
      while ((len = JSON.stringify(JSON.stringify(piece)).length) > size && piece.length > 1) {
        piece = piece.slice(0, Math.max(1, Math.floor(piece.length * size / len) - 2));
      }
      pieces.push(piece);
      pos += piece.length;
    }
    const n = pieces.length;
    return pieces.map((s, i) => JSON.stringify({ k: "part", id, i, n, s }));
  }

  // puts pieces back together, per sender; forgets unfinished ones after a while
  function createJoiner(now) {
    const open = new Map();   // from + "/" + id -> { from, n, got, parts, t, chars }
    let buffered = 0;
    const drop = (k) => { const v = open.get(k); if (v) { buffered -= v.chars; open.delete(k); } };
    function join(from, m) {
      const t = now();
      for (const [k, v] of open) if (t - v.t > 30000) drop(k);
      if (typeof m.id !== "string" || m.id.length > 64 || !Number.isInteger(m.n) || m.n < 2 || m.n > MAX_PARTS
          || !Number.isInteger(m.i) || m.i < 0 || m.i >= m.n || typeof m.s !== "string" || m.s.length > PART) return null;
      const key = from + "/" + m.id;
      let v = open.get(key);
      if (!v) {
        // many half-received messages (pieces lost on the way): the oldest is given up, never the
        // new one; at most 64 per sender and 256 in all (the memory is capped below)
        const mine = [...open.entries()].filter(([, x]) => x.from === from);
        if (mine.length >= 64) drop(mine[0][0]);
        if (open.size >= 256) drop(open.keys().next().value);
        v = { from, n: m.n, got: 0, parts: new Array(m.n), t, chars: 0 };
        open.set(key, v);
      }
      if (v.n !== m.n || v.parts[m.i] !== undefined) return null;
      // a cap on what's kept for unfinished messages (QA T-103): the oldest others go first
      while (buffered + m.s.length > MAX_BUFFERED && open.size > 1) drop([...open.keys()].find((k) => k !== key));
      v.parts[m.i] = m.s; v.got++; v.t = t; v.chars += m.s.length; buffered += m.s.length;
      if (v.got < v.n) return null;
      drop(key);
      return v.parts.join("");
    }
    // pieces are still arriving from someone: a picture is probably on its way
    join.busy = () => { const t = now(); for (const v of open.values()) if (t - v.t < 3000) return true; return false; };
    join.buffered = () => buffered;
    return join;
  }

  // W: workspace-model; opts: { state, post(string), apply(op, role) -> changed, merge(snap, role) -> changed,
  //   files: Map key -> { url }, gotFile(key, dataUrl), changed(), now() }
  function createSync(W, opts) {
    const now = opts.now || (() => Date.now());
    const joiner = createJoiner(now);
    const queue = [];              // strings waiting to go out (paced by pump)
    let msgCounter = 0;
    let lastSnapAt = -1e9, snapWanted = false;
    let snapEvery = 4000;          // doubles while the other side's board doesn't change, up to 20 s (QA T-103)
    let lastPeerHash = "";
    const asked = new Map();       // file key -> when we last asked for it
    const sentFile = new Map();    // file key + "/" + who asked -> when we last sent it to them

    function out(obj) {
      const json = JSON.stringify(obj);
      const id = "m" + (++msgCounter) + Math.random().toString(36).slice(2, 6);
      for (const s of split(json, id)) queue.push(s);
    }
    // the page calls this every 50 ms or so: about `perTick` messages per 50 ms, also when the page's
    // timers run slower (a minimised window), at most 40 at once
    let lastPump = -1;
    function pump(perTick) {
      const t = now();
      const count = lastPump < 0 ? perTick : Math.min(Math.max(40, perTick), Math.max(perTick, Math.round(perTick * (t - lastPump) / 50)));
      lastPump = t;
      for (let i = 0; i < count && queue.length; i++) opts.post(queue.shift());
      return queue.length;
    }

    function fingerprint() { return hash(W.digest(opts.state)); }

    // the whole board, as one message per operation: on a lossy connection each repair round
    // brings over whatever arrived, instead of one huge message that is lost if any piece is
    function sendSnapshot(force, peerHash) {
      const t = now();
      if (queue.length > 40) { snapWanted = true; return false; }   // still sending: later
      if (force ? t - lastSnapAt < 1500 : t - lastSnapAt < snapEvery) { if (!force) snapWanted = true; return false; }
      if (!force) {
        // their board changed since the last one (it helped): keep going; stuck: slow down
        snapEvery = peerHash !== undefined && peerHash !== lastPeerHash ? 4000 : Math.min(20000, snapEvery * 2);
        if (peerHash !== undefined) lastPeerHash = peerHash;
      }
      lastSnapAt = t; snapWanted = false;
      const snap = W.snapshot(opts.state);
      out({ k: "snap", snap: { v: snap.v, clock: snap.clock, ops: [], removed: snap.removed } });
      for (const op of snap.ops) out({ k: "op", op, s: 1 });   // s: part of a snapshot (nobody is sending its pictures)
      return true;
    }

    function missingFiles() {
      const keys = [];
      for (const c of Object.values(opts.state.cards)) {
        if (c.file && !opts.files.has(c.file) && keys.length < 40) keys.push(c.file);
      }
      return keys;
    }
    // a picture whose card just arrived is usually on its way right behind it: ask only if it hasn't
    // come in 10 s (soon = false after a snapshot: then nobody is sending it)
    const missingSince = new Map();
    function askForFiles(soon) {
      const t = now();
      if (soon && joiner.busy()) return;   // pieces still arriving: give them time
      const keys = missingFiles().filter((k) => {
        if (!missingSince.has(k)) missingSince.set(k, t);
        if (soon && t - missingSince.get(k) < 10000) return false;
        return !asked.has(k) || t - asked.get(k) > 8000;
      });
      if (!keys.length) return;
      keys.forEach((k) => asked.set(k, t));
      out({ k: "need", keys });
    }
    function sendFile(key, forWhom) {
      const f = opts.files.get(key);
      if (!f || typeof f.data !== "string") return;   // only pictures this computer made small
      const t = now(), k = key + "/" + (forWhom || "");
      if (queue.length > 2000) return;   // asked for too much at once: they'll ask again
      if (sentFile.has(k) && t - sentFile.get(k) < 5000) return;   // they asked again before it could arrive
      if (sentFile.size > 500) sentFile.clear();
      sentFile.set(k, t);
      out({ k: "file", key, data: f.data });
    }

    // one of my own operations, already applied here
    function sendOp(op) {
      out({ k: "op", op });
      // a new picture of mine goes out right after its card
      if (op.type === "addCard" && op.card && op.card.file) sendFile(op.card.file);
    }

    // a message from the network; role: what the app says the sender is ("teacher" | "student")
    function receive(from, text, role) {
      if (typeof text !== "string" || text.length > PART + 200) return;
      let m;
      try { m = JSON.parse(text); } catch (_) { return; }
      if (!m || typeof m !== "object" || Array.isArray(m)) return;
      if (m.k === "part") {
        const whole = joiner(String(from), m);
        if (whole === null) return;
        try { m = JSON.parse(whole); } catch (_) { return; }
        if (!m || typeof m !== "object" || m.k === "part") return;
      }
      switch (m.k) {
        case "op":
          if (!m.op || typeof m.op !== "object" || Array.isArray(m.op)) break;
          // a student removes, clears and renames only as themselves (QA T-103); a snapshot only adds and moves
          if (role !== "teacher" && NEEDS_AUTHOR[m.op.type] && (m.s === 1 || m.op.by !== String(from))) break;
          if (role !== "teacher" && m.op.type === "updateCard" && m.op.changes && typeof m.op.changes === "object"
              && Object.prototype.hasOwnProperty.call(m.op.changes, "name") && (m.s === 1 || m.op.by !== String(from))) break;
          if (opts.apply({ ...m.op, role }, role)) {
            opts.changed();
            askForFiles(m.s !== 1);
          }
          break;
        case "hello":
          sendSnapshot(true);
          break;
        case "snap":
          if (opts.merge(m.snap, role, String(from))) opts.changed();
          askForFiles(false);
          break;
        case "dig":
          if (typeof m.h !== "string") break;
          if (m.h !== fingerprint()) sendSnapshot(false, m.h);
          else snapEvery = 4000;   // we agree again
          break;
        case "need":
          if (Array.isArray(m.keys)) m.keys.slice(0, 40).forEach((k) => { if (typeof k === "string" && KEY_RE.test(k)) sendFile(k, String(from)); });
          break;
        case "file":
          if (typeof m.key === "string" && KEY_RE.test(m.key) && !opts.files.has(m.key)
              && typeof m.data === "string" && m.data.length <= MAX_FILE && DATA_RE.test(m.data)) {
            asked.delete(m.key); missingSince.delete(m.key);
            opts.gotFile(m.key, m.data);
          }
          break;
      }
    }

    // every few seconds while others are in the lesson
    function tick() {
      if (snapWanted) sendSnapshot(false);
      out({ k: "dig", h: fingerprint() });
      askForFiles(true);
    }

    function hello() { out({ k: "hello" }); }

    return { sendOp, receive, tick, hello, pump, sendSnapshot, pending: () => queue.length };
  }

  return { PART, HOST, MAX_FILE, hash, split, createJoiner, createSync };
});
