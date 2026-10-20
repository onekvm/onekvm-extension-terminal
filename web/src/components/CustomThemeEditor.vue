<script setup lang="ts">
import { computed } from 'vue'
import { NButton, NColorPicker, type ColorPickerProps } from 'naive-ui'

import { t } from '../i18n'
import {
  DEFAULT_CUSTOM_TERMINAL_THEME,
  normalizeTerminalHexColor,
  parseCustomTerminalTheme,
  type CustomTerminalTheme,
  type CustomThemeColorKey,
} from '../themes'

interface ColorField {
  key: CustomThemeColorKey
  labelKey: string
}

interface AnsiColorField {
  labelKey: string
  normal: CustomThemeColorKey
  bright: CustomThemeColorKey
}

const props = defineProps<{ modelValue: CustomTerminalTheme }>()
const emit = defineEmits<{
  'update:modelValue': [value: CustomTerminalTheme]
}>()
const colors = computed({
  get: () => props.modelValue,
  set: value => emit('update:modelValue', value),
})
const colorModes: ColorPickerProps['modes'] = ['hex']

const baseFields: readonly ColorField[] = [
  { key: 'background', labelKey: 'colorBackground' },
  { key: 'foreground', labelKey: 'colorForeground' },
  { key: 'cursor', labelKey: 'colorCursor' },
  { key: 'selectionBackground', labelKey: 'colorSelection' },
]

const ansiFields: readonly AnsiColorField[] = [
  { labelKey: 'colorBlack', normal: 'black', bright: 'brightBlack' },
  { labelKey: 'colorRed', normal: 'red', bright: 'brightRed' },
  { labelKey: 'colorGreen', normal: 'green', bright: 'brightGreen' },
  { labelKey: 'colorYellow', normal: 'yellow', bright: 'brightYellow' },
  { labelKey: 'colorBlue', normal: 'blue', bright: 'brightBlue' },
  { labelKey: 'colorMagenta', normal: 'magenta', bright: 'brightMagenta' },
  { labelKey: 'colorCyan', normal: 'cyan', bright: 'brightCyan' },
  { labelKey: 'colorWhite', normal: 'white', bright: 'brightWhite' },
]

function relativeLuminance(color: string): number {
  const channels = [1, 3, 5].map(offset => Number.parseInt(color.slice(offset, offset + 2), 16) / 255)
  const [red, green, blue] = channels.map(channel => (
    channel <= 0.04045 ? channel / 12.92 : ((channel + 0.055) / 1.055) ** 2.4
  ))
  return 0.2126 * red! + 0.7152 * green! + 0.0722 * blue!
}

const contrastRatio = computed(() => {
  const foreground = relativeLuminance(colors.value.foreground)
  const background = relativeLuminance(colors.value.background)
  return (Math.max(foreground, background) + 0.05) / (Math.min(foreground, background) + 0.05)
})

const lowContrast = computed(() => contrastRatio.value < 4.5)

function updateColor(key: CustomThemeColorKey, value: string | null): void {
  const normalized = normalizeTerminalHexColor(value)
  if (!normalized) return
  colors.value = { ...colors.value, [key]: normalized }
}

function resetToClassic(): void {
  colors.value = parseCustomTerminalTheme(DEFAULT_CUSTOM_TERMINAL_THEME)
}

function ariaLabel(labelKey: string, variantKey?: string): string {
  return variantKey ? `${t(labelKey)} — ${t(variantKey)}` : t(labelKey)
}
</script>

<template>
  <section class="terminal-custom-theme" :aria-label="t('customThemeHeading')">
    <header class="terminal-custom-theme-header">
      <div class="terminal-setting-copy">
        <strong>{{ t('customThemeHeading') }}</strong>
        <span>{{ t('customThemeHint') }}</span>
      </div>
      <NButton size="small" secondary @click="resetToClassic">
        {{ t('resetCustomTheme') }}
      </NButton>
    </header>

    <div class="terminal-color-section">
      <h3>{{ t('baseColorsHeading') }}</h3>
      <div class="terminal-base-color-grid">
        <label v-for="field in baseFields" :key="field.key" class="terminal-color-field">
          <span>{{ t(field.labelKey) }}</span>
          <NColorPicker
            :value="colors[field.key]"
            :modes="colorModes"
            :show-alpha="false"
            :aria-label="ariaLabel(field.labelKey)"
            @update:value="updateColor(field.key, $event)"
          />
        </label>
      </div>
    </div>

    <p v-if="lowContrast" class="terminal-contrast-warning" role="status">
      {{ t('contrastWarning') }} {{ contrastRatio.toFixed(1) }}:1
    </p>

    <div class="terminal-color-section">
      <h3>{{ t('ansiColorsHeading') }}</h3>
      <div class="terminal-ansi-color-grid">
        <div
          v-for="field in ansiFields"
          :key="field.normal"
          class="terminal-ansi-color-pair"
          role="group"
          :aria-label="t(field.labelKey)"
        >
          <h4>{{ t(field.labelKey) }}</h4>
          <label class="terminal-color-field is-compact">
            <span>{{ t('normalColor') }}</span>
            <NColorPicker
              :value="colors[field.normal]"
              :modes="colorModes"
              :show-alpha="false"
              :aria-label="ariaLabel(field.labelKey, 'normalColor')"
              @update:value="updateColor(field.normal, $event)"
            />
          </label>
          <label class="terminal-color-field is-compact">
            <span>{{ t('brightColor') }}</span>
            <NColorPicker
              :value="colors[field.bright]"
              :modes="colorModes"
              :show-alpha="false"
              :aria-label="ariaLabel(field.labelKey, 'brightColor')"
              @update:value="updateColor(field.bright, $event)"
            />
          </label>
        </div>
      </div>
    </div>
  </section>
</template>
