import { computed, nextTick, onBeforeUnmount, onMounted, shallowRef, watch, type Ref } from 'vue'

import { t } from '../i18n'
import { runtime, type TerminalHost, type XTermFitAddon, type XTermInstance } from '../runtime'
import type { TerminalThemeColors } from '../themes'

type SessionState = 'connecting' | 'connected' | 'disconnected' | 'unavailable' | 'busy'

interface SessionOptions {
  endpoint?: string
  reconnect?: boolean
  resetOnConnect?: boolean
  translate?: (key: string) => string
}

function websocketURL(endpoint: string, cols: number, rows: number): string {
  const url = new URL(endpoint, window.location.origin)
  url.protocol = url.protocol === 'https:' ? 'wss:' : 'ws:'
  url.searchParams.set('cols', String(cols))
  url.searchParams.set('rows', String(rows))
  return url.toString()
}

export function useTerminalSession(
  element: Readonly<Ref<HTMLElement | null>>,
  host: TerminalHost,
  theme: Readonly<Ref<TerminalThemeColors>>,
  options: SessionOptions = {},
) {
  const translate = options.translate ?? t
  const state = shallowRef<SessionState>('connecting')
  const stateLabel = computed(() => {
    if (state.value === 'connected') return translate('connected')
    if (state.value === 'connecting') return translate('connecting')
    if (state.value === 'unavailable') return translate('unavailable')
    if (state.value === 'busy') return translate('busy')
    return translate('disconnected')
  })

  let active = true
  let terminal: XTermInstance | null = null
  let fitAddon: XTermFitAddon | null = null
  let socket: WebSocket | null = null
  let resizeObserver: ResizeObserver | null = null
  let dataDisposable: { dispose: () => void } | null = null
  let resizeDisposable: { dispose: () => void } | null = null
  let reconnectTimer: number | null = null

  function clearReconnect(): void {
    if (reconnectTimer === null) return
    window.clearTimeout(reconnectTimer)
    reconnectTimer = null
  }

  function sendResize(): void {
    if (!terminal || !socket || socket.readyState !== WebSocket.OPEN) return
    socket.send(JSON.stringify({ cols: terminal.cols, rows: terminal.rows }))
  }

  function fit(): void {
    if (!element.value || element.value.clientWidth < 2 || element.value.clientHeight < 2) return
    fitAddon?.fit()
    sendResize()
  }

  function focusTerminal(): void {
    terminal?.focus()
  }

  function closeSocket(): void {
    const current = socket
    socket = null
    if (current && current.readyState < WebSocket.CLOSING) current.close()
  }

  function scheduleReconnect(): void {
    clearReconnect()
    if (!active || options.reconnect === false || host.extension.value.enabled === false) return
    reconnectTimer = window.setTimeout(() => {
      reconnectTimer = null
      connect()
    }, 1000)
  }

  function connect(): void {
    if (!active || !terminal || host.extension.value.enabled === false) return
    closeSocket()
    if (options.resetOnConnect) terminal.reset()
    state.value = 'connecting'
    const current = new WebSocket(websocketURL(
      options.endpoint ?? '/api/plugins/terminal/terminal', terminal.cols || 80, terminal.rows || 24,
    ))
    current.binaryType = 'arraybuffer'
    socket = current
    current.addEventListener('open', () => {
      if (socket !== current) return
      state.value = 'connected'
      sendResize()
      terminal?.focus()
    })
    current.addEventListener('message', (event) => {
      if (socket !== current || !terminal) return
      terminal.write(typeof event.data === 'string' ? event.data : new Uint8Array(event.data))
    })
    current.addEventListener('error', () => {
      if (socket === current) state.value = 'disconnected'
    })
    current.addEventListener('close', (event) => {
      if (socket !== current) return
      socket = null
      state.value = event.code === 1013 ? 'busy' : 'disconnected'
      scheduleReconnect()
    })
  }

  async function mountTerminal(): Promise<void> {
    try {
      const { Terminal, FitAddon } = await runtime.xterm.load()
      await nextTick()
      if (!active || !element.value) return
      terminal = new Terminal({
        cursorBlink: true,
        cursorStyle: 'block',
        fontFamily: 'ui-monospace, "SFMono-Regular", Menlo, Monaco, Consolas, "Liberation Mono", monospace',
        fontSize: 13,
        lineHeight: 1.3,
        scrollback: 2000,
        allowTransparency: false,
        theme: theme.value,
      })
      fitAddon = new FitAddon()
      terminal.loadAddon(fitAddon)
      terminal.open(element.value)
      dataDisposable = terminal.onData((data) => {
        if (socket?.readyState === WebSocket.OPEN) socket.send(new TextEncoder().encode(data))
      })
      resizeDisposable = terminal.onResize(sendResize)
      resizeObserver = new ResizeObserver(fit)
      resizeObserver.observe(element.value)
      fit()
      connect()
    } catch {
      state.value = 'unavailable'
    }
  }

  onMounted(() => { void mountTerminal() })

  watch(
    () => host.extension.value.enabled,
    (enabled) => {
      if (enabled === false) {
        clearReconnect()
        closeSocket()
        state.value = 'disconnected'
      } else if (terminal && !socket) {
        connect()
      }
    },
  )

  watch(theme, (colors) => {
    if (terminal) terminal.options.theme = colors
  })

  onBeforeUnmount(() => {
    active = false
    clearReconnect()
    closeSocket()
    resizeObserver?.disconnect()
    dataDisposable?.dispose()
    resizeDisposable?.dispose()
    terminal?.dispose()
    resizeObserver = null
    dataDisposable = null
    resizeDisposable = null
    terminal = null
    fitAddon = null
  })

  return { connect, focusTerminal, state, stateLabel }
}
