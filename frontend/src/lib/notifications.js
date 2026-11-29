// Turns a notification from the API ({ event, params, legacyText, bookingId }) into text in the
// current language. `t` is the i18next translate function.
import { formatDate, formatTime } from './format.js';
import { statusTone } from './status.js';

export function describeNotification(item, t, lang = 'en') {
  if (item.legacyText) return { title: t('notifications.legacyTitle'), body: item.legacyText, tone: 'info' };
  const p = item.params || {};
  const event = String(item.event || '');

  if (event.startsWith('status.')) {
    const status = event.slice('status.'.length);
    const label = t(`status.${status}`, { defaultValue: status });
    return {
      title: t('notifications.status.title', { status: label }),
      body: p.note
        ? t('notifications.status.bodyNote', { reference: p.reference, status: label, note: p.note })
        : t('notifications.status.body', { reference: p.reference, status: label }),
      tone: statusTone(status),
    };
  }
  const when = p.date ? `${formatDate(p.date, lang)} · ${formatTime(p.time, lang)}` : '';
  switch (event) {
    case 'booking.created':
      return { title: t('notifications.created.title'), body: t('notifications.created.body', { reference: p.reference, when }), tone: 'info' };
    case 'booking.rescheduled':
      return { title: t('notifications.rescheduled.title'), body: t('notifications.rescheduled.body', { reference: p.reference, when }), tone: 'info' };
    case 'payment.success':
      return {
        title: t('notifications.paymentSuccess.title'),
        body: t('notifications.paymentSuccess.body', { reference: p.reference, amount: `${p.amount} ${p.currency}`, last4: p.last4 }),
        tone: 'success',
      };
    case 'payment.failed':
      return {
        title: t('notifications.paymentFailed.title'),
        body: t('notifications.paymentFailed.body', { reference: p.reference, reason: t(`payment.reasons.${p.reason}`, { defaultValue: p.reason || '' }) }),
        tone: 'danger',
      };
    case 'support.joined':
      return { title: t('notifications.supportJoined.title'), body: t('notifications.supportJoined.body', { agent: p.agent }), tone: 'success' };
    case 'support.reply':
      return { title: t('notifications.supportReply.title'), body: t('notifications.supportReply.body', { agent: p.agent }), tone: 'info' };
    case 'reminder.appointment':
      return { title: t('notifications.reminder.title'), body: t('notifications.reminder.body', { reference: p.reference, when }), tone: 'warning' };
    default:
      return { title: event, body: p.reference || '', tone: 'info' };
  }
}

export const notificationLink = (item) => (item.bookingId ? `/bookings/${item.bookingId}` : null);

// A support notification opens the chat window instead of a booking page.
export const isSupportNotification = (item) => String(item.event || '').startsWith('support.');
