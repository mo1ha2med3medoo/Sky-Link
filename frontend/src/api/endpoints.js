import { del, download, get, http, post, put } from './client.js';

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

// ---- payments (simulated) and notifications ----
export const payBooking = (body) => post('/payments/simulate', body);
export const getPayments = (bookingId) => get(`/payments/${bookingId}`);
export const getNotifications = ({ limit = 50, unread = false } = {}) => get('/notifications', { limit, unread: unread ? 'true' : undefined });
export const getUnreadCount = () => get('/notifications/unread-count');
export const markNotificationRead = (id) => post(`/notifications/${id}/read`);
export const markAllNotificationsRead = () => post('/notifications/read-all');

// ---- admin panel (Admin role) ----
export const getAdminStats = () => get('/admin/stats');
export const getAdminBookings = (params) => get('/admin/bookings', params);
export const getAdminBooking = (id) => get(`/admin/bookings/${id}`);
export const changeBookingStatus = (id, status, note) => post(`/admin/bookings/${id}/status`, { status, note });
export const reviewUploadedDocument = (id, status) => post(`/admin/uploaded-documents/${id}/review`, { status });
export const downloadBookingsCsv = (params) => download('/admin/export/bookings.csv', params, 'skylink-bookings.csv');
export const downloadPaymentsCsv = () => download('/admin/export/payments.csv', undefined, 'skylink-payments.csv');

export const getAdminCountries = () => get('/admin/countries');
export const createCountry = (body) => post('/admin/countries', body);
export const updateCountry = (id, body) => put(`/admin/countries/${id}`, body);
export const deleteCountry = (id) => del(`/admin/countries/${id}`);

export const getAdminVisas = (params) => get('/admin/visas', params);
export const createVisa = (body) => post('/admin/visas', body);
export const updateVisa = (id, body) => put(`/admin/visas/${id}`, body);
export const deleteVisa = (id) => del(`/admin/visas/${id}`);
export const getVisaDocuments = (visaId) => get(`/admin/visas/${visaId}/documents`);
export const createVisaDocument = (visaId, body) => post(`/admin/visas/${visaId}/documents`, body);
export const updateVisaDocument = (id, body) => put(`/admin/documents/${id}`, body);
export const deleteVisaDocument = (id) => del(`/admin/documents/${id}`);

export const getAdminCenters = () => get('/admin/centers');
export const createCenter = (body) => post('/admin/centers', body);
export const updateCenter = (id, body) => put(`/admin/centers/${id}`, body);
export const deleteCenter = (id) => del(`/admin/centers/${id}`);
export const setCenterServices = (id, visaTypeIds) => put(`/admin/centers/${id}/services`, { visaTypeIds });
export const getAdminConnections = () => get('/admin/connections');
export const createConnection = (body) => post('/admin/connections', body);
export const updateConnection = (id, minutes) => put(`/admin/connections/${id}`, { minutes });
export const deleteConnection = (id) => del(`/admin/connections/${id}`);

export const getAdminSlots = (params) => get('/admin/slots', params);
export const createSlotsBulk = (body) => post('/admin/slots/bulk', body);
export const updateSlotCapacity = (id, capacity) => put(`/admin/slots/${id}`, { capacity });
export const deleteSlot = (id) => del(`/admin/slots/${id}`);

export const getAdminUsers = () => get('/admin/users');
export const createAgent = (body) => post('/admin/users', body);
export const setUserActive = (id, isActive) => put(`/admin/users/${id}`, { isActive });

export const getAuditLog = (limit = 100) => get('/admin/audit', { limit });
// The full benchmark can take a while (up to 100,000 elements): allow two minutes.
export const runBenchmarks = (quick) => get('/admin/benchmarks', { quick: quick ? 'true' : 'false' }, { timeout: 120000 });

// ---- AI assistant ----
export const getChatStatus = () => get('/chat/status');
// The server may try several AI services before it answers: allow up to 75 seconds.
export const sendChat = (messages, language) => post('/chat', { messages, language }, { timeout: 75000 });

// ---- human support ----
export const getSupportStatus = () => get('/support/status');
export const openSupport = ({ transcript, message, language, bookingId }) => post('/support/conversations', { transcript, message, language, bookingId });
export const getCurrentSupport = () => get('/support/conversations/current');
export const getSupportMessages = (id, after = 0) => get(`/support/conversations/${id}/messages`, { after });
export const postSupportMessage = (id, content) => post(`/support/conversations/${id}/messages`, { content });
export const closeSupport = (id, rating, comment) => post(`/support/conversations/${id}/close`, { rating, comment });
export const claimSupport = (id) => post(`/support/conversations/${id}/claim`);
export const saveSupportNotes = (id, notes) => put(`/support/conversations/${id}/notes`, { notes });
export const getSupportInbox = (scope) => get('/support/inbox', { scope });
export const getAgentAvailability = () => get('/support/availability');
export const setAgentAvailability = (online) => put('/support/availability', { online });
