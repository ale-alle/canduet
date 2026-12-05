// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios
// Run: node --test workspace-page/tests/
"use strict";

const test = require("node:test");
const assert = require("node:assert/strict");
const W = require("../workspace-model.js");
const S = require("../workspace-sync.js");

// a fake clock, and two (or more) computers joined by a network that can lose and reorder messages
function lesson(opts = {}) {
  let t = 0;
  const now = () => t;
  let seed = opts.seed || 1;
  const rand = () => { seed = (seed * 1103515245 + 12345) & 0x7fffffff; return seed / 0x7fffffff; };
  const people = [];
  function person(name, role) {
    const state = W.emptyState();
    const files = new Map();
    const p = { name, role, state, files, session: W.createSession(state, name, role), outbox: [] };
    p.sync = S.createSync(W, {
      state, files, now,
      post: (d) => p.outbox.push(d),
      apply: (op) => W.applyOp(state, op),
      merge: (snap, r) => W.mergeSnapshot(state, snap, r),
      changed: () => {},
      gotFile: (key, data) => files.set(key, { url: data }),
    });
    p.do = (op) => { assert.ok(W.applyOp(state, op)); p.sync.sendOp(op); return op; };
    people.push(p);
    return p;
  }
  // every message to everyone else; the teacher's app tells its page "student", a student's app believes "T|"
  function deliver(loss = opts.loss || 0) {
    let moved = 0;
    for (const p of people) {
      p.sync.pump(1e9);
      const batch = p.outbox.splice(0);
      if (opts.shuffle) batch.sort(() => rand() - 0.5);
      for (const d of batch) {
        assert.ok(d.length <= S.PART, "a message fits the app's limit");
        for (const q of people) {
          if (q === p || rand() < loss) continue;
          const role = q.role === "teacher" ? "student" : p.role;
          q.sync.receive(p.name, d, role);
          moved++;
        }
      }
    }
    return moved;
  }
  function settle(rounds = 60) {
    for (let i = 0; i < rounds; i++) {
      t += 3000;
      for (const p of people) p.sync.tick();
      deliver();
      deliver();
    }
  }
  return { person, deliver, settle, advance: (ms) => { t += ms; } };
}

const card = (over = {}) => ({ kind: "board", name: "Board 1", x: 0.1, y: 0.1, w: 0.45, aspect: 0.7, page: 1, hidden: false, file: null, ...over });
const stroke = (cardId, n = 3) => ({ card: cardId, kind: "pen", colour: "#47b0f8", points: Array.from({ length: n }, (_, i) => [i / n, (i % 7) / 7]) });
const picture = (kb) => "data:image/jpeg;base64," + "A".repeat(kb * 1024);

test("split and join give back the same text, in any order", () => {
  const text = JSON.stringify({ k: "snap", big: "x".repeat(20000) });
  const parts = S.split(text, "m1");
  assert.ok(parts.length > 5);
  for (const p of parts) assert.ok(p.length <= S.PART);
  const join = S.createJoiner(() => 0);
  let out = null;
  for (const p of parts.slice().reverse()) out = join("Ava", JSON.parse(p)) || out;
  assert.equal(out, text);
});

test("the joiner refuses pieces that don't add up", () => {
  const join = S.createJoiner(() => 0);
  assert.equal(join("x", { k: "part", id: "a", i: 5, n: 3, s: "" }), null);
  assert.equal(join("x", { k: "part", id: "a", i: 0, n: 1e9, s: "" }), null);
  assert.equal(join("x", { k: "part", id: "a", i: 0, n: 2, s: 7 }), null);
  // a second copy of a piece doesn't complete the message
  assert.equal(join("x", { k: "part", id: "b", i: 0, n: 2, s: "{" }), null);
  assert.equal(join("x", { k: "part", id: "b", i: 0, n: 2, s: "{" }), null);
  assert.equal(join("x", { k: "part", id: "b", i: 1, n: 2, s: "}" }), "{}");
});

test("what one draws, the other sees", () => {
  const L = lesson();
  const t = L.person("Ms Lee", "teacher"), s = L.person("Ava", "student");
  const c = t.do(t.session.addCard(card()));
  t.do(t.session.addMark(stroke(c.id)));
  L.deliver();
  s.do(s.session.addMark(stroke(c.id, 1500)));   // a long stroke: several messages
  L.deliver(); L.deliver();
  assert.equal(W.digest(t.state), W.digest(s.state));
  assert.equal(Object.keys(s.state.marks).length, 2);
});

