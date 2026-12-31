import createEngine from "../dist/engine/sudo_core.mjs";
import wasmModule from "../dist/engine/sudo_core.wasm";
import type { MatchEngine } from "../engine/bridge.mts";

export function loadEngine(): Promise<MatchEngine> {
  return createEngine({
    instantiateWasm(
      imports: WebAssembly.Imports,
      receiveInstance: (instance: WebAssembly.Instance, module: WebAssembly.Module) => void,
    ) {
      const instance = new WebAssembly.Instance(wasmModule, imports);
      receiveInstance(instance, wasmModule);
      return instance.exports;
    },
  });
}
