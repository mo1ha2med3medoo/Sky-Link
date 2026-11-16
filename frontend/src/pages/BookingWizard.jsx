import { useEffect, useState } from 'react';
import { useTranslation } from 'react-i18next';
import { Link, useNavigate, useParams, useSearchParams } from 'react-router-dom';

import { createBooking, getNearest, getSlots, getVisa } from '../api/endpoints.js';
import BookingQr, { trackingUrl } from '../components/BookingQr.jsx';
import { IconArrow, IconCheck, IconCopy, IconPin, IconPrinter } from '../components/icons.jsx';
import SlotPicker from '../components/SlotPicker.jsx';
import { ErrorState, Field, PageHeader, SimulatedNotice, Skeleton, Spinner, Stepper, StatusBadge } from '../components/ui.jsx';
import { todayIso } from '../lib/dates.js';
import { errorMessage } from '../lib/errors.js';
import { formatDate, formatMinutes, formatMoney, formatTime } from '../lib/format.js';
import { useAsync } from '../lib/useAsync.js';
import { useLocalized } from '../lib/useLocalized.js';
import { validateApplicant } from '../lib/validation.js';
import { useAuth } from '../store/auth.jsx';
import { useRefData } from '../store/refdata.jsx';
import { useToast } from '../store/toast.jsx';

// ------------------------------------------------------------------ step 1: appointment
function AppointmentStep({ visa, cityId, setCityId, selected, setSelected, slotParam }) {
  const { t, i18n } = useTranslation();
  const { name } = useLocalized();
  const { cities, centers, centerById } = useRefData();
  const [otherCenter, setOtherCenter] = useState('');
  const egyptCities = cities.filter((c) => c.countryCode === 'EG');
  const typeId = visa.visaType.id;

  const nearest = useAsync(() => getNearest({ visaTypeId: typeId, cityId, limit: 3 }), [typeId, cityId], { enabled: Boolean(cityId) });
  const others = useAsync(() => getSlots({ centerId: Number(otherCenter), visaTypeId: typeId, limit: 40 }), [otherCenter, typeId], { enabled: Boolean(otherCenter) });

  // Arrived from the finder with ?slot=...: preselect that slot once the results are here.
  useEffect(() => {
    if (selected || !slotParam || !nearest.data) return;
    for (const r of nearest.data.results) {
      const hit = r.nextSlots.find((s) => s.id === slotParam);
      if (hit) {
        setSelected({ slot: hit, center: r.center, routeMinutes: r.routeMinutes });
        return;
      }
    }
  }, [nearest.data, slotParam, selected, setSelected]);

  return (
    <div className="space-y-6">
      <Field label={t('finder.city')} htmlFor="w-city">
        <select id="w-city" className="input max-w-xs" value={cityId} onChange={(e) => { setCityId(Number(e.target.value)); setSelected(null); }}>
          {egyptCities.map((c) => (
            <option key={c.id} value={c.id}>{name(c)}</option>
          ))}
        </select>
      </Field>

      <section>
        <h3 className="mb-3 text-lg">{t('wizard.nearestCenters')}</h3>
        {nearest.loading ? (
          <div className="space-y-3"><Skeleton className="h-28" /><Skeleton className="h-28" /></div>
        ) : nearest.error ? (
          <ErrorState error={nearest.error} onRetry={nearest.reload} />
        ) : nearest.data.results.length === 0 ? (
          <p className="muted text-sm">{t('finder.noneText')}</p>
        ) : (
          <div className="space-y-3">
            {nearest.data.results.map((r) => (
              <div key={r.center.id} className="card p-4">
                <div className="flex flex-wrap items-center justify-between gap-2">
                  <p className="flex items-center gap-2 font-semibold">
                    <span className="flex h-7 w-7 items-center justify-center rounded-full bg-brand-600 text-sm text-white">{r.rank}</span>
                    {name(r.center)}
                  </p>
                  <span className="muted text-xs">{r.routeMinutes === 0 ? t('finder.sameCity') : formatMinutes(r.routeMinutes, i18n.language)}</span>
                </div>
                <div className="mt-3">
                  <SlotPicker
                    slots={r.nextSlots}
                    value={selected?.slot.id}
                    onChange={(slot) => setSelected({ slot, center: r.center, routeMinutes: r.routeMinutes })}
                  />
                </div>
              </div>
            ))}
          </div>
        )}
      </section>

      <section>
        <h3 className="mb-3 text-lg">{t('wizard.otherCenter')}</h3>
        <Field label={t('wizard.center')} htmlFor="w-other">
          <select id="w-other" className="input max-w-md" value={otherCenter} onChange={(e) => setOtherCenter(e.target.value)}>
            <option value="">{t('common.choose')}</option>
            {centers.map((c) => (
              <option key={c.id} value={c.id}>{name(c)}</option>
            ))}
          </select>
        </Field>
        {otherCenter && (
          <div className="mt-3">
            {others.loading ? (
              <Spinner className="text-brand-600" />
            ) : others.error ? (
              <p className="field-error">{errorMessage(t, others.error)}</p>
            ) : (
              <SlotPicker
                slots={others.data}
                value={selected?.slot.id}
                onChange={(slot) => setSelected({ slot, center: centerById(Number(otherCenter)), routeMinutes: null })}
              />
            )}
          </div>
        )}
      </section>

      {selected && (
        <div className="flex items-center gap-3 rounded-xl border border-emerald-300 bg-emerald-50 p-4 text-sm text-emerald-900 dark:border-emerald-800 dark:bg-emerald-950/50 dark:text-emerald-100">
          <IconCheck size={20} className="shrink-0" />
          <span>
            {t('wizard.selected')}: <strong>{name(selected.center)}</strong> · {formatDate(selected.slot.date, i18n.language)} · {formatTime(selected.slot.time, i18n.language)}
          </span>
        </div>
      )}
    </div>
  );
}

