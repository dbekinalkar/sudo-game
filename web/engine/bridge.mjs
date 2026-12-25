const encoder = new TextEncoder();

export function engineCall(engine, name, ...values) {
  const allocations = [];
  try {
    const argumentsForWasm = values.map((value) => {
      if (typeof value !== "string") return value;
      const bytes = encoder.encode(value);
      const address = engine._malloc(bytes.length + 1);
      if (!address) throw new Error("WASM allocation failed");
      allocations.push(address);
      engine.HEAPU8.set(bytes, address);
      engine.HEAPU8[address + bytes.length] = 0;
      return address;
    });
    return engine.UTF8ToString(
      engine[`_sudo_match_${name}_v1`](...argumentsForWasm),
    );
  } finally {
    for (const address of allocations) engine._free(address);
  }
}
