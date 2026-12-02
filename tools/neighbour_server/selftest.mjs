#!/usr/bin/env node
// An end-to-end check of the relay (no game needed): two pretend towns join a fresh room,
// swap chat lines, one leaves and misses a line, comes back and gets it replayed; a wrong
// password and a third town are refused. Protocol 2: seats by token, the layer-1 handshake (a
// different retail data hash or land refused, a different build or mod list warned). Exit 0 =
// everything held.
//
//   npm run dev            (in one terminal: the local relay on 127.0.0.1:8787)
//   node selftest.mjs ws://127.0.0.1:8787

import http from "node:http";
import https from "node:https";

const server = (process.argv[2] || "ws://127.0.0.1:8787").replace(/\/+$/, "");
const room = `selftest-${Date.now()}`;
let failures = 0;
// Every hello / create carries the layer-1 fields (docs/fork/NEIGHBOUR_PROTOCOL.md "hello").
const HS = { v: 2, engine: "openba", engineVer: "1.0.0", simBuild: "1111111111111111", dataHash: "2222222222222222",
             mods: "", exts: "neighbour:4", maxPlayers: 2 };
// The seat tokens the relay hands out, by room and town name, sent back on the next hello like a game does.
const tokens = new Map();
const keep = (roomName, name, m) => { if (m.t === "welcome" && m.token) tokens.set(`${roomName}/${name}`, m.token); };
const withToken = (roomName, first) => {
  const t = tokens.get(`${roomName}/${first.name}`);
  return t && first.t === "hello" && !("token" in first) ? { ...first, token: t } : first;   // an explicit token stays
};
const check = (ok, what) => { console.log(`${ok ? "ok  " : "FAIL"} ${what}`); if (!ok) failures++; };

// The relay sends long lists in batches (natBatch, roadBatch, roadsOff); the checks below read them as
// the one-a-tile messages they stand for.
function expand(m) {
  if (m.t === "natBatch") {
    const tmpls = m.tmpls.split("\n");
    return m.list.split(";").filter(Boolean).map((e) => {
      const [cell, op, k, grp, vr] = e.split(",").map(Number);
      const out = { t: "nat", op: op === 1 ? "add" : "rm", cell, tmpl: tmpls[k], batched: true };
      if (Number.isInteger(grp) && Number.isInteger(vr) && e.split(",").length === 5) { out.grp = grp; out.var = vr; }
      if (m.replay) out.replay = true;
      return out;
    });
  }
  if (m.t === "roadBatch") {
    const tmpls = m.tmpls.split("\n");
    const mats = m.mats ? m.mats.split("\n") : [];
    return m.list.split(";").filter(Boolean).map((e) => {
      const [cell, type, tt, ti, mi] = e.split(",").map(Number);
      const out = { t: "road", cell, type, tt, tmpl: tmpls[ti], batched: true };
      if (mi >= 0) out.mat = mats[mi];
      return out;
    });
  }
  if (m.t === "roadsOff") {
    return m.cells.split(",").filter(Boolean).map((c) => {
      const out = { t: "road", cell: Number(c), off: true, batched: true };
      if (m.replay) out.replay = true;
      return out;
    });
  }
  return [m];
}

function town(name, pass, lastSeq = 0) {
  const ws = new WebSocket(`${server}/room/${encodeURIComponent(room)}`);
  const inbox = [];
  const waiters = [];
  ws.addEventListener("open", () => ws.send(JSON.stringify(withToken(room, { ...HS, t: "hello", room, pass, name, lastSeq }))));
  ws.addEventListener("message", (ev) => {
    const raw = JSON.parse(ev.data);
    keep(room, name, raw);
    for (const m of expand(raw)) {
      inbox.push(m);
      for (const w of [...waiters]) if (w.pred(m)) { waiters.splice(waiters.indexOf(w), 1); w.resolve(m); }
    }
  });
  const closed = new Promise((r) => ws.addEventListener("close", (ev) => r(ev)));
  return {
    ws, inbox, closed,
    say: (text) => ws.send(JSON.stringify({ t: "chat", text })),
    wait: (pred, ms = 5000) => {
      const hit = inbox.find(pred);
      if (hit) return Promise.resolve(hit);
      return new Promise((resolve, reject) => {
        const w = { pred, resolve };
        waiters.push(w);
        setTimeout(() => reject(new Error("timed out")), ms);
      });
    },
    leave: () => { ws.close(1000, "bye"); return closed; },
  };
}

const tryWait = async (p) => { try { return await p; } catch { return null; } };

const a = town("Ashford", "pw");
const wa = await tryWait(a.wait((m) => m.t === "welcome"));
check(wa && wa.seat === 0 && wa.peer === "", "the first town gets seat 0 and an empty room");
check(wa && /^[0-9a-f]{32}$/.test(wa.token || ""), "the first join hands the town a seat token");

const b = town("Brookvale", "pw");
const wb = await tryWait(b.wait((m) => m.t === "welcome"));
check(wb && wb.seat === 1 && wb.peer === "Ashford" && wb.online === true, "the second town gets seat 1 and sees the first");
check(!!(await tryWait(a.wait((m) => m.t === "peer" && m.name === "Brookvale" && m.online))), "the first town hears the second arrive");

a.say("hello from Ashford");
const c1 = await tryWait(b.wait((m) => m.t === "chat" && m.text === "hello from Ashford"));
check(c1 && c1.from === "Ashford" && c1.seq === 1, "a chat line reaches the neighbour, numbered 1");

await b.leave();
check(!!(await tryWait(a.wait((m) => m.t === "peer" && m.name === "Brookvale" && !m.online))), "the first town hears the second leave");
a.say("while you were away");
await new Promise((r) => setTimeout(r, 300));

const b2 = town("Brookvale", "pw", 1);   // back, having seen line 1
const missed = await tryWait(b2.wait((m) => m.t === "chat" && m.text === "while you were away"));
check(missed && missed.seq === 2, "a town coming back gets the line it missed (and only that one)");
await new Promise((r) => setTimeout(r, 300));
check(!b2.inbox.some((m) => m.t === "chat" && m.seq === 1), "the line it had already seen is not replayed");

const wrong = town("Intruder", "nope");
const e1 = await tryWait(wrong.wait((m) => m.t === "error"));
check(e1 && /password/.test(e1.why), "a wrong password is refused");
const third = town("Thirdton", "pw");
const e2 = await tryWait(third.wait((m) => m.t === "error"));
check(e2 && /two towns/.test(e2.why), "a third town is refused");

