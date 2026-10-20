export type TerminalThemePresetId = 'classic' | 'one-dark' | 'solarized-dark' | 'dracula'
export type TerminalThemeId = TerminalThemePresetId | 'custom'

export interface TerminalThemeColors {
  [name: string]: string
  background: string
  foreground: string
  cursor: string
  cursorAccent: string
  selectionBackground: string
  selectionInactiveBackground: string
  black: string
  red: string
  green: string
  yellow: string
  blue: string
  magenta: string
  cyan: string
  white: string
  brightBlack: string
  brightRed: string
  brightGreen: string
  brightYellow: string
  brightBlue: string
  brightMagenta: string
  brightCyan: string
  brightWhite: string
}

export interface TerminalTheme {
  id: TerminalThemeId
  labelKey: string
  colors: TerminalThemeColors
}

export const CUSTOM_THEME_COLOR_KEYS = [
  'background',
  'foreground',
  'cursor',
  'selectionBackground',
  'black',
  'red',
  'green',
  'yellow',
  'blue',
  'magenta',
  'cyan',
  'white',
  'brightBlack',
  'brightRed',
  'brightGreen',
  'brightYellow',
  'brightBlue',
  'brightMagenta',
  'brightCyan',
  'brightWhite',
] as const

export type CustomThemeColorKey = typeof CUSTOM_THEME_COLOR_KEYS[number]
export type CustomTerminalTheme = Record<CustomThemeColorKey, string>

export const DEFAULT_TERMINAL_THEME_ID: TerminalThemeId = 'classic'

export const DEFAULT_CUSTOM_TERMINAL_THEME: Readonly<CustomTerminalTheme> = {
  background: '#000000',
  foreground: '#FFFFFF',
  cursor: '#FFFFFF',
  selectionBackground: '#404040',
  black: '#0C0C0C',
  red: '#C50F1F',
  green: '#13A10E',
  yellow: '#C19C00',
  blue: '#0037DA',
  magenta: '#881798',
  cyan: '#3A96DD',
  white: '#CCCCCC',
  brightBlack: '#767676',
  brightRed: '#E74856',
  brightGreen: '#16C60C',
  brightYellow: '#F9F1A5',
  brightBlue: '#3B78FF',
  brightMagenta: '#B4009E',
  brightCyan: '#61D6D6',
  brightWhite: '#F2F2F2',
}

export const TERMINAL_THEMES: readonly TerminalTheme[] = [
  {
    id: 'classic',
    labelKey: 'themeClassic',
    colors: {
      background: '#000000',
      foreground: '#FFFFFF',
      cursor: '#FFFFFF',
      cursorAccent: '#000000',
      selectionBackground: '#FFFFFF40',
      selectionInactiveBackground: '#FFFFFF24',
      black: '#0C0C0C',
      red: '#C50F1F',
      green: '#13A10E',
      yellow: '#C19C00',
      blue: '#0037DA',
      magenta: '#881798',
      cyan: '#3A96DD',
      white: '#CCCCCC',
      brightBlack: '#767676',
      brightRed: '#E74856',
      brightGreen: '#16C60C',
      brightYellow: '#F9F1A5',
      brightBlue: '#3B78FF',
      brightMagenta: '#B4009E',
      brightCyan: '#61D6D6',
      brightWhite: '#F2F2F2',
    },
  },
  {
    id: 'one-dark',
    labelKey: 'themeOneDark',
    colors: {
      background: '#282C34',
      foreground: '#ABB2BF',
      cursor: '#528BFF',
      cursorAccent: '#282C34',
      selectionBackground: '#3E4451',
      selectionInactiveBackground: '#3E445199',
      black: '#5C6370',
      red: '#E06C75',
      green: '#98C379',
      yellow: '#E5C07B',
      blue: '#61AFEF',
      magenta: '#C678DD',
      cyan: '#56B6C2',
      white: '#ABB2BF',
      brightBlack: '#4B5263',
      brightRed: '#BE5046',
      brightGreen: '#98C379',
      brightYellow: '#D19A66',
      brightBlue: '#61AFEF',
      brightMagenta: '#C678DD',
      brightCyan: '#56B6C2',
      brightWhite: '#FFFFFF',
    },
  },
  {
    id: 'solarized-dark',
    labelKey: 'themeSolarizedDark',
    colors: {
      background: '#002B36',
      foreground: '#839496',
      cursor: '#93A1A1',
      cursorAccent: '#002B36',
      selectionBackground: '#073642',
      selectionInactiveBackground: '#07364299',
      black: '#073642',
      red: '#DC322F',
      green: '#859900',
      yellow: '#B58900',
      blue: '#268BD2',
      magenta: '#D33682',
      cyan: '#2AA198',
      white: '#EEE8D5',
      brightBlack: '#657B83',
      brightRed: '#CB4B16',
      brightGreen: '#586E75',
      brightYellow: '#657B83',
      brightBlue: '#839496',
      brightMagenta: '#6C71C4',
      brightCyan: '#93A1A1',
      brightWhite: '#FDF6E3',
    },
  },
  {
    id: 'dracula',
    labelKey: 'themeDracula',
    colors: {
      background: '#282A36',
      foreground: '#F8F8F2',
      cursor: '#F8F8F2',
      cursorAccent: '#282A36',
      selectionBackground: '#44475A',
      selectionInactiveBackground: '#44475A99',
      black: '#21222C',
      red: '#FF5555',
      green: '#50FA7B',
      yellow: '#F1FA8C',
      blue: '#BD93F9',
      magenta: '#FF79C6',
      cyan: '#8BE9FD',
      white: '#F8F8F2',
      brightBlack: '#6272A4',
      brightRed: '#FF6E6E',
      brightGreen: '#69FF94',
      brightYellow: '#FFFFA5',
      brightBlue: '#D6ACFF',
      brightMagenta: '#FF92DF',
      brightCyan: '#A4FFFF',
      brightWhite: '#FFFFFF',
    },
  },
  {
    id: 'custom',
    labelKey: 'themeCustom',
    colors: customTerminalThemeColors(DEFAULT_CUSTOM_TERMINAL_THEME),
  },
]

