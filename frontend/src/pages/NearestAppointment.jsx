import { useEffect, useRef, useState } from 'react';
import { useTranslation } from 'react-i18next';
import { Link, useSearchParams } from 'react-router-dom';

import { getNearest, getVisa, getVisas } from '../api/endpoints.js';
import CentersMap from '../components/CentersMap.jsx';
import { IconArrow, IconClock, IconPin, IconRoute, IconSearch } from '../components/icons.jsx';
import { EmptyState, ErrorState, Field, PageHeader, Skeleton, Spinner } from '../components/ui.jsx';
import { formatDate, formatMinutes, formatTime } from '../lib/format.js';
import { useAsync } from '../lib/useAsync.js';
import { useLocalized } from '../lib/useLocalized.js';
import { useAuth } from '../store/auth.jsx';
import { useRefData } from '../store/refdata.jsx';

const RANK_STYLE = ['bg-brand-600', 'bg-accent-600', 'bg-amber-600'];

function ResultCard({ result, visaId, cityId }) {
  const { t, i18n } = useTranslation();
  const { name } = useLocalized();
  const { centerById, cityById } = useRefData();
  const center = result.center;
  const city = cityById(center.cityId);
  const bookLink = (slotId) => `/book/${visaId}?slot=${slotId}&city=${cityId}`;
  const first = result.earliestSlot;

  return (
    <article className="card p-5">
      <div className="flex items-start gap-4">
        <span className={`flex h-10 w-10 shrink-0 items-center justify-center rounded-full text-lg font-extrabold text-white ${RANK_STYLE[(result.rank - 1) % 3]}`}>{result.rank}</span>
        <div className="min-w-0 flex-1">
          <h3 className="text-lg">{name(center)}</h3>
          <p className="muted flex items-center gap-1 text-sm"><IconPin size={14} /> {city ? name(city) : ''} · {center.address}</p>
        </div>
        <div className="text-end">
          <p className="muted text-xs">{t('finder.routeTime')}</p>
          <p className="flex items-center justify-end gap-1 font-bold">
            <IconRoute size={16} className="text-brand-600" />
            {result.routeMinutes === 0 ? t('finder.sameCity') : formatMinutes(result.routeMinutes, i18n.language)}
          </p>
        </div>
      </div>

      {result.path.length > 1 && (
        <p className="muted mt-3 flex flex-wrap items-center gap-1 text-xs">
          {result.path.map((p, i) => (
            <span key={p.id} className="flex items-center gap-1">
              {i > 0 && <IconArrow size={12} className="rtl:rotate-180" />}
              <span className={i === result.path.length - 1 ? 'font-semibold text-slate-700 dark:text-slate-200' : ''}>{name(centerById(p.id) || p)}</span>
            </span>
          ))}
        </p>
      )}

      <div className="mt-4 rounded-xl bg-slate-50 p-4 dark:bg-slate-800/60">
        <p className="muted flex items-center gap-1 text-xs"><IconClock size={14} /> {t('finder.earliest')}</p>
        <p className="mt-1 text-lg font-bold">
          {formatDate(first.date, i18n.language)} · {formatTime(first.time, i18n.language)}
        </p>
        <div className="mt-3 flex flex-wrap gap-2">
          {result.nextSlots.map((s) => (
            <Link key={s.id} to={visaId ? bookLink(s.id) : '#'} onClick={(e) => !visaId && e.preventDefault()}
              className="rounded-lg border border-slate-300 bg-white px-2.5 py-1 text-xs font-semibold hover:border-brand-500 hover:text-brand-700 dark:border-slate-700 dark:bg-slate-900">
              {formatDate(s.date, i18n.language)} {formatTime(s.time, i18n.language)}
            </Link>
          ))}
        </div>
      </div>

      <div className="mt-4 flex flex-wrap items-center gap-3">
        <Link to={visaId ? bookLink(first.id) : '#'} onClick={(e) => !visaId && e.preventDefault()} className={`btn-primary ${visaId ? '' : 'pointer-events-none opacity-50'}`} aria-disabled={!visaId}>
          {t('finder.bookEarliest')} <IconArrow size={16} className="rtl:rotate-180" />
        </Link>
        {!visaId && <span className="muted text-xs">{t('finder.chooseCountryFirst')}</span>}
      </div>
    </article>
  );
}