// Parcels: sent while the neighbour is away, stored, delivered when it joins, gone once acked,
// and a resend of the same id is not a second parcel.
await b2.leave();
a.ws.send(JSON.stringify({ t: "parcel", id: "p-1", kind: "goods", body: "Template/Fish.rsc:25" }));
const st1 = await tryWait(a.wait((m) => m.t === "stored" && m.id === "p-1"));
check(!!st1, "the relay confirms it holds a parcel");
a.ws.send(JSON.stringify({ t: "parcel", id: "p-1", kind: "goods", body: "Template/Fish.rsc:25" }));
await tryWait(a.wait((m) => m.t === "stored" && m.id === "p-1" && m !== st1));
const b3 = town("Brookvale", "pw", 2);
const p1 = await tryWait(b3.wait((m) => m.t === "parcel" && m.id === "p-1"));
check(p1 && p1.kind === "goods" && p1.body === "Template/Fish.rsc:25" && p1.from === "Ashford",
      "a parcel sent while the neighbour was away arrives when it joins");
await new Promise((r) => setTimeout(r, 300));
check(b3.inbox.filter((m) => m.t === "parcel" && m.id === "p-1").length === 1, "a resent parcel arrives once");
b3.ws.send(JSON.stringify({ t: "ack", id: "p-1" }));
await new Promise((r) => setTimeout(r, 300));
await b3.leave();
const b4 = town("Brookvale", "pw", 2);
await tryWait(b4.wait((m) => m.t === "welcome"));
await new Promise((r) => setTimeout(r, 400));
check(!b4.inbox.some((m) => m.t === "parcel"), "an acknowledged parcel is not delivered again");
a.ws.send(JSON.stringify({ t: "parcel", id: "p-2", kind: "family", body: "30.0/1/0;28.5/0/0;6.2/0/1" }));
const p2 = await tryWait(b4.wait((m) => m.t === "parcel" && m.id === "p-2"));
check(p2 && p2.kind === "family", "a parcel to a town that is online is passed on at once");
check(p2 && !("names" in p2), "a family sent without names arrives without a names field");
// A family's names (the Neighbour window's People tab): kept with the parcel, passed on live and on a
// later join, cleaned; names that do not read as names are dropped and the family still travels.
a.ws.send(JSON.stringify({ t: "parcel", id: "p-3", kind: "family", body: "30.0/1/0;28.5/0/0;6.2/0/1",
                           names: "Tom;An\u0001na;Mia" }));
const p3 = await tryWait(b4.wait((m) => m.t === "parcel" && m.id === "p-3"));
check(p3 && p3.names === "Tom;An na;Mia", "a family's names are passed on, cleaned");
a.ws.send(JSON.stringify({ t: "parcel", id: "p-4", kind: "family", body: "30.0/1/0", names: "x;".repeat(20) }));
const p4 = await tryWait(b4.wait((m) => m.t === "parcel" && m.id === "p-4"));
check(p4 && p4.body === "30.0/1/0" && !("names" in p4), "names that cannot be a family's are dropped, the family kept");
a.ws.send(JSON.stringify({ t: "parcel", id: "p-5", kind: "goods", body: "Template/Fish.rsc:1", names: "Tom" }));
const p5 = await tryWait(b4.wait((m) => m.t === "parcel" && m.id === "p-5"));
check(p5 && !("names" in p5), "goods carry no names");
await b4.leave();
const b5 = town("Brookvale", "pw", 2);
const p3again = await tryWait(b5.wait((m) => m.t === "parcel" && m.id === "p-3"));
check(p3again && p3again.names === "Tom;An na;Mia", "a family's names wait with it for a town that was away");
for (const id of ["p-2", "p-3", "p-4", "p-5"]) b5.ws.send(JSON.stringify({ t: "ack", id }));
await new Promise((r) => setTimeout(r, 300));
await b5.leave();
const b4b = town("Brookvale", "pw", 2);
await tryWait(b4b.wait((m) => m.t === "welcome"));
a.ws.send(JSON.stringify({ t: "parcel", id: "BAD ID", kind: "goods", body: "x:1" }));
const e3 = await tryWait(a.wait((m) => m.t === "error" && /parcel id/.test(m.why)));
check(!!e3, "a malformed parcel is refused");

// Livestock and seeds (NEIGHBOUR_TOWNS.md §18): two more parcel kinds, kept and passed on as the others,
// their bodies checked as the game reads them; and the agri list, passed on live and kept nowhere.
a.ws.send(JSON.stringify({ t: "parcel", id: "p-6", kind: "livestock", body: "Template\\Sheep.rsc:6,C:/x/Cow.rsc:2" }));
const p6 = await tryWait(b4b.wait((m) => m.t === "parcel" && m.id === "p-6"));
check(p6 && p6.kind === "livestock" && p6.body === "Template\\Sheep.rsc:6,C:/x/Cow.rsc:2" && p6.from === "Ashford" &&
      !("names" in p6), "a livestock parcel is passed on as it was sent");
check(!!(await tryWait(a.wait((m) => m.t === "stored" && m.id === "p-6"))), "the relay holds a livestock parcel");
a.ws.send(JSON.stringify({ t: "parcel", id: "p-7", kind: "seeds", body: "Template/Wheat.rsc,Template/Apple.rsc",
                           names: "Tom" }));
const p7 = await tryWait(b4b.wait((m) => m.t === "parcel" && m.id === "p-7"));
check(p7 && p7.kind === "seeds" && p7.body === "Template/Wheat.rsc,Template/Apple.rsc" && !("names" in p7),
      "a seeds parcel is passed on, without names");
for (const [id, kind, body] of [["p-8", "livestock", "Template/Sheep.rsc"], ["p-9", "livestock", "Template/Sheep.rsc:0"],
                                ["p-10", "seeds", "Template/Wheat.rsc,,x"], ["p-11", "seeds", "A\u0001.rsc"],
                                ["p-12", "dragons", "x:1"]]) {
  a.ws.send(JSON.stringify({ t: "parcel", id, kind, body }));
}
await new Promise((r) => setTimeout(r, 500));
check(!b4b.inbox.some((m) => m.t === "parcel" && ["p-8", "p-9", "p-10", "p-11", "p-12"].includes(m.id)) &&
      a.inbox.filter((m) => m.t === "error" && /parcel (contents|kind)/.test(m.why)).length >= 5,
      "a livestock or seeds parcel the game could not read, or an unknown kind, is refused");
await b4b.leave();
const b4c = town("Brookvale", "pw", 2);
const p6again = await tryWait(b4c.wait((m) => m.t === "parcel" && m.id === "p-6"));
check(p6again && p6again.kind === "livestock", "animals wait with the relay for a town that was away");
for (const id of ["p-6", "p-7"]) b4c.ws.send(JSON.stringify({ t: "ack", id }));
a.ws.send(JSON.stringify({ t: "agri", seeds: "Template/Wheat.rsc,Template/Corn.rsc" }));
const ag = await tryWait(b4c.wait((m) => m.t === "agri"));
check(ag && ag.seeds === "Template/Wheat.rsc,Template/Corn.rsc" && !("from" in ag), "a town's seed list reaches the neighbour");
a.ws.send(JSON.stringify({ t: "agri", seeds: "" }));
const agEmpty = await tryWait(b4c.wait((m) => m.t === "agri" && m.seeds === ""));
check(!!agEmpty, "an empty seed list (no seeds yet) is passed on");
a.ws.send(JSON.stringify({ t: "agri", seeds: 7 }));
check(!!(await tryWait(a.wait((m) => m.t === "error" && /bad agri/.test(m.why)))), "a bad seed list is refused");
await b4c.leave();
const b4d = town("Brookvale", "pw", 2);
await tryWait(b4d.wait((m) => m.t === "welcome"));
await new Promise((r) => setTimeout(r, 400));
check(!b4d.inbox.some((m) => m.t === "agri") && !b4d.inbox.some((m) => m.t === "parcel"),
      "the seed list is kept nowhere, and acknowledged livestock and seeds are gone");

