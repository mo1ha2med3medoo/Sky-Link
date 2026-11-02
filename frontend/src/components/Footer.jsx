import { useTranslation } from 'react-i18next';
import { Link } from 'react-router-dom';

export default function Footer() {
  const { t } = useTranslation();
  return (
    <footer className="mt-16 border-t border-slate-200 bg-white py-10 dark:border-slate-800 dark:bg-slate-950 print:hidden">
      <div className="container-page grid gap-8 text-sm md:grid-cols-3">
        <div>
          <p className="text-base font-bold text-slate-900 dark:text-white">{t('appName')}</p>
          <p className="muted mt-2">{t('footer.about')}</p>
        </div>
        <div>
          <p className="font-semibold">{t('footer.links')}</p>
          <ul className="muted mt-2 space-y-1.5">
            <li><Link to="/visas" className="hover:text-brand-600">{t('nav.visas')}</Link></li>
            <li><Link to="/appointments" className="hover:text-brand-600">{t('nav.nearest')}</Link></li>
            <li><Link to="/track" className="hover:text-brand-600">{t('nav.track')}</Link></li>
          </ul>
        </div>
        <div>
          <p className="font-semibold">{t('footer.prototype')}</p>
          <p className="muted mt-2">{t('common.simulated')}</p>
        </div>
      </div>
    </footer>
  );
}
