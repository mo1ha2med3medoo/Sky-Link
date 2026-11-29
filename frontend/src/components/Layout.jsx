import { useEffect } from 'react';
import { useTranslation } from 'react-i18next';
import { Link, Outlet, useLocation } from 'react-router-dom';

import { useAuth } from '../store/auth.jsx';
import { useRefData } from '../store/refdata.jsx';
import ChatWidget from './ChatWidget.jsx';
import Footer from './Footer.jsx';
import Navbar from './Navbar.jsx';

function ScrollToTop() {
  const { pathname } = useLocation();
  useEffect(() => {
    window.scrollTo(0, 0);
  }, [pathname]);
  return null;
}

export default function Layout() {
  const { t } = useTranslation();
  const { sessionExpired, dismissExpired } = useAuth();
  const ref = useRefData();
  return (
    <div className="flex min-h-screen flex-col">
      <a href="#main" className="sr-only z-50 rounded-lg bg-white px-4 py-2 font-semibold text-brand-700 shadow focus:not-sr-only focus:fixed focus:start-3 focus:top-3 dark:bg-slate-900 dark:text-brand-200">
        {t('a11y.skip')}
      </a>
      <ScrollToTop />
      <div className="bg-amber-100 px-4 py-1.5 text-center text-xs font-medium text-amber-900 dark:bg-amber-950 dark:text-amber-100 print:hidden">
        {t('common.simulatedShort')}
      </div>
      <Navbar />
      {sessionExpired && (
        <div className="bg-red-50 px-4 py-3 text-center text-sm text-red-800 dark:bg-red-950 dark:text-red-100 print:hidden" role="alert">
          {t('auth.sessionExpired')}{' '}
          <Link to="/login" onClick={dismissExpired} className="font-bold underline">
            {t('nav.login')}
          </Link>
        </div>
      )}
      {ref.error && (
        <div className="flex flex-wrap items-center justify-center gap-3 bg-red-50 px-4 py-3 text-center text-sm text-red-800 dark:bg-red-950 dark:text-red-100 print:hidden" role="alert">
          {t('common.apiDown')}
          <button type="button" className="btn-secondary btn-sm" onClick={ref.reload}>{t('common.retry')}</button>
        </div>
      )}
      <main id="main" tabIndex={-1} className="flex-1 outline-none">
        <Outlet />
      </main>
      <Footer />
      <ChatWidget />
    </div>
  );
}