// M2: a CREATED room (the lobby's route): settings and seed kept and handed to the joiner, the
// room on the public list, a taken name refused, a join to a missing room refused, the world
// hash compared.
const lobbyRoom = `lobbytest-${Date.now()}`;
const settings = { seed: 123456789, size: 1, terrain: "Game/Terrain/Valleys.rsc", climate: "Game/Climate/Mild.rsc", start: "Game/StartCondition/Easy.rsc", disasters: 1 };
function opener(roomName, first) {
  const ws = new WebSocket(`${server}/room/${encodeURIComponent(roomName)}`);
  const inbox = [];
  const waiters = [];
  ws.addEventListener("open", () => ws.send(JSON.stringify(withToken(roomName, { ...HS, ...first }))));
  const closed = new Promise((r) => ws.addEventListener("close", (ev) => r(ev)));
  ws.addEventListener("message", (ev) => {
    const raw = JSON.parse(ev.data);
    keep(roomName, first.name, raw);
    for (const m of expand(raw)) {
      inbox.push(m);
      for (const w of [...waiters]) if (w.pred(m)) { waiters.splice(waiters.indexOf(w), 1); w.resolve(m); }
    }
  });
  return {
    ws, inbox, closed,
    wait: (pred, ms = 5000) => {
      const hit = inbox.find(pred);
      if (hit) return Promise.resolve(hit);
      return new Promise((resolve, reject) => { waiters.push({ pred, resolve }); setTimeout(() => reject(new Error("timed out")), ms); });
    },
  };
}
const creator = opener(lobbyRoom, { t: "create", pass: "pw2", name: "Creatorville", ...settings });
const cw = await tryWait(creator.wait((m) => m.t === "welcome"));
check(cw && cw.created === true && cw.seed === settings.seed && cw.size === 1 && cw.terrain === settings.terrain && cw.seat === 0,
      "creating a room keeps its seed and settings");
const dup = opener(lobbyRoom, { t: "create", pass: "x", name: "Copycat", ...settings });
const de = await tryWait(dup.wait((m) => m.t === "error"));
check(de && /already exists/.test(de.why), "a taken room name is refused");
const missing = opener(`nosuchroom-${Date.now()}`, { t: "hello", pass: "x", name: "Lost", join: true });
const me = await tryWait(missing.wait((m) => m.t === "error"));
check(me && /no room/.test(me.why), "joining a room that does not exist is refused");
const joiner = opener(lobbyRoom, { t: "hello", pass: "pw2", name: "Joinham", join: true });
const jw = await tryWait(joiner.wait((m) => m.t === "welcome"));
check(jw && jw.seed === settings.seed && jw.climate === settings.climate && jw.start === settings.start && jw.disasters === 1 && jw.creator === "Creatorville",
      "the joiner gets the room's seed and settings");

const lobby = new WebSocket(`${server}/lobby`);
const listed = [];
const listDone = new Promise((resolve) => {
  lobby.addEventListener("message", (ev) => {
    const m = JSON.parse(ev.data);
    if (m.t === "room") listed.push(m);
    if (m.t === "roomsEnd") resolve(m);
  });
  setTimeout(() => resolve(null), 5000);
});
lobby.addEventListener("open", () => lobby.send(JSON.stringify({ t: "list" })));
const end = await listDone;
const mine = listed.find((r) => r.name === lobbyRoom);
check(!!end && mine && mine.creator === "Creatorville" && mine.seats === 2 && mine.size === 1 && !("pass" in mine) && !("passHash" in mine),
      "the lobby lists the room (seats, settings) and no password");
lobby.close();

creator.ws.send(JSON.stringify({ t: "hash", hash: "abcdef12" }));
joiner.ws.send(JSON.stringify({ t: "hash", hash: "ABCDEF12" }));
const h1 = await tryWait(creator.wait((m) => m.t === "hashCheck"));
check(h1 && h1.same === true, "two towns with the same world hash are told the maps match");
// Land claims: first come first served, the neighbour told, released land free again.
creator.ws.send(JSON.stringify({ t: "claim", id: "cl1", rects: "10,10,3,3" }));
const cl1 = await tryWait(creator.wait((m) => m.t === "claimed" && m.id === "cl1"));
check(cl1 && cl1.ok === true, "a claim on free land is granted");
const told = await tryWait(joiner.wait((m) => m.t === "claims" && m.rects === "10,10,3,3"));
check(told && told.seat === 0, "the neighbour is told about the claim");
joiner.ws.send(JSON.stringify({ t: "claim", id: "cl2", rects: "11,11,2,2" }));
const cl2 = await tryWait(joiner.wait((m) => m.t === "claimed" && m.id === "cl2"));
check(cl2 && cl2.ok === false, "a claim overlapping the neighbour's land is refused");
// The building that claim was for (both towns placed there at once; the neighbour won): not mirrored.
joiner.ws.send(JSON.stringify({ t: "build", id: "lost1", tmpl: "Template\\WoodHouse.rsc", x: 0, y: 0, z: 0, rot: 0, tx: 11, ty: 11, tw: 2, th: 2, built: 25 }));
const br = await tryWait(joiner.wait((m) => m.t === "buildRefused" && m.id === "lost1"));
await new Promise((r) => setTimeout(r, 300));
check(br && !creator.inbox.some((m) => m.t === "build" && m.id === "lost1"), "a building on the neighbour's land is refused, not mirrored");
joiner.ws.send(JSON.stringify({ t: "claim", id: "cl3", rects: "40,40,2,2;50,50,1,1" }));
const cl3 = await tryWait(joiner.wait((m) => m.t === "claimed" && m.id === "cl3"));
check(cl3 && cl3.ok === true, "a claim elsewhere is granted");
joiner.ws.send(JSON.stringify({ t: "claim", id: "cl4", rects: "1,2,3" }));
check(!!(await tryWait(joiner.wait((m) => m.t === "error" && /claim/.test(m.why)))), "a malformed claim is refused");

