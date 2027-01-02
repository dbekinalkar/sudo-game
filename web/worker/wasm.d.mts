declare module "*.wasm" {
  const wasm: WebAssembly.Module;
  export default wasm;
}

declare module "*.ttf" {
  const font: ArrayBuffer;
  export default font;
}

declare module "*sudo_core.mjs" {
  const createEngine: (options: {
    instantiateWasm(
      imports: WebAssembly.Imports,
      receiveInstance: (instance: WebAssembly.Instance, module: WebAssembly.Module) => void,
    ): WebAssembly.Exports;
  }) => Promise<import("../engine/bridge.mts").MatchEngine>;
  export default createEngine;
}
