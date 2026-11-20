// Pure helpers behind the admin charts, forms and audit log (kept free of React so they can be tested).

const pad = (n) => String(n).padStart(2, '0');
const isoDay = (d) => `${d.getUTCFullYear()}-${pad(d.getUTCMonth() + 1)}-${pad(d.getUTCDate())}`;

// Revenue rows only exist for days with payments: return one row for each of the last `days` days
// (oldest first, ending today in UTC) with zeros where nothing was paid.
export function fillDays(rows, days = 30, now = new Date()) {
  const byDate = new Map((rows || []).map((r) => [r.date, r]));
  const out = [];
  for (let i = days - 1; i >= 0; i--) {
    const d = new Date(Date.UTC(now.getUTCFullYear(), now.getUTCMonth(), now.getUTCDate() - i));
    const key = isoDay(d);
    const r = byDate.get(key);
    out.push({ date: key, amount: r ? r.amount : 0, payments: r ? r.payments : 0 });
  }
  return out;
}

// "2026-11-05" -> "11-05" (short axis label)
export const shortDate = (iso) => String(iso || '').slice(5);

// New users per week -> running total.
export function cumulativeUsers(rows) {
  let total = 0;
  return (rows || []).map((r) => {
    total += r.users;
    return { week: r.week, users: r.users, total };
  });
}

const FLOOR_MS = 0.0001; // a log axis cannot show 0

// The benchmark report -> one chart per category, each with rows keyed by input size n:
//   [{ category, series: [{ key, name, complexity, unit, reference }], rows: [{ n, <key>: ms, ... }] }]
export function groupBenchmarks(report) {
  const groups = [];
  const index = new Map();
  for (const a of (report && report.algorithms) || []) {
    let g = index.get(a.category);
    if (!g) {
      g = { category: a.category, series: [], rows: [] };
      index.set(a.category, g);
      groups.push(g);
    }
    const key = `s${g.series.length}`;
    g.series.push({ key, name: a.name, complexity: a.complexity, unit: a.unit, reference: Boolean(a.reference) });
    for (const p of a.points) {
      let row = g.rows.find((r) => r.n === p.n);
      if (!row) {
        row = { n: p.n };
        g.rows.push(row);
      }
      row[key] = Math.max(p.ms, FLOOR_MS);
    }
  }
  for (const g of groups) g.rows.sort((x, y) => x.n - y.n);
  return groups;
}

// Last measured time of every algorithm (for the summary table).
export function lastPoints(report) {
  return ((report && report.algorithms) || []).map((a) => {
    const p = a.points[a.points.length - 1] || { n: 0, ms: 0 };
    return { name: a.name, category: a.category, complexity: a.complexity, unit: a.unit, reference: Boolean(a.reference), n: p.n, ms: p.ms };
  });
}

// The audit log stores the changed fields as JSON text: { "fee": { "from": 60, "to": 75 }, "code": "SA" }
// -> [{ key, from, to }] for changes and [{ key, value }] for plain values.
export function parseAuditDetails(text) {
  if (!text) return [];
  let obj;
  try {
    obj = JSON.parse(text);
  } catch {
    return [{ key: '', value: String(text) }]; // cut off at the size limit: show it as it is
  }
  if (!obj || typeof obj !== 'object') return [{ key: '', value: String(obj) }];
  return Object.entries(obj).map(([key, v]) =>
    v && typeof v === 'object' && 'from' in v && 'to' in v ? { key, from: v.from, to: v.to } : { key, value: typeof v === 'object' ? JSON.stringify(v) : v }
  );
}

// "09:00, 11:30 ، 14:00" -> ["09:00","11:30","14:00"], or null if any time is not HH:MM (24 hour).
export function parseTimes(text) {
  const parts = String(text || '').split(/[\s,،;]+/).filter(Boolean);
  if (parts.length === 0 || parts.length > 8) return null;
  for (const p of parts) {
    const m = /^(\d{1,2}):(\d{2})$/.exec(p);
    if (!m || Number(m[1]) > 23 || Number(m[2]) > 59) return null;
  }
  return parts.map((p) => p.padStart(5, '0'));
}

// The bulk-slots form -> request body, or { errors: { field: i18n key } }.
export function buildSlotRequest(form) {
  const errors = {};
  const centerId = Number(form.centerId);
  const visaTypeId = Number(form.visaTypeId);
  const capacity = Number(form.capacity);
  const times = parseTimes(form.times);
  if (!centerId) errors.centerId = 'admin.slots.errCenter';
  if (!visaTypeId) errors.visaTypeId = 'admin.slots.errType';
  if (!/^\d{4}-\d{2}-\d{2}$/.test(form.from || '')) errors.from = 'admin.slots.errDate';
  if (!/^\d{4}-\d{2}-\d{2}$/.test(form.to || '')) errors.to = 'admin.slots.errDate';
  if (!errors.from && !errors.to && form.from > form.to) errors.to = 'admin.slots.errRange';
  if (!times) errors.times = 'admin.slots.errTimes';
  if (!Number.isInteger(capacity) || capacity < 1 || capacity > 500) errors.capacity = 'admin.slots.errCapacity';
  if (Object.keys(errors).length) return { errors };
  return { body: { centerId, visaTypeId, from: form.from, to: form.to, times, capacity, skipWeekdays: [...(form.skipWeekdays || [])].sort() } };
}
