import { useState } from 'react';
import { useTranslation } from 'react-i18next';
import { Link, useNavigate } from 'react-router-dom';

import { IconArrow, IconCalendar, IconGlobe, IconHeadset, IconPin, IconRoute, IconSearch, IconShield, IconZap } from '../components/icons.jsx';
import { Field, Skeleton } from '../components/ui.jsx';
import { formatNumber } from '../lib/format.js';
import { isAdmin } from '../lib/roles.js';
import { useLocalized } from '../lib/useLocalized.js';
import { useAuth } from '../store/auth.jsx';
import { useRefData } from '../store/refdata.jsx';

function Hero() {
  const { t } = useTranslation();
  const { name } = useLocalized();
  const navigate = useNavigate();
  const { user } = useAuth();
  const { visaTypes, cities } = useRefData();
  const [typeId, setTypeId] = useState('');
  const [cityId, setCityId] = useState('');

  const submit = (e) => {
    e.preventDefault();
    const params = new URLSearchParams();
    if (typeId) params.set('typeId', typeId);
    if (cityId || user?.cityId) params.set('cityId', cityId || String(user.cityId));
    navigate(`/appointments?${params.toString()}`);
  };

  return (
    <section className="relative overflow-hidden bg-gradient-to-br from-brand-800 via-brand-700 to-accent-600 text-white">
      <div className="pointer-events-none absolute -end-24 -top-24 h-96 w-96 rounded-full bg-white/10 blur-3xl" />
      <div className="pointer-events-none absolute -bottom-32 start-10 h-80 w-80 rounded-full bg-accent-400/20 blur-3xl" />
      <div className="container-page relative grid items-center gap-10 py-16 lg:grid-cols-2 lg:py-24">
        <div>
          <span className="inline-flex items-center gap-2 rounded-full bg-white/15 px-3 py-1 text-xs font-semibold backdrop-blur">
            <IconZap size={14} /> {t('landing.badge')}
          </span>
          <h1 className="mt-5 text-4xl font-extrabold leading-tight text-white sm:text-5xl">{t('landing.title')}</h1>
          <p className="mt-5 max-w-xl text-lg text-brand-100">{t('landing.subtitle')}</p>
          <div className="mt-8 flex flex-wrap gap-3">
            <Link to="/appointments" className="btn bg-white text-brand-800 hover:bg-brand-50">
              {t('landing.ctaFind')} <IconArrow size={18} className="rtl:rotate-180" />
            </Link>
            <Link to="/visas" className="btn border border-white/40 text-white hover:bg-white/10">
              {t('landing.ctaBrowse')}
            </Link>
          </div>
        </div>

        <form onSubmit={submit} className="card space-y-4 p-6 text-slate-800 shadow-xl dark:text-slate-100">
          <h2 className="text-xl">{t('landing.quickTitle')}</h2>
          <Field label={t('visas.type')} htmlFor="hero-type">
            <select id="hero-type" className="input" value={typeId} onChange={(e) => setTypeId(e.target.value)}>
              <option value="">{t('common.choose')}</option>
              {visaTypes.map((v) => (
                <option key={v.id} value={v.id}>{name(v)}</option>
              ))}
            </select>
          </Field>
          <Field label={t('finder.city')} htmlFor="hero-city">
            <select id="hero-city" className="input" value={cityId} onChange={(e) => setCityId(e.target.value)}>
              <option value="">{user?.cityId ? t('landing.myCity') : t('common.choose')}</option>
              {cities.filter((c) => c.countryCode === 'EG').map((c) => (
                <option key={c.id} value={c.id}>{name(c)}</option>
              ))}
            </select>
          </Field>
          <button type="submit" className="btn-primary w-full">
            <IconSearch size={18} /> {t('landing.quickCta')}
          </button>
        </form>
      </div>
    </section>
  );
}

function Stats() {
  const { t, i18n } = useTranslation();
  const { countries, visaTypes, centers, loading } = useRefData();
  const items = [
    { label: t('landing.statCountries'), value: countries.length },
    { label: t('landing.statVisaTypes'), value: visaTypes.length },
    { label: t('landing.statCenters'), value: centers.length },
  ];
  return (
    <section className="container-page -mt-8 relative z-10">
      <div className="card grid grid-cols-3 divide-x divide-slate-200 py-6 text-center rtl:divide-x-reverse dark:divide-slate-800">
        {items.map((s) => (
          <div key={s.label} className="px-2">
            {loading ? <Skeleton className="mx-auto h-8 w-12" /> : <p className="text-3xl font-extrabold text-brand-700 dark:text-brand-300">{formatNumber(s.value, i18n.language)}</p>}
            <p className="muted mt-1 text-xs sm:text-sm">{s.label}</p>
          </div>
        ))}
      </div>
    </section>
  );
}

