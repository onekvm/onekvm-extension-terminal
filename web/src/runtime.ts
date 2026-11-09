import type { ComputedRef, Ref } from 'vue'

export type ExtensionSettings = Record<string, string | number | boolean | null>

export interface ExtensionStatus {
  enabled?: boolean
  settings: ExtensionSettings
}

export interface SettingsAdapter {
  dirty: Readonly<Ref<boolean>>
  valid: Readonly<Ref<boolean>>
  collect: () => ExtensionSettings
  reset: (settings: ExtensionSettings) => void
}

export interface TerminalHost {
  apiVersion: 1
  readonly toolId?: string
  extension: Readonly<ComputedRef<ExtensionStatus>>
  registerSettings?: (adapter: SettingsAdapter) => () => void
}

interface Disposable {
  dispose: () => void
}

export interface XTermInstance {
  cols: number
  rows: number
  options: { theme?: Record<string, string> }
  loadAddon: (addon: XTermFitAddon) => void
  open: (element: HTMLElement) => void
  focus: () => void
  reset: () => void
  write: (data: string | Uint8Array) => void
  writeln: (data: string) => void
  onData: (listener: (data: string) => void) => Disposable
  onResize: (listener: () => void) => Disposable
  dispose: () => void
}

export interface XTermFitAddon {
  fit: () => void
}

interface XTermRuntime {
  Terminal: new (options: Record<string, unknown>) => XTermInstance
  FitAddon: new () => XTermFitAddon
}

export interface PluginRuntime {
  register: (id: string, definition: { apiVersion: 1; component: unknown; styles?: string[] }) => void
  toolbox: {
    register: (
      extensionId: string,
      toolId: string,
      definition: { apiVersion: 1; component: unknown; styles?: string[] },
    ) => void
  }
  xterm: { load: () => Promise<XTermRuntime> }
  i18n: {
    createTranslator: (catalogs: Record<string, Record<string, string>>) => (key: string) => string
  }
}

declare global {
  interface Window {
    OneKVMPluginUI: { v1: PluginRuntime }
  }
}

export const runtime = window.OneKVMPluginUI.v1
