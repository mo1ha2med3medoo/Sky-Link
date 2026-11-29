import assert from 'node:assert/strict';
import { test } from 'node:test';

import { describeNotification, isSupportNotification, notificationLink } from '../src/lib/notifications.js';
import { TEST_CARDS, cardBrand, digitsOnly, formatCardNumber, formatExpiry, isExpired, luhnValid, maskCard, parseExpiry, validateCard } from '../src/lib/payment.js';

test('card number: digits only and grouping', () => {
  assert.equal(digitsOnly('4242-4242 4242.4242abc'), '4242424242424242');
  assert.equal(formatCardNumber('4242424242424242'), '4242 4242 4242 4242');
  assert.equal(formatCardNumber('42424'), '4242 4');
  assert.equal(formatCardNumber('4242 4242 4242 4242 4242 99'), '4242 4242 4242 4242 424');
  assert.equal(formatCardNumber(''), '');
});

test('card number: Luhn check, including every test card', () => {
  for (const c of TEST_CARDS) assert.equal(luhnValid(c.number), true, c.number);
  assert.equal(luhnValid('4242 4242 4242 4241'), false);
  assert.equal(luhnValid('1234'), false);
  assert.equal(luhnValid(''), false);
  assert.equal(luhnValid('5555555555554444'), true);
  assert.equal(luhnValid('378282246310005'), true);
});

test('expiry: formatting while typing', () => {
  assert.equal(formatExpiry('1', ''), '1');
  assert.equal(formatExpiry('12', '1'), '12/');       // slash added after the month
  assert.equal(formatExpiry('12', '12/'), '12');      // Backspace over the slash is allowed
  assert.equal(formatExpiry('129', '12/'), '12/9');
  assert.equal(formatExpiry('1229', '12/2'), '12/29');
  assert.equal(formatExpiry('12/2999', ''), '12/29'); // never more than 4 digits
});

test('expiry: parsing and expiry check', () => {
  assert.deepEqual(parseExpiry('07/29'), { month: 7, year: 2029 });
  assert.deepEqual(parseExpiry('12/2031'), { month: 12, year: 2031 });
  for (const bad of ['', '7/29', '13/29', '00/29', '07-29', '07/2', 'ab/cd']) assert.equal(parseExpiry(bad), null, bad);
  const now = new Date(2026, 10, 15); // 15 Nov 2026
  assert.equal(isExpired({ month: 11, year: 2026 }, now), false); // valid through the end of the month
  assert.equal(isExpired({ month: 10, year: 2026 }, now), true);
  assert.equal(isExpired({ month: 12, year: 2025 }, now), true);
  assert.equal(isExpired({ month: 1, year: 2027 }, now), false);
});

test('card brand and mask', () => {
  assert.equal(cardBrand('4242'), 'Visa');
  assert.equal(cardBrand('5555 5555'), 'Mastercard');
  assert.equal(cardBrand('2221 00'), 'Mastercard');
  assert.equal(cardBrand('3782'), 'Amex');
  assert.equal(cardBrand('9999'), '');
  assert.equal(maskCard('4242'), '•••• 4242');
});

test('validateCard checks formats only (an expired date is left to the gateway)', () => {
  const ok = { cardNumber: '4242 4242 4242 4242', cardHolder: 'Ahmed Hassan', expiry: '12/35', cvc: '123' };
  assert.deepEqual(validateCard(ok), {});
  assert.deepEqual(validateCard({ ...ok, expiry: '01/20' }), {});
  assert.equal(validateCard({ ...ok, cardNumber: '4242 4242 4242 4241' }).cardNumber, 'validation.cardNumber');
  assert.equal(validateCard({ ...ok, cardHolder: 'A' }).cardHolder, 'validation.cardHolder');
  assert.equal(validateCard({ ...ok, expiry: '1235' }).expiry, 'validation.expiry');
  assert.equal(validateCard({ ...ok, cvc: '12' }).cvc, 'validation.cvc');
  assert.equal(Object.keys(validateCard({})).length, 4);
});

// ---- notifications text ----
const t = (key, opts) => (opts ? `${key} ${JSON.stringify(opts)}` : key);

test('notifications: status change, with and without a note', () => {
  const plain = describeNotification({ event: 'status.Paid', params: { reference: 'VB-1', status: 'Paid' } }, t, 'en');
  assert.match(plain.title, /^notifications\.status\.title/);
  assert.match(plain.body, /^notifications\.status\.body /);
  assert.equal(plain.tone, 'success');
  const note = describeNotification({ event: 'status.AdditionalDocumentsRequired', params: { reference: 'VB-1', note: 'upload a clearer statement' } }, t, 'en');
  assert.match(note.body, /bodyNote/);
  assert.match(note.body, /clearer statement/);
  assert.equal(note.tone, 'warning');
  assert.equal(describeNotification({ event: 'status.Rejected', params: {} }, t, 'en').tone, 'danger');
});

test('notifications: payment, booking and reminder events', () => {
  assert.equal(describeNotification({ event: 'payment.success', params: { reference: 'VB-1', amount: '42.00', currency: 'USD', last4: '4242' } }, t, 'en').tone, 'success');
  const failed = describeNotification({ event: 'payment.failed', params: { reference: 'VB-1', reason: 'CARD_DECLINED' } }, t, 'en');
  assert.equal(failed.tone, 'danger');
  assert.match(failed.body, /payment\.reasons\.CARD_DECLINED/);
  const reminder = describeNotification({ event: 'reminder.appointment', params: { reference: 'VB-1', date: '2026-11-05', time: '09:00' } }, t, 'en');
  assert.equal(reminder.tone, 'warning');
  assert.match(reminder.body, /5 Nov 2026/);
  assert.match(describeNotification({ event: 'booking.created', params: { reference: 'VB-1', date: '2026-11-05', time: '09:00' } }, t, 'en').title, /created/);
  assert.match(describeNotification({ event: 'booking.rescheduled', params: { reference: 'VB-1' } }, t, 'en').title, /rescheduled/);
});

test('notifications: old plain-text rows and unknown events do not break', () => {
  const legacy = describeNotification({ event: 'Application update', params: {}, legacyText: 'Your booking VB-1 is now: Paid' }, t, 'en');
  assert.equal(legacy.body, 'Your booking VB-1 is now: Paid');
  const unknown = describeNotification({ event: 'something.new', params: { reference: 'VB-9' } }, t, 'en');
  assert.equal(unknown.title, 'something.new');
  assert.equal(unknown.body, 'VB-9');
  assert.equal(notificationLink({ bookingId: 7 }), '/bookings/7');
  assert.equal(notificationLink({ bookingId: null }), null);
});

test('notifications: support events', () => {
  const joined = describeNotification({ event: 'support.joined', params: { agent: 'Mona' } }, t, 'en');
  assert.match(joined.title, /supportJoined/);
  assert.match(joined.body, /Mona/);
  assert.equal(joined.tone, 'success');
  assert.match(describeNotification({ event: 'support.reply', params: { agent: 'Mona' } }, t, 'en').title, /supportReply/);
  assert.equal(isSupportNotification({ event: 'support.reply' }), true);
  assert.equal(isSupportNotification({ event: 'payment.success' }), false);
  assert.equal(isSupportNotification({}), false);
});
