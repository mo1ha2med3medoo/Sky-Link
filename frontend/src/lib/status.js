// Booking statuses (same names as the API).
export const STATUS_FLOW = ['PaymentPending', 'Paid', 'DocumentsUnderReview', 'AppointmentConfirmed', 'Approved'];
export const ALL_STATUSES = [
  'Submitted', 'PaymentPending', 'Paid', 'DocumentsUnderReview', 'AdditionalDocumentsRequired',
  'AppointmentConfirmed', 'Approved', 'Rejected', 'Cancelled',
];
export const CANCELLABLE = ['Submitted', 'PaymentPending', 'Paid', 'DocumentsUnderReview', 'AdditionalDocumentsRequired', 'AppointmentConfirmed'];
export const RESCHEDULABLE = ['PaymentPending', 'Paid', 'DocumentsUnderReview', 'AdditionalDocumentsRequired', 'AppointmentConfirmed'];

export const canCancel = (status) => CANCELLABLE.includes(status);
export const canReschedule = (status) => RESCHEDULABLE.includes(status);

// success | danger | warning | info | neutral  -> picks the badge style
export function statusTone(status) {
  switch (status) {
    case 'Approved':
    case 'Paid':
    case 'AppointmentConfirmed':
      return 'success';
    case 'Rejected':
      return 'danger';
    case 'Cancelled':
      return 'neutral';
    case 'AdditionalDocumentsRequired':
    case 'PaymentPending':
      return 'warning';
    default:
      return 'info';
  }
}