// ------------------------------------------------------------------ step 2: applicant
function ApplicantStep({ form, setForm, errors }) {
  const { t } = useTranslation();
  const set = (field) => (e) => setForm((f) => ({ ...f, [field]: e.target.value }));
  const input = (field, props = {}) => (
    <input id={`a-${field}`} className={`input ${errors[field] ? 'input-error' : ''}`} value={form[field]} onChange={set(field)} {...props} />
  );
  return (
    <div className="grid gap-5 sm:grid-cols-2">
      <Field label={t('wizard.fullName')} hint={t('wizard.nameHint')} error={errors.fullName} htmlFor="a-fullName" required className="sm:col-span-2">
        {input('fullName', { autoComplete: 'name' })}
      </Field>
      <Field label={t('wizard.passport')} hint={t('wizard.passportHint')} error={errors.passportNumber} htmlFor="a-passportNumber" required>
        {input('passportNumber', { dir: 'ltr', autoCapitalize: 'characters', onChange: (e) => setForm((f) => ({ ...f, passportNumber: e.target.value.toUpperCase() })) })}
      </Field>
      <Field label={t('wizard.nationality')} error={errors.nationality} htmlFor="a-nationality" required>
        {input('nationality')}
      </Field>
      <Field label={t('wizard.dob')} error={errors.dateOfBirth} htmlFor="a-dateOfBirth" required>
        {input('dateOfBirth', { type: 'date', dir: 'ltr' })}
      </Field>
      <Field label={t('wizard.gender')} error={errors.gender} htmlFor="a-gender">
        <select id="a-gender" className="input" value={form.gender} onChange={set('gender')}>
          <option value="">{t('common.choose')}</option>
          <option value="M">{t('wizard.male')}</option>
          <option value="F">{t('wizard.female')}</option>
        </select>
      </Field>
      <Field label={t('wizard.passportExpiry')} hint={t('wizard.expiryHint')} error={errors.passportExpiry} htmlFor="a-passportExpiry" required>
        {input('passportExpiry', { type: 'date', dir: 'ltr' })}
      </Field>
      <Field label={t('wizard.travelDate')} hint={t('wizard.travelHint')} error={errors.travelDate} htmlFor="a-travelDate">
        {input('travelDate', { type: 'date', dir: 'ltr' })}
      </Field>
      <Field label={t('auth.phone')} error={errors.phone} htmlFor="a-phone">
        {input('phone', { type: 'tel', dir: 'ltr' })}
      </Field>
      <Field label={t('auth.email')} error={errors.email} htmlFor="a-email">
        {input('email', { type: 'email', dir: 'ltr' })}
      </Field>
    </div>
  );
}

