import { defineConfig } from "vite";

export default defineConfig({
  define: { "process.env.NODE_ENV": JSON.stringify("production") },
  build: {
    target: "es2022",
    copyPublicDir: false,
    lib: {
      entry: {
        "match-pane": "match-pane.tsx",
        "room-data": "room-data.ts",
        "site-routes": "site-routes.tsx",
      },
      formats: ["es"],
      fileName: (_format, entry) => entry + ".mjs",
    },
    // Bundle the runtime with this entry while the surrounding client uses
    // native browser modules.
    minify: true,
    emptyOutDir: true,
  },
});
