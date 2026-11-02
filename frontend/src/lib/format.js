import { parseIso } from './dates.js';

const localeOf = (lang) => (lang === 'ar' ? 'ar-EG' : 'en-GB');

// "2026-11-02" -> "Mon, 2 Nov 2026" / Arabic equivalent. Built from the parts, so no time-zone shift.
export function formatDate(iso, lang = 'en') {
  const p = parseIso(iso);
  if (!p) return iso || '';
  return new Intl.DateTimeFormat(localeOf(lang), { weekday: 'short', day: 'numeric', month: 'short', year: 'numeric' }).format(
    new Date(p.y, p.m - 1, p.d)
  );
}

export function formatDateLong(iso, lang = 'en') {
  const p = parseIso(iso);
  if (!p) return iso || '';
  return new Intl.DateTimeFormat(localeOf(lang), { day: 'numeric', month: 'long', year: 'numeric' }).format(
    new Date(p.y, p.m - 1, p.d)
  );
}

// "09:00" -> "09:00" / "٠٩:٠٠" (Arabic digits when the language is Arabic).
export function formatTime(hhmm, lang = 'en') {
  const m = /^(\d{1,2}):(\d{2})/.exec(String(hhmm || ''));
  if (!m) return hhmm || '';
  const dt = new Date(2000, 0, 1, Number(m[1]), Number(m[2]));
  return new Intl.DateTimeFormat(localeOf(lang), { hour: '2-digit', minute: '2-digit', hour12: false }).format(dt);
}

// Server timestamps are UTC ("2026-10-31T12:05:11Z"); show them in the browser's time zone.
export function formatDateTime(isoUtc, lang = 'en') {
  const dt = new Date(isoUtc);
  if (Number.isNaN(dt.getTime())) return isoUtc || '';
  return new Intl.DateTimeFormat(localeOf(lang), { day: 'numeric', month: 'short', year: 'numeric', hour: '2-digit', minute: '2-digit', hour12: false }).format(dt);
}

export function formatMoney(amount, currency = 'USD', lang = 'en') {
  const n = Number(amount);
  if (!Number.isFinite(n)) return '';
  try {
    return new Intl.NumberFormat(localeOf(lang), { style: 'currency', currency, maximumFractionDigits: n % 1 === 0 ? 0 : 2 }).format(n);
  } catch {
    return `${n} ${currency}`;
  }
}

export function formatNumber(n, lang = 'en') {
  return new Intl.NumberFormat(localeOf(lang)).format(Number(n) || 0);
}

// 170 -> "2 h 50 min" / "2 س 50 د"
export function formatMinutes(total, lang = 'en') {
  const minutes = Math.max(0, Math.round(Number(total) || 0));
  const h = Math.floor(minutes / 60);
  const m = minutes % 60;
  const hUnit = lang === 'ar' ? 'س' : 'h';
  const mUnit = lang === 'ar' ? 'د' : 'min';
  const nf = new Intl.NumberFormat(localeOf(lang));
  if (h === 0) return `${nf.format(m)} ${mUnit}`;
  if (m === 0) return `${nf.format(h)} ${hUnit}`;
  return `${nf.format(h)} ${hUnit} ${nf.format(m)} ${mUnit}`;
}