// Mirrored buildings: passed on, kept, and handed to a town that joins later.
creator.ws.send(JSON.stringify({ t: "build", id: "b1", tmpl: "Template\\WoodHouse.rsc", x: 1250, y: -300, z: 40, rot: 90, tx: 10, ty: 10, tw: 3, th: 3, built: 25 }));
const b1 = await tryWait(joiner.wait((m) => m.t === "build" && m.id === "b1"));
check(b1 && b1.tmpl === "Template\\WoodHouse.rsc" && b1.built === 25 && b1.tw === 3, "a building is mirrored to the neighbour");
creator.ws.send(JSON.stringify({ t: "build", id: "b1", tmpl: "Template\\WoodHouse.rsc", x: 1250, y: -300, z: 40, rot: 90, tx: 10, ty: 10, tw: 3, th: 3, built: 100 }));
await tryWait(joiner.wait((m) => m.t === "build" && m.id === "b1" && m.built === 100));
joiner.ws.close();
await new Promise((r) => setTimeout(r, 300));
const rejoin = opener(lobbyRoom, { t: "hello", pass: "pw2", name: "Joinham", join: true, lastSeq: 99 });
const blk = await tryWait(rejoin.wait((m) => m.t === "claimBlock"));
check(blk && blk.bx === 0 && blk.by === 0 && blk.owner[10 * 32 + 10] === "0" && blk.owner[40 * 32 + 40] !== "1",
      "a town joining gets the neighbour's land (and only the neighbour's)");
const mEnd = await tryWait(rejoin.wait((m) => m.t === "mirrorEnd"));
const b1again = rejoin.inbox.find((m) => m.t === "build" && m.id === "b1");
check(mEnd && mEnd.count === 1 && b1again && b1again.built === 100, "a town joining gets the neighbour's buildings, up to date");
creator.ws.send(JSON.stringify({ t: "unbuild", id: "b1" }));
check(!!(await tryWait(rejoin.wait((m) => m.t === "unbuild" && m.id === "b1"))), "a removed building is removed from the mirror");
creator.ws.send(JSON.stringify({ t: "release", rects: "10,10,3,3" }));
await tryWait(rejoin.wait((m) => m.t === "released"));
rejoin.ws.send(JSON.stringify({ t: "claim", id: "cl5", rects: "11,11,2,2" }));
const cl5 = await tryWait(rejoin.wait((m) => m.t === "claimed" && m.id === "cl5"));
check(cl5 && cl5.ok === true, "released land can be claimed by the neighbour");

// M3: solid tiles, shared roads and resource changes.
creator.ws.send(JSON.stringify({ t: "build", id: "b2", tmpl: "Template\\Barn.rsc", x: 0, y: 0, z: 0, rot: 0, tx: 60, ty: 60, tw: 2, th: 2, built: 100, bm: "1101", dec: "60,60,2,2,90,0" }));
const bb2 = await tryWait(rejoin.wait((m) => m.t === "build" && m.id === "b2"));
check(bb2 && bb2.bm === "1101", "a building's solid tiles are passed on");
check(bb2 && bb2.dec === "60,60,2,2,90,0", "and its ground (footprint, rotation, decal state)");
// A walkway over water: the tiles it makes walkable pass on; a list that is not one is dropped.
creator.ws.send(JSON.stringify({ t: "build", id: "b3", tmpl: "Template\\Walkway.rsc", x: 0, y: 0, z: 0, rot: 0, tx: 64, ty: 60, tw: 3, th: 1, built: 100, wk: "2.2" }));
const bb3 = await tryWait(rejoin.wait((m) => m.t === "build" && m.id === "b3"));
creator.ws.send(JSON.stringify({ t: "build", id: "b4", tmpl: "Template\\Walkway.rsc", x: 0, y: 0, z: 0, rot: 0, tx: 68, ty: 60, tw: 3, th: 1, built: 100, wk: "2;2" }));
const bb4 = await tryWait(rejoin.wait((m) => m.t === "build" && m.id === "b4"));
creator.ws.send(JSON.stringify({ t: "build", id: "b5", tmpl: "Template\\Walkway.rsc", x: 0, y: 0, z: 0, rot: 0, tx: 72, ty: 60, tw: 3, th: 1, built: 100, wk: "22" }));
const bb5 = await tryWait(rejoin.wait((m) => m.t === "build" && m.id === "b5"));
check(bb3 && bb3.wk === "2.2" && bb4 && bb4.wk === undefined && bb5 && bb5.wk === undefined,
      "a walkway's walkable tiles are passed on; a bad list or one of the wrong length is dropped");
creator.ws.send(JSON.stringify({ t: "road", cell: 70000, type: 0, tt: 6, tmpl: "Template\\RoadDirt.rsc" }));
const rd = await tryWait(rejoin.wait((m) => m.t === "road" && m.cell === 70000));
check(rd && rd.type === 0 && rd.tt === 6 && rd.tmpl === "Template\\RoadDirt.rsc", "a finished road tile is passed on");
creator.ws.send(JSON.stringify({ t: "road", cell: 70001, type: 1, tt: 7, tmpl: "Template\\RoadStone.rsc" }));
await tryWait(rejoin.wait((m) => m.t === "road" && m.cell === 70001));
creator.ws.send(JSON.stringify({ t: "road", cell: 70001, off: true }));
check(!!(await tryWait(rejoin.wait((m) => m.t === "road" && m.cell === 70001 && m.off === true))), "a removed road tile is passed on");
// A town taking up the NEIGHBOUR's road in its own copy (the Remove tool over it) never takes it up in
// the neighbour's game: the relay passes on only a town's own road removals.
rejoin.ws.send(JSON.stringify({ t: "road", cell: 70000, off: true }));
await new Promise((r) => setTimeout(r, 300));
check(!creator.inbox.some((m) => m.t === "road" && m.cell === 70000 && m.off === true), "a town cannot take up the neighbour's road");
creator.ws.send(JSON.stringify({ t: "road", cell: -4, type: 0, tt: 6, tmpl: "" }));
check(!!(await tryWait(creator.wait((m) => m.t === "error" && /road/.test(m.why)))), "a malformed road is refused");
// A mod's road type (Colonial Charter's run past a dozen) with its material, kept and passed on.
creator.ws.send(JSON.stringify({ t: "road", cell: 70100, type: 7, tt: 6, tmpl: "", mat: "CC\\Material\\RoadGravel.rsc" }));
const modRoad = await tryWait(rejoin.wait((m) => m.t === "road" && m.cell === 70100));
check(modRoad && modRoad.type === 7 && modRoad.mat === "CC\\Material\\RoadGravel.rsc", "a mod's road type is passed on with its material");
creator.ws.send(JSON.stringify({ t: "nat", op: "rm", cell: 1234, tmpl: "Template\\Tree.rsc" }));
const nr = await tryWait(rejoin.wait((m) => m.t === "nat" && m.cell === 1234));
check(nr && nr.op === "rm", "a felled tree is passed on");
creator.ws.send(JSON.stringify({ t: "nat", op: "add", cell: 1235, tmpl: "Template\\Tree.rsc", grp: 1, var: 3 }));
const na = await tryWait(rejoin.wait((m) => m.t === "nat" && m.cell === 1235));
check(na && na.op === "add" && na.grp === 1 && na.var === 3, "a new plant is passed on with its look");
rejoin.ws.close();
await new Promise((r) => setTimeout(r, 300));
creator.ws.send(JSON.stringify({ t: "nat", op: "add", cell: 999, tmpl: "Template\\Tree.rsc", grp: 2, var: 5 }));
// Roads taken up while the neighbour is away reach it when it comes back (it holds them in its save);
// one laid again meanwhile does not.
creator.ws.send(JSON.stringify({ t: "road", cell: 70002, type: 0, tt: 6, tmpl: "Template\\RoadDirt.rsc" }));
creator.ws.send(JSON.stringify({ t: "road", cell: 70003, type: 0, tt: 6, tmpl: "Template\\RoadDirt.rsc" }));
creator.ws.send(JSON.stringify({ t: "road", cell: 70002, off: true }));
creator.ws.send(JSON.stringify({ t: "road", cell: 70003, off: true }));
creator.ws.send(JSON.stringify({ t: "road", cell: 70003, type: 0, tt: 6, tmpl: "Template\\RoadDirt.rsc" }));
await new Promise((r) => setTimeout(r, 300));
const rejoin2 = opener(lobbyRoom, { t: "hello", pass: "pw2", name: "Joinham", join: true, lastSeq: 99 });
const queued = await tryWait(rejoin2.wait((m) => m.t === "nat" && m.cell === 999));
check(queued && queued.op === "add" && queued.grp === 2 && queued.var === 5, "a resource change waits for a town that is away (a plant with its look)");
const roads = await tryWait(rejoin2.wait((m) => m.t === "road" && m.cell === 70000));
check(roads && !rejoin2.inbox.some((m) => m.t === "road" && m.cell === 70001 && !m.off), "a town joining gets the neighbour's roads (not removed ones)");
const keptMod = await tryWait(rejoin2.wait((m) => m.t === "road" && m.cell === 70100));
check(keptMod && keptMod.mat === "CC\\Material\\RoadGravel.rsc", "and a mod road keeps its material");
const awayOff = await tryWait(rejoin2.wait((m) => m.t === "road" && m.cell === 70002 && m.off === true));
check(!!awayOff, "a road taken up while the town was away is taken up on its return");
check(!rejoin2.inbox.some((m) => m.t === "road" && m.cell === 70003 && m.off === true), "but not one laid again meanwhile");
rejoin2.ws.close();

