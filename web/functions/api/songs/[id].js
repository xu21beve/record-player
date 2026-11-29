// /api/songs/:id  GET = the MP3 (page or device), PATCH = title / record slot / NFC tag / lights (page), DELETE (page)
import { SLOTS, ID_RE, TAG_RE, parseLights, isAdmin, isDevice, json, unauthorized, badRequest, readManifest, writeManifest, publicSong } from "../../../src/lib.js";

export async function onRequestGet({ request, env, params }) { // download
  if (!isAdmin(request, env) && !isDevice(request, env)) return unauthorized(); // page or device
  if (!ID_RE.test(params.id)) return badRequest("bad id"); // validate
  const obj = await env.SONGS.get(`songs/${params.id}.mp3`); // fetch
  if (!obj) return json({ error: "not found" }, 404); // missing
  return new Response(obj.body, { // stream it
    headers: { "content-type": "audio/mpeg", "content-length": String(obj.size), etag: obj.httpEtag, "cache-control": "no-store" }, // headers
  });
}

export async function onRequestPatch({ request, env, params }) { // edit
  if (!isAdmin(request, env)) return unauthorized(); // page only
  if (!ID_RE.test(params.id)) return badRequest("bad id"); // validate
  let body; // JSON body
  try { body = await request.json(); } catch { return badRequest("expected JSON"); } // parse
  const m = await readManifest(env); // manifest
  const song = m.songs.find((s) => s.id === params.id); // target
  if (!song) return json({ error: "not found" }, 404); // missing
  if (body.title !== undefined) { // rename
    const t = String(body.title).trim().slice(0, 100); // cleaned
    if (!t) return badRequest("empty title"); // reject blank
    song.title = t; // set
  }
  if (body.slot !== undefined) { // record assignment
    const slot = Number(body.slot); // number
    if (!Number.isInteger(slot) || slot < 0 || slot > SLOTS) return badRequest(`slot must be 0..${SLOTS}`); // range
    if (slot > 0) for (const s of m.songs) if (s.slot === slot) s.slot = 0; // one song per record
    song.slot = slot; // set
  }
  if (body.tag !== undefined) { // NFC tag assignment ("" = none)
    const tag = String(body.tag).trim().toLowerCase().replace(/[^0-9a-f]/g, ""); // accept "04:A2:B3..." too
    if (tag && !TAG_RE.test(tag)) return badRequest("tag must be 8-20 hex digits (a 4, 7 or 10 byte NFC id)"); // format
    if (tag) for (const s of m.songs) if (s.tag === tag) s.tag = ""; // one song per tag
    song.tag = tag; // set
  }
  if (body.lights !== undefined) { // LED look while it plays
    const r = parseLights(body.lights); // validate
    if (r.error) return badRequest(r.error); // reject
    song.lights = r.lights; // set
  }
  await writeManifest(env, m); // save
  return json({ songs: m.songs.map(publicSong) }); // updated list (other slots may have changed)
}

export async function onRequestDelete({ request, env, params }) { // remove
  if (!isAdmin(request, env)) return unauthorized(); // page only
  if (!ID_RE.test(params.id)) return badRequest("bad id"); // validate
  await env.SONGS.delete(`songs/${params.id}.mp3`); // file
  const m = await readManifest(env); // manifest
  m.songs = m.songs.filter((s) => s.id !== params.id); // drop entry
  await writeManifest(env, m); // save
  return json({ ok: true }); // done
}
