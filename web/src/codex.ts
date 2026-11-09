import CodexView from './components/CodexView.vue'
import { runtime } from './runtime'
import styles from './codex.css?inline'

runtime.toolbox.register('codex', 'codex', { apiVersion: 1, component: CodexView, styles: [styles] })
