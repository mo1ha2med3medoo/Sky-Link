import { useState } from 'react';
import { useTranslation } from 'react-i18next';
import { Link, Navigate, useLocation, useNavigate } from 'react-router-dom';

import { Field, Spinner } from '../components/ui.jsx';
import { errorMessage } from '../lib/errors.js';
import { homeFor } from '../lib/roles.js';
import { validateLogin } from '../lib/validation.js';
import { useAuth } from '../store/auth.jsx';
import { useToast } from '../store/toast.jsx';

export default function Login() {
  const { t } = useTranslation();
  const { login, user, ready } = useAuth();
  const toast = useToast();
  const navigate = useNavigate();
  const location = useLocation();
  const [values, setValues] = useState({ email: '', password: '' });
  const [errors, setErrors] = useState({});
  const [serverError, setServerError] = useState('');
  const [busy, setBusy] = useState(false);
  const from = location.state?.from?.pathname || null; // a page the user wanted before being asked to sign in

  if (ready && user) return <Navigate to={from || homeFor(user)} replace />;

  const set = (field) => (e) => setValues((v) => ({ ...v, [field]: e.target.value }));

  async function submit(e) {
    e.preventDefault();
    const found = validateLogin(values);
    setErrors(found);
    setServerError('');
    if (Object.keys(found).length) return;
    setBusy(true);
    try {
      const u = await login(values.email.trim(), values.password);
      toast.success(t('auth.welcome', { name: u.fullName.split(' ')[0] }));
      navigate(from || homeFor(u), { replace: true });
    } catch (err) {
      setServerError(errorMessage(t, err));
    } finally {
      setBusy(false);
    }
  }

  return (
    <div className="container-page flex justify-center py-12">
      <form onSubmit={submit} noValidate className="card w-full max-w-md space-y-5 p-8">
        <div>
          <h1 className="text-2xl">{t('auth.loginTitle')}</h1>
          <p className="muted mt-1 text-sm">{t('auth.loginSubtitle')}</p>
        </div>
        {serverError && <div className="rounded-xl bg-red-50 px-4 py-3 text-sm text-red-800 dark:bg-red-950 dark:text-red-100" role="alert">{serverError}</div>}
        <Field label={t('auth.email')} error={errors.email} htmlFor="login-email" required>
          <input id="login-email" type="email" autoComplete="username" dir="ltr" className={`input ${errors.email ? 'input-error' : ''}`} value={values.email} onChange={set('email')} />
        </Field>
        <Field label={t('auth.password')} error={errors.password} htmlFor="login-password" required>
          <input id="login-password" type="password" autoComplete="current-password" dir="ltr" className={`input ${errors.password ? 'input-error' : ''}`} value={values.password} onChange={set('password')} />
        </Field>
        <button type="submit" className="btn-primary w-full" disabled={busy}>
          {busy && <Spinner className="h-4 w-4" />} {t('nav.login')}
        </button>
        <button type="button" className="btn-ghost btn-sm w-full" onClick={() => setValues({ email: 'user1@visa-demo.example', password: 'User@12345' })}>
          {t('auth.fillDemo')}
        </button>
        <p className="muted text-center text-sm">
          {t('auth.noAccount')}{' '}
          <Link to="/register" state={{ from: location.state?.from }} className="font-semibold text-brand-600 hover:underline">
            {t('nav.register')}
          </Link>
        </p>
      </form>
    </div>
  );
}
