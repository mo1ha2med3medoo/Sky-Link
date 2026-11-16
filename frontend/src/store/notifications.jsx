import { createContext, useCallback, useContext, useEffect, useMemo, useState } from 'react';
import { useLocation } from 'react-router-dom';

import { getUnreadCount } from '../api/endpoints.js';
import { useAuth } from './auth.jsx';

const NotificationsContext = createContext(null);
const POLL_MS = 30000;

// Keeps the unread count for the bell in the navbar: refreshed every 30 seconds and after every page change.
export function NotificationsProvider({ children }) {
  const { user } = useAuth();
  const location = useLocation();
  const [unread, setUnread] = useState(0);
  const signedIn = Boolean(user);

  const refresh = useCallback(async () => {
    try {
      const res = await getUnreadCount();
      setUnread(res.unread);
    } catch {
      /* the bell is a convenience: ignore failures */
    }
  }, []);

  useEffect(() => {
    if (!signedIn) {
      setUnread(0);
      return undefined;
    }
    const timer = setInterval(refresh, POLL_MS);
    return () => clearInterval(timer);
  }, [signedIn, refresh]);

  useEffect(() => {
    if (signedIn) refresh();
  }, [signedIn, location.pathname, refresh]);

  const value = useMemo(() => ({ unread, setUnread, refresh }), [unread, refresh]);
  return <NotificationsContext.Provider value={value}>{children}</NotificationsContext.Provider>;
}

export function useNotifications() {
  const ctx = useContext(NotificationsContext);
  if (!ctx) throw new Error('useNotifications must be used inside NotificationsProvider');
  return ctx;
}
