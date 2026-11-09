<script setup lang="ts">
import { computed, shallowRef } from 'vue'

import { t } from '../codex-i18n'
import { useTerminalSession } from '../composables/useTerminalSession'
import type { TerminalHost } from '../runtime'
import { getTerminalTheme } from '../themes'

const props = defineProps<{ host: TerminalHost }>()
// The shared plugin runtime exposes shallowRef; useTemplateRef is not part
// of its v1 contract even when the host itself runs Vue 3.5.
const terminalHost = shallowRef<HTMLElement | null>(null)
const theme = computed(() => getTerminalTheme('classic').colors)
const { connect, focusTerminal, state, stateLabel } = useTerminalSession(
  terminalHost, props.host, theme,
  { endpoint: '/api/plugins/codex/terminal', reconnect: false, resetOnConnect: true, translate: t },
)
const canConnect = computed(() =>
  props.host.extension.value.enabled !== false && ['disconnected', 'busy'].includes(state.value),
)
</script>

<template>
  <section class="codex-session">
    <div class="codex-session-bar">
      <span class="codex-session-status" role="status" aria-live="polite">
        <span class="codex-session-dot" :class="{ 'is-connected': state === 'connected' }" />
        {{ state === 'connected' || state === 'connecting' ? stateLabel : 'codex' }}
      </span>
      <span class="codex-session-hint">{{ t('closeHint') }}</span>
      <button class="codex-action" type="button" :disabled="!canConnect" @click="connect">
        {{ t('newSession') }}
      </button>
    </div>
    <div class="codex-terminal-area" @pointerdown="focusTerminal">
      <div ref="terminalHost" class="codex-terminal-host" />
      <div v-if="state !== 'connected'" class="codex-session-overlay" role="status" aria-live="polite">
        {{ stateLabel }}
      </div>
    </div>
  </section>
</template>
