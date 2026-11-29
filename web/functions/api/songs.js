// /api/songs  GET = list (page), POST = upload an MP3 (page). Both need the ADMIN_TOKEN.
import { SLOTS, MAX_BYTES, isAdmin, json, unauthorized, badRequest, readManifest, writeManifest, publicSong } from "../../src/lib.js";

export async function onRequestGet({ request, env }) { // song list
  if (!isAdmin(request, env)) return unauthorized(); // page only
  const m = await readManifest(env); // manifest
  return json({ songs: m.songs.map(publicSong), slots: SLOTS, control: m.control }); // list + slot count + control mode
}

async function looksLikeMp3(file) { // ID3 tag or an MPEG audio frame sync at the start
  const b = new Uint8Array(await file.slice(0, 3).arrayBuffer()); // first bytes
  const id3 = b[0] === 0x49 && b[1] === 0x44 && b[2] === 0x33; // "ID3"
  const sync = b[0] === 0xff && (b[1] & 0xe0) === 0xe0; // frame sync
  return id3 || sync; // either
}

export async function onRequestPost({ request, env }) { // upload
  if (!isAdmin(request, env)) return unauthorized(); // page only
  let form; // multipart body
  try { form = await request.formData(); } catch { return badRequest("expected multipart form data"); } // parse
  const file = form.get("file"); // the MP3
  if (!(file instanceof File)) return badRequest("missing file"); // nothing sent
  if (file.size === 0 || file.size > MAX_BYTES) return badRequest(`file must be 1 B to ${MAX_BYTES / 1048576} MB`); // size
  if (!(await looksLikeMp3(file))) return badRequest("not an MP3 file"); // content check
  const rawTitle = String(form.get("title") || file.name.replace(/\.mp3$/i, "")); // title (default: file name)
  const title = rawTitle.trim().slice(0, 100) || "Untitled"; // cleaned
  const id = crypto.randomUUID().replace(/-/g, "").slice(0, 12); // new id
  const obj = await env.SONGS.put(`songs/${id}.mp3`, file, { httpMetadata: { contentType: "audio/mpeg" } }); // store
  const m = await readManifest(env); // manifest
  const song = { id, title, size: obj.size, etag: obj.etag, slot: 0, uploaded: new Date().toISOString() }; // entry
  m.songs.push(song); // add
  await writeManifest(env, m); // save
  return json(publicSong(song), 201); // created
}
