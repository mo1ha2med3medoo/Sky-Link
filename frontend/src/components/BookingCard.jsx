import { useTranslation } from 'react-i18next';
import { Link } from 'react-router-dom';

import { formatDate, formatMoney, formatTime } from '../lib/format.js';
import { canCancel, canReschedule } from '../lib/status.js';
import { useLocalized } from '../lib/useLocalized.js';
import { IconCalendar, IconPin } from './icons.jsx';
import { StatusBadge } from './ui.jsx';

export default function BookingCard({ booking, onCancel, onReschedule }) {
  const { t, i18n } = useTranslation();
  const { name } = useLocalized();
  return (
    <article className="card card-hover p-5">
      <div className="flex flex-wrap items-start justify-between gap-3">
        <div>
          <Link to={`/bookings/${booking.id}`} className="font-mono text-lg font-extrabold tracking-wider text-brand-700 hover:underline dark:text-brand-300" dir="ltr">
            {booking.reference}
          </Link>
          <p className="mt-1 font-semibold">{name(booking.visa.visaType)} — {name(booking.visa.country)}</p>
        </div>
        <StatusBadge status={booking.status} />
      </div>
      <div className="muted mt-3 grid gap-2 text-sm sm:grid-cols-2">
        <p className="flex items-center gap-1.5"><IconCalendar size={15} /> {formatDate(booking.appointment.date, i18n.language)} · {formatTime(booking.appointment.time, i18n.language)}</p>
        <p className="flex items-center gap-1.5"><IconPin size={15} /> {name(booking.appointment.center)}</p>
      </div>
      <div className="mt-4 flex flex-wrap items-center justify-between gap-3">
        <span className="font-bold">{formatMoney(booking.fee, booking.currency, i18n.language)}</span>
        <div className="flex flex-wrap gap-2">
          {booking.status === 'PaymentPending' && <Link to={`/pay/${booking.id}`} className="btn-primary btn-sm">{t('bookings.payNow')}</Link>}
          <Link to={`/bookings/${booking.id}`} className="btn-secondary btn-sm">{t('bookings.view')}</Link>
          {canReschedule(booking.status) && <button type="button" className="btn-secondary btn-sm" onClick={() => onReschedule(booking)}>{t('bookings.reschedule')}</button>}
          {canCancel(booking.status) && <button type="button" className="btn-ghost btn-sm text-red-600 hover:bg-red-50 dark:text-red-400 dark:hover:bg-red-950" onClick={() => onCancel(booking)}>{t('bookings.cancel')}</button>}
        </div>
      </div>
    </article>
  );
}
