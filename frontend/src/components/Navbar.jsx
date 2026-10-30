import { useState } from 'react';
import { useTranslation } from 'react-i18next';

export default function Navbar() {
  const { t, i18n } = useTranslation();
  const [dark, setDark] = useState(document.documentElement.classList.contains('dark'));

  const toggleLang = () => i18n.changeLanguage(i18n.language === 'ar' ? 'en' : 'ar');
  const toggleTheme = () => {
    const next = !dark;
    document.documentElement.classList.toggle('dark', next);
    setDark(next);
  };

  return (
    <header className="border-b border-slate-200 bg-white dark:border-slate-700 dark:bg-slate-900">
      <div className="mx-auto flex max-w-5xl items-center justify-between px-4 py-3">
        <span className="text-lg font-bold text-brand-600 dark:text-blue-400">{t('appName')}</span>
        <div className="flex gap-2">
          <button
            onClick={toggleTheme}
            className="rounded-lg border border-slate-300 px-3 py-1 text-sm text-slate-700 hover:bg-slate-100 dark:border-slate-600 dark:text-slate-200 dark:hover:bg-slate-800"
          >
            {t('theme.toggle')}
          </button>
          <button
            onClick={toggleLang}
            className="rounded-lg bg-brand-600 px-3 py-1 text-sm text-white hover:bg-brand-700"
          >
            {t('lang.toggle')}
          </button>
        </div>
      </div>
    </header>
  );
}
