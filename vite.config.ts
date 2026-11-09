import { fileURLToPath, URL } from 'node:url'

import vue from '@vitejs/plugin-vue'
import { defineConfig } from 'vite'

export default defineConfig(({ mode }) => {
  const entries: Record<string, { source: string; name: string; file: string }> = {
    page: { source: 'page.ts', name: 'OneKVMTerminalPage', file: 'page.js' },
    toolbox: { source: 'tool.ts', name: 'OneKVMTerminalTool', file: 'terminal-tool.js' },
    codex: { source: 'codex.ts', name: 'OneKVMCodexTool', file: 'codex-tool.js' },
    'codex-page': { source: 'codex-page.ts', name: 'OneKVMCodexPage', file: 'codex-page.js' },
  }
  const entry = entries[mode] ?? entries.page!
  return {
    plugins: [vue()],
    build: {
      emptyOutDir: mode === 'page',
      lib: {
        entry: fileURLToPath(new URL(`./web/src/${entry.source}`, import.meta.url)),
        name: entry.name,
        formats: ['iife'],
        fileName: () => entry.file,
      },
      outDir: 'web/dist',
      rollupOptions: {
        external: ['vue', 'naive-ui'],
        output: {
          globals: {
            vue: 'OneKVMPluginUI.v1.vue',
            'naive-ui': 'OneKVMPluginUI.v1.naive',
          },
        },
      },
    },
  }
})