test("a picture goes over in pieces and appears on the other side", () => {
  const L = lesson();
  const t = L.person("Ms Lee", "teacher"), s = L.person("Ava", "student");
  t.files.set("f.abc.1", { url: "blob:local", data: picture(300) });
  t.do(t.session.addCard(card({ kind: "image", name: "Scale.png", file: "f.abc.1" })));
  L.deliver(); L.deliver();
  assert.equal(Object.keys(s.state.cards).length, 1);
  assert.equal(s.files.get("f.abc.1").url, t.files.get("f.abc.1").data);
});

test("a board opened later gets everything so far, pictures too", () => {
  const L = lesson();
  const t = L.person("Ms Lee", "teacher");
  t.files.set("f.abc.1", { url: "blob:local", data: picture(40) });
  const c = t.do(t.session.addCard(card({ kind: "image", name: "Bars 9-16.png", file: "f.abc.1" })));
  for (let i = 0; i < 30; i++) t.do(t.session.addMark(stroke(c.id, 50)));
  L.deliver();   // nobody there yet: lost
  const s = L.person("Ava", "student");
  s.sync.hello();
  L.deliver(); L.deliver(); L.deliver(); L.deliver();
  assert.equal(W.digest(t.state), W.digest(s.state));
  assert.ok(s.files.has("f.abc.1"));
});

test("with lost and reordered messages, both sides end up the same", () => {
  for (const seed of [1, 2, 3, 4, 5]) {
    const L = lesson({ seed, loss: 0.2, shuffle: true });
    const t = L.person("Ms Lee", "teacher"), s = L.person("Ava", "student");
    t.files.set("f.t.1", { url: "blob:t", data: picture(60) });
    const c1 = t.do(t.session.addCard(card({ kind: "image", name: "Etude.png", file: "f.t.1" })));
    const c2 = s.do(s.session.addCard(card({ name: "My board" })));
    L.deliver(0); L.deliver(0);   // both cards on both sides before drawing on them
    for (let i = 0; i < 20; i++) {
      t.do(t.session.addMark(stroke(c1.id, 20 + i)));
      s.do(s.session.addMark(stroke(i % 2 ? c1.id : c2.id, 400)));
      if (i % 5 === 0) L.deliver();
    }
    t.do(t.session.updateCard(c1.id, { x: 0.3 }));
    s.do(s.session.updateCard(c1.id, { y: 0.2 }));
    L.settle();
    if (process.env.DEBUG_SYNC && W.digest(t.state) !== W.digest(s.state)) {
      const tm = new Set(Object.keys(t.state.marks)), sm = new Set(Object.keys(s.state.marks));
      console.log("seed", seed, "only teacher:", [...tm].filter((x) => !sm.has(x)), "only student:", [...sm].filter((x) => !tm.has(x)),
        "cards", JSON.stringify(Object.values(t.state.cards).map((c) => [c.id, c.x, c.y])), JSON.stringify(Object.values(s.state.cards).map((c) => [c.id, c.x, c.y])),
        "queues", t.sync.pending(), s.sync.pending());
    }
    assert.equal(W.digest(t.state), W.digest(s.state), "seed " + seed);
    assert.ok(s.files.has("f.t.1"), "the picture arrived (seed " + seed + ")");
  }
});

test("a student's message can't act as the teacher's", () => {
  const L = lesson();
  const t = L.person("Ms Lee", "teacher"), s = L.person("Ava", "student");
  const c = t.do(t.session.addCard(card()));
  L.deliver();
  // the student's page claims to be the teacher: the teacher's app says "student" anyway
  const forged = { ...s.session.removeCard(c.id), role: "teacher" };
  t.sync.receive("Ava", JSON.stringify({ k: "op", op: forged }), "student");
  assert.ok(t.state.cards[c.id], "the teacher's card is still there");
});

test("bad messages from the network are ignored", () => {
  const L = lesson();
  const s = L.person("Ava", "student");
  for (const d of ["", "{", "[]", "null", JSON.stringify({ k: "op", op: [] }), JSON.stringify({ k: "file", key: "../x", data: picture(1) }),
                   JSON.stringify({ k: "file", key: "f.a.1", data: "javascript:alert(1)" }), JSON.stringify({ k: "need", keys: "all" }),
                   JSON.stringify({ k: "snap", snap: { v: 99 } }), "x".repeat(S.PART + 500)]) {
    s.sync.receive("Ms Lee", d, "teacher");
  }
  assert.equal(Object.keys(s.state.cards).length, 0);
  assert.equal(s.files.size, 0);
});

test("only a small copy of a picture is ever sent, and only by whoever has it", () => {
  const L = lesson();
  const t = L.person("Ms Lee", "teacher"), s = L.person("Ava", "student");
  t.files.set("f.t.1", { url: "blob:t" });   // no small copy: nothing to send
  t.do(t.session.addCard(card({ kind: "image", name: "Big.png", file: "f.t.1" })));
  L.deliver(); L.deliver();
  assert.equal(s.files.has("f.t.1"), false);
});
