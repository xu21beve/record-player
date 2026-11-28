// /api/manifest  GET = the song list the record player should hold (DEVICE_TOKEN)
import { isDevice, json, unauthorized, readManifest, publicSong } from "../../src/lib.js";

export async function onRequestGet({ request, env }) { // device song list
  if (!isDevice(request, env)) return unauthorized(); // device only
  const m = await readManifest(env); // manifest
  return json({ songs: m.songs.map(publicSong) }); // id, title, size, etag, slot
}
