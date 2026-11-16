import { useTranslation } from 'react-i18next';
import { Link, useParams } from 'react-router-dom';

import { getPayments } from '../api/endpoints.js';
import { IconPrinter, IconTicket } from '../components/icons.jsx';
import { EmptyState, ErrorState, SimulatedNotice, Skeleton, StatusBadge } from '../components/ui.jsx';
import { formatDate, formatDateTime, formatMoney, formatTime } from '../lib/format.js';
import { maskCard } from '../lib/payment.js';
import { useAsync } from '../lib/useAsync.js';
import { useLocalized } from '../lib/useLocalized.js';

function Line({ label, children }) {
  return (
    <div className="flex items-baseline justify-between gap-4 border-b border-dashed border-slate-200 py-2.5 text-sm last:border-0 dark:border-slate-800">
      <dt className="muted">{label}</dt>
      <dd className="text-end font-semibold">{children}</dd>
    </div>
  );
}

export default function Receipt() {
  const { bookingId } = useParams();
  const { t, i18n } = useTranslation();
  const { name } = useLocalized();
  const { data, error, loading, reload } = useAsync(() => getPayments(bookingId), [bookingId]);

  if (loading) return <div className="container-page max-w-2xl py-10"><Skeleton className="h-96" /></div>;
  if (error) return <div className="container-page max-w-2xl py-10"><ErrorState error={error} onRetry={reload} /></div>;

  const { booking: b, payments } = data;
  const paid = payments.find((p) => p.status === 'Success');
  if (!paid) {
    return (
      <div className="container-page max-w-2xl py-10">
        <EmptyState icon={IconTicket} title={t('receipt.noPaymentTitle')} text={t('receipt.noPaymentText')}>
          {b.status === 'PaymentPending' ? <Link to={`/pay/${b.id}`} className="btn-primary mt-2">{t('bookings.payNow')}</Link> : <Link to={`/bookings/${b.id}`} className="btn-secondary mt-2">{t('wizard.viewBooking')}</Link>}
        </EmptyState>
      </div>
    );
  }

  const failed = payments.filter((p) => p.status === 'Failed');
  return (
    <div className="container-page max-w-2xl py-10">
      <article className="card relative overflow-hidden">
        <div className="bg-gradient-to-br from-brand-700 to-accent-600 px-6 py-6 text-white">
          <p className="text-sm text-brand-100">{t('receipt.subtitle')}</p>
          <h1 className="mt-1 text-3xl text-white">{t('receipt.title')}</h1>
        </div>
        <span className="pointer-events-none absolute end-6 top-20 -rotate-12 rounded-lg border-4 border-amber-500/60 px-3 py-1 text-lg font-black tracking-widest text-amber-500/60">{t('receipt.stamp')}</span>
        <div className="p-6">
          <p className="muted text-sm">{t('receipt.amountPaid')}</p>
          <p className="text-4xl font-extrabold text-emerald-600 dark:text-emerald-400">{formatMoney(paid.amount, paid.currency, i18n.language)}</p>
          <dl className="mt-5">
            <Line label={t('receipt.number')}><span className="font-mono" dir="ltr">{paid.providerRef}</span></Line>
            <Line label={t('receipt.date')}>{formatDateTime(paid.createdAt, i18n.language)}</Line>
            <Line label={t('receipt.method')}><span dir="ltr">{maskCard(paid.cardLast4)}</span></Line>
            <Line label={t('wizard.reference')}><span className="font-mono" dir="ltr">{b.reference}</span></Line>
            <Line label={t('wizard.visa')}>{name(b.visa.visaType)} — {name(b.visa.country)}</Line>
            <Line label={t('wizard.appointment')}>{formatDate(b.appointment.date, i18n.language)} · {formatTime(b.appointment.time, i18n.language)}</Line>
            <Line label={t('wizard.center')}>{name(b.appointment.center)}</Line>
            <Line label={t('tracking.status')}><StatusBadge status={b.status} /></Line>
          </dl>
          {failed.length > 0 && <p className="muted mt-4 text-xs">{t('receipt.failedAttempts', { count: failed.length })}</p>}
          <div className="mt-6 print:hidden">
            <SimulatedNotice />
            <div className="mt-4 flex flex-wrap gap-3">
              <button type="button" className="btn-primary" onClick={() => window.print()}><IconPrinter size={16} /> {t('wizard.print')}</button>
              <Link to={`/bookings/${b.id}`} className="btn-secondary">{t('wizard.viewBooking')}</Link>
              <Link to="/bookings" className="btn-ghost">{t('bookings.back')}</Link>
            </div>
          </div>
        </div>
      </article>
    </div>
  );
}