// ------------------------------------------------------------------ step 3: documents
function DocumentsStep({ visa, checked, setChecked }) {
  const { t } = useTranslation();
  const { pick } = useLocalized();
  return (
    <div className="space-y-4">
      <p className="muted text-sm">{t('wizard.docsIntro')}</p>
      <ul className="card divide-y divide-slate-100 dark:divide-slate-800">
        {visa.requiredDocuments.map((d) => (
          <li key={d.id}>
            <label className="flex cursor-pointer items-center gap-3 px-4 py-3 text-sm">
              <input type="checkbox" className="h-4 w-4 rounded border-slate-300 text-brand-600" checked={Boolean(checked[d.id])} onChange={(e) => setChecked((c) => ({ ...c, [d.id]: e.target.checked }))} />
              <span className="flex-1">{pick(d.nameEn, d.nameAr)}</span>
              <span className={d.mandatory ? 'badge-warning' : 'badge-neutral'}>{d.mandatory ? t('visas.mandatory') : t('visas.optional')}</span>
            </label>
          </li>
        ))}
      </ul>
      <p className="muted text-xs">{t('wizard.docsNote')}</p>
    </div>
  );
}

// ------------------------------------------------------------------ step 4: review
function Row({ label, children }) {
  return (
    <div className="flex flex-col gap-0.5 py-2.5 sm:flex-row sm:items-baseline sm:justify-between sm:gap-6">
      <dt className="muted text-sm">{label}</dt>
      <dd className="text-sm font-semibold sm:text-end">{children}</dd>
    </div>
  );
}

function ReviewStep({ visa, selected, form, consent, setConsent }) {
  const { t, i18n } = useTranslation();
  const { name } = useLocalized();
  return (
    <div className="space-y-5">
      <dl className="card divide-y divide-slate-100 px-5 dark:divide-slate-800">
        <Row label={t('wizard.visa')}>{name(visa.visaType)} — {name(visa.country)}</Row>
        <Row label={t('wizard.center')}>{name(selected.center)}</Row>
        <Row label={t('wizard.appointment')}>{formatDate(selected.slot.date, i18n.language)} · {formatTime(selected.slot.time, i18n.language)}</Row>
        <Row label={t('wizard.fullName')}>{form.fullName}</Row>
        <Row label={t('wizard.passport')}><span dir="ltr">{form.passportNumber}</span></Row>
        <Row label={t('wizard.nationality')}>{form.nationality}</Row>
        <Row label={t('wizard.dob')}>{formatDate(form.dateOfBirth, i18n.language)}</Row>
        <Row label={t('wizard.passportExpiry')}>{formatDate(form.passportExpiry, i18n.language)}</Row>
        {form.travelDate && <Row label={t('wizard.travelDate')}>{formatDate(form.travelDate, i18n.language)}</Row>}
        <Row label={t('visas.fee')}><span className="text-lg text-brand-700 dark:text-brand-300">{formatMoney(visa.fee, visa.currency, i18n.language)}</span></Row>
      </dl>
      <SimulatedNotice />
      <label className="flex cursor-pointer items-start gap-3 text-sm">
        <input type="checkbox" className="mt-0.5 h-4 w-4 rounded border-slate-300 text-brand-600" checked={consent} onChange={(e) => setConsent(e.target.checked)} />
        <span>{t('wizard.consent')}</span>
      </label>
    </div>
  );
}

