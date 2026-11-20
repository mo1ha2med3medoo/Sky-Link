import { useState } from 'react';
import { useTranslation } from 'react-i18next';
import { useNavigate } from 'react-router-dom';

import { downloadBookingsCsv, getAdminBookings } from '../../api/endpoints.js';
import { DataTable, useSave } from '../../components/admin/AdminUi.jsx';
import { IconDownload, IconSearch, IconTicket } from '../../components/icons.jsx';
import { EmptyState, ErrorState, PageHeader, Skeleton, StatusBadge } from '../../components/ui.jsx';
import { formatDate, formatMoney, formatTime } from '../../lib/format.js';
import { ALL_STATUSES } from '../../lib/status.js';
import { useAsync } from '../../lib/useAsync.js';
import { useDebounced } from '../../lib/useDebounced.js';
import { useLocalized } from '../../lib/useLocalized.js';

const PAGE = 15;
const SORT_KEYS = ['createdAt', 'appointmentDate', 'status', 'fee', 'reference', 'applicant', 'country'];

export default function Applications() {
  const { t, i18n } = useTranslation();
  const { name } = useLocalized();
  const navigate = useNavigate();
  const { busy, run } = useSave();
  const [q, setQ] = useState('');
  const [status, setStatus] = useState('');
  const [sortBy, setSortBy] = useState('createdAt');
  const [order, setOrder] = useState('desc');
  const [algorithm, setAlgorithm] = useState('merge');
  const [page, setPage] = useState(0);
  const dq = useDebounced(q);

  const filters = { q: dq, status, sortBy, order, algorithm };
  const list = useAsync(() => getAdminBookings({ ...filters, limit: PAGE, offset: page * PAGE }), [dq, status, sortBy, order, algorithm, page]);

  const change = (setter) => (e) => {
    setter(e.target.value);
    setPage(0);
  };

  const columns = [
    { key: 'reference', header: t('wizard.reference'), render: (b) => <span className="font-mono font-semibold" dir="ltr">{b.reference}</span> },
    { key: 'applicant', header: t('admin.applications.applicant'), render: (b) => b.applicant.name || '—' },
    { key: 'visa', header: t('wizard.visa'), render: (b) => `${name(b.visa.visaType)} — ${name(b.visa.country)}` },
    { key: 'appointment', header: t('wizard.appointment'), render: (b) => `${formatDate(b.appointment.date, i18n.language)} · ${formatTime(b.appointment.time, i18n.language)}` },
    { key: 'status', header: t('tracking.status'), render: (b) => <StatusBadge status={b.status} /> },
    { key: 'fee', header: t('visas.fee'), className: 'text-end', render: (b) => formatMoney(b.fee, b.currency, i18n.language) },
  ];

  const total = list.data ? list.data.total : 0;
  const first = total === 0 ? 0 : page * PAGE + 1;
  const last = Math.min(total, (page + 1) * PAGE);

  return (
    <>
      <PageHeader title={t('admin.applications.title')} subtitle={t('admin.applications.subtitle')}>
        <button type="button" className="btn-secondary btn-sm" disabled={busy} onClick={() => run(() => downloadBookingsCsv(filters))}>
          <IconDownload size={16} /> {t('admin.applications.export')}
        </button>
      </PageHeader>

      <div className="card mb-4 grid gap-3 p-4 sm:grid-cols-2 xl:grid-cols-[2fr_1fr_1fr_auto_1fr]">
        <div className="relative">
          <IconSearch size={16} className="pointer-events-none absolute start-3 top-3 text-slate-400" />
          <input className="input ps-9" value={q} onChange={change(setQ)} placeholder={t('admin.applications.search')} aria-label={t('admin.applications.search')} />
        </div>
        <select className="input" value={status} onChange={change(setStatus)} aria-label={t('tracking.status')}>
          <option value="">{t('admin.applications.allStatuses')}</option>
          {ALL_STATUSES.map((s) => <option key={s} value={s}>{t(`status.${s}`)}</option>)}
        </select>
        <select className="input" value={sortBy} onChange={change(setSortBy)} aria-label={t('admin.applications.sortBy')}>
          {SORT_KEYS.map((k) => <option key={k} value={k}>{t(`admin.applications.sort.${k}`)}</option>)}
        </select>
        <button type="button" className="btn-secondary" onClick={() => { setOrder(order === 'asc' ? 'desc' : 'asc'); setPage(0); }} aria-label={t('admin.applications.order')}>
          {order === 'asc' ? '↑ ' : '↓ '}{t(`admin.applications.${order}`)}
        </button>
        <select className="input" value={algorithm} onChange={change(setAlgorithm)} aria-label={t('admin.applications.algorithm')} title={t('admin.applications.algorithmHint')}>
          <option value="merge">{t('admin.applications.merge')}</option>
          <option value="quick">{t('admin.applications.quick')}</option>
        </select>
      </div>

      {list.loading ? (
        <div className="space-y-2">{[1, 2, 3, 4, 5].map((i) => <Skeleton key={i} className="h-12" />)}</div>
      ) : list.error ? (
        <ErrorState error={list.error} onRetry={list.reload} />
      ) : list.data.items.length === 0 ? (
        <EmptyState icon={IconTicket} title={t('admin.applications.emptyTitle')} text={t('admin.applications.emptyText')} />
      ) : (
        <>
          <DataTable columns={columns} rows={list.data.items} onRowClick={(b) => navigate(`/admin/applications/${b.id}`)} />
          <div className="mt-4 flex items-center justify-between gap-3 text-sm">
            <span className="muted">{t('admin.applications.showing', { from: first, to: last, total })}</span>
            <div className="flex gap-2">
              <button type="button" className="btn-secondary btn-sm" disabled={page === 0} onClick={() => setPage(page - 1)}>{t('admin.common.previous')}</button>
              <button type="button" className="btn-secondary btn-sm" disabled={last >= total} onClick={() => setPage(page + 1)}>{t('admin.common.next')}</button>
            </div>
          </div>
        </>
      )}
    </>
  );
}
