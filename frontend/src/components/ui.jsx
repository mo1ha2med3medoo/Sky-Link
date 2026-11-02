import { useEffect } from 'react';
import { useTranslation } from 'react-i18next';

import { errorMessage } from '../lib/errors.js';
import { statusTone } from '../lib/status.js';
import { IconAlert, IconInfo, IconX } from './icons.jsx';

export function Spinner({ className = '' }) {
  return (
    <svg className={`h-5 w-5 animate-spin ${className}`} viewBox="0 0 24 24" fill="none" aria-hidden="true">
      <circle cx="12" cy="12" r="10" stroke="currentColor" strokeWidth="4" className="opacity-25" />
      <path d="M4 12a8 8 0 0 1 8-8" stroke="currentColor" strokeWidth="4" strokeLinecap="round" className="opacity-90" />
    </svg>
  );
}

export function FullPageSpinner() {
  return (
    <div className="flex min-h-[50vh] items-center justify-center text-brand-600">
      <Spinner className="h-8 w-8" />
    </div>
  );
}

export function Skeleton({ className = '' }) {
  return <div className={`skeleton ${className}`} />;
}

export function SkeletonCards({ count = 6 }) {
  return (
    <div className="grid gap-4 sm:grid-cols-2 lg:grid-cols-3" aria-busy="true">
      {Array.from({ length: count }, (_, i) => (
        <div key={i} className="card space-y-3 p-5">
          <Skeleton className="h-5 w-2/3" />
          <Skeleton className="h-4 w-1/3" />
          <Skeleton className="h-16 w-full" />
          <Skeleton className="h-9 w-full" />
        </div>
      ))}
    </div>
  );
}

export function EmptyState({ icon: Icon = IconInfo, title, text, children }) {
  return (
    <div className="card flex flex-col items-center gap-3 px-6 py-12 text-center">
      <span className="flex h-12 w-12 items-center justify-center rounded-full bg-brand-50 text-brand-600 dark:bg-brand-900/40 dark:text-brand-300">
        <Icon size={24} />
      </span>
      <h3 className="text-lg">{title}</h3>
      {text && <p className="muted max-w-md text-sm">{text}</p>}
      {children}
    </div>
  );
}

export function ErrorState({ error, onRetry }) {
  const { t } = useTranslation();
  return (
    <div className="card flex flex-col items-center gap-3 border-red-200 px-6 py-10 text-center dark:border-red-900" role="alert">
      <span className="flex h-12 w-12 items-center justify-center rounded-full bg-red-50 text-red-600 dark:bg-red-900/30 dark:text-red-300">
        <IconAlert size={24} />
      </span>
      <h3 className="text-lg">{t('common.errorTitle')}</h3>
      <p className="muted max-w-md text-sm">{errorMessage(t, error)}</p>
      {onRetry && (
        <button type="button" className="btn-secondary" onClick={onRetry}>
          {t('common.retry')}
        </button>
      )}
    </div>
  );
}

// label + control + error/hint. The control is passed as children and should use className "input".
export function Field({ label, error, hint, required, htmlFor, children, className = '' }) {
  const { t } = useTranslation();
  return (
    <div className={className}>
      {label && (
        <label className="label" htmlFor={htmlFor}>
          {label}
          {required && <span className="ms-1 text-red-500">*</span>}
        </label>
      )}
      {children}
      {error && <p className="field-error">{t(error, { defaultValue: error })}</p>}
      {!error && hint && <p className="field-hint">{hint}</p>}
    </div>
  );
}

export function PageHeader({ title, subtitle, children }) {
  return (
    <div className="mb-8 flex flex-col gap-4 sm:flex-row sm:items-end sm:justify-between">
      <div>
        <h1 className="text-3xl">{title}</h1>
        {subtitle && <p className="muted mt-2 max-w-2xl">{subtitle}</p>}
      </div>
      {children && <div className="flex flex-wrap gap-2">{children}</div>}
    </div>
  );
}

