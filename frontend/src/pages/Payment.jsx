import { useEffect, useState } from 'react';
import { useTranslation } from 'react-i18next';
import { Link, useNavigate, useParams } from 'react-router-dom';

import { getBooking, payBooking } from '../api/endpoints.js';
import { IconAlert, IconCreditCard, IconLock } from '../components/icons.jsx';
import { EmptyState, ErrorState, Field, PageHeader, SimulatedNotice, Skeleton, Spinner, StatusBadge } from '../components/ui.jsx';
import { errorMessage } from '../lib/errors.js';
import { formatDate, formatMoney, formatTime } from '../lib/format.js';
import { TEST_CARDS, cardBrand, digitsOnly, formatCardNumber, formatExpiry, validateCard } from '../lib/payment.js';
import { useAsync } from '../lib/useAsync.js';
import { useLocalized } from '../lib/useLocalized.js';
import { useAuth } from '../store/auth.jsx';
import { useNotifications } from '../store/notifications.jsx';
import { useToast } from '../store/toast.jsx';

export default function Payment() {
  const { bookingId } = useParams();
  const { t, i18n } = useTranslation();
  const { name } = useLocalized();
  const { user } = useAuth();
  const toast = useToast();
  const navigate = useNavigate();
  const { refresh } = useNotifications();
  const booking = useAsync(() => getBooking(bookingId), [bookingId]);

  const [values, setValues] = useState({ cardNumber: '', cardHolder: '', expiry: '', cvc: '' });
  const [errors, setErrors] = useState({});
  const [busy, setBusy] = useState(false);
  const [declinedReason, setDeclinedReason] = useState('');

  useEffect(() => {
    if (user) setValues((v) => (v.cardHolder ? v : { ...v, cardHolder: user.fullName }));
  }, [user]);

  const fillTestCard = (number) => {
    setValues((v) => ({ ...v, cardNumber: number, expiry: v.expiry || '12/35', cvc: v.cvc || '123' }));
    setErrors({});
    setDeclinedReason('');
  };

  async function submit(e) {
    e.preventDefault();
    const found = validateCard(values);
    setErrors(found);
    setDeclinedReason('');
    if (Object.keys(found).length) return;
    setBusy(true);
    try {
      const res = await payBooking({
        bookingId: Number(bookingId),
        cardNumber: digitsOnly(values.cardNumber),
        cardHolder: values.cardHolder.trim(),
        expiry: values.expiry,
        cvc: values.cvc,
      });
      refresh();
      if (res.success) {
        toast.success(t('payment.paid'));
        navigate(`/receipt/${bookingId}`, { replace: true });
      } else {
        setDeclinedReason(res.payment?.failureReason || 'CARD_DECLINED');
        setValues((v) => ({ ...v, cvc: '' }));
        booking.reload();
      }
    } catch (err) {
      if (err.code === 'ALREADY_PAID') {
        toast.info(errorMessage(t, err));
        navigate(`/receipt/${bookingId}`, { replace: true });
      } else {
        if (Object.keys(err.fieldErrors || {}).length) setErrors(err.fieldErrors);
        toast.error(errorMessage(t, err));
      }
    } finally {
      setBusy(false);
    }
  }

  if (booking.loading) return <div className="container-page py-10"><Skeleton className="h-96" /></div>;
  if (booking.error) return <div className="container-page py-10"><ErrorState error={booking.error} onRetry={booking.reload} /></div>;
  const b = booking.data;

  if (b.status !== 'PaymentPending') {
    return (
      <div className="container-page max-w-2xl py-10">
        <EmptyState icon={IconAlert} title={t('payment.notPayableTitle')} text={t('payment.notPayableText', { status: t(`status.${b.status}`, { defaultValue: b.status }) })}>
          <div className="mt-2 flex flex-wrap justify-center gap-2">
            <Link to={`/receipt/${b.id}`} className="btn-primary">{t('bookings.viewReceipt')}</Link>
            <Link to={`/bookings/${b.id}`} className="btn-secondary">{t('wizard.viewBooking')}</Link>
          </div>
        </EmptyState>
      </div>
    );
  }

  const brand = cardBrand(values.cardNumber);
  const amount = formatMoney(b.fee, b.currency, i18n.language);
  return (
    <div className="container-page py-10">
      <PageHeader title={t('payment.title')} subtitle={t('payment.subtitle')} />
      <SimulatedNotice className="mb-6" />

      <div className="grid gap-8 lg:grid-cols-3">
        <form onSubmit={submit} noValidate className="card space-y-5 p-6 lg:col-span-2">
          {declinedReason && (
            <div className="flex items-start gap-3 rounded-xl border border-red-300 bg-red-50 p-4 text-sm text-red-900 dark:border-red-900 dark:bg-red-950/50 dark:text-red-100" role="alert">
              <IconAlert size={20} className="mt-0.5 shrink-0" />
              <div>
                <p className="font-bold">{t('payment.failedTitle')}</p>
                <p>{t(`payment.reasons.${declinedReason}`, { defaultValue: declinedReason })}</p>
                <p className="mt-1 text-xs opacity-80">{t('payment.failedText')}</p>
              </div>
            </div>
          )}

          <Field label={t('payment.cardNumber')} error={errors.cardNumber} htmlFor="p-number" required>
            <div className="relative">
              <IconCreditCard size={18} className="pointer-events-none absolute start-3 top-3 text-slate-400" />
              <input id="p-number" className={`input ps-10 font-mono tracking-wider ${errors.cardNumber ? 'input-error' : ''}`} dir="ltr" inputMode="numeric" autoComplete="cc-number"
                placeholder="4242 4242 4242 4242" value={values.cardNumber} onChange={(e) => setValues((v) => ({ ...v, cardNumber: formatCardNumber(e.target.value) }))} />
              {brand && <span className="badge-neutral absolute end-3 top-2.5">{brand}</span>}
            </div>
          </Field>
          <Field label={t('payment.cardHolder')} error={errors.cardHolder} htmlFor="p-holder" required>
            <input id="p-holder" className={`input ${errors.cardHolder ? 'input-error' : ''}`} autoComplete="cc-name" value={values.cardHolder} onChange={(e) => setValues((v) => ({ ...v, cardHolder: e.target.value }))} />
          </Field>
          <div className="grid gap-5 sm:grid-cols-2">
            <Field label={t('payment.expiry')} error={errors.expiry} htmlFor="p-expiry" required>
              <input id="p-expiry" className={`input font-mono ${errors.expiry ? 'input-error' : ''}`} dir="ltr" inputMode="numeric" autoComplete="cc-exp" placeholder="MM/YY"
                value={values.expiry} onChange={(e) => setValues((v) => ({ ...v, expiry: formatExpiry(e.target.value, v.expiry) }))} />
            </Field>
            <Field label={t('payment.cvc')} error={errors.cvc} htmlFor="p-cvc" required>
              <input id="p-cvc" className={`input font-mono ${errors.cvc ? 'input-error' : ''}`} dir="ltr" inputMode="numeric" autoComplete="cc-csc" placeholder="123" type="password"
                value={values.cvc} onChange={(e) => setValues((v) => ({ ...v, cvc: digitsOnly(e.target.value).slice(0, 4) }))} />
            </Field>
          </div>
          <button type="submit" className="btn-primary w-full py-3 text-base" disabled={busy}>
            {busy ? <Spinner className="h-5 w-5" /> : <IconLock size={18} />} {t('payment.payNow', { amount })}
          </button>
          <p className="muted flex items-center gap-2 text-xs"><IconLock size={14} /> {t('payment.securityNote')}</p>
        </form>

        <aside className="space-y-5">
          <div className="card p-5">
            <h2 className="text-lg">{t('payment.summary')}</h2>
            <dl className="mt-3 space-y-2 text-sm">
              <div className="flex justify-between gap-3"><dt className="muted">{t('wizard.reference')}</dt><dd className="font-mono font-bold" dir="ltr">{b.reference}</dd></div>
              <div className="flex justify-between gap-3"><dt className="muted">{t('wizard.visa')}</dt><dd className="text-end font-semibold">{name(b.visa.visaType)} — {name(b.visa.country)}</dd></div>
              <div className="flex justify-between gap-3"><dt className="muted">{t('wizard.appointment')}</dt><dd className="text-end font-semibold">{formatDate(b.appointment.date, i18n.language)} · {formatTime(b.appointment.time, i18n.language)}</dd></div>
              <div className="flex justify-between gap-3"><dt className="muted">{t('tracking.status')}</dt><dd><StatusBadge status={b.status} /></dd></div>
              <div className="flex justify-between gap-3 border-t border-slate-200 pt-3 dark:border-slate-800"><dt className="font-semibold">{t('payment.amount')}</dt><dd className="text-xl font-extrabold text-brand-700 dark:text-brand-300">{amount}</dd></div>
            </dl>
          </div>

          <details className="card p-5" open>
            <summary className="cursor-pointer list-none font-semibold marker:content-none">{t('payment.testCards')}</summary>
            <p className="muted mt-2 text-xs">{t('payment.testCardsHint')}</p>
            <ul className="mt-3 space-y-2">
              {TEST_CARDS.map((c) => (
                <li key={c.number}>
                  <button type="button" onClick={() => fillTestCard(c.number)}
                    className="flex w-full items-center justify-between gap-3 rounded-lg border border-slate-200 px-3 py-2 text-start text-xs hover:border-brand-400 hover:bg-brand-50 dark:border-slate-700 dark:hover:bg-slate-800">
                    <span className="font-mono" dir="ltr">{c.number}</span>
                    <span className="muted">{t(`payment.testCard.${c.outcome}`)}</span>
                  </button>
                </li>
              ))}
            </ul>
          </details>
        </aside>
      </div>
    </div>
  );
}
