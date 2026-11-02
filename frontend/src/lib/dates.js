// Calendar dates as "YYYY-MM-DD" strings (no time zones): ISO strings compare correctly as text.
const pad = (n) => String(n).padStart(2, '0');

export function todayIso(now = new Date()) {
  return `${now.getFullYear()}-${pad(now.getMonth() + 1)}-${pad(now.getDate())}`;
}

export function parseIso(iso) {
  const m = /^(\d{4})-(\d{2})-(\d{2})$/.exec(String(iso || ''));
  if (!m) return null;
  const y = Number(m[1]);
  const mo = Number(m[2]);
  const d = Number(m[3]);
  if (y < 1900 || y > 2200 || mo < 1 || mo > 12) return null;
  const last = new Date(y, mo, 0).getDate();
  if (d < 1 || d > last) return null;
  return { y, m: mo, d };
}

export function addMonthsIso(iso, months) {
  const p = parseIso(iso);
  if (!p) return null;
  const total = p.y * 12 + (p.m - 1) + months;
  const y = Math.floor(total / 12);
  const m = (total % 12) + 1;
  const last = new Date(y, m, 0).getDate();
  return `${y}-${pad(m)}-${pad(Math.min(p.d, last))}`;
}

export function addDaysIso(iso, days) {
  const p = parseIso(iso);
  if (!p) return null;
  const dt = new Date(p.y, p.m - 1, p.d + days);
  return `${dt.getFullYear()}-${pad(dt.getMonth() + 1)}-${pad(dt.getDate())}`;
}
