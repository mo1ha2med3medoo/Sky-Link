import i18n from 'i18next';
import { initReactI18next } from 'react-i18next';
import ar from './ar.json';
import en from './en.json';

function savedLang() {
  try {
    return localStorage.getItem('lang') || 'ar';
  } catch {
    return 'ar';
  }
}

// Keep <html lang> and <html dir> in sync so RTL/LTR switches everywhere.
function applyDirection(lng) {
  document.documentElement.lang = lng;
  document.documentElement.dir = lng === 'ar' ? 'rtl' : 'ltr';
  try {
    localStorage.setItem('lang', lng);
  } catch {
    /* storage unavailable: ignore */
  }
}

i18n.use(initReactI18next).init({
  resources: { ar: { translation: ar }, en: { translation: en } },
  lng: savedLang(),
  fallbackLng: 'en',
  interpolation: { escapeValue: false },
});

applyDirection(i18n.language);
i18n.on('languageChanged', applyDirection);

export default i18n;
