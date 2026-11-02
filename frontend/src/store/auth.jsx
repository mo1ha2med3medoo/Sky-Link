import { createContext, useCallback, useContext, useEffect, useMemo, useRef, useState } from 'react';

import { setAuthToken, setUnauthorizedHandler } from '../api/client.js';
import * as api from '../api/endpoints.js';
import { isTokenValid, tokenExpiresAt } from '../lib/jwt.js';

const AuthContext = createContext(null);
const STORAGE_KEY = 'vb_token';

function readStoredToken() {
  try {
    return localStorage.getItem(STORAGE_KEY);
  } catch {
    return null;
  }
}
function storeToken(token) {
  try {
    if (token) localStorage.setItem(STORAGE_KEY, token);
    else localStorage.removeItem(STORAGE_KEY);
  } catch {
    /* storage unavailable: the session just will not survive a reload */
  }
}

export function AuthProvider({ children }) {
  const [token, setToken] = useState(null);
  const [user, setUser] = useState(null);
  const [ready, setReady] = useState(false);
  const [sessionExpired, setSessionExpired] = useState(false);
  const tokenRef = useRef(null);

  const clearSession = useCallback((expired = false) => {
    tokenRef.current = null;
    setAuthToken(null);
    storeToken(null);
    setToken(null);
    setUser(null);
    if (expired) setSessionExpired(true);
  }, []);

  const startSession = useCallback((newToken, newUser) => {
    tokenRef.current = newToken;
    setAuthToken(newToken);
    storeToken(newToken);
    setToken(newToken);
    setUser(newUser);
    setSessionExpired(false);
  }, []);

  // The API client calls this when the server rejects our token.
  useEffect(() => {
    setUnauthorizedHandler(() => {
      if (tokenRef.current) clearSession(true);
    });
    return () => setUnauthorizedHandler(null);
  }, [clearSession]);

  // Restore the session after a page reload.
  useEffect(() => {
    let cancelled = false;
    const stored = readStoredToken();
    if (!stored || !isTokenValid(stored)) {
      storeToken(null);
      setReady(true);
      return undefined;
    }
    tokenRef.current = stored;
    setAuthToken(stored);
    api
      .fetchMe()
      .then((res) => {
        if (cancelled) return;
        setToken(stored);
        setUser(res.user);
      })
      .catch(() => {
        if (!cancelled) clearSession(false);
      })
      .finally(() => {
        if (!cancelled) setReady(true);
      });
    return () => {
      cancelled = true;
    };
  }, [clearSession]);

  // Log out by ourselves right when the token expires.
  useEffect(() => {
    if (!token) return undefined;
    const exp = tokenExpiresAt(token);
    if (!exp) return undefined;
    const delay = Math.min(Math.max(exp - Date.now(), 0), 2 ** 31 - 1);
    const timer = setTimeout(() => clearSession(true), delay);
    return () => clearTimeout(timer);
  }, [token, clearSession]);

  const login = useCallback(
    async (email, password) => {
      const res = await api.login(email, password);
      startSession(res.token, res.user);
      return res.user;
    },
    [startSession]
  );

  const register = useCallback(
    async (body) => {
      const res = await api.register(body);
      startSession(res.token, res.user);
      return res.user;
    },
    [startSession]
  );

  const logout = useCallback(() => clearSession(false), [clearSession]);

  const value = useMemo(
    () => ({ user, token, ready, sessionExpired, isAuthenticated: Boolean(user), login, register, logout, dismissExpired: () => setSessionExpired(false) }),
    [user, token, ready, sessionExpired, login, register, logout]
  );
  return <AuthContext.Provider value={value}>{children}</AuthContext.Provider>;
}

export function useAuth() {
  const ctx = useContext(AuthContext);
  if (!ctx) throw new Error('useAuth must be used inside AuthProvider');
  return ctx;
}
