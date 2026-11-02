// Reads the expiry of our own JWT so the app can log out before the server rejects the token.
// The signature is NOT checked here (the server does that); this is only for UX.
export function decodeJwtPayload(token) {
  try {
    const part = String(token).split('.')[1];
    if (!part) return null;
    const b64 = part.replace(/-/g, '+').replace(/_/g, '/');
    const padded = b64 + '='.repeat((4 - (b64.length % 4)) % 4);
    return JSON.parse(atob(padded));
  } catch {
    return null;
  }
}

export function tokenExpiresAt(token) {
  const payload = decodeJwtPayload(token);
  return payload && typeof payload.exp === 'number' ? payload.exp * 1000 : null;
}

export function isTokenValid(token, now = Date.now()) {
  const exp = tokenExpiresAt(token);
  return exp !== null && exp > now + 5000;
}
