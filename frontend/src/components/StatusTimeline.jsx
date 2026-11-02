import { useTranslation } from 'react-i18next';

import { formatDateTime } from '../lib/format.js';
import { statusTone } from '../lib/status.js';

const DOT = {
  success: 'bg-emerald-500',
  danger: 'bg-red-500',
  warning: 'bg-amber-500',
  info: 'bg-brand-500',
  neutral: 'bg-slate-400',
};

// timeline: [{ status, from, note, at }] in chronological order (as the API returns it).
export default function StatusTimeline({ timeline }) {
  const { t, i18n } = useTranslation();
  if (!timeline || timeline.length === 0) return <p className="muted text-sm">{t('tracking.noHistory')}</p>;
  return (
    <ol className="relative space-y-6 border-s-2 border-slate-200 ps-6 dark:border-slate-800">
      {timeline.map((e, i) => {
        const last = i === timeline.length - 1;
        return (
          <li key={`${e.status}-${e.at}-${i}`} className="relative">
            <span
              className={`absolute -start-[34px] top-1 h-4 w-4 rounded-full ring-4 ring-slate-50 dark:ring-slate-950 ${DOT[statusTone(e.status)]} ${last ? 'scale-125' : ''}`}
            />
            <div className="flex flex-wrap items-baseline gap-x-3 gap-y-1">
              <span className={`font-semibold ${last ? 'text-slate-900 dark:text-white' : ''}`}>{t(`status.${e.status}`, { defaultValue: e.status })}</span>
              <time className="muted text-xs" dateTime={e.at}>
                {formatDateTime(e.at, i18n.language)}
              </time>
            </div>
            {e.note && <p className="muted mt-1 text-sm">{e.note}</p>}
          </li>
        );
      })}
    </ol>
  );
}
