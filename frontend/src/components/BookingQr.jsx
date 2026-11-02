import { QRCodeSVG } from 'qrcode.react';

// The QR code opens the public tracking page for a booking reference.
export function trackingUrl(reference) {
  return `${window.location.origin}/track/${encodeURIComponent(reference)}`;
}

export default function BookingQr({ reference, size = 132 }) {
  return (
    <div className="inline-block rounded-xl bg-white p-3 shadow-sm ring-1 ring-slate-200">
      <QRCodeSVG value={trackingUrl(reference)} size={size} level="M" />
    </div>
  );
}
