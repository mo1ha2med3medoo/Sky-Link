import { useTranslation } from 'react-i18next';
import { Link, Navigate, Outlet, useLocation } from 'react-router-dom';

import { isStaff } from '../../lib/roles.js';
import { useAuth } from '../../store/auth.jsx';
import { IconShield } from '../icons.jsx';
import { EmptyState, FullPageSpinner } from '../ui.jsx';

// The support inbox: agents and administrators only (the server checks the role again on every request).
export default function AgentRoute() {
  const { t } = useTranslation();
  const { user, ready } = useAuth();
  const location = useLocation();
  if (!ready) return <FullPageSpinner />;
  if (!user) return <Navigate to="/login" replace state={{ from: location }} />;
  if (!isStaff(user)) {
    return (
      <div className="container-page max-w-2xl py-16">
        <EmptyState icon={IconShield} title={t('agent.forbiddenTitle')} text={t('agent.forbiddenText')}>
          <Link to="/" className="btn-primary mt-2">{t('nav.home')}</Link>
        </EmptyState>
      </div>
    );
  }
  return <Outlet />;
}
