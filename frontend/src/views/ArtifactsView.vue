<script setup lang="ts">
import { computed, onMounted, ref } from 'vue'
import { api, formatTime, humanBytes } from '../api/client'
import { t } from '../i18n'
import { useAppStore } from '../stores/app'
import type { Artifact } from '../types'
import Icon from '../components/Icon.vue'
import EmptyState from '../components/EmptyState.vue'

const app = useAppStore()
const items = ref<Artifact[]>([])
const stats = ref<Record<string, number>>({})
const loading = ref(true)
const busy = ref('')
const filter = ref('')
const syncTaskId = ref('')

const visible = computed(() => filter.value ? items.value.filter((item) => item.status === filter.value) : items.value)

async function load() {
  loading.value = true
  try {
    const query = filter.value ? `?status=${encodeURIComponent(filter.value)}` : ''
    const data = await api.get<{ items: Artifact[]; stats: Record<string, number> }>(`/api/v1/artifacts${query}`)
    items.value = data.items || []
    stats.value = data.stats || {}
  } catch (error) {
    app.fromError(error, t('加载产物列表失败'))
  } finally {
    loading.value = false
  }
}

async function action(item: Artifact, kind: 'verify' | 'archive' | 'retry') {
  busy.value = `${kind}:${item.id}`
  try {
    await api.post(`/api/v1/artifacts/${item.id}/${kind}`)
    app.toast('success', t('操作已提交'), kind === 'archive' ? t('归档在后台进行，稍后刷新查看') : '')
    await load()
  } catch (error) {
    app.fromError(error, t('产物操作失败'))
  } finally {
    busy.value = ''
  }
}

async function remove(item: Artifact) {
  if (!window.confirm(t('删除产物记录？勾选删除文件会同时移除磁盘文件。'))) return
  const files = window.confirm(t('是否同时删除磁盘文件？选择“取消”只删除记录。'))
  busy.value = `delete:${item.id}`
  try {
    await api.delete(`/api/v1/artifacts/${item.id}?files=${files ? '1' : '0'}`)
    app.toast('success', t('产物已删除'))
    await load()
  } catch (error) {
    app.fromError(error, t('删除产物失败'))
  } finally {
    busy.value = ''
  }
}

async function sync() {
  if (!syncTaskId.value.trim()) return
  busy.value = 'sync'
  try {
    const created = await api.post<Artifact[]>('/api/v1/artifacts/sync', { taskId: syncTaskId.value.trim() })
    app.toast('success', t('已同步 {0} 个产物', [String(created.length)]))
    await load()
  } catch (error) {
    app.fromError(error, t('同步产物失败'))
  } finally {
    busy.value = ''
  }
}

onMounted(load)
</script>

