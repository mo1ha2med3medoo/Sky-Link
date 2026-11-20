import { useState } from 'react';
import { useTranslation } from 'react-i18next';

import { createSlotsBulk, deleteSlot, getAdminCenters, getAdminSlots, updateSlotCapacity } from '../../api/endpoints.js';
import { DataTable, RowActions, useSave } from '../../components/admin/AdminUi.jsx';
import { IconCalendar, IconPlus } from '../../components/icons.jsx';
import { ConfirmDialog, EmptyState, ErrorState, Field, Modal, PageHeader, Skeleton, Spinner } from '../../components/ui.jsx';
import { buildSlotRequest } from '../../lib/charts.js';
import { formatDate, formatTime } from '../../lib/format.js';
import { useAsync } from '../../lib/useAsync.js';
import { useLocalized } from '../../lib/useLocalized.js';
import { useRefData } from '../../store/refdata.jsx';
import { useToast } from '../../store/toast.jsx';

const today = () => new Date().toISOString().slice(0, 10);

function BulkForm({ centers, visaTypes, onClose, onDone }) {
  const { t } = useTranslation();
  const { name } = useLocalized();
  const toast = useToast();
  const { busy, run } = useSave();
  const [v, setV] = useState({ centerId: '', visaTypeId: '', from: today(), to: today(), times: '09:00, 11:00', capacity: '5', skipWeekdays: [5, 6] });
  const [errors, setErrors] = useState({});
  const set = (key) => (e) => setV((s) => ({ ...s, [key]: e.target.value }));
  const toggleDay = (d) => setV((s) => ({ ...s, skipWeekdays: s.skipWeekdays.includes(d) ? s.skipWeekdays.filter((x) => x !== d) : [...s.skipWeekdays, d] }));
  const serving = v.centerId ? (centers.find((c) => c.id === Number(v.centerId)) || {}).visaTypeIds || [] : [];

  async function submit(e) {
    e.preventDefault();
    const built = buildSlotRequest(v);
    setErrors(built.errors || {});
    if (built.errors) return;
    const res = await run(() => createSlotsBulk(built.body));
    if (res.ok) {
      toast.success(t('admin.slots.bulkDone', { created: res.data.created, skipped: res.data.skipped }));
      onDone();
    } else setErrors(res.error.fieldErrors || {});
  }

  return (
    <Modal
      title={t('admin.slots.bulkTitle')}
      onClose={onClose}
      footer={
        <>
          <button type="button" className="btn-secondary" onClick={onClose} disabled={busy}>{t('common.back')}</button>
          <button type="submit" form="bulk-form" className="btn-primary" disabled={busy}>{busy && <Spinner className="h-4 w-4" />} {t('admin.slots.create')}</button>
        </>
      }
    >
      <form id="bulk-form" onSubmit={submit} className="space-y-4" noValidate>
        <div className="grid gap-4 sm:grid-cols-2">
          <Field label={t('admin.slots.center')} error={errors.centerId} htmlFor="b-center" required>
            <select id="b-center" className="input" value={v.centerId} onChange={set('centerId')}>
              <option value="">{t('admin.applications.choose')}</option>
              {centers.filter((c) => c.isActive).map((c) => <option key={c.id} value={c.id}>{c.code} — {name(c)}</option>)}
            </select>
          </Field>
          <Field label={t('admin.slots.type')} error={errors.visaTypeId} htmlFor="b-type" required>
            <select id="b-type" className="input" value={v.visaTypeId} onChange={set('visaTypeId')}>
              <option value="">{t('admin.applications.choose')}</option>
              {visaTypes.filter((x) => !v.centerId || serving.includes(x.id)).map((x) => <option key={x.id} value={x.id}>{name(x)}</option>)}
            </select>
          </Field>
          <Field label={t('admin.slots.from')} error={errors.from} htmlFor="b-from" required>
            <input id="b-from" type="date" className="input" dir="ltr" value={v.from} onChange={set('from')} />
          </Field>
          <Field label={t('admin.slots.to')} error={errors.to || errors.range} htmlFor="b-to" required>
            <input id="b-to" type="date" className="input" dir="ltr" value={v.to} onChange={set('to')} />
          </Field>
          <Field label={t('admin.slots.times')} hint={t('admin.slots.timesHint')} error={errors.times} htmlFor="b-times" required>
            <input id="b-times" className={`input ${errors.times ? 'input-error' : ''}`} dir="ltr" value={v.times} onChange={set('times')} />
          </Field>
          <Field label={t('admin.slots.capacity')} error={errors.capacity} htmlFor="b-cap" required>
            <input id="b-cap" className={`input ${errors.capacity ? 'input-error' : ''}`} dir="ltr" inputMode="numeric" value={v.capacity} onChange={set('capacity')} />
          </Field>
        </div>
        <fieldset>
          <legend className="label">{t('admin.slots.skipDays')}</legend>
          <div className="flex flex-wrap gap-3">
            {[0, 1, 2, 3, 4, 5, 6].map((d) => (
              <label key={d} className="flex cursor-pointer items-center gap-1.5 text-sm">
                <input type="checkbox" className="h-4 w-4 rounded border-slate-300 text-brand-600" checked={v.skipWeekdays.includes(d)} onChange={() => toggleDay(d)} />
                {t(`admin.slots.weekdays.${d}`)}
              </label>
            ))}
          </div>
          {errors.skipWeekdays && <p className="field-error">{t(errors.skipWeekdays, { defaultValue: errors.skipWeekdays })}</p>}
        </fieldset>
      </form>
    </Modal>
  );
}

