import { useEffect, useState } from 'react';
import { useTranslation } from 'react-i18next';
import { Link, NavLink, useLocation, useNavigate } from 'react-router-dom';

import { useTheme } from '../lib/useTheme.js';
import { isStaff } from '../lib/roles.js';
import { useAuth } from '../store/auth.jsx';
import { useNotifications } from '../store/notifications.jsx';
import { IconBell, IconGlobe, IconLogout, IconMenu, IconMoon, IconSun, IconUser, IconX } from './icons.jsx';

const linkClass = ({ isActive }) =>
  `rounded-lg px-3 py-2 text-sm font-medium transition ${
    isActive ? 'bg-brand-50 text-brand-700 dark:bg-brand-900/40 dark:text-brand-200' : 'text-slate-600 hover:bg-slate-100 dark:text-slate-300 dark:hover:bg-slate-800'
  }`;

export default function Navbar() {
  const { t, i18n } = useTranslation();
  const { dark, toggle } = useTheme();
  const { user, logout } = useAuth();
  const { unread } = useNotifications();
  const [open, setOpen] = useState(false);
  const location = useLocation();
  const navigate = useNavigate();

  useEffect(() => {
    setOpen(false);
  }, [location.pathname]);

  const toggleLang = () => i18n.changeLanguage(i18n.language === 'ar' ? 'en' : 'ar');
  const onLogout = () => {
    logout();
    navigate('/');
  };

  const links = [
    { to: '/', label: t('nav.home'), end: true },
    { to: '/visas', label: t('nav.visas') },
    { to: '/appointments', label: t('nav.nearest') },
    { to: '/track', label: t('nav.track') },
  ];

  return (
    <header className="sticky top-0 z-30 border-b border-slate-200 bg-white/85 backdrop-blur dark:border-slate-800 dark:bg-slate-950/85 print:hidden">
      <div className="container-page flex h-16 items-center justify-between gap-4">
        <Link to="/" className="flex items-center gap-2 text-lg font-extrabold text-brand-700 dark:text-brand-300">
          <span className="flex h-9 w-9 items-center justify-center rounded-xl bg-gradient-to-br from-brand-600 to-accent-500 text-white">
            <IconGlobe size={20} />
          </span>
          <span className="hidden sm:inline">{t('appName')}</span>
        </Link>

        <nav className="hidden items-center gap-1 md:flex" aria-label="main">
          {links.map((l) => (
            <NavLink key={l.to} to={l.to} end={l.end} className={linkClass}>
              {l.label}
            </NavLink>
          ))}
          {user && (
            <NavLink to="/bookings" className={linkClass}>
              {t('nav.bookings')}
            </NavLink>
          )}
          {user && user.role === 'Admin' && (
            <NavLink to="/admin" className="btn-primary btn-sm">
              {t('nav.admin')}
            </NavLink>
          )}
          {user && isStaff(user) && (
            <NavLink to="/agent" className={user.role === 'Agent' ? 'btn-primary btn-sm' : linkClass}>
              {t('nav.support')}
            </NavLink>
          )}
        </nav>

        <div className="flex items-center gap-1.5">
          <button type="button" onClick={toggleLang} className="btn-ghost btn-sm" title={t('lang.toggle')}>
            <IconGlobe size={16} />
            {t('lang.toggle')}
          </button>
          {user && (
            <Link to="/notifications" className="btn-ghost btn-sm relative" aria-label={t('nav.notifications')} title={t('nav.notifications')}>
              <IconBell size={18} />
              {unread > 0 && (
                <span className="absolute -end-0.5 -top-0.5 flex h-4 min-w-[1rem] items-center justify-center rounded-full bg-red-600 px-1 text-[10px] font-bold text-white">
                  {unread > 99 ? '99+' : unread}
                </span>
              )}
            </Link>
          )}
          <button type="button" onClick={toggle} className="btn-ghost btn-sm" aria-label={t('theme.toggle')} title={t('theme.toggle')}>
            {dark ? <IconSun size={16} /> : <IconMoon size={16} />}
          </button>
          <div className="hidden items-center gap-1.5 md:flex">
            {user ? (
              <>
                <Link to="/profile" className="btn-secondary btn-sm">
                  <IconUser size={16} />
                  {user.fullName.split(' ')[0]}
                </Link>
                <button type="button" onClick={onLogout} className="btn-ghost btn-sm" aria-label={t('nav.logout')} title={t('nav.logout')}>
                  <IconLogout size={16} />
                </button>
              </>
            ) : (
              <>
                <Link to="/login" className="btn-ghost btn-sm">{t('nav.login')}</Link>
                <Link to="/register" className="btn-primary btn-sm">{t('nav.register')}</Link>
              </>
            )}
          </div>
          <button type="button" className="btn-ghost btn-sm md:hidden" onClick={() => setOpen((v) => !v)} aria-expanded={open} aria-label="menu">
            {open ? <IconX size={20} /> : <IconMenu size={20} />}
          </button>
        </div>
      </div>

      {open && (
        <div className="border-t border-slate-200 bg-white px-4 py-3 dark:border-slate-800 dark:bg-slate-950 md:hidden">
          <nav className="flex flex-col gap-1" aria-label="mobile">
            {links.map((l) => (
              <NavLink key={l.to} to={l.to} end={l.end} className={linkClass}>
                {l.label}
              </NavLink>
            ))}
            {user ? (
              <>
                <NavLink to="/bookings" className={linkClass}>{t('nav.bookings')}</NavLink>
                {user.role === 'Admin' && <NavLink to="/admin" className={linkClass}>{t('nav.admin')}</NavLink>}
                {isStaff(user) && <NavLink to="/agent" className={linkClass}>{t('nav.support')}</NavLink>}
                <NavLink to="/notifications" className={linkClass}>{t('nav.notifications')}{unread > 0 ? ` (${unread})` : ''}</NavLink>
                <NavLink to="/profile" className={linkClass}>{t('nav.profile')}</NavLink>
                <button type="button" onClick={onLogout} className="btn-ghost justify-start">
                  <IconLogout size={16} /> {t('nav.logout')}
                </button>
              </>
            ) : (
              <div className="mt-2 flex gap-2">
                <Link to="/login" className="btn-secondary flex-1">{t('nav.login')}</Link>
                <Link to="/register" className="btn-primary flex-1">{t('nav.register')}</Link>
              </div>
            )}
          </nav>
        </div>
      )}
    </header>
  );
}

