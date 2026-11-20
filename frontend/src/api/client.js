import axios from 'axios';

const baseURL = import.meta.env?.VITE_API_URL || 'http://localhost:8081';

// Every failed request becomes an ApiRequestError with the server's code/message,
// so pages never deal with raw axios errors.
export class ApiRequestError extends Error {
  constructor({ status = 0, code = 'UNKNOWN', message = 'Request failed', details = null }) {
    super(message);
    this.name = 'ApiRequestError';
    this.status = status;
    this.code = code;
    this.details = details;
  }

  // { "applicant.fullName": "message", email: "message" }
  get fieldErrors() {
    const out = {};
    if (Array.isArray(this.details)) for (const d of this.details) if (d && d.field) out[d.field] = d.message;
    return out;
  }
}

let authToken = null;
let unauthorizedHandler = null;

export const setAuthToken = (token) => {
  authToken = token || null;
};
export const setUnauthorizedHandler = (fn) => {
  unauthorizedHandler = fn;
};

const http = axios.create({ baseURL, timeout: 15000 });

http.interceptors.request.use((config) => {
  if (authToken) config.headers.Authorization = `Bearer ${authToken}`;
  return config;
});

http.interceptors.response.use(
  (response) => response,
  (error) => {
    const res = error.response;
    let normalized;
    if (res && res.data && res.data.error) {
      const e = res.data.error;
      normalized = new ApiRequestError({ status: res.status, code: e.code, message: e.message, details: e.details || null });
    } else if (res) {
      normalized = new ApiRequestError({ status: res.status, code: 'HTTP_' + res.status, message: 'Unexpected server response' });
    } else if (error.code === 'ECONNABORTED') {
      normalized = new ApiRequestError({ code: 'TIMEOUT', message: 'The server took too long to respond' });
    } else {
      normalized = new ApiRequestError({ code: 'NETWORK_ERROR', message: 'Cannot reach the server' });
    }
    // A rejected token (expired or revoked) while logged in: let the auth store log the user out.
    if (normalized.status === 401 && authToken && unauthorizedHandler) unauthorizedHandler();
    return Promise.reject(normalized);
  }
);

// Empty values are not sent (so "?q=&status=" never reaches the server).
const clean = (params) => (params ? Object.fromEntries(Object.entries(params).filter(([, v]) => v !== '' && v !== null && v !== undefined)) : undefined);

export const get = (url, params, config) => http.get(url, { params: clean(params), ...config }).then((r) => r.data);
export const post = (url, body, config) => http.post(url, body, config).then((r) => r.data);
export const put = (url, body) => http.put(url, body).then((r) => r.data);
export const del = (url) => http.delete(url).then((r) => r.data);

// Downloads a file from the API (the token is sent, which a plain link could not do).
export async function download(url, params, filename) {
  const res = await http.get(url, { params: clean(params), responseType: 'blob', timeout: 60000 });
  const href = URL.createObjectURL(res.data);
  const a = document.createElement('a');
  a.href = href;
  a.download = filename;
  document.body.appendChild(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(href), 1000);
}
export { http, baseURL };
