<script setup lang="ts">
import { computed, onBeforeUnmount, shallowRef } from 'vue'
import { NSelect, NSwitch, type SelectOption } from 'naive-ui'

import { t } from '../i18n'
import type { ExtensionSettings, TerminalHost } from '../runtime'
import {
  TERMINAL_THEMES,
  getTerminalTheme,
  isCustomTerminalTheme,
  isTerminalThemeId,
  normalizeTerminalThemeId,
  parseCustomTerminalTheme,
  serializeCustomTerminalTheme,
  terminalThemeSwatches,
  type CustomTerminalTheme,
  type TerminalThemeId,
} from '../themes'
import CustomThemeEditor from './CustomThemeEditor.vue'
import TerminalConnectionGate from './TerminalConnectionGate.vue'
import TerminalView from './TerminalView.vue'

const props = defineProps<{ host: TerminalHost }>()
const initialRoot = props.host.extension.value.settings.run_as_root === true
const savedRoot = shallowRef(initialRoot)
const runAsRoot = shallowRef(initialRoot)
const initialTheme = normalizeTerminalThemeId(props.host.extension.value.settings.theme)
const savedTheme = shallowRef<TerminalThemeId>(initialTheme)
const theme = shallowRef<TerminalThemeId>(initialTheme)
const initialCustomTheme = parseCustomTerminalTheme(
  props.host.extension.value.settings.custom_theme,
)
const savedCustomTheme = shallowRef(serializeCustomTerminalTheme(initialCustomTheme))
const customTheme = shallowRef<CustomTerminalTheme>(initialCustomTheme)
const previewConnected = shallowRef(false)
const selectedTheme = computed(() => getTerminalTheme(theme.value, customTheme.value))
const themeOptions = computed<SelectOption[]>(() => TERMINAL_THEMES.map(item => ({
  label: t(item.labelKey),
  value: item.id,
})))
const themeSwatches = computed(() => terminalThemeSwatches(selectedTheme.value))
const dirty = computed(() => (
  runAsRoot.value !== savedRoot.value
  || theme.value !== savedTheme.value
  || serializeCustomTerminalTheme(customTheme.value) !== savedCustomTheme.value
))
const valid = computed(() => (
  isTerminalThemeId(theme.value) && isCustomTerminalTheme(customTheme.value)
))

function reset(settings: ExtensionSettings): void {
  const value = settings.run_as_root === true
  savedRoot.value = value
  runAsRoot.value = value
  const themeId = normalizeTerminalThemeId(settings.theme)
  savedTheme.value = themeId
  theme.value = themeId
  const custom = parseCustomTerminalTheme(settings.custom_theme)
  savedCustomTheme.value = serializeCustomTerminalTheme(custom)
  customTheme.value = custom
}

const unregister = props.host.registerSettings?.({
  dirty,
  valid,
  collect: () => ({
    run_as_root: runAsRoot.value,
    theme: theme.value,
    custom_theme: serializeCustomTerminalTheme(customTheme.value),
  }),
  reset,
}) ?? (() => undefined)

onBeforeUnmount(unregister)
</script>

<template>
  <section class="terminal-settings-page">
    <div class="terminal-setting-row is-root-setting">
      <div class="terminal-setting-copy">
        <strong>{{ t('rootLabel') }}</strong>
        <span>{{ t('rootHint') }}</span>
      </div>
      <NSwitch v-model:value="runAsRoot" :aria-label="t('rootLabel')" />
    </div>
    <div class="terminal-setting-row is-theme-setting">
      <div class="terminal-setting-copy">
        <strong>{{ t('themeLabel') }}</strong>
        <span>{{ t('themeHint') }}</span>
      </div>
      <div class="terminal-theme-control">
        <NSelect
          v-model:value="theme"
          class="terminal-theme-select"
          :options="themeOptions"
          :aria-label="t('themeLabel')"
        />
        <div class="terminal-theme-palette" role="img" :aria-label="t('themePaletteLabel')">
          <span
            v-for="(color, index) in themeSwatches"
            :key="`${color}-${index}`"
            class="terminal-theme-swatch"
            :style="{ backgroundColor: color }"
            aria-hidden="true"
          />
        </div>
      </div>
    </div>
    <CustomThemeEditor v-if="theme === 'custom'" v-model="customTheme" />
    <div class="terminal-page-stage">
      <TerminalConnectionGate
        v-if="!previewConnected"
        :colors="selectedTheme.colors"
        @connect="previewConnected = true"
      />
      <TerminalView
        v-else
        :host="host"
        :theme="theme"
        :custom-theme="customTheme"
      />
    </div>
  </section>
</template>
