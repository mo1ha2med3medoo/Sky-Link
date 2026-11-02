import { useState } from 'react';
import { useTranslation } from 'react-i18next';
import { Link } from 'react-router-dom';

import { cancelBooking, getBookings } from '../api/endpoints.js';
import BookingCard from '../components/BookingCard.jsx';
import RescheduleDialog from '../components/RescheduleDialog.jsx';
import { IconTicket } from '../components/icons.jsx';
import { ConfirmDialog, EmptyState, ErrorState, PageHeader, SkeletonCards } from '../components/ui.jsx';
import { errorMessage } from '../lib/errors.js';
import { useAsync } from '../lib/useAsync.js';
import { useToast } from '../store/toast.jsx';

export default function MyBookings() {
  const { t } = useTranslation();
  const toast = useToast();
  const list = useAsync(() => getBookings(), []);
  const [toCancel, setToCancel] = useState(null);
  const [toMove, setToMove] = useState(null);
  const [busy, setBusy] = useState(false);

  async function doCancel() {
    setBusy(true);
    try {
      await cancelBooking(toCancel.id);
      toast.success(t('bookings.cancelled'));
      setToCancel(null);
      list.reload();
    } catch (err) {
      toast.error(errorMessage(t, err));
    } finally {
      setBusy(false);
    }
  }

  return (
    <div className="container-page py-10">
      <PageHeader title={t('bookings.title')} subtitle={t('bookings.subtitle')}>
        <Link to="/visas" className="btn-primary">{t('bookings.newBooking')}</Link>
      </PageHeader>

      {list.loading ? (
        <SkeletonCards count={4} />
      ) : list.error ? (
        <ErrorState error={list.error} onRetry={list.reload} />
      ) : list.data.length === 0 ? (
        <EmptyState icon={IconTicket} title={t('bookings.emptyTitle')} text={t('bookings.emptyText')}>
          <Link to="/appointments" className="btn-primary mt-2">{t('landing.ctaFind')}</Link>
        </EmptyState>
      ) : (
        <div className="grid gap-4 lg:grid-cols-2">
          {list.data.map((b) => (
            <BookingCard key={b.id} booking={b} onCancel={setToCancel} onReschedule={setToMove} />
          ))}
        </div>
      )}

      {toCancel && (
        <ConfirmDialog
          title={t('bookings.cancelTitle')}
          text={t('bookings.cancelText', { reference: toCancel.reference })}
          confirmLabel={t('bookings.cancelConfirm')}
          danger
          busy={busy}
          onConfirm={doCancel}
          onClose={() => setToCancel(null)}
        />
      )}
      {toMove && (
        <RescheduleDialog
          booking={toMove}
          onClose={() => setToMove(null)}
          onDone={() => {
            setToMove(null);
            list.reload();
          }}
        />
      )}
    </div>
  );
}
