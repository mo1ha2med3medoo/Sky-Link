import { useState } from 'react';
import { useTranslation } from 'react-i18next';

import { getSlots, rescheduleBooking } from '../api/endpoints.js';
import { errorMessage } from '../lib/errors.js';
import { useAsync } from '../lib/useAsync.js';
import { useLocalized } from '../lib/useLocalized.js';
import { useRefData } from '../store/refdata.jsx';
import { useToast } from '../store/toast.jsx';
import SlotPicker from './SlotPicker.jsx';
import { Field, Modal, Spinner } from './ui.jsx';

// Lets the user move a booking to another free slot (same visa type, any center).
export default function RescheduleDialog({ booking, onClose, onDone }) {
  const { t } = useTranslation();
  const { name } = useLocalized();
  const toast = useToast();
  const { centers, visaTypeByCode } = useRefData();
  const [centerId, setCenterId] = useState(booking.appointment.center.id);
  const [slot, setSlot] = useState(null);
  const [busy, setBusy] = useState(false);
  const typeId = visaTypeByCode(booking.visa.visaType.code)?.id;

  const slots = useAsync(() => getSlots({ centerId, visaTypeId: typeId, limit: 40 }), [centerId, typeId], { enabled: Boolean(typeId) });
  const list = (slots.data || []).filter((s) => s.id !== booking.appointment.slotId);

  async function confirm() {
    if (!slot) return;
    setBusy(true);
    try {
      const updated = await rescheduleBooking(booking.id, slot.id);
      toast.success(t('bookings.rescheduled'));
      onDone(updated);
    } catch (err) {
      toast.error(errorMessage(t, err));
      if (err.code === 'SLOT_FULL') {
        setSlot(null);
        slots.reload();
      }
    } finally {
      setBusy(false);
    }
  }

  return (
    <Modal
      title={t('bookings.reschedule')}
      onClose={busy ? () => {} : onClose}
      footer={
        <>
          <button type="button" className="btn-secondary" onClick={onClose} disabled={busy}>
            {t('common.back')}
          </button>
          <button type="button" className="btn-primary" onClick={confirm} disabled={!slot || busy}>
            {busy && <Spinner className="h-4 w-4" />}
            {t('bookings.confirmReschedule')}
          </button>
        </>
      }
    >
      <Field label={t('wizard.center')} htmlFor="resched-center">
        <select id="resched-center" className="input" value={centerId} onChange={(e) => { setCenterId(Number(e.target.value)); setSlot(null); }}>
          {centers.map((c) => (
            <option key={c.id} value={c.id}>{name(c)}</option>
          ))}
        </select>
      </Field>
      <div className="mt-4">
        {slots.loading ? (
          <div className="flex justify-center py-6 text-brand-600"><Spinner className="h-6 w-6" /></div>
        ) : slots.error ? (
          <p className="field-error">{errorMessage(t, slots.error)}</p>
        ) : (
          <SlotPicker slots={list} value={slot?.id} onChange={setSlot} />
        )}
      </div>
    </Modal>
  );
}
