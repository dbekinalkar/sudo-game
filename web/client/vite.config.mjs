import { defineConfig } from "vite";

export default defineConfig({
  define: { "process.env.NODE_ENV": JSON.stringify("production") },
  build: {
    target: "es2022",
    copyPublicDir: false,
    lib: {
      entry: "module-market.tsx",
      formats: ["es"],
      fileName: () => "module-market.mjs",
    },
    // Bundle the runtime with this entry while the surrounding client uses
    // native browser modules.
    minify: true,
  },
});
