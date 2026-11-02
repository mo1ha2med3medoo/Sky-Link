import { useEffect, useState } from 'react';
import { useTranslation } from 'react-i18next';
import { useNavigate, useParams } from 'react-router-dom';

import { trackBooking } from '../api/endpoints.js';
import StatusTimeline from '../components/StatusTimeline.jsx';
import { IconCalendar, IconPin, IconSearch, IconTicket } from '../components/icons.jsx';
import { EmptyState, ErrorState, PageHeader, Skeleton, StatusBadge } from '../components/ui.jsx';
import { formatDate, formatDateTime, formatTime } from '../lib/format.js';
import { useAsync } from '../lib/useAsync.js';
import { useLocalized } from '../lib/useLocalized.js';

export default function Tracking() {
  const { reference } = useParams();
  const navigate = useNavigate();
  const { t, i18n } = useTranslation();
  const { name } = useLocalized();
  const [input, setInput] = useState(reference || '');
  useEffect(() => {
    setInput(reference || '');
  }, [reference]);

  const result = useAsync(() => trackBooking(reference), [reference], { enabled: Boolean(reference) });

  const submit = (e) => {
    e.preventDefault();
    const ref = input.trim().toUpperCase();
    if (ref) navigate(`/track/${encodeURIComponent(ref)}`);
  };

  const b = result.data;
  return (
    <div className="container-page max-w-3xl py-10">
      <PageHeader title={t('tracking.title')} subtitle={t('tracking.subtitle')} />

      <form onSubmit={submit} className="card mb-8 flex flex-col gap-3 p-5 sm:flex-row">
        <label className="sr-only" htmlFor="track-ref">{t('tracking.reference')}</label>
        <input id="track-ref" dir="ltr" className="input flex-1 font-mono tracking-wider" placeholder="VB-XXXXXXXX" value={input} onChange={(e) => setInput(e.target.value.toUpperCase())} autoComplete="off" />
        <button type="submit" className="btn-primary" disabled={!input.trim()}>
          <IconSearch size={18} /> {t('tracking.track')}
        </button>
      </form>

      {!reference ? (
        <EmptyState icon={IconTicket} title={t('tracking.startTitle')} text={t('tracking.startText')} />
      ) : result.loading ? (
        <div className="space-y-4"><Skeleton className="h-32" /><Skeleton className="h-64" /></div>
      ) : result.error ? (
        result.error.code === 'BOOKING_NOT_FOUND' ? (
          <EmptyState icon={IconSearch} title={t('tracking.notFoundTitle')} text={t('tracking.notFoundText')} />
        ) : (
          <ErrorState error={result.error} onRetry={result.reload} />
        )
      ) : (
        <div className="space-y-6">
          <section className="card p-6">
            <div className="flex flex-wrap items-start justify-between gap-4">
              <div>
                <p className="muted text-sm">{t('tracking.reference')}</p>
                <p className="text-2xl font-extrabold tracking-wider" dir="ltr">{b.reference}</p>
              </div>
              <StatusBadge status={b.status} />
            </div>
            <dl className="mt-5 grid gap-4 text-sm sm:grid-cols-2">
              <div>
                <dt className="muted">{t('wizard.visa')}</dt>
                <dd className="mt-0.5 font-semibold">{name(b.visa.visaType)} — {name(b.visa.country)}</dd>
              </div>
              <div>
                <dt className="muted flex items-center gap-1"><IconCalendar size={14} /> {t('wizard.appointment')}</dt>
                <dd className="mt-0.5 font-semibold">{formatDate(b.appointment.date, i18n.language)} · {formatTime(b.appointment.time, i18n.language)}</dd>
              </div>
              <div className="sm:col-span-2">
                <dt className="muted flex items-center gap-1"><IconPin size={14} /> {t('wizard.center')}</dt>
                <dd className="mt-0.5 font-semibold">{name(b.appointment.center)} — {name(b.appointment.city)}</dd>
              </div>
            </dl>
            <p className="muted mt-4 text-xs">{t('tracking.updated')}: {formatDateTime(b.updatedAt, i18n.language)}</p>
          </section>
          <section className="card p-6">
            <h2 className="mb-5 text-xl">{t('tracking.history')}</h2>
            <StatusTimeline timeline={b.timeline} />
          </section>
        </div>
      )}
    </div>
  );
}
