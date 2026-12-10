import { createHash, randomBytes, randomUUID } from "node:crypto";
import type { RoomStore } from "./store";
import { makeAPI } from "./api-core";

export function api(store: RoomStore) {
  return makeAPI(store, {
    hash: (value) => createHash("sha256").update(value).digest("hex"),
    randomBytes,
    randomUUID,
  });
}
