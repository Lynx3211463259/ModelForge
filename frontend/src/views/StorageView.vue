<script setup lang="ts">
import { onMounted, ref } from 'vue'
import { api, humanBytes } from '../api/client'
import { t } from '../i18n'
import { useAppStore } from '../stores/app'
import Icon from '../components/Icon.vue'

interface DuplicateGroup { size: number; hash: string; paths: string[]; wastedBytes: number }
interface Report {
  checkedAt: string
  mode: string
  scannedFiles: number
  minSizeBytes: number
  reclaimableBytes: number
  roots: Array<{ path: string; files: number; bytes: number }>
  duplicateGroups: DuplicateGroup[]
  orphanGguf: Array<{ path: string; size: number }>
  truncated: boolean
}

const app = useAppStore()
const report = ref<Report | null>(null)
const loading = ref(false)
const fullHash = ref(false)
const maxFiles = ref(0)

async function run() {
  loading.value = true
  try {
    report.value = await api.post<Report>('/api/v1/storage/analysis', { fullHash: fullHash.value, maxFiles: maxFiles.value })
  } catch (error) {
    app.fromError(error, t('存储分析失败'))
  } finally {
    loading.value = false
  }
}

onMounted(run)
</script>

<template>
  <div>
    <div class="page-head">
      <div>
        <div class="page-kicker">DELIVERY / STORAGE</div>
        <h1>{{ t('存储分析') }}</h1>
        <p class="page-sub">{{ t('按目录统计占用，基于大小与哈希识别重复模型，并列出未被引用的 GGUF。') }}</p>
      </div>
      <div class="page-actions">
        <label class="check" style="margin-right: 8px">
          <input v-model="fullHash" type="checkbox" /><span>{{ t('全量 SHA256（更慢但更准确）') }}</span>
        </label>
        <button class="btn btn-primary" :disabled="loading" @click="run">
          <span v-if="loading" class="spinner"></span><Icon v-else name="refresh" :size="13" /> {{ t('重新分析') }}
        </button>
      </div>
    </div>

    <div v-if="report" class="stat-grid" style="margin-bottom: 14px">
      <div class="card stat-card"><div class="stat-label">{{ t('扫描文件') }}</div><div class="stat-value">{{ report.scannedFiles }}</div></div>
      <div class="card stat-card"><div class="stat-label">{{ t('可回收空间') }}</div><div class="stat-value">{{ humanBytes(report.reclaimableBytes) }}</div></div>
      <div class="card stat-card"><div class="stat-label">{{ t('重复组') }}</div><div class="stat-value">{{ report.duplicateGroups.length }}</div></div>
      <div class="card stat-card"><div class="stat-label">{{ t('孤儿 GGUF') }}</div><div class="stat-value">{{ report.orphanGguf.length }}</div></div>
    </div>

    <div v-if="report && report.truncated" class="notice warning" style="margin-bottom: 12px">
      <Icon name="warning" :size="14" class="notice-icon" />
      <div>{{ t('已达到扫描文件上限，结果可能不完整。可在设置中调整上限。') }}</div>
    </div>

    <div v-if="report" class="split-panel">
      <div class="card">
        <div class="card-header"><div><div class="card-title">{{ t('目录占用') }}</div><div class="card-subtitle">{{ report.mode }} · {{ report.checkedAt }}</div></div></div>
        <div class="card-body">
          <div v-for="root in report.roots" :key="root.path" class="kv">
            <span class="mono tiny" style="word-break: break-all">{{ root.path }}</span>
            <span>{{ humanBytes(root.bytes) }} · {{ root.files }} {{ t('文件') }}</span>
          </div>
        </div>
      </div>

      <div class="card">
        <div class="card-header">
          <div><div class="card-title">{{ t('重复模型 / 文件') }}</div><div class="card-subtitle">{{ t('同尺寸分组后按哈希确认；全量模式更准确。') }}</div></div>
          <span class="tag">{{ report.duplicateGroups.length }}</span>
        </div>
        <div class="card-body">
          <div v-if="!report.duplicateGroups.length" class="faint small">{{ t('未发现超过阈值的重复文件。') }}</div>
          <div v-for="group in report.duplicateGroups.slice(0, 20)" :key="group.hash" class="dup-group">
            <div class="dup-head">
              <span class="mono tiny">{{ group.hash.slice(0, 16) }}…</span>
              <span class="badge no-dot warning">{{ humanBytes(group.wastedBytes) }} {{ t('可回收') }}</span>
            </div>
            <div v-for="path in group.paths" :key="path" class="mono tiny faint" style="word-break: break-all">{{ path }}</div>
          </div>
        </div>
      </div>
    </div>

    <div v-if="report && report.orphanGguf.length" class="card" style="margin-top: 14px">
      <div class="card-header"><div><div class="card-title">{{ t('孤儿 GGUF') }}</div><div class="card-subtitle">{{ t('不在模型版本树或任务输出记录中，可人工确认后清理。') }}</div></div></div>
      <div class="card-body">
        <div v-for="item in report.orphanGguf.slice(0, 50)" :key="item.path" class="kv">
          <span class="mono tiny" style="word-break: break-all">{{ item.path }}</span>
          <span>{{ humanBytes(item.size) }}</span>
        </div>
      </div>
    </div>
  </div>
</template>

<style scoped>
.dup-group { border-top: 1px solid var(--border); padding: 8px 0; }
.dup-group:first-of-type { border-top: 0; }
.dup-head { display: flex; justify-content: space-between; gap: 8px; margin-bottom: 4px; }
</style>
