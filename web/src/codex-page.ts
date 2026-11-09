import CodexPage from './components/CodexPage.vue'
import { runtime } from './runtime'
import styles from './codex.css?inline'

runtime.register('codex', { apiVersion: 1, component: CodexPage, styles: [styles] })
