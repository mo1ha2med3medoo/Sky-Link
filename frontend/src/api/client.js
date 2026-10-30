import axios from 'axios';

const api = axios.create({
  baseURL: import.meta.env.VITE_API_URL || 'http://localhost:8080',
  timeout: 15000,
});

// Normalize errors: the API returns { error: { code, message } }.
api.interceptors.response.use(
  (res) => res,
  (err) => {
    const apiError = err.response?.data?.error;
    err.apiError = apiError || { code: 'NETWORK_ERROR', message: err.message };
    return Promise.reject(err);
  }
);

export default api;

// /health answers 503 when the DB is down; we still want the body.
export async function getHealth() {
  try {
    const res = await api.get('/health', { validateStatus: () => true });
    return { reachable: true, ...res.data };
  } catch {
    return { reachable: false };
  }
}
