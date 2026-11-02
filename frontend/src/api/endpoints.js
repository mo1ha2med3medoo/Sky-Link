import { get, http, post } from './client.js';

// ---- auth ----
export const login = (email, password) => post('/auth/login', { email, password });
export const register = (body) => post('/auth/register', body);
export const fetchMe = () => get('/auth/me');

// ---- reference data ----
export const getCountries = () => get('/countries');
export const searchCountries = (q, limit = 10) => get('/countries/search', { q, limit });
export const getVisaTypes = () => get('/visa-types');
export const getCities = () => get('/cities');
export const getCenters = () => get('/centers');

// ---- visas ----
// params: country, type, q, maxFee, maxProcessingDays, sortBy, order, algorithm (empty values are dropped)
export const getVisas = (params = {}) => {
  const clean = {};
  for (const [k, v] of Object.entries(params)) if (v !== '' && v !== null && v !== undefined) clean[k] = v;
  return get('/visas', clean);
};
export const getVisa = (id) => get(`/visas/${id}`);

// ---- appointments ----
export const getNearest = ({ visaTypeId, cityId, limit = 3 }) => get('/appointments/nearest', { visaTypeId, cityId, limit });
export const getSlots = ({ centerId, visaTypeId, limit = 30 }) => get('/appointments/slots', { centerId, visaTypeId, limit });

// ---- bookings ----
export const createBooking = (body) => post('/bookings', body);
export const getBookings = () => get('/bookings');
export const getBooking = (id) => get(`/bookings/${id}`);
export const cancelBooking = (id) => post(`/bookings/${id}/cancel`);
export const rescheduleBooking = (id, slotId) => post(`/bookings/${id}/reschedule`, { slotId });
export const trackBooking = (reference) => get(`/bookings/track/${encodeURIComponent(reference)}`);

// /health answers 503 when the database is down; we still want the body.
export async function getHealth() {
  try {
    const res = await http.get('/health', { validateStatus: () => true });
    return { reachable: true, ...res.data };
  } catch {
    return { reachable: false };
  }
}
