import { useState } from 'react';
import { useTranslation } from 'react-i18next';
import { Link, Navigate, useLocation, useNavigate } from 'react-router-dom';

import { Field, Spinner } from '../components/ui.jsx';
import { errorMessage } from '../lib/errors.js';
import { useLocalized } from '../lib/useLocalized.js';
import { validateRegister } from '../lib/validation.js';
import { useAuth } from '../store/auth.jsx';
import { useRefData } from '../store/refdata.jsx';
import { useToast } from '../store/toast.jsx';

export default function Register() {
  const { t, i18n } = useTranslation();
  const { name } = useLocalized();
  const { register, user, ready } = useAuth();
  const { cities } = useRefData();
  const toast = useToast();
  const navigate = useNavigate();
  const location = useLocation();
  const [values, setValues] = useState({
    fullName: '', email: '', phone: '', cityId: '', password: '', confirmPassword: '', language: i18n.language === 'ar' ? 'ar' : 'en',
  });
  const [errors, setErrors] = useState({});
  const [serverError, setServerError] = useState('');
  const [busy, setBusy] = useState(false);
  const from = location.state?.from?.pathname || '/';

  if (ready && user) return <Navigate to={from} replace />;

  const set = (field) => (e) => setValues((v) => ({ ...v, [field]: e.target.value }));

  async function submit(e) {
    e.preventDefault();
    const found = validateRegister(values);
    setErrors(found);
    setServerError('');
    if (Object.keys(found).length) return;
    const body = { fullName: values.fullName.trim(), email: values.email.trim(), password: values.password, language: values.language };
    if (values.phone.trim()) body.phone = values.phone.trim();
    if (values.cityId) body.cityId = Number(values.cityId);
    setBusy(true);
    try {
      const u = await register(body);
      toast.success(t('auth.registered', { name: u.fullName.split(' ')[0] }));
      navigate(from, { replace: true });
    } catch (err) {
      const fe = err.fieldErrors || {};
      if (Object.keys(fe).length) setErrors(fe);
      setServerError(errorMessage(t, err));
    } finally {
      setBusy(false);
    }
  }

  return (
    <div className="container-page flex justify-center py-12">
      <form onSubmit={submit} noValidate className="card w-full max-w-lg space-y-5 p-8">
        <div>
          <h1 className="text-2xl">{t('auth.registerTitle')}</h1>
          <p className="muted mt-1 text-sm">{t('auth.registerSubtitle')}</p>
        </div>
        {serverError && <div className="rounded-xl bg-red-50 px-4 py-3 text-sm text-red-800 dark:bg-red-950 dark:text-red-100" role="alert">{serverError}</div>}
        <Field label={t('auth.fullName')} error={errors.fullName} htmlFor="reg-name" required>
          <input id="reg-name" autoComplete="name" className={`input ${errors.fullName ? 'input-error' : ''}`} value={values.fullName} onChange={set('fullName')} />
        </Field>
        <Field label={t('auth.email')} error={errors.email} htmlFor="reg-email" required>
          <input id="reg-email" type="email" autoComplete="email" dir="ltr" className={`input ${errors.email ? 'input-error' : ''}`} value={values.email} onChange={set('email')} />
        </Field>
        <div className="grid gap-5 sm:grid-cols-2">
          <Field label={t('auth.phone')} error={errors.phone} htmlFor="reg-phone">
            <input id="reg-phone" type="tel" autoComplete="tel" dir="ltr" className={`input ${errors.phone ? 'input-error' : ''}`} value={values.phone} onChange={set('phone')} />
          </Field>
          <Field label={t('auth.city')} htmlFor="reg-city">
            <select id="reg-city" className="input" value={values.cityId} onChange={set('cityId')}>
              <option value="">{t('common.choose')}</option>
              {cities.filter((c) => c.countryCode === 'EG').map((c) => (
                <option key={c.id} value={c.id}>{name(c)}</option>
              ))}
            </select>
          </Field>
        </div>
        <div className="grid gap-5 sm:grid-cols-2">
          <Field label={t('auth.password')} error={errors.password} hint={t('validation.passwordHint')} htmlFor="reg-pass" required>
            <input id="reg-pass" type="password" autoComplete="new-password" dir="ltr" className={`input ${errors.password ? 'input-error' : ''}`} value={values.password} onChange={set('password')} />
          </Field>
          <Field label={t('auth.confirmPassword')} error={errors.confirmPassword} htmlFor="reg-pass2" required>
            <input id="reg-pass2" type="password" autoComplete="new-password" dir="ltr" className={`input ${errors.confirmPassword ? 'input-error' : ''}`} value={values.confirmPassword} onChange={set('confirmPassword')} />
          </Field>
        </div>
        <Field label={t('auth.language')} htmlFor="reg-lang">
          <select id="reg-lang" className="input" value={values.language} onChange={set('language')}>
            <option value="ar">العربية</option>
            <option value="en">English</option>
          </select>
        </Field>
        <button type="submit" className="btn-primary w-full" disabled={busy}>
          {busy && <Spinner className="h-4 w-4" />} {t('nav.register')}
        </button>
        <p className="muted text-center text-sm">
          {t('auth.haveAccount')}{' '}
          <Link to="/login" state={{ from: location.state?.from }} className="font-semibold text-brand-600 hover:underline">
            {t('nav.login')}
          </Link>
        </p>
      </form>
    </div>
  );
}