export default function Slots() {
  const { t, i18n } = useTranslation();
  const { name } = useLocalized();
  const { visaTypes } = useRefData();
  const centers = useAsync(getAdminCenters, []);
  const [centerId, setCenterId] = useState('');
  const [typeId, setTypeId] = useState('');
  const [from, setFrom] = useState(today());
  const [to, setTo] = useState('');
  const list = useAsync(() => getAdminSlots({ centerId, visaTypeId: typeId, from, to, limit: 300 }), [centerId, typeId, from, to]);
  const { busy, run } = useSave();
  const [bulk, setBulk] = useState(false);
  const [editing, setEditing] = useState(null); // { slot, capacity, error }
  const [deleting, setDeleting] = useState(null);

  async function saveCapacity(e) {
    e.preventDefault();
    const c = Number(editing.capacity);
    if (!Number.isInteger(c) || c < 1 || c > 500) {
      setEditing({ ...editing, error: 'admin.slots.errCapacity' });
      return;
    }
    const res = await run(() => updateSlotCapacity(editing.slot.id, c), 'admin.common.saved');
    if (res.ok) {
      setEditing(null);
      list.reload();
    }
  }

  async function remove() {
    const res = await run(() => deleteSlot(deleting.id), 'admin.common.deleted');
    setDeleting(null);
    if (res.ok) list.reload();
  }

  const columns = [
    { key: 'date', header: t('admin.slots.date'), render: (s) => formatDate(s.date, i18n.language) },
    { key: 'time', header: t('admin.slots.time'), render: (s) => formatTime(s.time, i18n.language) },
    { key: 'center', header: t('admin.slots.center'), render: (s) => <span className="font-mono" dir="ltr">{s.centerCode}</span> },
    { key: 'type', header: t('admin.slots.type'), render: (s) => <span className="font-mono" dir="ltr">{s.typeCode}</span> },
    {
      key: 'load',
      header: t('admin.slots.booked'),
      render: (s) => (
        <span className={s.booked >= s.capacity ? 'badge-danger' : s.booked > 0 ? 'badge-warning' : 'badge-neutral'}>
          {s.booked} / {s.capacity}
        </span>
      ),
    },
    { key: 'actions', header: '', render: (s) => <RowActions onEdit={() => setEditing({ slot: s, capacity: String(s.capacity) })} onDelete={() => setDeleting(s)} /> },
  ];

  return (
    <>
      <PageHeader title={t('admin.slots.title')} subtitle={t('admin.slots.subtitle')}>
        <button type="button" className="btn-primary btn-sm" disabled={!centers.data} onClick={() => setBulk(true)}><IconPlus size={16} /> {t('admin.slots.bulkTitle')}</button>
      </PageHeader>

      <div className="card mb-4 grid gap-3 p-4 sm:grid-cols-2 xl:grid-cols-4">
        <select className="input" value={centerId} onChange={(e) => setCenterId(e.target.value)} aria-label={t('admin.slots.center')}>
          <option value="">{t('admin.slots.allCenters')}</option>
          {(centers.data || []).map((c) => <option key={c.id} value={c.id}>{c.code} — {name(c)}</option>)}
        </select>
        <select className="input" value={typeId} onChange={(e) => setTypeId(e.target.value)} aria-label={t('admin.slots.type')}>
          <option value="">{t('admin.visas.allTypes')}</option>
          {visaTypes.map((x) => <option key={x.id} value={x.id}>{name(x)}</option>)}
        </select>
        <input type="date" className="input" dir="ltr" value={from} onChange={(e) => setFrom(e.target.value)} aria-label={t('admin.slots.from')} />
        <input type="date" className="input" dir="ltr" value={to} onChange={(e) => setTo(e.target.value)} aria-label={t('admin.slots.to')} />
      </div>

      {list.loading ? (
        <div className="space-y-2">{[1, 2, 3, 4, 5].map((i) => <Skeleton key={i} className="h-12" />)}</div>
      ) : list.error ? (
        <ErrorState error={list.error} onRetry={list.reload} />
      ) : list.data.length === 0 ? (
        <EmptyState icon={IconCalendar} title={t('admin.slots.emptyTitle')} text={t('admin.slots.emptyText')} />
      ) : (
        <>
          <DataTable columns={columns} rows={list.data} />
          {list.data.length >= 300 && <p className="muted mt-3 text-xs">{t('admin.slots.limitNote')}</p>}
        </>
      )}

      {bulk && <BulkForm centers={centers.data || []} visaTypes={visaTypes} onClose={() => setBulk(false)} onDone={() => { setBulk(false); list.reload(); centers.reload(); }} />}
      {editing && (
        <Modal title={t('admin.slots.editCapacity')} onClose={() => setEditing(null)}
          footer={<><button type="button" className="btn-secondary" onClick={() => setEditing(null)} disabled={busy}>{t('common.back')}</button><button type="submit" form="cap-form" className="btn-primary" disabled={busy}>{t('admin.common.save')}</button></>}>
          <form id="cap-form" onSubmit={saveCapacity} noValidate>
            <p className="muted mb-3 text-sm">{t('admin.slots.capacityInfo', { date: formatDate(editing.slot.date, i18n.language), time: formatTime(editing.slot.time, i18n.language), booked: editing.slot.booked })}</p>
            <Field label={t('admin.slots.capacity')} error={editing.error} htmlFor="s-cap">
              <input id="s-cap" className="input" dir="ltr" inputMode="numeric" value={editing.capacity} onChange={(e) => setEditing({ ...editing, capacity: e.target.value, error: '' })} />
            </Field>
          </form>
        </Modal>
      )}
      {deleting && (
        <ConfirmDialog danger busy={busy} title={t('admin.slots.deleteTitle')}
          text={t('admin.slots.deleteText', { date: formatDate(deleting.date, i18n.language), time: formatTime(deleting.time, i18n.language) })}
          confirmLabel={t('admin.common.delete')} onConfirm={remove} onClose={() => setDeleting(null)} />
      )}
    </>
  );
}
