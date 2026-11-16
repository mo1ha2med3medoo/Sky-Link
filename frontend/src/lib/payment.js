// Card form helpers. The numbers below are TEST cards of the pretend gateway on the server;
// nothing real is ever charged.
export const TEST_CARDS = [
  { number: '4242 4242 4242 4242', outcome: 'ok' },
  { number: '4000 0000 0000 0002', outcome: 'declined' },
  { number: '4000 0000 0000 9995', outcome: 'funds' },
  { number: '4000 0000 0000 0069', outcome: 'expired' },
  { number: '4000 0000 0000 0127', outcome: 'cvc' },
];

export const digitsOnly = (v) => String(v ?? '').replace(/\D/g, '');

// "4242424242424242" -> "4242 4242 4242 4242" (at most 19 digits)
export function formatCardNumber(v) {
  return digitsOnly(v).slice(0, 19).replace(/(.{4})/g, '$1 ').trim();
}

export function luhnValid(v) {
  const d = digitsOnly(v);
  if (d.length < 13 || d.length > 19) return false;
  let sum = 0;
  let double = false;
  for (let i = d.length - 1; i >= 0; i--) {
    let n = Number(d[i]);
    if (double) {
      n *= 2;
      if (n > 9) n -= 9;
    }
    sum += n;
    double = !double;
  }
  return sum % 10 === 0;
}

// Adds the slash while typing: "1229" -> "12/29". `previous` lets Backspace remove the slash.
export function formatExpiry(value, previous = '') {
  const d = digitsOnly(value).slice(0, 4);
  if (d.length >= 3) return `${d.slice(0, 2)}/${d.slice(2)}`;
  if (d.length === 2 && String(value).length > String(previous).length) return `${d}/`;
  return d;
}

// "MM/YY" or "MM/YYYY" -> { month, year } or null
export function parseExpiry(v) {
  const m = /^(\d{2})\/(\d{2}|\d{4})$/.exec(String(v ?? '').trim());
  if (!m) return null;
  const month = Number(m[1]);
  let year = Number(m[2]);
  if (m[2].length === 2) year += 2000;
  if (month < 1 || month > 12) return null;
  return { month, year };
}

export function isExpired(expiry, now = new Date()) {
  const y = now.getFullYear();
  const m = now.getMonth() + 1;
  return expiry.year < y || (expiry.year === y && expiry.month < m);
}

export function cardBrand(v) {
  const d = digitsOnly(v);
  if (/^4/.test(d)) return 'Visa';
  if (/^(5[1-5]|2(2[2-9][1-9]|2[3-9]|[3-6]|7[01]|720))/.test(d)) return 'Mastercard';
  if (/^3[47]/.test(d)) return 'Amex';
  return '';
}

export const maskCard = (last4) => `•••• ${last4}`;

// Format checks only. An expired date is not blocked here: the gateway answers CARD_EXPIRED,
// which is one of the demo outcomes.
export function validateCard(values) {
  const e = {};
  if (!luhnValid(values.cardNumber)) e.cardNumber = 'validation.cardNumber';
  if (Array.from(String(values.cardHolder || '').trim()).length < 2) e.cardHolder = 'validation.cardHolder';
  if (!parseExpiry(values.expiry)) e.expiry = 'validation.expiry';
  if (!/^\d{3,4}$/.test(String(values.cvc || ''))) e.cvc = 'validation.cvc';
  return e;
}
