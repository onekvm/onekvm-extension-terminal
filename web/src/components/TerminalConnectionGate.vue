<script setup lang="ts">
import { NButton } from 'naive-ui'

import { t } from '../i18n'
import type { TerminalThemeColors } from '../themes'

const props = defineProps<{ colors: TerminalThemeColors }>()
const emit = defineEmits<{ connect: [] }>()
</script>

<template>
  <div
    class="terminal-connect-mask"
    :style="{
      '--terminal-background': props.colors.background,
      '--terminal-foreground': props.colors.foreground,
    }"
  >
    <div class="terminal-connect-action">
      <NButton
        type="primary"
        size="large"
        :aria-label="t('connectTerminal')"
        @click="emit('connect')"
      >
        {{ t('connectTerminal') }}
      </NButton>
    </div>
  </div>
</template>
