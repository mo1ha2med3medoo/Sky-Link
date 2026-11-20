import { useState } from 'react';
import { useTranslation } from 'react-i18next';
import { Link, useParams } from 'react-router-dom';

import { changeBookingStatus, getAdminBooking, reviewUploadedDocument } from '../../api/endpoints.js';
import { DataTable, useSave } from '../../components/admin/AdminUi.jsx';
import StatusTimeline from '../../components/StatusTimeline.jsx';
import { ErrorState, Field, PageHeader, Skeleton, Spinner, StatusBadge } from '../../components/ui.jsx';
import { formatDate, formatDateTime, formatMoney, formatTime } from '../../lib/format.js';
import { maskCard } from '../../lib/payment.js';
import { useAsync } from '../../lib/useAsync.js';
import { useLocalized } from '../../lib/useLocalized.js';

function Item({ label, children }) {
  return (
    <div>
      <dt className="muted text-xs uppercase tracking-wide">{label}</dt>
      <dd className="mt-0.5 font-semibold">{children || '—'}</dd>
    </div>
  );
}

const DOC_BADGE = { Accepted: 'badge-success', Rejected: 'badge-danger', Pending: 'badge-warning' };

export default function ApplicationDetail() {
  const { id } = useParams();
  const { t, i18n } = useTranslation();
  const { name, pick } = useLocalized();
  const { busy, run } = useSave();
  const detail = useAsync(() => getAdminBooking(id), [id]);
  const [next, setNext] = useState('');
  const [note, setNote] = useState('');

  if (detail.loading) return <Skeleton className="h-96" />;
  if (detail.error) return <ErrorState error={detail.error} onRetry={detail.reload} />;
  const b = detail.data;
  const a = b.applicant;
  const lang = i18n.language;

  async function submitStatus(e) {
    e.preventDefault();
    if (!next) return;
    const res = await run(() => changeBookingStatus(b.id, next, note.trim()), 'admin.applications.statusChanged');
    if (res.ok) {
      setNext('');
      setNote('');
      detail.reload();
    }
  }

  async function review(doc, status) {
    const res = await run(() => reviewUploadedDocument(doc.id, status), 'admin.applications.documentUpdated');
    if (res.ok) detail.reload();
  }

  const paymentColumns = [
    { key: 'createdAt', header: t('receipt.date'), render: (p) => formatDateTime(p.createdAt, lang) },
    { key: 'amount', header: t('payment.amount'), render: (p) => formatMoney(p.amount, p.currency, lang) },
    { key: 'card', header: t('receipt.method'), render: (p) => <span dir="ltr">{maskCard(p.cardLast4)}</span> },
    {
      key: 'status',
      header: t('tracking.status'),
      render: (p) => (
        <span className={p.status === 'Success' ? 'badge-success' : 'badge-danger'}>
          {p.status === 'Success' ? t('admin.applications.paymentSuccess') : t('admin.applications.paymentFailed')}
          {p.failureReason ? ` · ${t(`payment.reasons.${p.failureReason}`, { defaultValue: p.failureReason })}` : ''}
        </span>
      ),
    },
  ];

  return (
    <>
      <PageHeader title={b.reference} subtitle={`${name(b.visa.visaType)} — ${name(b.visa.country)}`}>
        <Link to="/admin/applications" className="btn-secondary btn-sm">{t('admin.applications.backToList')}</Link>
      </PageHeader>

      <div className="grid gap-6 xl:grid-cols-3">
        <div className="space-y-6 xl:col-span-2">
          <section className="card p-6">
            <div className="mb-4 flex flex-wrap items-center gap-3">
              <StatusBadge status={b.status} />
              <span className="muted text-sm">{t('admin.applications.created', { date: formatDateTime(b.createdAt, lang) })}</span>
            </div>
            <dl className="grid gap-4 sm:grid-cols-2">
              <Item label={t('admin.applications.applicant')}>{a && a.fullName}</Item>
              <Item label={t('admin.applications.passport')}><span dir="ltr">{a && a.passportNumber}</span></Item>
              <Item label={t('admin.applications.nationality')}>{a && a.nationality}</Item>
              <Item label={t('admin.applications.birth')}>{a && a.dateOfBirth && formatDate(a.dateOfBirth, lang)}</Item>
              <Item label={t('wizard.appointment')}>{`${formatDate(b.appointment.date, lang)} · ${formatTime(b.appointment.time, lang)}`}</Item>
              <Item label={t('wizard.center')}>{name(b.appointment.center)}</Item>
              <Item label={t('visas.fee')}>{formatMoney(b.fee, b.currency, lang)}</Item>
              <Item label={t('admin.applications.travelDate')}>{b.travelDate && formatDate(b.travelDate, lang)}</Item>
            </dl>
          </section>

          <section>
            <h2 className="mb-3 text-lg">{t('admin.applications.payments')}</h2>
            {b.payments.length === 0 ? <p className="muted text-sm">{t('admin.applications.noPayments')}</p> : <DataTable columns={paymentColumns} rows={b.payments} />}
          </section>

          <section className="card p-6">
            <h2 className="mb-3 text-lg">{t('admin.applications.documents')}</h2>
            {b.documents.length === 0 ? (
              <p className="muted text-sm">{t('admin.applications.noDocuments')}</p>
            ) : (
              <ul className="divide-y divide-slate-100 dark:divide-slate-800">
                {b.documents.map((d) => (
                  <li key={d.id} className="flex flex-wrap items-center justify-between gap-3 py-3">
                    <div className="min-w-0">
                      <p className="truncate font-semibold">{d.fileName}</p>
                      <p className="muted text-xs">{pick(d.requirementEn, d.requirementAr) || t('admin.applications.otherDocument')}</p>
                    </div>
                    <div className="flex items-center gap-2">
                      <span className={DOC_BADGE[d.status] || 'badge-neutral'}>{t(`admin.applications.doc.${d.status}`, { defaultValue: d.status })}</span>
                      <button type="button" className="btn-secondary btn-sm" disabled={busy || d.status === 'Accepted'} onClick={() => review(d, 'Accepted')}>{t('admin.applications.accept')}</button>
                      <button type="button" className="btn-secondary btn-sm text-red-600" disabled={busy || d.status === 'Rejected'} onClick={() => review(d, 'Rejected')}>{t('admin.applications.reject')}</button>
                    </div>
                  </li>
                ))}
              </ul>
            )}
          </section>
        </div>

        <div className="space-y-6">
          <section className="card p-6">
            <h2 className="mb-3 text-lg">{t('admin.applications.changeStatus')}</h2>
            {b.allowedNextStatuses.length === 0 ? (
              <p className="muted text-sm">{t('admin.applications.finalStatus')}</p>
            ) : (
              <form onSubmit={submitStatus} className="space-y-4">
                <Field label={t('admin.applications.newStatus')} htmlFor="ns-status">
                  <select id="ns-status" className="input" value={next} onChange={(e) => setNext(e.target.value)}>
                    <option value="">{t('admin.applications.choose')}</option>
                    {b.allowedNextStatuses.map((s) => <option key={s} value={s}>{t(`status.${s}`)}</option>)}
                  </select>
                </Field>
                <Field label={t('admin.applications.note')} hint={t('admin.applications.noteHint')} htmlFor="ns-note">
                  <textarea id="ns-note" className="input min-h-[88px]" maxLength={500} value={note} onChange={(e) => setNote(e.target.value)} />
                </Field>
                <button type="submit" className="btn-primary w-full" disabled={!next || busy}>
                  {busy && <Spinner className="h-4 w-4" />} {t('admin.applications.apply')}
                </button>
              </form>
            )}
          </section>

          <section className="card p-6">
            <h2 className="mb-4 text-lg">{t('admin.applications.timeline')}</h2>
            <StatusTimeline timeline={b.timeline} />
          </section>
        </div>
      </div>
    </>
  );
}
