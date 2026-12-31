import createEngine from "./engine/sudo_core.mjs";
import { readPreview } from "./preview.mts";

const status = document.querySelector("#status");
const preview = document.querySelector("#preview");
if (!status || !preview) throw new Error("The preview page is incomplete.");

try {
  const [engine, response] = await Promise.all([
    createEngine(),
    fetch("/api/preview"),
  ]);
  if (!response.ok) throw new Error("The server check failed.");

  const local = readPreview(engine);
  const remote = await response.json();
  if (JSON.stringify(local) !== JSON.stringify(remote)) {
    throw new Error("The browser and server produced different results.");
  }
  status.textContent = "Browser and server WASM agree.";
  preview.textContent = JSON.stringify(local, null, 2);
} catch (error) {
  status.textContent = error instanceof Error ? error.message : String(error);
}