creator.ws.close(); joiner.ws.close(); dup.ws.close(); missing.ws.close();

// Protocol 2: seats by token, the handshake's refusals and warnings, another land refused.
const name2 = town("Brookvale", "pw", 2);   // b4d holds Brookvale's seat with its token; this one has it too
await tryWait(name2.wait((m) => m.t === "welcome"));
const tokenless = opener(room, { t: "hello", pass: "pw", name: "Brookvale", token: "" });   // the name, no token
const tl = await tryWait(tokenless.wait((m) => m.t === "error"));
check(tl && tl.fatal === true && /two towns/.test(tl.why), "a town with another town's name but not its token gets no seat");
name2.ws.close();
const v1 = opener(`v1-${Date.now()}`, { t: "hello", v: 1, pass: "x", name: "Oldtown" });
const ev1 = await tryWait(v1.wait((m) => m.t === "error"));
check(ev1 && ev1.fatal === true && /protocol 2/.test(ev1.why), "a protocol 1 game is refused, and told not to retry");
const hsRoom = `hstest-${Date.now()}`;
const hsA = opener(hsRoom, { t: "create", pass: "pw3", name: "Alpha", ...settings, mods: "Fields.pkm|10|" });
await tryWait(hsA.wait((m) => m.t === "welcome"));
const hsData = opener(hsRoom, { t: "hello", pass: "pw3", name: "Delta", join: true, dataHash: "3333333333333333" });
const ed = await tryWait(hsData.wait((m) => m.t === "error"));
check(ed && ed.fatal === true && /game data/.test(ed.why), "a town with other retail data is refused");
const hsB = opener(hsRoom, { t: "hello", pass: "pw3", name: "Beta", join: true, simBuild: "4444444444444444",
                             mods: "Fields.pkm|10|;Roads.pkm|5|" });
const bw = await tryWait(hsB.wait((m) => m.t === "welcome"));
const bwarn = await tryWait(hsB.wait((m) => m.t === "compat" && /mods/.test(m.warn)));
const bbuild = await tryWait(hsB.wait((m) => m.t === "compat" && /build/.test(m.warn)));
check(bw && bw.seat === 1 && !!bbuild && bwarn && /Roads\.pkm/.test(bwarn.warn), "another build and other mods only warn the joiner");
check(!!(await tryWait(hsA.wait((m) => m.t === "compat" && /Roads\.pkm/.test(m.warn)))), "and the neighbour is warned too");
hsA.ws.send(JSON.stringify({ t: "hash", hash: "1234abcd" }));
await new Promise((r) => setTimeout(r, 500));   // A's land first (over the internet B's could overtake it)
hsB.ws.send(JSON.stringify({ t: "hash", hash: "9999aaaa" }));
const el = await tryWait(hsB.wait((m) => m.t === "error"));
check(el && el.fatal === true && /same land/.test(el.why), "a town that built other land is refused");
check(!!(await tryWait(hsA.wait((m) => m.t === "hashCheck" && m.same === false))), "and the neighbour is told the lands differ");
for (const x of [tokenless, v1, hsA, hsData, hsB]) x.ws.close();

// Shared pause: one town's pause reaches the other, with its name.
const pauseRoom = `pausetest-${Date.now()}`;
const pa = opener(pauseRoom, { t: "hello", pass: "pw5", name: "Pauser" });
await tryWait(pa.wait((m) => m.t === "welcome"));
const pb = opener(pauseRoom, { t: "hello", pass: "pw5", name: "Waiter" });
await tryWait(pb.wait((m) => m.t === "welcome"));
pa.ws.send(JSON.stringify({ t: "pause", on: true }));
const paused = await tryWait(pb.wait((m) => m.t === "pause" && m.on === true));
pa.ws.send(JSON.stringify({ t: "pause", on: false }));
const resumed = await tryWait(pb.wait((m) => m.t === "pause" && m.on === false));
check(paused && paused.from === "Pauser" && !!resumed, "a pause and its end reach the neighbour, with the town's name");
pa.ws.send(JSON.stringify({ t: "speed", x: 5 }));
const sped = await tryWait(pb.wait((m) => m.t === "speed"));
pa.ws.send(JSON.stringify({ t: "speed", x: 0 }));
const badSpeed = await tryWait(pa.wait((m) => m.t === "error" && /speed/.test(m.why)));
check(sped && sped.x === 5 && sped.from === "Pauser" && !!badSpeed, "a speed change reaches the neighbour; a bad one is refused");
pa.ws.send(JSON.stringify({ t: "walkers", tmpl: "Template\\Citizen.rsc", list: "1,100,-200,300,450,1,0,100,3;2,0,0,0,0,0,1,66,5" }));
const walkers = await tryWait(pb.wait((m) => m.t === "walkers"));
pa.ws.send(JSON.stringify({ t: "walkers", tmpl: "Template\\Citizen.rsc", list: "1,a,b" }));
const badWalkers = await tryWait(pa.wait((m) => m.t === "error" && /walkers/.test(m.why)));
check(walkers && walkers.list.startsWith("1,100,-200") && !!badWalkers, "villagers reach the neighbour; a bad list is refused");
pa.ws.send(JSON.stringify({ t: "piles", id: "s10_20_123", goods: "Template\\RawMaterialLogs.rsc|Template\\RawMaterialStone.rsc", list: "0.3,,1.0" }));
const piles = await tryWait(pb.wait((m) => m.t === "piles"));
pa.ws.send(JSON.stringify({ t: "piles", id: "s10_20_123", goods: "x", list: "0.3;rm" }));
const badPiles = await tryWait(pa.wait((m) => m.t === "error" && /piles/.test(m.why)));
check(piles && piles.id === "s10_20_123" && piles.list === "0.3,,1.0" && piles.goods.endsWith("Stone.rsc") && !!badPiles,
      "a stockpile's piles reach the neighbour; a bad list is refused");

