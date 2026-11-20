import { Route, Routes } from 'react-router-dom';

import AdminRoute from './components/admin/AdminRoute.jsx';
import Layout from './components/Layout.jsx';
import ProtectedRoute from './components/ProtectedRoute.jsx';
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
import AdminApplicationDetail from './pages/admin/ApplicationDetail.jsx';
import AdminApplications from './pages/admin/Applications.jsx';
import AdminAudit from './pages/admin/Audit.jsx';
import AdminBenchmarks from './pages/admin/Benchmarks.jsx';
import AdminCenters from './pages/admin/Centers.jsx';
import AdminCountries from './pages/admin/Countries.jsx';
import AdminDashboard from './pages/admin/Dashboard.jsx';
import AdminSlots from './pages/admin/Slots.jsx';
import AdminUsers from './pages/admin/Users.jsx';
import AdminVisas from './pages/admin/Visas.jsx';
import Tracking from './pages/Tracking.jsx';
import VisaDetails from './pages/VisaDetails.jsx';
import VisaSearch from './pages/VisaSearch.jsx';

export default function App() {
  return (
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
  );
}