// ------------------------------------------------------------------ confirmation
function Confirmation({ booking }) {
  const { t, i18n } = useTranslation();
  const { name } = useLocalized();
  const toast = useToast();
  const copy = async () => {
    try {
      await navigator.clipboard.writeText(booking.reference);
      toast.success(t('wizard.copied'));
    } catch {
      toast.info(booking.reference);
    }
  };
  return (
    <div className="container-page max-w-3xl py-10">
      <div className="card overflow-hidden">
        <div className="bg-gradient-to-br from-emerald-500 to-accent-600 px-6 py-8 text-center text-white">
          <span className="mx-auto flex h-14 w-14 items-center justify-center rounded-full bg-white/20"><IconCheck size={30} /></span>
          <h1 className="mt-4 text-3xl text-white">{t('wizard.doneTitle')}</h1>
          <p className="mt-1 text-emerald-50">{t('wizard.doneText')}</p>
        </div>
        <div className="grid gap-6 p-6 sm:grid-cols-[1fr_auto] sm:items-center">
          <div>
            <p className="muted text-sm">{t('wizard.reference')}</p>
            <p className="mt-1 flex items-center gap-3 text-3xl font-extrabold tracking-wider" dir="ltr">
              {booking.reference}
              <button type="button" className="btn-ghost btn-sm print:hidden" onClick={copy} aria-label={t('wizard.copy')}><IconCopy size={16} /></button>
            </p>
            <div className="mt-3 flex flex-wrap items-center gap-2">
              <StatusBadge status={booking.status} />
              <span className="muted text-xs">{t('wizard.statusNote')}</span>
            </div>
            <dl className="mt-5 space-y-1 text-sm">
              <p><span className="muted">{t('wizard.visa')}: </span><strong>{name(booking.visa.visaType)} — {name(booking.visa.country)}</strong></p>
              <p className="flex items-center gap-1"><IconPin size={14} /><strong>{name(booking.appointment.center)}</strong></p>
              <p><span className="muted">{t('wizard.appointment')}: </span><strong>{formatDate(booking.appointment.date, i18n.language)} · {formatTime(booking.appointment.time, i18n.language)}</strong></p>
              <p><span className="muted">{t('visas.fee')}: </span><strong>{formatMoney(booking.fee, booking.currency, i18n.language)}</strong></p>
            </dl>
          </div>
          <div className="text-center">
            <BookingQr reference={booking.reference} />
            <p className="muted mt-2 max-w-[10rem] text-xs">{t('wizard.qrNote')}</p>
          </div>
        </div>
        <div className="space-y-4 border-t border-slate-200 p-6 dark:border-slate-800 print:hidden">
          <SimulatedNotice />
          <div className="flex flex-wrap gap-3">
            <Link to={`/pay/${booking.id}`} className="btn-primary">{t('bookings.payNow')} <IconArrow size={16} className="rtl:rotate-180" /></Link>
            <Link to={`/bookings/${booking.id}`} className="btn-secondary">{t('wizard.viewBooking')}</Link>
            <Link to={`/track/${booking.reference}`} className="btn-secondary">{t('nav.track')}</Link>
            <button type="button" className="btn-secondary" onClick={() => window.print()}><IconPrinter size={16} /> {t('wizard.print')}</button>
          </div>
          <p className="muted break-all text-xs" dir="ltr">{trackingUrl(booking.reference)}</p>
        </div>
      </div>
    </div>
  );
}

// ------------------------------------------------------------------ the wizard
const FIELD_OF = (key) => key.replace(/^applicant\./, '');

