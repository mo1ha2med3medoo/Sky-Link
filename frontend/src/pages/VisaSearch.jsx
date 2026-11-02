import { useEffect, useState } from 'react';
import { useTranslation } from 'react-i18next';
import { Link, useSearchParams } from 'react-router-dom';

import { getVisas } from '../api/endpoints.js';
import { IconCalendar, IconClock, IconGlobe, IconSearch, IconX } from '../components/icons.jsx';
import { EmptyState, ErrorState, Field, PageHeader, SkeletonCards } from '../components/ui.jsx';
import { formatMoney } from '../lib/format.js';
import { useAsync } from '../lib/useAsync.js';
import { useLocalized } from '../lib/useLocalized.js';
import { useRefData } from '../store/refdata.jsx';

export function VisaCard({ visa }) {
  const { t, i18n } = useTranslation();
  const { name } = useLocalized();
  return (
    <article className="card card-hover flex flex-col p-5">
      <div className="flex items-start justify-between gap-3">
        <div>
          <h3 className="text-lg">{name(visa.country)}</h3>
          <span className="badge-info mt-1">{name(visa.visaType)}</span>
        </div>
        <span className="badge-neutral">{visa.country.code}</span>
      </div>
      <p className="mt-4 text-3xl font-extrabold text-brand-700 dark:text-brand-300">{formatMoney(visa.fee, visa.currency, i18n.language)}</p>
      <dl className="muted mt-3 grid grid-cols-3 gap-2 text-xs">
        <div><dt className="flex items-center gap-1"><IconClock size={14} />{t('visas.processing')}</dt><dd className="mt-0.5 text-sm font-semibold text-slate-800 dark:text-slate-200">{t('common.days', { count: visa.processingDays })}</dd></div>
        <div><dt className="flex items-center gap-1"><IconCalendar size={14} />{t('visas.validity')}</dt><dd className="mt-0.5 text-sm font-semibold text-slate-800 dark:text-slate-200">{t('common.days', { count: visa.validityDays })}</dd></div>
        <div><dt className="flex items-center gap-1"><IconGlobe size={14} />{t('visas.maxStay')}</dt><dd className="mt-0.5 text-sm font-semibold text-slate-800 dark:text-slate-200">{t('common.days', { count: visa.maxStayDays })}</dd></div>
      </dl>
      <div className="mt-5 flex gap-2">
        <Link to={`/visas/${visa.id}`} className="btn-secondary btn-sm flex-1">{t('visas.details')}</Link>
        <Link to={`/appointments?visaId=${visa.id}`} className="btn-primary btn-sm flex-1">{t('visas.findAppointment')}</Link>
      </div>
    </article>
  );
}

