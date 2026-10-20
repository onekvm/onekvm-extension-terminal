import TerminalSettingsPage from './components/TerminalSettingsPage.vue'
import { runtime } from './runtime'
import terminalStyles from './terminal.css?inline'

runtime.register('terminal', {
  apiVersion: 1,
  component: TerminalSettingsPage,
  styles: [terminalStyles],
})