// The nature sync: passed straight through both ways, a malformed one refused.
pa.ws.send(JSON.stringify({ t: "natSyncReq", id: 7, half: 1 }));
const syncReq = await tryWait(pb.wait((m) => m.t === "natSyncReq" && m.id === 7));
pb.ws.send(JSON.stringify({ t: "natDigest", id: 7, half: 1, list: "300,2,00000000000000ff", end: true }));
const digest = await tryWait(pa.wait((m) => m.t === "natDigest" && m.id === 7));
pb.ws.send(JSON.stringify({ t: "natBlock", id: 7, half: 1, tmpls: "Template\\Tree.rsc", list: "5000,0,1,2,500", done: "300" }));
const block = await tryWait(pa.wait((m) => m.t === "natBlock" && m.id === 7));
pa.ws.send(JSON.stringify({ t: "natBlockReq", id: 7, half: 2, blocks: "300" }));
const badSync = await tryWait(pa.wait((m) => m.t === "error" && /nature sync/.test(m.why)));
check(syncReq && syncReq.half === 1 && digest && digest.end === true && digest.list === "300,2,00000000000000ff" &&
      block && block.done === "300" && block.tmpls === "Template\\Tree.rsc" && !!badSync,
      "nature sync messages reach the neighbour; a bad one is refused");
for (const x of [pa, pb]) x.ws.close();

// Starting over: a town back in its seat with a new game (hello `fresh`) takes its old buildings,
// roads and land with it, and the neighbour is told.
const freshRoom = `freshtest-${Date.now()}`;
const fa = opener(freshRoom, { t: "create", pass: "pw4", name: "Firstly", ...settings });
await tryWait(fa.wait((m) => m.t === "welcome"));
const fb = opener(freshRoom, { t: "hello", pass: "pw4", name: "Secondly", join: true });
await tryWait(fb.wait((m) => m.t === "welcome"));
fa.ws.send(JSON.stringify({ t: "claim", id: "fc1", rects: "5,5,2,2" }));
await tryWait(fa.wait((m) => m.t === "claimed" && m.id === "fc1"));
fa.ws.send(JSON.stringify({ t: "build", id: "fb1", tmpl: "Template\\WoodHouse.rsc", x: 0, y: 0, z: 0, rot: 0, tx: 5, ty: 5, tw: 2, th: 2, built: 100 }));
fa.ws.send(JSON.stringify({ t: "road", cell: 1234, type: 1, tt: 0, tmpl: "Template\\Road.rsc" }));
await tryWait(fb.wait((m) => m.t === "road" && m.cell === 1234 && !m.off));
fa.ws.close(1000, "bye");
await fa.closed;
const fa2 = opener(freshRoom, { t: "hello", pass: "pw4", name: "Firstly", fresh: true });
const fw = await tryWait(fa2.wait((m) => m.t === "welcome"));
const gone = await tryWait(fb.wait((m) => m.t === "unbuild" && m.id === "fb1"));
const unpaved = await tryWait(fb.wait((m) => m.t === "road" && m.cell === 1234 && m.off === true));
const freed = await tryWait(fb.wait((m) => m.t === "released" && m.seat === 0 && m.rects === "0,0,32,32"));
check(fw && fw.seat === 0 && !!gone && !!unpaved && !!freed, "a town starting over in its seat takes its old buildings, roads and land");
fb.ws.close(1000, "bye");
await fb.closed;
const fb2 = opener(freshRoom, { t: "hello", pass: "pw4", name: "Secondly", join: true });
const fend = await tryWait(fb2.wait((m) => m.t === "mirrorEnd"));
check(fend && fend.count === 0 && !fb2.inbox.some((m) => m.t === "claimBlock"), "and a neighbour joining later sees none of them");
// A loaded save (hello `reload`): the seat's buildings and roads go the same way (the town sends what
// its save holds again), but the neighbour's resource changes waiting for it stay.
fa2.ws.send(JSON.stringify({ t: "build", id: "rb1", tmpl: "Template\\WoodHouse.rsc", x: 0, y: 0, z: 0, rot: 0, tx: 8, ty: 8, tw: 2, th: 2, built: 100 }));
fa2.ws.send(JSON.stringify({ t: "road", cell: 4321, type: 1, tt: 0, tmpl: "Template\\Road.rsc" }));
await tryWait(fb2.wait((m) => m.t === "road" && m.cell === 4321 && !m.off));
fa2.ws.close(1000, "bye");
await fa2.closed;
fb2.ws.send(JSON.stringify({ t: "nat", op: "add", cell: 777, tmpl: "Template\\Tree.rsc", grp: 0, var: 4 }));
await new Promise((r) => setTimeout(r, 300));
const fa3 = opener(freshRoom, { t: "hello", pass: "pw4", name: "Firstly", reload: true });
const rgone = await tryWait(fb2.wait((m) => m.t === "unbuild" && m.id === "rb1"));
const runpaved = await tryWait(fb2.wait((m) => m.t === "road" && m.cell === 4321 && m.off === true));
const kept = await tryWait(fa3.wait((m) => m.t === "nat" && m.cell === 777));
check(!!rgone && !!runpaved && !!kept, "a town loading a save drops what its seat held, but keeps the changes waiting for it");
// A resource change that reached the town live (and so sits in no queue) comes again when it loads a
// save (which may be older than that change), its own changes too; a plain reconnect does not get them.
fb2.ws.send(JSON.stringify({ t: "nat", op: "rm", cell: 4097, tmpl: "Template\\Tree.rsc" }));
const live = await tryWait(fa3.wait((m) => m.t === "nat" && m.cell === 4097 && !m.replay));
fa3.ws.send(JSON.stringify({ t: "nat", op: "rm", cell: 12, tmpl: "Template\\Rock.rsc" }));
await tryWait(fb2.wait((m) => m.t === "nat" && m.cell === 12));
// A plant one town spread and the other felled later: the replay has the felling only, whichever seat's
// record the relay reads first.
fb2.ws.send(JSON.stringify({ t: "nat", op: "add", cell: 9001, tmpl: "Template\\Tree.rsc", grp: 0, var: 2 }));
await tryWait(fa3.wait((m) => m.t === "nat" && m.cell === 9001));
fa3.ws.send(JSON.stringify({ t: "nat", op: "rm", cell: 9001, tmpl: "Template\\Tree.rsc" }));
await tryWait(fb2.wait((m) => m.t === "nat" && m.cell === 9001 && m.op === "rm"));
fa3.ws.send(JSON.stringify({ t: "nat", op: "add", cell: 9002, tmpl: "Template\\Tree.rsc" }));
await tryWait(fb2.wait((m) => m.t === "nat" && m.cell === 9002));
fb2.ws.send(JSON.stringify({ t: "nat", op: "rm", cell: 9002, tmpl: "Template\\Tree.rsc" }));
await tryWait(fa3.wait((m) => m.t === "nat" && m.cell === 9002 && m.op === "rm"));
fa3.ws.close(1000, "bye");
await fa3.closed;
// A road the neighbour laid and took up again while this town was here (so in no queue) is taken up
// again when the town loads a save, which may still have it; one laid again since is not.
fb2.ws.send(JSON.stringify({ t: "road", cell: 5555, type: 1, tt: 0, tmpl: "Template\\Road.rsc" }));
fb2.ws.send(JSON.stringify({ t: "road", cell: 5556, type: 1, tt: 0, tmpl: "Template\\Road.rsc" }));
fb2.ws.send(JSON.stringify({ t: "road", cell: 5555, off: true }));
fb2.ws.send(JSON.stringify({ t: "road", cell: 5556, off: true }));
fb2.ws.send(JSON.stringify({ t: "road", cell: 5556, type: 1, tt: 0, tmpl: "Template\\Road.rsc" }));
await new Promise((r) => setTimeout(r, 400));
const fa4 = opener(freshRoom, { t: "hello", pass: "pw4", name: "Firstly", reload: true });
const again = await tryWait(fa4.wait((m) => m.t === "nat" && m.cell === 4097 && m.replay === true));
const own = await tryWait(fa4.wait((m) => m.t === "nat" && m.cell === 12 && m.replay === true));
const latest = await tryWait(fa4.wait((m) => m.t === "nat" && m.cell === 777 && m.replay === true));
check(!!live && again && again.op === "rm" && again.tmpl === "Template\\Tree.rsc" && own && own.op === "rm" &&
      latest && latest.op === "add" && latest.var === 4, "a town loading a save gets both towns' resource changes again");
{
  const felled = await tryWait(fa4.wait((m) => m.t === "nat" && m.cell === 9001 && m.replay === true));
  const felled2 = await tryWait(fa4.wait((m) => m.t === "nat" && m.cell === 9002 && m.replay === true));
  const back = fa4.inbox.filter((m) => m.t === "nat" && (m.cell === 9001 || m.cell === 9002) && m.op === "add");
  check(felled && felled.op === "rm" && felled2 && felled2.op === "rm" && back.length === 0,
        "a plant one town spread and the other felled is not planted again by the replay");
}
const roadAgain = await tryWait(fa4.wait((m) => m.t === "road" && m.cell === 5555 && m.off === true && m.replay === true));
check(!!roadAgain && !fa4.inbox.some((m) => m.t === "road" && m.cell === 5556 && m.off === true),
      "a town loading a save gets the neighbour's road removals again (not a road laid again since)");