const BADGE_CLASS = {
  success: 'badge-success',
  danger: 'badge-danger',
  warning: 'badge-warning',
  info: 'badge-info',
  neutral: 'badge-neutral',
};

export function StatusBadge({ status }) {
  const { t } = useTranslation();
  return <span className={BADGE_CLASS[statusTone(status)]}>{t(`status.${status}`, { defaultValue: status })}</span>;
}

export function Modal({ title, onClose, children, footer }) {
  const { t } = useTranslation();
  useEffect(() => {
    const onKey = (e) => e.key === 'Escape' && onClose();
    document.addEventListener('keydown', onKey);
    return () => document.removeEventListener('keydown', onKey);
  }, [onClose]);
  return (
    <div className="fixed inset-0 z-40 flex items-end justify-center bg-slate-900/60 p-4 backdrop-blur-sm sm:items-center print:hidden" onMouseDown={onClose}>
      <div role="dialog" aria-modal="true" aria-label={title} className="card max-h-[90vh] w-full max-w-lg overflow-y-auto p-6 shadow-xl" onMouseDown={(e) => e.stopPropagation()}>
        <div className="mb-4 flex items-start justify-between gap-4">
          <h2 className="text-xl">{title}</h2>
          <button type="button" className="btn-ghost btn-sm" onClick={onClose} aria-label={t('common.close')}>
            <IconX size={18} />
          </button>
        </div>
        <div>{children}</div>
        {footer && <div className="mt-6 flex flex-wrap justify-end gap-2">{footer}</div>}
      </div>
    </div>
  );
}

export function ConfirmDialog({ title, text, confirmLabel, danger, busy, onConfirm, onClose }) {
  const { t } = useTranslation();
  return (
    <Modal
      title={title}
      onClose={busy ? () => {} : onClose}
      footer={
        <>
          <button type="button" className="btn-secondary" onClick={onClose} disabled={busy}>
            {t('common.back')}
          </button>
          <button type="button" className={danger ? 'btn-danger' : 'btn-primary'} onClick={onConfirm} disabled={busy}>
            {busy && <Spinner className="h-4 w-4" />}
            {confirmLabel}
          </button>
        </>
      }
    >
      <p className="muted text-sm">{text}</p>
    </Modal>
  );
}

// The honest "this is a prototype" notice required for the investor demo.
export function SimulatedNotice({ className = '' }) {
  const { t } = useTranslation();
  return (
    <div className={`flex items-start gap-3 rounded-xl border border-amber-300 bg-amber-50 px-4 py-3 text-sm text-amber-900 dark:border-amber-800 dark:bg-amber-950/50 dark:text-amber-100 ${className}`}>
      <IconInfo size={18} className="mt-0.5 shrink-0" />
      <span>{t('common.simulated')}</span>
    </div>
  );
}

export function Stepper({ steps, current }) {
  return (
    <ol className="mb-8 flex items-center" aria-label="progress">
      {steps.map((label, i) => {
        const done = i < current;
        const active = i === current;
        return (
          <li key={label} className="flex flex-1 items-center last:flex-none" aria-current={active ? 'step' : undefined}>
            <div className="flex items-center gap-2">
              <span
                className={`flex h-8 w-8 shrink-0 items-center justify-center rounded-full text-sm font-bold ${
                  done ? 'bg-emerald-500 text-white' : active ? 'bg-brand-600 text-white ring-4 ring-brand-100 dark:ring-brand-900' : 'bg-slate-200 text-slate-500 dark:bg-slate-800 dark:text-slate-400'
                }`}
              >
                {done ? '✓' : i + 1}
              </span>
              <span className={`hidden text-sm font-medium sm:inline ${active ? 'text-slate-900 dark:text-white' : 'muted'}`}>{label}</span>
            </div>
            {i < steps.length - 1 && <div className={`mx-3 h-0.5 flex-1 rounded ${done ? 'bg-emerald-500' : 'bg-slate-200 dark:bg-slate-800'}`} />}
          </li>
        );
      })}
    </ol>
  );
}
