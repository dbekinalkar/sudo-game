import createEngine from "../dist/engine/sudo_core.mjs";
import wasmModule from "../dist/engine/sudo_core.wasm";

export function loadEngine() {
  return createEngine({
    instantiateWasm(imports, receiveInstance) {
      const instance = new WebAssembly.Instance(wasmModule, imports);
      receiveInstance(instance, wasmModule);
      return instance.exports;
    },
  });
}