fa4.ws.close(1000, "bye");
await fa4.closed;
const fa5 = opener(freshRoom, { t: "hello", pass: "pw4", name: "Firstly" });
await tryWait(fa5.wait((m) => m.t === "mirrorEnd"));
await new Promise((r) => setTimeout(r, 300));
check(!fa5.inbox.some((m) => m.t === "nat" && m.replay), "a plain reconnect is not sent the record");
fa5.ws.close();
fb2.ws.close();

// The restate (inv / want): a town's whole list puts the room's record right after changes that never
// reached it (sent down a line that died without closing).
const restRoom = `restatetest-${Date.now()}`;
const rs = opener(restRoom, { t: "create", pass: "pw6", name: "Restater", ...settings });
await tryWait(rs.wait((m) => m.t === "welcome"));
const rw = opener(restRoom, { t: "hello", pass: "pw6", name: "Watcher", join: true });
await tryWait(rw.wait((m) => m.t === "mirrorEnd"));
const rsSend = (m) => rs.ws.send(JSON.stringify(m));
const house = (id, tx, ty, w, built) => ({ t: "build", id, tmpl: "Template\\WoodHouse.rsc", x: 0, y: 0, z: 0, rot: 0, tx, ty, tw: w, th: w, built });
rsSend({ t: "claim", id: "rc1", rects: "100,100,2,2;110,110,1,1" });
rsSend(house("rb1", 100, 100, 2, 100));
rsSend(house("rb2", 110, 110, 1, 50));
rsSend({ t: "road", cell: 5000, type: 1, tt: 6, tmpl: "Template\\RoadDirt.rsc" });
rsSend({ t: "road", cell: 5001, type: 1, tt: 6, tmpl: "Template\\RoadDirt.rsc" });
await tryWait(rw.wait((m) => m.t === "road" && m.cell === 5001));
// The town's list: rb1 is gone (its unbuild and release were lost), rb2 is further on, rb3 is new (lost too),
// road 5001 is taken up and 5002 laid (both lost), and a tile at 120,120 is new land.
rsSend({ t: "inv", gen: 1, part: 0, dim: 384, b: "rb2:60;rb3:100", r: "5000:1" });
rsSend({ t: "inv", gen: 1, part: 1, last: true, r: "5002:0", l: "110,110,1,1;120,120,1,1" });
const rdown = await tryWait(rw.wait((m) => m.t === "unbuild" && m.id === "rb1"));
check(!!rdown, "a building the town's list does not name is taken down, and the neighbour told");
const rup = await tryWait(rw.wait((m) => m.t === "road" && m.cell === 5001 && m.off === true));
check(!!rup && !rw.inbox.some((m) => m.t === "road" && m.cell === 5000 && m.off), "a road tile the list does not name is taken up (only that one)");
const rfree = await tryWait(rw.wait((m) => m.t === "released" && m.seat === 0 && /^100,100,2,1;100,101,2,1$/.test(m.rects)));
check(!!rfree, "the gone building's land is given back");
const rnew = await tryWait(rw.wait((m) => m.t === "claims" && m.seat === 0 && m.rects === "120,120,1,1"));
check(!!rnew, "free land the list names is claimed, and the neighbour told");
const wantedB = await tryWait(rs.wait((m) => m.t === "want" && typeof m.b === "string"));
check(wantedB && wantedB.b.split(",").sort().join(",") === "rb2,rb3", "the buildings the record lacks or holds at another stage are asked for again");
const wantedR = await tryWait(rs.wait((m) => m.t === "want" && typeof m.r === "string"));
check(wantedR && wantedR.r === "5002", "and the road tiles it lacks");
// The town sends them again; then the same list matches and nothing happens.
rsSend(house("rb2", 110, 110, 1, 60));
rsSend({ t: "claim", id: "rc2", rects: "130,130,1,1" });
await tryWait(rs.wait((m) => m.t === "claimed" && m.id === "rc2"));
rsSend(house("rb3", 130, 130, 1, 100));
rsSend({ t: "road", cell: 5002, type: 0, tt: 6, tmpl: "Template\\RoadStone.rsc" });
await tryWait(rw.wait((m) => m.t === "road" && m.cell === 5002));
// A road of the town's on land the neighbour won (cell 5003 is tile 11,13 on a 384 map), which its list
// cannot name, and a building of its refused for standing on the neighbour's land.
rw.ws.send(JSON.stringify({ t: "claim", id: "wc1", rects: "11,13,1,1;20,20,2,2" }));
await tryWait(rw.wait((m) => m.t === "claimed" && m.id === "wc1"));
rsSend({ t: "road", cell: 5003, type: 1, tt: 6, tmpl: "Template\\RoadDirt.rsc" });
await tryWait(rw.wait((m) => m.t === "road" && m.cell === 5003));
rsSend(house("rb9", 20, 20, 2, 100));
await tryWait(rs.wait((m) => m.t === "buildRefused" && m.id === "rb9"));
const seenRs = rs.inbox.length;
const seenRw = rw.inbox.length;
rsSend({ t: "inv", gen: 2, part: 0, last: true, dim: 384, b: "rb2:60;rb3:100;rb9:100", r: "5000:1;5002:0", l: "110,110,1,1;120,120,1,1;130,130,1,1" });
await new Promise((r) => setTimeout(r, 500));
check(rs.inbox.length === seenRs && rw.inbox.length === seenRw, "a list that matches the record changes nothing and asks for nothing");
check(!rw.inbox.some((m) => m.t === "road" && m.cell === 5003 && m.off), "a road of the town's on the neighbour's land is not taken up");
check(!rs.inbox.some((m) => m.t === "want" && /rb9/.test(m.b || "")), "a building the relay refused is not asked for again");
// A building that arrives while a list is coming in is newer than the list: it stays.
rsSend({ t: "inv", gen: 3, part: 0, dim: 384, b: "rb2:60;rb9:100" });
rsSend(house("rb4", 140, 140, 1, 10));
rsSend({ t: "inv", gen: 3, part: 1, last: true, b: "rb3:100", r: "5000:1;5002:0", l: "110,110,1,1;120,120,1,1;130,130,1,1" });
await new Promise((r) => setTimeout(r, 500));
check(!rw.inbox.some((m) => m.t === "unbuild" && m.id === "rb4"), "a building placed while the list comes in is not taken down");
// A part out of turn drops the list; a malformed one is refused.
rsSend({ t: "inv", gen: 4, part: 1, last: true, b: "" });
await new Promise((r) => setTimeout(r, 300));
check(!rw.inbox.some((m) => m.t === "unbuild" && (m.id === "rb2" || m.id === "rb3")), "a list missing its first part changes nothing");
rsSend({ t: "inv", gen: 5, part: 0, last: true, b: "Bad Id:5" });
check(!!(await tryWait(rs.wait((m) => m.t === "error" && /inventory/.test(m.why)))), "a malformed list is refused");
// Every join ends the neighbour's roads with roadsEnd (the game takes up the ones its copy has besides).
rw.ws.close();
await new Promise((r) => setTimeout(r, 300));
const rw2 = opener(restRoom, { t: "hello", pass: "pw6", name: "Watcher", join: true });
const rend = await tryWait(rw2.wait((m) => m.t === "roadsEnd"));
check(rend && rend.count === 3 && !rw2.inbox.some((m) => m.t === "road" && m.cell === 5001 && !m.off),
      "a joining town gets the neighbour's roads, then roadsEnd with their count");