const HEX_COLOR = /^#[0-9A-F]{6}$/i

function cloneCustomTheme(colors: Readonly<CustomTerminalTheme>): CustomTerminalTheme {
  return Object.fromEntries(
    CUSTOM_THEME_COLOR_KEYS.map(key => [key, colors[key]]),
  ) as CustomTerminalTheme
}

export function normalizeTerminalHexColor(value: unknown): string | null {
  return typeof value === 'string' && HEX_COLOR.test(value) ? value.toUpperCase() : null
}

export function isCustomTerminalTheme(value: unknown): value is CustomTerminalTheme {
  if (!value || typeof value !== 'object' || Array.isArray(value)) return false
  const record = value as Record<string, unknown>
  const keys = Object.keys(record)
  return keys.length === CUSTOM_THEME_COLOR_KEYS.length
    && keys.every(key => CUSTOM_THEME_COLOR_KEYS.includes(key as CustomThemeColorKey))
    && CUSTOM_THEME_COLOR_KEYS.every(key => normalizeTerminalHexColor(record[key]) !== null)
}

export function parseCustomTerminalTheme(value: unknown): CustomTerminalTheme {
  let parsed = value
  if (typeof value === 'string') {
    try {
      parsed = JSON.parse(value) as unknown
    } catch {
      return cloneCustomTheme(DEFAULT_CUSTOM_TERMINAL_THEME)
    }
  }
  if (!isCustomTerminalTheme(parsed)) return cloneCustomTheme(DEFAULT_CUSTOM_TERMINAL_THEME)
  return Object.fromEntries(
    CUSTOM_THEME_COLOR_KEYS.map(key => [key, normalizeTerminalHexColor(parsed[key])!]),
  ) as CustomTerminalTheme
}

export function serializeCustomTerminalTheme(colors: unknown): string {
  return JSON.stringify(parseCustomTerminalTheme(colors))
}

export function customTerminalThemeColors(
  customTheme: Readonly<CustomTerminalTheme>,
): TerminalThemeColors {
  return {
    ...customTheme,
    cursorAccent: customTheme.background,
    selectionInactiveBackground: `${customTheme.selectionBackground}99`,
  }
}

export function isTerminalThemeId(value: unknown): value is TerminalThemeId {
  return typeof value === 'string' && TERMINAL_THEMES.some(theme => theme.id === value)
}

export function normalizeTerminalThemeId(value: unknown): TerminalThemeId {
  return isTerminalThemeId(value) ? value : DEFAULT_TERMINAL_THEME_ID
}

export function getTerminalTheme(value: unknown, customTheme?: unknown): TerminalTheme {
  const id = normalizeTerminalThemeId(value)
  if (id === 'custom') {
    return {
      id,
      labelKey: 'themeCustom',
      colors: customTerminalThemeColors(parseCustomTerminalTheme(customTheme)),
    }
  }
  return TERMINAL_THEMES.find(theme => theme.id === id) ?? TERMINAL_THEMES[0]!
}

export function terminalThemeSwatches(theme: TerminalTheme): readonly string[] {
  const colors = theme.colors
  return [
    colors.black,
    colors.red,
    colors.green,
    colors.yellow,
    colors.blue,
    colors.magenta,
    colors.cyan,
    colors.white,
    colors.brightBlack,
    colors.brightRed,
    colors.brightGreen,
    colors.brightYellow,
    colors.brightBlue,
    colors.brightMagenta,
    colors.brightCyan,
    colors.brightWhite,
  ]
}
