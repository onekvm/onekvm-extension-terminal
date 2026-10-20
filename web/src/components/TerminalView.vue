<script setup lang="ts">
import { computed, shallowRef } from 'vue'

import { useTerminalSession } from '../composables/useTerminalSession'
import type { TerminalHost } from '../runtime'
import {
  getTerminalTheme,
  type CustomTerminalTheme,
  type TerminalThemeId,
} from '../themes'

const props = defineProps<{
  host: TerminalHost
  theme?: TerminalThemeId
  customTheme?: CustomTerminalTheme
}>()
const terminalHost = shallowRef<HTMLElement | null>(null)
const effectiveTheme = computed(() => getTerminalTheme(
  props.theme ?? props.host.extension.value.settings.theme,
  props.customTheme ?? props.host.extension.value.settings.custom_theme,
))
const themeColors = computed(() => effectiveTheme.value.colors)
const { focusTerminal, state, stateLabel } = useTerminalSession(
  terminalHost,
  props.host,
  themeColors,
)
const showStatus = computed(() => state.value !== 'connected')
</script>

<template>
  <section
    class="terminal-surface"
    :class="{ 'is-tool': Boolean(host.toolId) }"
    :style="{
      '--terminal-background': effectiveTheme.colors.background,
      '--terminal-foreground': effectiveTheme.colors.foreground,
      '--terminal-status-color': effectiveTheme.colors.brightCyan,
    }"
    @pointerdown="focusTerminal"
  >
    <div ref="terminalHost" class="terminal-host" />
    <div v-if="showStatus" class="terminal-status" role="status" aria-live="polite">
      <span class="terminal-status-dot" />
      {{ stateLabel }}
    </div>
  </section>
</template>
