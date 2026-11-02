import { useTranslation } from 'react-i18next';

import { formatDate, formatTime } from '../lib/format.js';

// Free slots grouped by day; click a time to choose it. slots: [{ id, date, time, remaining }]
export default function SlotPicker({ slots, value, onChange }) {
  const { t, i18n } = useTranslation();
  const days = [];
  for (const s of slots) {
    const last = days[days.length - 1];
    if (last && last.date === s.date) last.items.push(s);
    else days.push({ date: s.date, items: [s] });
  }
  if (days.length === 0) return <p className="muted text-sm">{t('slots.none')}</p>;
  return (
    <div className="space-y-3">
      {days.map((day) => (
        <div key={day.date} className="flex flex-wrap items-center gap-2">
          <span className="w-32 shrink-0 text-sm font-medium">{formatDate(day.date, i18n.language)}</span>
          {day.items.map((s) => {
            const selected = value === s.id;
            return (
              <button
                key={s.id}
                type="button"
                onClick={() => onChange(s)}
                aria-pressed={selected}
                title={t('slots.remaining', { count: s.remaining })}
                className={`rounded-lg border px-3 py-1.5 text-sm font-semibold transition ${
                  selected
                    ? 'border-brand-600 bg-brand-600 text-white shadow-sm'
                    : 'border-slate-300 bg-white hover:border-brand-400 hover:bg-brand-50 dark:border-slate-700 dark:bg-slate-900 dark:hover:bg-slate-800'
                }`}
              >
                {formatTime(s.time, i18n.language)}
              </button>
            );
          })}
        </div>
      ))}
    </div>
  );
}
