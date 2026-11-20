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
      <main className="flex-1">
        <Outlet />
      </main>
      <Footer />
      <ChatWidget />
    </div>
  );
}