<template>
  <div>
    <div class="page-head">
      <div>
        <div class="page-kicker">DELIVERY / ARTIFACTS</div>
        <h1>{{ t('产物交付') }}</h1>
        <p class="page-sub">{{ t('转换产物的校验、归档、下载与重试。归档包含 GGUF、报告与 SHA256SUMS。') }}</p>
      </div>
      <div class="page-actions">
        <button class="btn" :disabled="loading" @click="load"><Icon name="refresh" :size="13" /> {{ t('刷新') }}</button>
      </div>
    </div>

    <div class="stat-grid" style="margin-bottom: 14px">
      <div class="card stat-card"><div class="stat-label">{{ t('全部产物') }}</div><div class="stat-value">{{ stats.total || 0 }}</div></div>
      <div class="card stat-card"><div class="stat-label">{{ t('已校验') }}</div><div class="stat-value">{{ stats.verified || 0 }}</div></div>
      <div class="card stat-card"><div class="stat-label">{{ t('已归档') }}</div><div class="stat-value">{{ stats.archived || 0 }}</div></div>
      <div class="card stat-card"><div class="stat-label">{{ t('异常') }}</div><div class="stat-value">{{ stats.failed || 0 }}</div></div>
    </div>

    <div class="card">
      <div class="card-header">
        <div>
          <div class="card-title">{{ t('产物列表') }}</div>
          <div class="card-subtitle">{{ t('校验失败或文件缺失时会保留记录，可用于重试。') }}</div>
        </div>
        <div class="card-header-actions">
          <select v-model="filter" class="select" style="width: 150px" @change="load">
            <option value="">{{ t('全部状态') }}</option>
            <option value="PENDING">PENDING</option>
            <option value="VERIFIED">VERIFIED</option>
            <option value="ARCHIVING">ARCHIVING</option>
            <option value="ARCHIVED">ARCHIVED</option>
            <option value="FAILED">FAILED</option>
            <option value="MISSING">MISSING</option>
          </select>
        </div>
      </div>
      <div class="card-body">
        <div class="field" style="max-width: 560px; margin-bottom: 12px">
          <label class="field-label">{{ t('按任务同步产物') }}</label>
          <div class="input-with-button">
            <input v-model="syncTaskId" class="input mono" placeholder="task_xxx" />
            <button class="btn btn-sm" :disabled="busy === 'sync'" @click="sync">{{ t('同步') }}</button>
          </div>
          <div class="field-hint">{{ t('任务成功但未登记产物时使用；重复同步不会创建重复记录。') }}</div>
        </div>

        <EmptyState v-if="!loading && !visible.length" icon="download" :title="t('还没有产物')" :copy="t('完成一次转换后，产物会自动出现在这里。')" />
        <div v-else class="table-wrap">
          <table class="table">
            <thead>
              <tr>
                <th>{{ t('类型') }}</th>
                <th>{{ t('任务 / 模型') }}</th>
                <th>{{ t('大小') }}</th>
                <th>{{ t('状态') }}</th>
                <th>{{ t('SHA256') }}</th>
                <th>{{ t('时间') }}</th>
                <th style="width: 240px">{{ t('操作') }}</th>
              </tr>
            </thead>
            <tbody>
              <tr v-for="item in visible" :key="item.id">
                <td><span class="badge no-dot">{{ item.kind }}</span></td>
                <td class="mono tiny">
                  <div>{{ item.task_id || '—' }}</div>
                  <div class="faint">{{ item.model_id || '—' }}</div>
                </td>
                <td>{{ humanBytes(item.size) }}</td>
                <td>
                  <span class="badge no-dot" :class="{ warning: item.status === 'FAILED' || item.status === 'MISSING', success: item.status === 'VERIFIED' || item.status === 'ARCHIVED' }">
                    {{ item.status }}
                  </span>
                  <div v-if="item.error" class="faint tiny">{{ item.error }}</div>
                </td>
                <td class="mono tiny">{{ item.sha256 ? item.sha256.slice(0, 12) + '…' : '—' }}</td>
                <td class="tiny">{{ formatTime(item.created_at) }}</td>
                <td>
                  <div class="btn-row" style="gap: 4px; flex-wrap: wrap">
                    <button class="btn btn-sm" :disabled="busy !== ''" @click="action(item, 'verify')">{{ t('校验') }}</button>
                    <button class="btn btn-sm" :disabled="busy !== ''" @click="action(item, 'archive')">{{ t('归档') }}</button>
                    <a v-if="item.path" class="btn btn-sm" :href="`/api/v1/artifacts/${item.id}/download`"><Icon name="download" :size="11" /> {{ t('下载') }}</a>
                    <button class="btn btn-sm" :disabled="busy !== ''" @click="action(item, 'retry')">{{ t('重试') }}</button>
                    <button class="btn btn-sm btn-danger" :disabled="busy !== ''" @click="remove(item)"><Icon name="trash" :size="11" /></button>
                  </div>
                </td>
              </tr>
            </tbody>
          </table>
        </div>
      </div>
    </div>
  </div>
</template>