export default function VisaSearch() {
  const { t } = useTranslation();
  const { name } = useLocalized();
  const { visaTypes, countries } = useRefData();
  const [params, setParams] = useSearchParams();
  const get = (k, d = '') => params.get(k) ?? d;

  const [qInput, setQInput] = useState(get('q'));
  const filters = {
    q: get('q'), country: get('country'), type: get('type'), maxFee: get('maxFee'), maxDays: get('maxDays'),
    sortBy: get('sortBy', 'country'), order: get('order', 'asc'), algorithm: get('algorithm', 'merge'),
  };

  const setParam = (key, value) => {
    const next = new URLSearchParams(params);
    if (value === '' || value === null || value === undefined) next.delete(key);
    else next.set(key, value);
    setParams(next, { replace: true });
  };

  // Typing in the search box updates the URL after a short pause, so we do not call the API on every key.
  useEffect(() => {
    if (qInput === get('q')) return undefined;
    const timer = setTimeout(() => setParam('q', qInput.trim()), 350);
    return () => clearTimeout(timer);
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [qInput]);

  const result = useAsync(
    () =>
      getVisas({
        q: filters.q, country: filters.country, type: filters.type, maxFee: filters.maxFee,
        maxProcessingDays: filters.maxDays, sortBy: filters.sortBy, order: filters.order, algorithm: filters.algorithm,
      }),
    [filters.q, filters.country, filters.type, filters.maxFee, filters.maxDays, filters.sortBy, filters.order, filters.algorithm]
  );

  const reset = () => {
    setQInput('');
    setParams(new URLSearchParams(), { replace: true });
  };
  const hasFilters = Boolean(filters.q || filters.country || filters.type || filters.maxFee || filters.maxDays);
  const selectedCountry = countries.find((c) => c.code === filters.country);

  return (
    <div className="container-page py-10">
      <PageHeader title={t('visas.title')} subtitle={t('visas.subtitle')} />

      <div className="card mb-6 grid gap-4 p-5 sm:grid-cols-2 lg:grid-cols-4">
        <Field label={t('visas.search')} htmlFor="f-q" className="sm:col-span-2 lg:col-span-2">
          <div className="relative">
            <IconSearch size={18} className="pointer-events-none absolute start-3 top-3 text-slate-400" />
            <input id="f-q" className="input ps-10" value={qInput} onChange={(e) => setQInput(e.target.value)} placeholder={t('visas.searchPlaceholder')} />
          </div>
        </Field>
        <Field label={t('visas.type')} htmlFor="f-type">
          <select id="f-type" className="input" value={filters.type} onChange={(e) => setParam('type', e.target.value)}>
            <option value="">{t('common.all')}</option>
            {visaTypes.map((v) => (
              <option key={v.id} value={v.code}>{name(v)}</option>
            ))}
          </select>
        </Field>
        <Field label={t('visas.sortBy')} htmlFor="f-sort">
          <div className="flex gap-2">
            <select id="f-sort" className="input" value={filters.sortBy} onChange={(e) => setParam('sortBy', e.target.value === 'country' ? '' : e.target.value)}>
              <option value="country">{t('visas.sort.country')}</option>
              <option value="fee">{t('visas.sort.fee')}</option>
              <option value="processingDays">{t('visas.sort.processingDays')}</option>
              <option value="type">{t('visas.sort.type')}</option>
            </select>
            <button type="button" className="btn-secondary px-3" onClick={() => setParam('order', filters.order === 'asc' ? 'desc' : '')} aria-label={t('visas.order')} title={t('visas.order')}>
              {filters.order === 'asc' ? '↑' : '↓'}
            </button>
          </div>
        </Field>
        <Field label={t('visas.maxFee')} htmlFor="f-fee">
          <input id="f-fee" type="number" min="0" inputMode="decimal" dir="ltr" className="input" value={filters.maxFee} onChange={(e) => setParam('maxFee', e.target.value)} />
        </Field>
        <Field label={t('visas.maxDays')} htmlFor="f-days">
          <input id="f-days" type="number" min="0" inputMode="numeric" dir="ltr" className="input" value={filters.maxDays} onChange={(e) => setParam('maxDays', e.target.value)} />
        </Field>
        <Field label={t('visas.algorithm')} htmlFor="f-algo" hint={t('visas.algorithmHint')}>
          <select id="f-algo" className="input" value={filters.algorithm} onChange={(e) => setParam('algorithm', e.target.value === 'merge' ? '' : e.target.value)}>
            <option value="merge">{t('visas.algo.merge')}</option>
            <option value="quick">{t('visas.algo.quick')}</option>
          </select>
        </Field>
        <div className="flex items-end">
          <button type="button" className="btn-ghost w-full" onClick={reset} disabled={!hasFilters && filters.sortBy === 'country' && filters.order === 'asc'}>
            <IconX size={16} /> {t('visas.reset')}
          </button>
        </div>
      </div>

      {filters.country && (
        <div className="mb-4 flex items-center gap-2 text-sm">
          <span className="muted">{t('visas.country')}:</span>
          <span className="badge-info">
            {selectedCountry ? name(selectedCountry) : filters.country}
            <button type="button" onClick={() => setParam('country', '')} aria-label={t('common.close')}><IconX size={12} /></button>
          </span>
        </div>
      )}

      {result.loading ? (
        <SkeletonCards />
      ) : result.error ? (
        <ErrorState error={result.error} onRetry={result.reload} />
      ) : result.data.visas.length === 0 ? (
        <EmptyState icon={IconSearch} title={t('visas.emptyTitle')} text={t('visas.emptyText')}>
          <button type="button" className="btn-secondary mt-2" onClick={reset}>{t('visas.reset')}</button>
        </EmptyState>
      ) : (
        <>
          <p className="muted mb-4 text-sm" aria-live="polite">
            {t('visas.count', { count: result.data.count })} · {t('visas.sortedWith', { algorithm: t(`visas.algo.${result.data.algorithm}`) })}
          </p>
          <div className="grid gap-4 sm:grid-cols-2 lg:grid-cols-3">
            {result.data.visas.map((v) => (
              <VisaCard key={v.id} visa={v} />
            ))}
          </div>
        </>
      )}
    </div>
  );
}