function HowItWorks() {
  const { t } = useTranslation();
  const steps = [
    { icon: IconSearch, title: t('landing.how1Title'), text: t('landing.how1Text') },
    { icon: IconRoute, title: t('landing.how2Title'), text: t('landing.how2Text') },
    { icon: IconCalendar, title: t('landing.how3Title'), text: t('landing.how3Text') },
  ];
  return (
    <section className="container-page mt-20">
      <h2 className="section-title text-center">{t('landing.howTitle')}</h2>
      <div className="mt-10 grid gap-6 md:grid-cols-3">
        {steps.map((s, i) => (
          <div key={s.title} className="card card-hover relative p-6">
            <span className="absolute end-5 top-4 text-5xl font-black text-slate-100 dark:text-slate-800">{i + 1}</span>
            <span className="flex h-12 w-12 items-center justify-center rounded-2xl bg-brand-50 text-brand-600 dark:bg-brand-900/40 dark:text-brand-300">
              <s.icon size={24} />
            </span>
            <h3 className="mt-4 text-lg">{s.title}</h3>
            <p className="muted mt-2 text-sm">{s.text}</p>
          </div>
        ))}
      </div>
    </section>
  );
}

function VisaTypes() {
  const { t } = useTranslation();
  const { name } = useLocalized();
  const { visaTypes, loading } = useRefData();
  return (
    <section className="container-page mt-20">
      <h2 className="section-title text-center">{t('landing.typesTitle')}</h2>
      <div className="mt-10 grid gap-4 sm:grid-cols-2 lg:grid-cols-3">
        {loading
          ? Array.from({ length: 6 }, (_, i) => <Skeleton key={i} className="h-24" />)
          : visaTypes.map((v) => (
              <Link key={v.id} to={`/visas?type=${v.code}`} className="card card-hover flex items-center gap-4 p-5">
                <span className="flex h-11 w-11 shrink-0 items-center justify-center rounded-xl bg-accent-500/10 text-accent-600 dark:text-accent-400">
                  <IconGlobe size={22} />
                </span>
                <span>
                  <span className="block font-semibold">{name(v)}</span>
                  <span className="muted line-clamp-1 text-xs">{v.description}</span>
                </span>
              </Link>
            ))}
      </div>
    </section>
  );
}

function Countries() {
  const { t } = useTranslation();
  const { name } = useLocalized();
  const { countries, loading } = useRefData();
  return (
    <section className="container-page mt-20">
      <h2 className="section-title text-center">{t('landing.countriesTitle')}</h2>
      <div className="mt-8 flex flex-wrap justify-center gap-2.5">
        {loading
          ? Array.from({ length: 12 }, (_, i) => <Skeleton key={i} className="h-10 w-28" />)
          : countries.map((c) => (
              <Link key={c.id} to={`/visas?country=${c.code}`} className="card card-hover flex items-center gap-2 px-4 py-2 text-sm font-medium">
                <span className="badge-neutral">{c.code}</span>
                {name(c)}
              </Link>
            ))}
      </div>
    </section>
  );
}

function Features() {
  const { t } = useTranslation();
  const items = [
    { icon: IconRoute, title: t('landing.f1Title'), text: t('landing.f1Text') },
    { icon: IconPin, title: t('landing.f2Title'), text: t('landing.f2Text') },
    { icon: IconShield, title: t('landing.f3Title'), text: t('landing.f3Text') },
    { icon: IconHeadset, title: t('landing.f4Title'), text: t('landing.f4Text') },
  ];
  return (
    <section className="container-page mt-20">
      <h2 className="section-title text-center">{t('landing.whyTitle')}</h2>
      <div className="mt-10 grid gap-6 sm:grid-cols-2">
        {items.map((f) => (
          <div key={f.title} className="card flex gap-4 p-6">
            <span className="flex h-12 w-12 shrink-0 items-center justify-center rounded-2xl bg-gradient-to-br from-brand-600 to-accent-500 text-white">
              <f.icon size={22} />
            </span>
            <div>
              <h3 className="text-lg">{f.title}</h3>
              <p className="muted mt-1 text-sm">{f.text}</p>
            </div>
          </div>
        ))}
      </div>
    </section>
  );
}

