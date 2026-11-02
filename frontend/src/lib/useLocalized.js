import { useTranslation } from 'react-i18next';

// Picks the Arabic or English name of API objects ({ nameEn, nameAr }) for the current language.
export function useLocalized() {
  const { i18n } = useTranslation();
  const lang = i18n.language === 'ar' ? 'ar' : 'en';
  const pick = (en, ar) => (lang === 'ar' ? ar || en || '' : en || ar || '');
  const name = (obj) => (obj ? pick(obj.nameEn, obj.nameAr) : '');
  return { lang, pick, name };
}
