import { useTranslation } from 'react-i18next';
import { Link, useNavigate } from 'react-router-dom';

import { getBookings } from '../api/endpoints.js';
import { IconLogout, IconUser } from '../components/icons.jsx';
import { Field, PageHeader, Skeleton } from '../components/ui.jsx';
import { useAsync } from '../lib/useAsync.js';
import { useLocalized } from '../lib/useLocalized.js';
import { useAuth } from '../store/auth.jsx';
import { useRefData } from '../store/refdata.jsx';

export default function Profile() {
  const { t, i18n } = useTranslation();
  const { name } = useLocalized();
  const { user, logout } = useAuth();
  const { cityById } = useRefData();
  const navigate = useNavigate();
  const bookings = useAsync(() => getBookings(), []);
  const city = user.cityId ? cityById(user.cityId) : null;
  const active = (bookings.data || []).filter((b) => !['Cancelled', 'Rejected', 'Approved'].includes(b.status)).length;

  return (
    <div className="container-page max-w-3xl py-10">
      <PageHeader title={t('profile.title')} subtitle={t('profile.subtitle')} />
      <div className="card p-6">
        <div className="flex items-center gap-4">
          <span className="flex h-16 w-16 items-center justify-center rounded-full bg-gradient-to-br from-brand-600 to-accent-500 text-2xl font-bold text-white">
            {Array.from(user.fullName)[0]}
          </span>
          <div>
            <h2 className="text-xl">{user.fullName}</h2>
            <p className="muted text-sm" dir="ltr">{user.email}</p>
            <span className="badge-info mt-1"><IconUser size={12} /> {t(`profile.role.${user.role}`, { defaultValue: user.role })}</span>
          </div>
        </div>
        <dl className="mt-6 grid gap-5 sm:grid-cols-2">
          <div><dt className="muted text-xs">{t('auth.phone')}</dt><dd className="mt-0.5 text-sm font-semibold" dir="ltr">{user.phone || '—'}</dd></div>
          <div><dt className="muted text-xs">{t('auth.city')}</dt><dd className="mt-0.5 text-sm font-semibold">{city ? name(city) : '—'}</dd></div>
          <div>
            <dt className="muted text-xs">{t('profile.bookingsCount')}</dt>
            <dd className="mt-0.5 text-sm font-semibold">
              {bookings.loading ? <Skeleton className="h-5 w-16" /> : <Link to="/bookings" className="text-brand-600 hover:underline">{t('profile.activeOfTotal', { active, total: (bookings.data || []).length })}</Link>}
            </dd>
          </div>
        </dl>
        <div className="mt-6 grid gap-5 border-t border-slate-200 pt-6 dark:border-slate-800 sm:grid-cols-2">
          <Field label={t('auth.language')} htmlFor="p-lang" hint={t('profile.languageHint')}>
            <select id="p-lang" className="input" value={i18n.language === 'ar' ? 'ar' : 'en'} onChange={(e) => i18n.changeLanguage(e.target.value)}>
              <option value="ar">العربية</option>
              <option value="en">English</option>
            </select>
          </Field>
        </div>
        <div className="mt-6 flex justify-end">
          <button type="button" className="btn-secondary" onClick={() => { logout(); navigate('/'); }}>
            <IconLogout size={16} /> {t('nav.logout')}
          </button>
        </div>
      </div>
    </div>
  );
}
