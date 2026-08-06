import { defineConfig } from "vite";
import react from "@vitejs/plugin-react";
import type { Connect } from "vite";

/**
 * Mounts the same /api handlers the production server uses, so `npm run dev`
 * and `npm start` behave identically instead of the dev build quietly lacking
 * the breach endpoint.
 */
function apiPlugin() {
  return {
    name: "veritrace-api",
    configureServer(server: { middlewares: Connect.Server }) {
      server.middlewares.use((req, res, next) => {
        void (async () => {
          try {
            const { handleApi } = await import("./server/api.mjs");
            const handled = await handleApi(req, res);
            if (!handled) next();
          } catch (err) {
            console.error("api middleware error", err);
            next();
          }
        })();
      });
    },
  };
}

export default defineConfig({
  plugins: [react(), apiPlugin()],
  server: { port: 5173, strictPort: true },
});
