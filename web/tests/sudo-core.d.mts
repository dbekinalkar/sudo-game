declare module "*/engine/sudo_core.mjs" {
  export default function createEngine(
    options?: { wasmBinary?: Uint8Array },
  ): Promise<import("../engine/bridge.mts").MatchEngine>;
}
