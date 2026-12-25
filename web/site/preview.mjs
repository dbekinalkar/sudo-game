export function readPreview(engine) {
  return JSON.parse(engine.UTF8ToString(engine._sudo_preview()));
}
