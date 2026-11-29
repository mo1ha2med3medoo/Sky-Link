import React from 'react';
import ReactDOM from 'react-dom/client';
import { HashRouter } from 'react-router-dom';

import './i18n';
import './styles/index.css';
import App from './App.jsx';
import ErrorBoundary from './components/ErrorBoundary.jsx';
import { AuthProvider } from './store/auth.jsx';
import { NotificationsProvider } from './store/notifications.jsx';
import { RefDataProvider } from './store/refdata.jsx';
import { ToastProvider } from './store/toast.jsx';

ReactDOM.createRoot(document.getElementById('root')).render(
  <React.StrictMode>
    <ErrorBoundary>
      <HashRouter>
        <ToastProvider>
          <AuthProvider>
            <RefDataProvider>
              <NotificationsProvider>
                <App />
              </NotificationsProvider>
            </RefDataProvider>
          </AuthProvider>
        </ToastProvider>
      </HashRouter>
    </ErrorBoundary>
  </React.StrictMode>
);