rs.ws.close();
rw2.ws.close();

// A lobby probe (the lobby's own check of a room just before the game connects) is not announced to
// the neighbour, arriving or leaving, and does not replace the town's game line.
const probeRoom = `probetest-${Date.now()}`;
const prA = opener(probeRoom, { t: "create", pass: "pw5", name: "Prober", ...settings });
await tryWait(prA.wait((m) => m.t === "welcome"));
const prB = opener(probeRoom, { t: "hello", pass: "pw5", name: "Probed", join: true });
await tryWait(prB.wait((m) => m.t === "welcome"));
await tryWait(prA.wait((m) => m.t === "peer" && m.name === "Probed" && m.online === true));
const seenBefore = prA.inbox.filter((m) => m.t === "peer").length;
const prP = opener(probeRoom, { t: "hello", pass: "pw5", name: "Probed", join: true, probe: true });
const prPw = await tryWait(prP.wait((m) => m.t === "welcome"));
prP.ws.close(1000, "bye");
await prP.closed;
await new Promise((r) => setTimeout(r, 400));
check(prPw && prPw.seat === 1 && prA.inbox.filter((m) => m.t === "peer").length === seenBefore &&
      prB.ws.readyState === WebSocket.OPEN, "a lobby probe is not announced and leaves the game's line be");
for (const x of [prA, prB]) x.ws.close();

// The Upgrade value is case-insensitive (RFC 6455 4.2.1): macOS's Network.framework sends "WebSocket".
const upgradeStatus = await new Promise((resolve) => {
  const u = new URL(`${server}/lobby`.replace(/^ws/, "http"));
  const req = (u.protocol === "https:" ? https : http).request(u, { headers: {
    Connection: "Upgrade", Upgrade: "WebSocket", "Sec-WebSocket-Version": "13", "Sec-WebSocket-Key": "dGhlIHNhbXBsZSBub25jZQ==" } });
  req.on("upgrade", (res, sock) => { sock.destroy(); resolve(res.statusCode); });
  req.on("response", (res) => { res.resume(); resolve(res.statusCode); });
  req.on("error", () => resolve(0));
  req.setTimeout(5000, () => { req.destroy(); resolve(0); });
  req.end();
});
check(upgradeStatus === 101, `a Mac's "Upgrade: WebSocket" is accepted (got ${upgradeStatus})`);

const bad = new WebSocket(`${server}/room/${encodeURIComponent(room)}`);
await new Promise((r) => bad.addEventListener("open", r));
bad.send('{"t":"chat","text":"no hello"}');
const badClose = await new Promise((r) => bad.addEventListener("close", (ev) => r(ev)));
check(badClose.code === 4000, "chat before hello closes the line");

a.ws.close(); b4d.ws.close();
console.log(failures === 0 ? "\nrelay selftest: all good" : `\nrelay selftest: ${failures} failure(s)`);
process.exit(failures === 0 ? 0 : 1);
