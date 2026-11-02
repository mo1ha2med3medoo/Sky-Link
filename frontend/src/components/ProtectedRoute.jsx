import { Navigate, Outlet, useLocation } from 'react-router-dom';

import { useAuth } from '../store/auth.jsx';
import { FullPageSpinner } from './ui.jsx';

// Pages that need a signed-in user. Anonymous visitors are sent to the login page and come back afterwards.
export default function ProtectedRoute() {
  const { user, ready } = useAuth();
  const location = useLocation();
  if (!ready) return <FullPageSpinner />;
  if (!user) return <Navigate to="/login" replace state={{ from: location }} />;
  return <Outlet />;
}
