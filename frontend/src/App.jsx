import { Suspense, lazy } from 'react';
import { Route, Routes } from 'react-router-dom';

import AdminRoute from './components/admin/AdminRoute.jsx';
import AgentRoute from './components/agent/AgentRoute.jsx';
import Layout from './components/Layout.jsx';
import ProtectedRoute from './components/ProtectedRoute.jsx';
import { FullPageSpinner } from './components/ui.jsx';
import BookingDetails from './pages/BookingDetails.jsx';
import BookingWizard from './pages/BookingWizard.jsx';
import Landing from './pages/Landing.jsx';
import Login from './pages/Login.jsx';
import MyBookings from './pages/MyBookings.jsx';
import NearestAppointment from './pages/NearestAppointment.jsx';
import NotFound from './pages/NotFound.jsx';
import Notifications from './pages/Notifications.jsx';
import Payment from './pages/Payment.jsx';
import Profile from './pages/Profile.jsx';
import Receipt from './pages/Receipt.jsx';
import Register from './pages/Register.jsx';
import Tracking from './pages/Tracking.jsx';
import VisaDetails from './pages/VisaDetails.jsx';
import VisaSearch from './pages/VisaSearch.jsx';

// The admin panel and the agents' inbox are loaded only when someone opens them: visitors never download the charts library.
const AdminApplicationDetail = lazy(() => import('./pages/admin/ApplicationDetail.jsx'));
const AdminApplications = lazy(() => import('./pages/admin/Applications.jsx'));
const AdminAudit = lazy(() => import('./pages/admin/Audit.jsx'));
const AdminBenchmarks = lazy(() => import('./pages/admin/Benchmarks.jsx'));
const AdminCenters = lazy(() => import('./pages/admin/Centers.jsx'));
const AdminCountries = lazy(() => import('./pages/admin/Countries.jsx'));
const AdminDashboard = lazy(() => import('./pages/admin/Dashboard.jsx'));
const AdminSlots = lazy(() => import('./pages/admin/Slots.jsx'));
const AdminUsers = lazy(() => import('./pages/admin/Users.jsx'));
const AdminVisas = lazy(() => import('./pages/admin/Visas.jsx'));
const AgentInbox = lazy(() => import('./pages/agent/Inbox.jsx'));

export default function App() {
  return (
    <Suspense fallback={<FullPageSpinner />}>
      <Routes>
        <Route element={<Layout />}>
          <Route index element={<Landing />} />
          <Route path="login" element={<Login />} />
          <Route path="register" element={<Register />} />
          <Route path="visas" element={<VisaSearch />} />
          <Route path="visas/:id" element={<VisaDetails />} />
          <Route path="appointments" element={<NearestAppointment />} />
          <Route path="track" element={<Tracking />} />
          <Route path="track/:reference" element={<Tracking />} />
          <Route element={<ProtectedRoute />}>
            <Route path="book/:visaId" element={<BookingWizard />} />
            <Route path="bookings" element={<MyBookings />} />
            <Route path="bookings/:id" element={<BookingDetails />} />
            <Route path="pay/:bookingId" element={<Payment />} />
            <Route path="receipt/:bookingId" element={<Receipt />} />
            <Route path="notifications" element={<Notifications />} />
            <Route path="profile" element={<Profile />} />
          </Route>
          <Route path="agent" element={<AgentRoute />}>
            <Route index element={<AgentInbox />} />
          </Route>
          <Route path="admin" element={<AdminRoute />}>
            <Route index element={<AdminDashboard />} />
            <Route path="applications" element={<AdminApplications />} />
            <Route path="applications/:id" element={<AdminApplicationDetail />} />
            <Route path="visas" element={<AdminVisas />} />
            <Route path="countries" element={<AdminCountries />} />
            <Route path="centers" element={<AdminCenters />} />
            <Route path="slots" element={<AdminSlots />} />
            <Route path="users" element={<AdminUsers />} />
            <Route path="audit" element={<AdminAudit />} />
            <Route path="benchmarks" element={<AdminBenchmarks />} />
          </Route>
          <Route path="*" element={<NotFound />} />
        </Route>
      </Routes>
    </Suspense>
  );
}