function Testimonials() {
  const { t } = useTranslation();
  const items = [1, 2, 3].map((i) => ({ text: t(`landing.testi${i}Text`), who: t(`landing.testi${i}Who`) }));
  return (
    <section className="container-page mt-20">
      <h2 className="section-title text-center">{t('landing.testiTitle')}</h2>
      <p className="muted mt-2 text-center text-xs">{t('landing.testiNote')}</p>
      <div className="mt-8 grid gap-6 md:grid-cols-3">
        {items.map((x) => (
          <figure key={x.who} className="card p-6">
            <blockquote className="text-sm leading-relaxed">“{x.text}”</blockquote>
            <figcaption className="muted mt-4 text-xs font-semibold">{x.who}</figcaption>
          </figure>
        ))}
      </div>
    </section>
  );
}

function Business() {
  const { t } = useTranslation();
  const plans = [
    { title: t('landing.plan1Title'), text: t('landing.plan1Text'), tag: t('landing.planNow') },
    { title: t('landing.plan2Title'), text: t('landing.plan2Text'), tag: t('landing.planRoadmap') },
    { title: t('landing.plan3Title'), text: t('landing.plan3Text'), tag: t('landing.planRoadmap') },
  ];
  return (
    <section className="container-page mt-20">
      <h2 className="section-title text-center">{t('landing.bizTitle')}</h2>
      <p className="muted mx-auto mt-2 max-w-2xl text-center text-sm">{t('landing.bizSubtitle')}</p>
      <div className="mt-8 grid gap-6 md:grid-cols-3">
        {plans.map((p) => (
          <div key={p.title} className="card p-6">
            <span className="badge-info">{p.tag}</span>
            <h3 className="mt-3 text-lg">{p.title}</h3>
            <p className="muted mt-2 text-sm">{p.text}</p>
          </div>
        ))}
      </div>
    </section>
  );
}

function Faq() {
  const { t } = useTranslation();
  return (
    <section className="container-page mt-20 max-w-3xl">
      <h2 className="section-title text-center">{t('landing.faqTitle')}</h2>
      <div className="mt-8 space-y-3">
        {[1, 2, 3, 4].map((i) => (
          <details key={i} className="card group p-5">
            <summary className="cursor-pointer list-none font-semibold marker:content-none">{t(`landing.faq${i}Q`)}</summary>
            <p className="muted mt-3 text-sm">{t(`landing.faq${i}A`)}</p>
          </details>
        ))}
      </div>
    </section>
  );
}

function FinalCta() {
  const { t } = useTranslation();
  return (
    <section className="container-page mt-20">
      <div className="rounded-3xl bg-gradient-to-br from-brand-700 to-accent-600 px-6 py-12 text-center text-white">
        <h2 className="text-3xl font-bold text-white">{t('landing.finalTitle')}</h2>
        <p className="mx-auto mt-3 max-w-xl text-brand-100">{t('landing.finalText')}</p>
        <Link to="/appointments" className="btn mt-6 bg-white text-brand-800 hover:bg-brand-50">
          {t('landing.ctaFind')} <IconArrow size={18} className="rtl:rotate-180" />
        </Link>
      </div>
    </section>
  );
}

function AdminBanner() {
  const { t } = useTranslation();
  const { user } = useAuth();
  if (!isAdmin(user)) return null;
  return (
    <div className="bg-amber-50 text-amber-900 dark:bg-amber-950/60 dark:text-amber-100">
      <div className="container-page flex flex-wrap items-center justify-between gap-3 py-3 text-sm">
        <span>{t('admin.banner.text', { name: user.fullName.split(' ')[0] })}</span>
        <Link to="/admin" className="btn-primary btn-sm">{t('admin.banner.open')}</Link>
      </div>
    </div>
  );
}

export default function Landing() {
  return (
    <>
      <AdminBanner />
      <Hero />
      <Stats />
      <HowItWorks />
      <VisaTypes />
      <Countries />
      <Features />
      <Testimonials />
      <Business />
      <Faq />
      <FinalCta />
    </>
  );
}
