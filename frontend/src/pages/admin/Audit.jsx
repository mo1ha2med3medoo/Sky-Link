import { useState } from 'react';
import { useTranslation } from 'react-i18next';

import { getAuditLog } from '../../api/endpoints.js';
import { DataTable } from '../../components/admin/AdminUi.jsx';
import { IconList } from '../../components/icons.jsx';
import { EmptyState, ErrorState, PageHeader, Skeleton } from '../../components/ui.jsx';
import { parseAuditDetails } from '../../lib/charts.js';
import { formatDateTime } from '../../lib/format.js';
import { useAsync } from '../../lib/useAsync.js';

function Details({ text }) {
  const rows = parseAuditDetails(text);
  if (rows.length === 0) return <span className="muted">—</span>;
  return (
    <ul className="space-y-0.5 text-xs">
      {rows.map((r, i) => (
        <li key={`${r.key}-${i}`} dir="ltr" className="font-mono">
          {r.key && <span className="muted">{r.key}: </span>}
          {'from' in r ? (
            <>
              <span className="text-red-600 line-through dark:text-red-400">{String(r.from)}</span>
              {' → '}
              <span className="font-semibold text-emerald-700 dark:text-emerald-400">{String(r.to)}</span>
            </>
          ) : (
            <span>{String(r.value)}</span>
          )}
        </li>
      ))}
    </ul>
  );
}

export default function Audit() {
  const { t, i18n } = useTranslation();
  const [limit, setLimit] = useState(100);
  const list = useAsync(() => getAuditLog(limit), [limit]);

  const columns = [
    { key: 'time', header: t('admin.audit.time'), render: (a) => <span className="whitespace-nowrap">{formatDateTime(a.createdAt + 'Z', i18n.language)}</span> },
    { key: 'admin', header: t('admin.audit.admin'), render: (a) => a.adminName || '—' },
    { key: 'action', header: t('admin.audit.action.title'), render: (a) => <span className="badge-info">{t(`admin.audit.action.${a.action}`, { defaultValue: a.action })}</span> },
    { key: 'entity', header: t('admin.audit.entity'), render: (a) => <span className="font-mono text-xs" dir="ltr">{a.entityType}{a.entityId ? ` #${a.entityId}` : ''}</span> },
    { key: 'details', header: t('admin.audit.details'), render: (a) => <Details text={a.details} /> },
    { key: 'ip', header: t('admin.audit.ip'), render: (a) => <span className="font-mono text-xs" dir="ltr">{a.ip || '—'}</span> },
  ];

  return (
    <>
      <PageHeader title={t('admin.audit.title')} subtitle={t('admin.audit.subtitle')}>
        <select className="input !w-auto" value={limit} onChange={(e) => setLimit(Number(e.target.value))} aria-label={t('admin.audit.show')}>
          {[50, 100, 200, 500].map((n) => <option key={n} value={n}>{t('admin.audit.last', { count: n })}</option>)}
        </select>
        <button type="button" className="btn-secondary btn-sm" onClick={list.reload}>{t('admin.common.refresh')}</button>
      </PageHeader>
      {list.loading ? (
        <div className="space-y-2">{[1, 2, 3, 4, 5].map((i) => <Skeleton key={i} className="h-12" />)}</div>
      ) : list.error ? (
        <ErrorState error={list.error} onRetry={list.reload} />
      ) : list.data.length === 0 ? (
        <EmptyState icon={IconList} title={t('admin.audit.emptyTitle')} text={t('admin.audit.emptyText')} />
      ) : (
        <DataTable columns={columns} rows={list.data} />
      )}
    </>
  );
}
