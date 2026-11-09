<script setup lang="ts">
import { shallowRef } from 'vue'

import { t } from '../codex-i18n'
import type { TerminalHost } from '../runtime'
import CodexView from './CodexView.vue'

defineProps<{ host: TerminalHost }>()
const opened = shallowRef(false)
</script>

<template>
  <div class="codex-page">
    <p class="codex-page-copy">{{ t('accountHint') }}</p>
    <p class="codex-page-copy">{{ t('mcpHint') }}</p>
    <div class="codex-page-stage">
      <CodexView v-if="opened" :host="host" />
      <div v-else class="codex-page-launch">
        <button class="codex-action" type="button" :disabled="host.extension.value.enabled === false" @click="opened = true">
          {{ t('open') }}
        </button>
      </div>
    </div>
  </div>
</template>
