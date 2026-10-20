import { fileURLToPath, URL } from 'node:url'

import vue from '@vitejs/plugin-vue'
import { defineConfig } from 'vite'

export default defineConfig(({ mode }) => {
  const toolbox = mode === 'toolbox'
  return {
    plugins: [vue()],
    build: {
      emptyOutDir: !toolbox,
      lib: {
        entry: fileURLToPath(new URL(toolbox ? './web/src/tool.ts' : './web/src/page.ts', import.meta.url)),
        name: toolbox ? 'OneKVMTerminalTool' : 'OneKVMTerminalPage',
        formats: ['iife'],
        fileName: () => toolbox ? 'terminal-tool.js' : 'page.js',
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
