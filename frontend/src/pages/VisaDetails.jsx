import { useTranslation } from 'react-i18next';
import { Link, useParams } from 'react-router-dom';

import { getVisa } from '../api/endpoints.js';
import { IconArrow, IconCheck, IconFile, IconInfo } from '../components/icons.jsx';
import { ErrorState, Skeleton } from '../components/ui.jsx';
import { formatMoney } from '../lib/format.js';
import { useAsync } from '../lib/useAsync.js';
import { useLocalized } from '../lib/useLocalized.js';

function Fact({ label, value }) {
  return (
    <div className="rounded-xl bg-slate-50 p-4 dark:bg-slate-800/60">
      <dt className="muted text-xs">{label}</dt>
      <dd className="mt-1 text-lg font-bold">{value}</dd>
    </div>
  );
}

export default function VisaDetails() {
  const { id } = useParams();
  const { t, i18n } = useTranslation();
  const { pick, name } = useLocalized();
  const { data: visa, error, loading, reload } = useAsync(() => getVisa(id), [id]);

  if (loading) {
    return (
      <div className="container-page space-y-4 py-10">
        <Skeleton className="h-10 w-1/2" />
        <Skeleton className="h-40 w-full" />
        <Skeleton className="h-64 w-full" />
      </div>
    );
  }
  if (error) {
    return (
      <div className="container-page py-10">
        <ErrorState error={error} onRetry={reload} />
      </div>
    );
  }

  return (
    <div className="container-page py-10">
      <Link to="/visas" className="muted mb-4 inline-flex items-center gap-1 text-sm hover:text-brand-600">
        <IconArrow size={14} className="ltr:rotate-180" /> {t('visas.backToList')}
      </Link>
      <div className="grid gap-8 lg:grid-cols-3">
        <div className="space-y-6 lg:col-span-2">
          <header className="card p-6">
            <div className="flex flex-wrap items-center gap-3">
              <span className="badge-neutral">{visa.country.code}</span>
              <span className="badge-info">{name(visa.visaType)}</span>
            </div>
            <h1 className="mt-3 text-3xl">
              {name(visa.visaType)} — {name(visa.country)}
            </h1>
            <dl className="mt-6 grid grid-cols-2 gap-3 sm:grid-cols-4">
              <Fact label={t('visas.fee')} value={formatMoney(visa.fee, visa.currency, i18n.language)} />
              <Fact label={t('visas.processing')} value={t('common.days', { count: visa.processingDays })} />
              <Fact label={t('visas.validity')} value={t('common.days', { count: visa.validityDays })} />
              <Fact label={t('visas.maxStay')} value={t('common.days', { count: visa.maxStayDays })} />
            </dl>
          </header>

          <section className="card p-6">
            <h2 className="flex items-center gap-2 text-xl"><IconFile size={20} /> {t('visas.requiredDocs')}</h2>
            <ul className="mt-4 divide-y divide-slate-100 dark:divide-slate-800">
              {visa.requiredDocuments.map((d) => (
                <li key={d.id} className="flex items-center justify-between gap-3 py-3 text-sm">
                  <span className="flex items-center gap-2">
                    <IconCheck size={16} className="text-emerald-500" />
                    {pick(d.nameEn, d.nameAr)}
                  </span>
                  <span className={d.mandatory ? 'badge-warning' : 'badge-neutral'}>{d.mandatory ? t('visas.mandatory') : t('visas.optional')}</span>
                </li>
              ))}
            </ul>
          </section>
        </div>

        <aside className="space-y-4">
          <div className="card space-y-3 p-6">
            <h2 className="text-lg">{t('visas.readyTitle')}</h2>
            <Link to={`/book/${visa.id}`} className="btn-primary w-full">{t('visas.bookNow')}</Link>
            <Link to={`/appointments?visaId=${visa.id}`} className="btn-secondary w-full">{t('visas.findAppointment')}</Link>
          </div>
          <div className="flex items-start gap-3 rounded-xl border border-brand-200 bg-brand-50 p-4 text-sm text-brand-900 dark:border-brand-900 dark:bg-brand-950/50 dark:text-brand-100">
            <IconInfo size={18} className="mt-0.5 shrink-0" />
            <span>{t('visas.infoNote')}</span>
          </div>
        </aside>
      </div>
    </div>
  );
}
