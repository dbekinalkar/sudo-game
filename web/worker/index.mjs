import createEngine from "../dist/engine/sudo_core.mjs";
import wasmModule from "../dist/engine/sudo_core.wasm";
import { readPreview } from "../site/preview.mjs";

let engine;

export default {
  async fetch(request) {
    if (new URL(request.url).pathname !== "/api/preview") {
      return Response.json({ error: "Unknown API route" }, { status: 404 });
    }
    if (request.method !== "GET") {
      return Response.json(
        { error: "Use GET" },
        { status: 405, headers: { Allow: "GET" } },
      );
    }

    engine ??= createEngine({
      instantiateWasm(imports, receiveInstance) {
        const instance = new WebAssembly.Instance(wasmModule, imports);
        receiveInstance(instance, wasmModule);
        return instance.exports;
      },
    });
    return Response.json(readPreview(await engine));
  },
};