export default function NearestAppointment() {
  const { t } = useTranslation();
  const { name } = useLocalized();
  const { user } = useAuth();
  const { visaTypes, cities, centers } = useRefData();
  const [params] = useSearchParams();

  const egyptCities = cities.filter((c) => c.countryCode === 'EG');
  const cairo = egyptCities.find((c) => c.nameEn === 'Cairo');
  const defaultCity = Number(params.get('cityId')) || user?.cityId || cairo?.id || egyptCities[0]?.id || '';

  const [typeId, setTypeId] = useState(Number(params.get('typeId')) || '');
  const [visaId, setVisaId] = useState(Number(params.get('visaId')) || '');
  const [cityId, setCityId] = useState(defaultCity);
  const [query, setQuery] = useState(null);

  // Arrived from a visa page (?visaId=...): learn its type.
  const [urlTypeId, setUrlTypeId] = useState(Number(params.get('typeId')) || 0);
  useEffect(() => {
    const fromUrl = Number(params.get('visaId'));
    if (!fromUrl) return;
    getVisa(fromUrl)
      .then((v) => {
        setTypeId(v.visaType.id);
        setVisaId(v.id);
        setUrlTypeId(v.visaType.id);
      })
      .catch(() => {});
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, []);

  // When the type came from the URL (landing page or visa page), search right away - but only once the
  // cities have loaded, because the search needs a city.
  const autoRan = useRef(false);
  useEffect(() => {
    if (autoRan.current || !urlTypeId || !cityId) return;
    autoRan.current = true;
    setQuery({ typeId: urlTypeId, cityId: Number(cityId) });
  }, [urlTypeId, cityId]);

  // Default to the first visa type once the reference data has loaded.
  useEffect(() => {
    if (!typeId && visaTypes.length) setTypeId(visaTypes[0].id);
  }, [typeId, visaTypes]);
  useEffect(() => {
    if (!cityId && defaultCity) setCityId(defaultCity);
  }, [cityId, defaultCity]);

  // The same visa type is offered by many countries: list them so the user can pick one (needed to book).
  const visasOfType = useAsync(() => getVisas({ type: String(typeId), sortBy: 'country' }), [typeId], { enabled: Boolean(typeId) });
  useEffect(() => {
    const list = visasOfType.data?.visas;
    if (list && visaId && !list.some((v) => v.id === visaId)) setVisaId('');
  }, [visasOfType.data, visaId]);

  const nearest = useAsync(() => getNearest({ visaTypeId: query.typeId, cityId: query.cityId, limit: 3 }), [query], { enabled: Boolean(query) });

  const submit = (e) => {
    e.preventDefault();
    if (typeId && cityId) setQuery({ typeId: Number(typeId), cityId: Number(cityId) });
  };

  const originCity = cities.find((c) => c.id === Number(query?.cityId));

  return (
    <div className="container-page py-10">
      <PageHeader title={t('finder.title')} subtitle={t('finder.subtitle')} />

      <form onSubmit={submit} className="card mb-8 grid gap-4 p-5 md:grid-cols-4">
        <Field label={t('visas.type')} htmlFor="n-type">
          <select id="n-type" className="input" value={typeId} onChange={(e) => setTypeId(Number(e.target.value))}>
            {visaTypes.map((v) => (
              <option key={v.id} value={v.id}>{name(v)}</option>
            ))}
          </select>
        </Field>
        <Field label={t('finder.country')} htmlFor="n-country" hint={t('finder.countryHint')}>
          <select id="n-country" className="input" value={visaId} onChange={(e) => setVisaId(Number(e.target.value) || '')} disabled={visasOfType.loading}>
            <option value="">{t('common.choose')}</option>
            {(visasOfType.data?.visas || []).map((v) => (
              <option key={v.id} value={v.id}>{name(v.country)}</option>
            ))}
          </select>
        </Field>
        <Field label={t('finder.city')} htmlFor="n-city">
          <select id="n-city" className="input" value={cityId} onChange={(e) => setCityId(Number(e.target.value))}>
            {egyptCities.map((c) => (
              <option key={c.id} value={c.id}>{name(c)}</option>
            ))}
          </select>
        </Field>
        <div className="flex items-end">
          <button type="submit" className="btn-primary w-full" disabled={!typeId || !cityId || nearest.loading}>
            {nearest.loading ? <Spinner className="h-4 w-4" /> : <IconSearch size={18} />} {t('finder.search')}
          </button>
        </div>
      </form>

      {!query ? (
        <EmptyState icon={IconRoute} title={t('finder.startTitle')} text={t('finder.startText')} />
      ) : nearest.loading ? (
        <div className="grid gap-6 lg:grid-cols-2">
          <Skeleton className="h-96" />
          <div className="space-y-4"><Skeleton className="h-56" /><Skeleton className="h-56" /></div>
        </div>
      ) : nearest.error ? (
        <ErrorState error={nearest.error} onRetry={nearest.reload} />
      ) : nearest.data.results.length === 0 ? (
        <EmptyState icon={IconPin} title={t('finder.noneTitle')} text={t('finder.noneText')} />
      ) : (
        <div className="grid gap-6 lg:grid-cols-2">
          <div className="lg:sticky lg:top-24 lg:self-start">
            {originCity && <CentersMap centers={centers} origin={originCity} results={nearest.data.results} />}
            <p className="muted mt-3 text-xs">{t('finder.howNote')}</p>
          </div>
          <div className="space-y-4">
            {nearest.data.results.map((r) => (
              <ResultCard key={r.center.id} result={r} visaId={visaId} cityId={query.cityId} />
            ))}
          </div>
        </div>
      )}
    </div>
  );
}
