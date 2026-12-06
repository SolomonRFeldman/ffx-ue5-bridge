import tailwindcss from "@tailwindcss/vite";
import react from "@vitejs/plugin-react";
import { defineConfig } from "vite";

// Bot: In dev, Vite serves the page and hands the rest to a running harness_viewer.py, on VIEWER_PORT when it isn't the
// user's 8765. The viewer takes the toolbar's calls only addressed to itself, hence changeOrigin.
const viewer = `http://127.0.0.1:${process.env.VIEWER_PORT ?? "8765"}`;

export default defineConfig({
  plugins: [react(), tailwindcss()],
  server: { proxy: { "/state": viewer, "/captures": viewer, "/checkouts": viewer, "/user": { target: viewer, changeOrigin: true } } },
});
