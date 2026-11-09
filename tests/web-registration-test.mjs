// Each host surface accepts registration only from its own executing script.
import assert from 'node:assert/strict'
import { readFileSync, readdirSync } from 'node:fs'
import vm from 'node:vm'
import * as vue from 'vue'

// Check against the runtime's public exports, which are a subset of Vue.
const shared = readFileSync(new URL('../../onekvm-ui/src/extensions/pluginUi.ts', import.meta.url), 'utf8')
const exports = shared.match(/const vueRuntime = Object.freeze\(\{([\s\S]*?)\}\)/)[1]
const allowed = new Set(exports.match(/\b\w+\b/g))
const sourceRoot = new URL('../web/src/', import.meta.url)
for (const file of readdirSync(sourceRoot, { recursive: true }).filter(name => /\.(ts|vue)$/.test(name))) {
  const source = readFileSync(new URL(file, sourceRoot), 'utf8')
  for (const match of source.matchAll(/import\s*\{([^}]+)\}\s*from\s*['"]vue['"]/g)) {
    for (const specifier of match[1].split(',').map(name => name.trim()).filter(Boolean)) {
      if (specifier.startsWith('type ')) continue
      const name = specifier.split(/\s+as\s+/)[0]
      assert.ok(allowed.has(name), `${file} imports unavailable Vue export ${name}`)
    }
  }
}
const publicVue = new Proxy(vue, { get(target, key) {
  assert.ok(allowed.has(key), `Vue export ${String(key)} is absent from the shared runtime`)
  return target[key]
} })

for (const [file, surface] of [['codex-tool.js', 'toolbox'], ['codex-page.js', 'page']]) {
  const registered = []
  const runtime = {
    vue: publicVue,
    i18n: { createTranslator: () => key => key },
    register(id, definition) {
      assert.equal(surface, 'page', 'page registration outside a page load')
      registered.push([id, definition])
    },
    toolbox: { register(id, tool, definition) {
      assert.equal(surface, 'toolbox', 'tool registration outside a tool load')
      assert.equal(tool, 'codex')
      registered.push([id, definition])
    } },
  }
  const global = { OneKVMPluginUI: { v1: runtime } }
  vm.runInNewContext(readFileSync(new URL(`../web/dist/${file}`, import.meta.url), 'utf8'), {
    window: global, ...global,
  })
  assert.equal(registered.length, 1)
  assert.equal(registered[0][0], 'codex')
  assert.equal(registered[0][1].apiVersion, 1)
  assert.ok(registered[0][1].component)
}
