import { useTranslation } from 'react-i18next';
import { NavLink, Outlet } from 'react-router-dom';

import { IconActivity, IconFile, IconGlobe, IconGrid, IconList, IconPin, IconTicket, IconUsers, IconCalendar } from '../icons.jsx';

const ITEMS = [
  { to: '/admin', end: true, icon: IconGrid, key: 'dashboard' },
  { to: '/admin/applications', icon: IconTicket, key: 'applications' },
  { to: '/admin/visas', icon: IconFile, key: 'visas' },
  { to: '/admin/countries', icon: IconGlobe, key: 'countries' },
  { to: '/admin/centers', icon: IconPin, key: 'centers' },
  { to: '/admin/slots', icon: IconCalendar, key: 'slots' },
  { to: '/admin/users', icon: IconUsers, key: 'users' },
  { to: '/admin/audit', icon: IconList, key: 'audit' },
  { to: '/admin/benchmarks', icon: IconActivity, key: 'benchmarks' },
];

const linkClass = ({ isActive }) =>
  `flex shrink-0 items-center gap-2 rounded-lg px-3 py-2 text-sm font-medium transition ${
    isActive ? 'bg-brand-50 text-brand-700 dark:bg-brand-900/40 dark:text-brand-200' : 'text-slate-600 hover:bg-slate-100 dark:text-slate-300 dark:hover:bg-slate-800'
  }`;

// A side menu on large screens, a scrolling row of tabs on small ones.
export default function AdminLayout() {
  const { t } = useTranslation();
  return (
    <div className="container-page py-6 lg:py-10">
      <div className="grid gap-6 lg:grid-cols-[220px_minmax(0,1fr)]">
        <aside>
          <p className="mb-3 hidden px-3 text-xs font-bold uppercase tracking-wider text-slate-400 lg:block">{t('admin.title')}</p>
          <nav className="flex gap-1 overflow-x-auto pb-2 lg:flex-col lg:overflow-visible lg:pb-0" aria-label={t('admin.title')}>
            {ITEMS.map(({ to, end, icon: Icon, key }) => (
              <NavLink key={to} to={to} end={end} className={linkClass}>
                <Icon size={16} />
                {t(`admin.nav.${key}`)}
              </NavLink>
            ))}
          </nav>
        </aside>
        <main className="min-w-0">
          <Outlet />
        </main>
      </div>
    </div>
  );
}
