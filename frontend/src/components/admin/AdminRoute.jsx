import { useTranslation } from 'react-i18next';
import { Link, Navigate, useLocation } from 'react-router-dom';

import { useAuth } from '../../store/auth.jsx';
import { IconShield } from '../icons.jsx';
import { EmptyState, FullPageSpinner } from '../ui.jsx';
import AdminLayout from './AdminLayout.jsx';

// The admin pages: administrators only (the server checks the role again on every request).
export default function AdminRoute() {
  const { t } = useTranslation();
  const { user, ready } = useAuth();
  const location = useLocation();
  if (!ready) return <FullPageSpinner />;
  if (!user) return <Navigate to="/login" replace state={{ from: location }} />;
  if (user.role !== 'Admin') {
    return (
      <div className="container-page max-w-2xl py-16">
        <EmptyState icon={IconShield} title={t('admin.forbiddenTitle')} text={t('admin.forbiddenText')}>
          <Link to="/" className="btn-primary mt-2">
            {t('nav.home')}
          </Link>
        </EmptyState>
      </div>
    );
  }
  return <AdminLayout />;
}
