import { useState } from 'react';
import { useTranslation } from 'react-i18next';

import { errorMessage } from '../../lib/errors.js';
import { useToast } from '../../store/toast.jsx';
import { IconEdit, IconTrash } from '../icons.jsx';

// A plain responsive table. columns: [{ key, header, render?(row), className? }]
export function DataTable({ columns, rows, rowKey = 'id', onRowClick }) {
  return (
    <div className="card overflow-x-auto">
      <table className="w-full min-w-[640px] text-sm">
        <thead>
          <tr className="border-b border-slate-200 text-xs uppercase tracking-wide text-slate-500 dark:border-slate-800 dark:text-slate-400">
            {columns.map((c) => (
              <th key={c.key} className={`px-4 py-3 text-start font-semibold ${c.className || ''}`}>
                {c.header}
              </th>
            ))}
          </tr>
        </thead>
        <tbody>
          {rows.map((row) => (
            <tr
              key={row[rowKey]}
              onClick={onRowClick ? () => onRowClick(row) : undefined}
              onKeyDown={onRowClick ? (e) => e.key === 'Enter' && onRowClick(row) : undefined}
              tabIndex={onRowClick ? 0 : undefined}
              className={`border-b border-slate-100 last:border-0 dark:border-slate-800 ${onRowClick ? 'cursor-pointer hover:bg-slate-50 focus:bg-slate-50 dark:hover:bg-slate-800/60 dark:focus:bg-slate-800/60' : ''}`}
            >
              {columns.map((c) => (
                <td key={c.key} className={`px-4 py-3 align-middle ${c.className || ''}`}>
                  {c.render ? c.render(row) : row[c.key]}
                </td>
              ))}
            </tr>
          ))}
        </tbody>
      </table>
    </div>
  );
}

// Edit / delete icon buttons for the last column of a table row (they do not trigger the row click).
export function RowActions({ onEdit, onDelete, children }) {
  const { t } = useTranslation();
  return (
    <div className="flex items-center justify-end gap-1" onClick={(e) => e.stopPropagation()}>
      {children}
      {onEdit && (
        <button type="button" className="btn-ghost btn-sm" onClick={onEdit} aria-label={t('admin.common.edit')} title={t('admin.common.edit')}>
          <IconEdit size={16} />
        </button>
      )}
      {onDelete && (
        <button type="button" className="btn-ghost btn-sm text-red-600 dark:text-red-400" onClick={onDelete} aria-label={t('admin.common.delete')} title={t('admin.common.delete')}>
          <IconTrash size={16} />
        </button>
      )}
    </div>
  );
}

export function StatCard({ label, value, hint }) {
  return (
    <div className="card p-5">
      <p className="muted text-sm">{label}</p>
      <p className="mt-1 text-3xl font-extrabold text-slate-900 dark:text-white">{value}</p>
      {hint && <p className="muted mt-1 text-xs">{hint}</p>}
    </div>
  );
}

// A card with a title and a fixed-height box for a chart (text-slate-500 is the colour of the axes).
export function ChartCard({ title, subtitle, children, className = '', height = 'h-64' }) {
  return (
    <section className={`card p-5 ${className}`}>
      <h2 className="text-base font-bold">{title}</h2>
      {subtitle && <p className="muted text-xs">{subtitle}</p>}
      <div className={`mt-4 w-full text-slate-500 dark:text-slate-400 ${height}`}>{children}</div>
    </section>
  );
}

export function Tabs({ tabs, value, onChange }) {
  return (
    <div className="mb-6 flex gap-1 border-b border-slate-200 dark:border-slate-800" role="tablist">
      {tabs.map((tab) => (
        <button
          key={tab.id}
          type="button"
          role="tab"
          aria-selected={value === tab.id}
          onClick={() => onChange(tab.id)}
          className={`-mb-px border-b-2 px-4 py-2 text-sm font-semibold transition ${
            value === tab.id ? 'border-brand-600 text-brand-700 dark:border-brand-400 dark:text-brand-300' : 'border-transparent text-slate-500 hover:text-slate-800 dark:text-slate-400 dark:hover:text-slate-200'
          }`}
        >
          {tab.label}
        </button>
      ))}
    </div>
  );
}

// Runs a save/delete call: shows a busy state, a success toast and an error toast.
//   const { busy, run } = useSave();
//   const res = await run(() => updateVisa(id, body), 'admin.common.saved');   // { ok, data } or { ok: false, error }
export function useSave() {
  const { t } = useTranslation();
  const toast = useToast();
  const [busy, setBusy] = useState(false);
  const run = async (fn, successKey) => {
    setBusy(true);
    try {
      const data = await fn();
      if (successKey) toast.success(t(successKey));
      return { ok: true, data };
    } catch (error) {
      toast.error(errorMessage(t, error));
      return { ok: false, error };
    } finally {
      setBusy(false);
    }
  };
  return { busy, run };
}
