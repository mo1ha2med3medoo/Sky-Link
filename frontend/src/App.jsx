import { Route, Routes } from 'react-router-dom';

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
        <Route path="*" element={<NotFound />} />
      </Route>
    </Routes>
  );
}
