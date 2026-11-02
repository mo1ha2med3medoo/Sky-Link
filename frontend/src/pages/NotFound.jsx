import { useTranslation } from 'react-i18next';
import { Link } from 'react-router-dom';

import { IconAlert } from '../components/icons.jsx';
import { EmptyState } from '../components/ui.jsx';

export default function NotFound() {
  const { t } = useTranslation();
  return (
    <div className="container-page py-16">
      <EmptyState icon={IconAlert} title={t('notFound.title')} text={t('notFound.text')}>
        <Link to="/" className="btn-primary mt-2">{t('notFound.home')}</Link>
      </EmptyState>
    </div>
  );
}
