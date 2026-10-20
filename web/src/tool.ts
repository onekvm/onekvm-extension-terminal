import TerminalView from './components/TerminalView.vue'
import { runtime } from './runtime'
import terminalStyles from './terminal.css?inline'

runtime.toolbox.register('terminal', 'terminal', {
  apiVersion: 1,
  component: TerminalView,
  styles: [terminalStyles],
})
