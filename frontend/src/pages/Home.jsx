import { useCallback, useEffect, useState } from 'react';
import { useTranslation } from 'react-i18next';
import { getHealth } from '../api/client';

export default function Home() {
  const { t } = useTranslation();
  const [health, setHealth] = useState(null);

  const check = useCallback(async () => {
    setHealth(null);
    setHealth(await getHealth());
  }, []);

  useEffect(() => {
    check();
  }, [check]);

  let state = 'checking';
  if (health) {
    if (!health.reachable) state = 'unreachable';
    else state = health.status === 'ok' ? 'ok' : 'degraded';
  }
  const color = {
    checking: 'bg-slate-400',
    ok: 'bg-emerald-500',
    degraded: 'bg-amber-500',
    unreachable: 'bg-red-500',
  }[state];

  return (
    <main className="mx-auto max-w-5xl px-4 py-12">
      <h1 className="text-3xl font-bold text-slate-900 dark:text-white">{t('appName')}</h1>
      <p className="mt-2 text-slate-600 dark:text-slate-300">{t('tagline')}</p>

      <section className="mt-8 max-w-md rounded-2xl border border-slate-200 bg-white p-5 shadow-sm dark:border-slate-700 dark:bg-slate-800">
        <h2 className="font-semibold text-slate-900 dark:text-white">{t('health.title')}</h2>
        <div className="mt-3 flex items-center gap-2">
          <span className={`inline-block h-3 w-3 rounded-full ${color}`} />
          <span className="text-slate-700 dark:text-slate-200">{t(`health.${state}`)}</span>
        </div>
        {health?.database?.message && (
          <p className="mt-2 break-words text-sm text-slate-500 dark:text-slate-400" dir="ltr">
            {t('health.database')}: {health.database.message}
          </p>
        )}
        <button
          onClick={check}
          className="mt-4 rounded-lg border border-slate-300 px-3 py-1 text-sm text-slate-700 hover:bg-slate-100 dark:border-slate-600 dark:text-slate-200 dark:hover:bg-slate-700"
        >
          {t('health.retry')}
        </button>
      </section>
    </main>
  );
}
