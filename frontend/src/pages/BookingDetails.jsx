import { useState } from 'react';
import { useTranslation } from 'react-i18next';
import { Link, useParams } from 'react-router-dom';

import { cancelBooking, getBooking } from '../api/endpoints.js';
import BookingQr from '../components/BookingQr.jsx';
import RescheduleDialog from '../components/RescheduleDialog.jsx';
import StatusTimeline from '../components/StatusTimeline.jsx';
import { IconArrow, IconPin, IconPrinter } from '../components/icons.jsx';
import { ConfirmDialog, ErrorState, SimulatedNotice, Skeleton, StatusBadge } from '../components/ui.jsx';
import { errorMessage } from '../lib/errors.js';
import { formatDate, formatMoney, formatTime } from '../lib/format.js';
import { canCancel, canReschedule } from '../lib/status.js';
import { useAsync } from '../lib/useAsync.js';
import { useLocalized } from '../lib/useLocalized.js';
import { useToast } from '../store/toast.jsx';

function Item({ label, children }) {
  return (
    <div>
      <dt className="muted text-xs">{label}</dt>
      <dd className="mt-0.5 text-sm font-semibold">{children}</dd>
    </div>
  );
}

export default function BookingDetails() {
  const { id } = useParams();
  const { t, i18n } = useTranslation();
  const { name } = useLocalized();
  const toast = useToast();
  const { data: b, error, loading, reload } = useAsync(() => getBooking(id), [id]);
  const [confirmCancel, setConfirmCancel] = useState(false);
  const [moving, setMoving] = useState(false);
  const [busy, setBusy] = useState(false);

  async function doCancel() {
    setBusy(true);
    try {
      await cancelBooking(id);
      toast.success(t('bookings.cancelled'));
      setConfirmCancel(false);
      reload();
    } catch (err) {
      toast.error(errorMessage(t, err));
    } finally {
      setBusy(false);
    }
  }

  if (loading) return <div className="container-page space-y-4 py-10"><Skeleton className="h-12 w-1/2" /><Skeleton className="h-64" /></div>;
  if (error) return <div className="container-page py-10"><ErrorState error={error} onRetry={reload} /></div>;

  const a = b.applicant;
  return (
    <div className="container-page py-10">
      <Link to="/bookings" className="muted mb-4 inline-flex items-center gap-1 text-sm hover:text-brand-600 print:hidden">
        <IconArrow size={14} className="ltr:rotate-180" /> {t('bookings.back')}
      </Link>

      <div className="grid gap-6 lg:grid-cols-3">
        <div className="space-y-6 lg:col-span-2">
          <section className="card p-6">
            <div className="flex flex-wrap items-start justify-between gap-4">
              <div>
                <p className="muted text-sm">{t('wizard.reference')}</p>
                <h1 className="font-mono text-3xl tracking-wider" dir="ltr">{b.reference}</h1>
                <p className="mt-2 font-semibold">{name(b.visa.visaType)} — {name(b.visa.country)}</p>
              </div>
              <StatusBadge status={b.status} />
            </div>
            <dl className="mt-6 grid gap-5 sm:grid-cols-2">
              <Item label={t('wizard.appointment')}>{formatDate(b.appointment.date, i18n.language)} · {formatTime(b.appointment.time, i18n.language)}</Item>
              <Item label={t('wizard.center')}><span className="inline-flex items-center gap-1"><IconPin size={14} />{name(b.appointment.center)}</span></Item>
              <Item label={t('visas.fee')}>{formatMoney(b.fee, b.currency, i18n.language)}</Item>
              {b.travelDate && <Item label={t('wizard.travelDate')}>{formatDate(b.travelDate, i18n.language)}</Item>}
            </dl>
            <div className="mt-6 flex flex-wrap gap-2 print:hidden">
              {b.status === 'PaymentPending' && <Link to={`/pay/${b.id}`} className="btn-primary">{t('bookings.payNow')}</Link>}
              {!['Submitted', 'PaymentPending'].includes(b.status) && <Link to={`/receipt/${b.id}`} className="btn-secondary">{t('bookings.viewReceipt')}</Link>}
              {canReschedule(b.status) && <button type="button" className="btn-secondary" onClick={() => setMoving(true)}>{t('bookings.reschedule')}</button>}
              {canCancel(b.status) && <button type="button" className="btn-secondary text-red-600" onClick={() => setConfirmCancel(true)}>{t('bookings.cancel')}</button>}
              <button type="button" className="btn-ghost" onClick={() => window.print()}><IconPrinter size={16} /> {t('wizard.print')}</button>
            </div>
          </section>

          {a && (
            <section className="card p-6">
              <h2 className="mb-4 text-xl">{t('bookings.applicant')}</h2>
              <dl className="grid gap-5 sm:grid-cols-2">
                <Item label={t('wizard.fullName')}>{a.fullName}</Item>
                <Item label={t('wizard.passport')}><span dir="ltr">{a.passportNumber}</span></Item>
                <Item label={t('wizard.nationality')}>{a.nationality}</Item>
                <Item label={t('wizard.dob')}>{formatDate(a.dateOfBirth, i18n.language)}</Item>
                <Item label={t('wizard.passportExpiry')}>{formatDate(a.passportExpiry, i18n.language)}</Item>
                {a.phone && <Item label={t('auth.phone')}><span dir="ltr">{a.phone}</span></Item>}
              </dl>
            </section>
          )}

          <section className="card p-6">
            <h2 className="mb-5 text-xl">{t('tracking.history')}</h2>
            <StatusTimeline timeline={b.timeline} />
          </section>
        </div>

        <aside className="space-y-4">
          <div className="card p-6 text-center">
            <BookingQr reference={b.reference} />
            <p className="muted mt-3 text-xs">{t('wizard.qrNote')}</p>
          </div>
          <SimulatedNotice />
        </aside>
      </div>

      {confirmCancel && (
        <ConfirmDialog
          title={t('bookings.cancelTitle')}
          text={t('bookings.cancelText', { reference: b.reference })}
          confirmLabel={t('bookings.cancelConfirm')}
          danger
          busy={busy}
          onConfirm={doCancel}
          onClose={() => setConfirmCancel(false)}
        />
      )}
      {moving && (
        <RescheduleDialog
          booking={b}
          onClose={() => setMoving(false)}
          onDone={() => {
            setMoving(false);
            reload();
          }}
        />
      )}
    </div>
  );
}
