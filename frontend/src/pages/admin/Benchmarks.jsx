import { useEffect, useRef, useState } from 'react';
import { useTranslation } from 'react-i18next';
import { CartesianGrid, Legend, Line, LineChart, ResponsiveContainer, Tooltip, XAxis, YAxis } from 'recharts';

import { runBenchmarks } from '../../api/endpoints.js';
import { ChartCard, DataTable } from '../../components/admin/AdminUi.jsx';
import { IconActivity, IconAlert } from '../../components/icons.jsx';
import { ErrorState, PageHeader, Spinner } from '../../components/ui.jsx';
import { groupBenchmarks, lastPoints } from '../../lib/charts.js';
import { formatDateTime, formatNumber } from '../../lib/format.js';

const COLORS = ['#2563eb', '#d97706', '#64748b', '#0d9488', '#7c3aed'];
const tick = { fill: 'currentColor', fontSize: 12 };

const formatMs = (v) => (v >= 100 ? v.toFixed(0) : v >= 1 ? v.toFixed(2) : v.toFixed(4));

export default function Benchmarks() {
  const { t, i18n } = useTranslation();
  const [state, setState] = useState({ report: null, loading: false, error: null, full: false });
  const alive = useRef(true);

  async function run(full) {
    setState((s) => ({ ...s, loading: true, error: null, full }));
    try {
      const report = await runBenchmarks(!full);
      if (alive.current) setState({ report, loading: false, error: null, full });
    } catch (error) {
      if (alive.current) setState((s) => ({ ...s, loading: false, error }));
    }
  }

  useEffect(() => {
    alive.current = true;
    run(false); // a quick run on opening the page
    return () => {
      alive.current = false;
    };
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, []);

  const { report, loading, error } = state;
  const groups = report ? groupBenchmarks(report) : [];
  const debug = report && /debug/i.test(report.buildType || '');

  const columns = [
    { key: 'name', header: t('admin.benchmarks.algorithm'), render: (r) => <span className="font-mono font-semibold" dir="ltr">{r.name}</span> },
    { key: 'category', header: t('admin.benchmarks.category.title'), render: (r) => t(`admin.benchmarks.category.${r.category}`, { defaultValue: r.category }) },
    { key: 'complexity', header: t('admin.benchmarks.complexity'), render: (r) => <span className="font-mono" dir="ltr">{r.complexity}</span> },
    { key: 'n', header: t('admin.benchmarks.inputSize'), render: (r) => formatNumber(r.n, i18n.language) },
    { key: 'ms', header: t('admin.benchmarks.time'), render: (r) => <span className="font-semibold" dir="ltr">{formatMs(r.ms)} ms</span> },
  ];

  return (
    <>
      <PageHeader title={t('admin.benchmarks.title')} subtitle={t('admin.benchmarks.subtitle')}>
        <button type="button" className="btn-secondary btn-sm" disabled={loading} onClick={() => run(false)}>
          {loading && !state.full && <Spinner className="h-4 w-4" />} {t('admin.benchmarks.runQuick')}
        </button>
        <button type="button" className="btn-primary btn-sm" disabled={loading} onClick={() => run(true)}>
          {loading && state.full ? <Spinner className="h-4 w-4" /> : <IconActivity size={16} />} {t('admin.benchmarks.runFull')}
        </button>
      </PageHeader>

      {loading && <p className="muted mb-4 text-sm">{t('admin.benchmarks.running')}</p>}
      {error && <ErrorState error={error} onRetry={() => run(state.full)} />}

      {report && !error && (
        <>
          <p className="muted mb-4 text-sm">
            {t('admin.benchmarks.meta', { date: formatDateTime(report.generatedAt, i18n.language), build: report.buildType, mode: report.quick ? t('admin.benchmarks.quick') : t('admin.benchmarks.full') })}
          </p>
          {debug && (
            <div className="mb-6 flex items-start gap-3 rounded-xl border border-amber-300 bg-amber-50 px-4 py-3 text-sm text-amber-900 dark:border-amber-800 dark:bg-amber-950/50 dark:text-amber-100" role="alert">
              <IconAlert size={18} className="mt-0.5 shrink-0" />
              <span>{t('admin.benchmarks.debugWarning')}</span>
            </div>
          )}

          <div className="grid gap-6 lg:grid-cols-2">
            {groups.map((g) => (
              <ChartCard key={g.category} title={t(`admin.benchmarks.category.${g.category}`, { defaultValue: g.category })} subtitle={t(`admin.benchmarks.axis.${g.category}`, { defaultValue: '' })}
                className={groups.length % 2 === 1 && g === groups[groups.length - 1] ? 'lg:col-span-2' : ''} height="h-72">
                <ResponsiveContainer width="100%" height="100%">
                  <LineChart data={g.rows} margin={{ top: 8, right: 16, left: 0, bottom: 0 }}>
                    <CartesianGrid strokeDasharray="3 3" stroke="currentColor" strokeOpacity={0.15} />
                    <XAxis dataKey="n" type="number" scale="log" domain={['dataMin', 'dataMax']} ticks={g.rows.map((r) => r.n)} tickFormatter={(n) => formatNumber(n, i18n.language)} tick={tick} />
                    <YAxis scale="log" domain={['auto', 'auto']} allowDataOverflow tickFormatter={formatMs} tick={tick} width={56} />
                    <Tooltip formatter={(v) => `${formatMs(v)} ms`} labelFormatter={(n) => t('admin.benchmarks.tooltipSize', { n: formatNumber(n, i18n.language) })} />
                    <Legend />
                    {g.series.map((s, i) => (
                      <Line key={s.key} type="monotone" dataKey={s.key} name={s.name} stroke={COLORS[i % COLORS.length]} strokeWidth={2} strokeDasharray={s.reference ? '6 4' : undefined} dot connectNulls />
                    ))}
                  </LineChart>
                </ResponsiveContainer>
              </ChartCard>
            ))}
          </div>

          <h2 className="mb-3 mt-8 text-lg">{t('admin.benchmarks.summary')}</h2>
          <DataTable columns={columns} rows={lastPoints(report).map((r, i) => ({ ...r, id: i }))} />
          <p className="muted mt-3 text-xs">{t('admin.benchmarks.note')}</p>
        </>
      )}
    </>
  );
}