export default function BookingWizard() {
  const { visaId } = useParams();
  const [params] = useSearchParams();
  const navigate = useNavigate();
  const { t } = useTranslation();
  const { user } = useAuth();
  const toast = useToast();
  const { cities } = useRefData();
  const { name } = useLocalized();
  const visaState = useAsync(() => getVisa(visaId), [visaId]);

  const egyptCities = cities.filter((c) => c.countryCode === 'EG');
  const cairo = egyptCities.find((c) => c.nameEn === 'Cairo');
  const [cityId, setCityId] = useState(Number(params.get('city')) || user?.cityId || cairo?.id || '');
  useEffect(() => {
    if (!cityId && (cairo?.id || egyptCities[0]?.id)) setCityId(cairo?.id || egyptCities[0].id);
  }, [cityId, cairo, egyptCities]);

  const [step, setStep] = useState(0);
  const [selected, setSelected] = useState(null);
  const [form, setForm] = useState({
    fullName: user?.fullName || '', passportNumber: '', nationality: '', dateOfBirth: '', gender: user?.gender || '',
    passportExpiry: '', phone: user?.phone || '', email: user?.email || '', travelDate: '',
  });
  const [errors, setErrors] = useState({});
  const [checked, setChecked] = useState({});
  const [consent, setConsent] = useState(false);
  const [submitting, setSubmitting] = useState(false);
  const [created, setCreated] = useState(null);

  if (visaState.loading) return <div className="container-page py-10"><Skeleton className="h-96" /></div>;
  if (visaState.error) return <div className="container-page py-10"><ErrorState error={visaState.error} onRetry={visaState.reload} /></div>;
  const visa = visaState.data;
  if (created) return <Confirmation booking={created} />;

  const steps = [t('wizard.steps.appointment'), t('wizard.steps.applicant'), t('wizard.steps.documents'), t('wizard.steps.review')];
  const mandatoryDocs = visa.requiredDocuments.filter((d) => d.mandatory);
  const allDocsReady = mandatoryDocs.every((d) => checked[d.id]);

  function next() {
    if (step === 0 && !selected) return toast.error(t('wizard.pickSlot'));
    if (step === 1) {
      const found = validateApplicant(form, { today: todayIso(), appointmentDate: selected.slot.date });
      setErrors(found);
      if (Object.keys(found).length) return toast.error(t('wizard.fixErrors'));
    }
    if (step === 2 && !allDocsReady) return toast.error(t('wizard.docsRequired'));
    setStep((s) => s + 1);
  }

  async function submit() {
    if (!consent) return toast.error(t('wizard.consentRequired'));
    setSubmitting(true);
    const applicant = {
      fullName: form.fullName.trim(), passportNumber: form.passportNumber.trim().toUpperCase(), nationality: form.nationality.trim(),
      dateOfBirth: form.dateOfBirth, passportExpiry: form.passportExpiry,
    };
    if (form.gender) applicant.gender = form.gender;
    if (form.phone.trim()) applicant.phone = form.phone.trim();
    if (form.email.trim()) applicant.email = form.email.trim();
    const body = { visaId: visa.id, slotId: selected.slot.id, applicant };
    if (form.travelDate) body.travelDate = form.travelDate;
    try {
      const booking = await createBooking(body);
      setCreated(booking);
      toast.success(t('wizard.created'));
    } catch (err) {
      if (err.code === 'SLOT_FULL' || err.code === 'SLOT_IN_PAST' || err.code === 'SLOT_NOT_FOUND') {
        toast.error(errorMessage(t, err));
        setSelected(null);
        setStep(0);
      } else if (err.code === 'VALIDATION_ERROR') {
        const mapped = {};
        for (const [k, v] of Object.entries(err.fieldErrors)) mapped[FIELD_OF(k)] = v;
        setErrors(mapped);
        toast.error(errorMessage(t, err));
        setStep(1);
      } else {
        toast.error(errorMessage(t, err));
      }
    } finally {
      setSubmitting(false);
    }
  }

  return (
    <div className="container-page max-w-3xl py-10">
      <PageHeader title={t('wizard.title')} subtitle={`${name(visa.visaType)} — ${name(visa.country)}`} />
      <Stepper steps={steps} current={step} />
      <div className="card p-6">
        {step === 0 && <AppointmentStep visa={visa} cityId={cityId} setCityId={setCityId} selected={selected} setSelected={setSelected} slotParam={Number(params.get('slot')) || 0} />}
        {step === 1 && <ApplicantStep form={form} setForm={setForm} errors={errors} />}
        {step === 2 && <DocumentsStep visa={visa} checked={checked} setChecked={setChecked} />}
        {step === 3 && <ReviewStep visa={visa} selected={selected} form={form} consent={consent} setConsent={setConsent} />}
      </div>
      <div className="mt-6 flex items-center justify-between gap-3">
        <button type="button" className="btn-secondary" onClick={() => (step === 0 ? navigate(`/visas/${visa.id}`) : setStep((s) => s - 1))} disabled={submitting}>
          {t('common.back')}
        </button>
        {step < 3 ? (
          <button type="button" className="btn-primary" onClick={next}>
            {t('common.next')} <IconArrow size={16} className="rtl:rotate-180" />
          </button>
        ) : (
          <button type="button" className="btn-primary" onClick={submit} disabled={submitting || !consent}>
            {submitting && <Spinner className="h-4 w-4" />} {t('wizard.confirm')}
          </button>
        )}
      </div>
    </div>
  );
}
