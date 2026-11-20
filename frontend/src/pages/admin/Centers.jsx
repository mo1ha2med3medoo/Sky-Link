import { useState } from 'react';
import { useTranslation } from 'react-i18next';

import { createCenter, createConnection, deleteCenter, deleteConnection, getAdminCenters, getAdminConnections, setCenterServices, updateCenter, updateConnection } from '../../api/endpoints.js';
import { DataTable, RowActions, Tabs, useSave } from '../../components/admin/AdminUi.jsx';
import { IconAlert, IconPin, IconPlus } from '../../components/icons.jsx';
import { ConfirmDialog, EmptyState, ErrorState, Field, Modal, PageHeader, Skeleton, Spinner } from '../../components/ui.jsx';
import { fitProjection } from '../../lib/geo.js';
import { useAsync } from '../../lib/useAsync.js';
import { useLocalized } from '../../lib/useLocalized.js';
import { useRefData } from '../../store/refdata.jsx';

// ------------------------------------------------------------------ centers
function CenterForm({ center, cities, visaTypes, onClose, onSaved }) {
  const { t } = useTranslation();
  const { name } = useLocalized();
  const { busy, run } = useSave();
  const isNew = !center.id;
  const [v, setV] = useState({
    code: center.code || '',
    cityId: center.cityId || '',
    nameEn: center.nameEn || '',
    nameAr: center.nameAr || '',
    address: center.address || '',
    latitude: center.latitude ?? '',
    longitude: center.longitude ?? '',
    phone: center.phone || '',
    isActive: center.isActive ?? true,
  });
  const [types, setTypes] = useState(center.visaTypeIds || []);
  const [errors, setErrors] = useState({});
  const set = (key) => (e) => setV((s) => ({ ...s, [key]: e.target.type === 'checkbox' ? e.target.checked : e.target.value }));
  const toggleType = (id) => setTypes((cur) => (cur.includes(id) ? cur.filter((x) => x !== id) : [...cur, id]));

  async function submit(e) {
    e.preventDefault();
    const found = {};
    if (!v.cityId) found.cityId = 'admin.common.errRequired';
    const lat = Number(v.latitude);
    const lon = Number(v.longitude);
    if (v.latitude === '' || !Number.isFinite(lat) || lat < -90 || lat > 90) found.latitude = 'admin.centers.errLatitude';
    if (v.longitude === '' || !Number.isFinite(lon) || lon < -180 || lon > 180) found.longitude = 'admin.centers.errLongitude';
    setErrors(found);
    if (Object.keys(found).length) return;
    const body = { cityId: Number(v.cityId), nameEn: v.nameEn, nameAr: v.nameAr, address: v.address, latitude: lat, longitude: lon, phone: v.phone, isActive: v.isActive };
    const sorted = [...types].sort((a, b) => a - b);
    const before = [...(center.visaTypeIds || [])].sort((a, b) => a - b);
    const res = await run(async () => {
      if (isNew) return createCenter({ code: v.code, ...body, visaTypeIds: sorted });
      const updated = await updateCenter(center.id, body);
      if (sorted.join(',') !== before.join(',')) await setCenterServices(center.id, sorted);
      return updated;
    }, 'admin.common.saved');
    if (res.ok) onSaved();
    else setErrors(res.error.fieldErrors || {});
  }

  const text = (key, label, extra = {}) => (
    <Field label={label} error={errors[key]} htmlFor={`ce-${key}`} required={extra.required}>
      <input id={`ce-${key}`} className={`input ${errors[key] ? 'input-error' : ''}`} dir={extra.dir} value={v[key]} onChange={set(key)} {...extra.input} />
    </Field>
  );

  return (
    <Modal
      title={isNew ? t('admin.centers.new') : t('admin.centers.edit')}
      onClose={onClose}
      footer={
        <>
          <button type="button" className="btn-secondary" onClick={onClose} disabled={busy}>{t('common.back')}</button>
          <button type="submit" form="center-form" className="btn-primary" disabled={busy}>{busy && <Spinner className="h-4 w-4" />} {t('admin.common.save')}</button>
        </>
      }
    >
      <form id="center-form" onSubmit={submit} className="space-y-4" noValidate>
        <div className="grid gap-4 sm:grid-cols-2">
          {isNew && text('code', t('admin.centers.code'), { required: true, dir: 'ltr', input: { maxLength: 10, className: `input uppercase ${errors.code ? 'input-error' : ''}` } })}
          <Field label={t('admin.centers.city')} error={errors.cityId} htmlFor="ce-city" required>
            <select id="ce-city" className="input" value={v.cityId} onChange={set('cityId')}>
              <option value="">{t('admin.applications.choose')}</option>
              {cities.map((c) => <option key={c.id} value={c.id}>{name(c)}</option>)}
            </select>
          </Field>
        </div>
        {text('nameEn', t('admin.common.nameEn'), { required: true, dir: 'ltr' })}
        {text('nameAr', t('admin.common.nameAr'), { required: true, dir: 'rtl' })}
        {text('address', t('admin.centers.address'))}
        <div className="grid gap-4 sm:grid-cols-3">
          {text('latitude', t('admin.centers.latitude'), { required: true, dir: 'ltr', input: { inputMode: 'decimal' } })}
          {text('longitude', t('admin.centers.longitude'), { required: true, dir: 'ltr', input: { inputMode: 'decimal' } })}
          {text('phone', t('admin.centers.phone'), { dir: 'ltr' })}
        </div>
        <fieldset>
          <legend className="label">{t('admin.centers.services')}</legend>
          <div className="grid gap-2 sm:grid-cols-2">
            {visaTypes.map((x) => (
              <label key={x.id} className="flex cursor-pointer items-center gap-2 text-sm">
                <input type="checkbox" className="h-4 w-4 rounded border-slate-300 text-brand-600" checked={types.includes(x.id)} onChange={() => toggleType(x.id)} />
                {name(x)}
              </label>
            ))}
          </div>
        </fieldset>
        <label className="flex cursor-pointer items-center gap-2 text-sm">
          <input type="checkbox" className="h-4 w-4 rounded border-slate-300 text-brand-600" checked={v.isActive} onChange={set('isActive')} />
          {t('admin.centers.activeHint')}
        </label>
      </form>
    </Modal>
  );
}

function CentersTab({ centers, onChanged }) {
  const { t } = useTranslation();
  const { name } = useLocalized();
  const { cities, visaTypes } = useRefData();
  const { busy, run } = useSave();
  const [editing, setEditing] = useState(null);
  const [deleting, setDeleting] = useState(null);

  const columns = [
    { key: 'code', header: t('admin.centers.code'), render: (c) => <span className="font-mono font-semibold" dir="ltr">{c.code}</span> },
    { key: 'name', header: t('admin.common.name'), render: (c) => name(c) },
    { key: 'city', header: t('admin.centers.city'), render: (c) => name({ nameEn: c.cityNameEn, nameAr: c.cityNameAr }) },
    { key: 'services', header: t('admin.centers.services'), render: (c) => c.visaTypeIds.length },
    { key: 'edges', header: t('admin.centers.roads'), render: (c) => c.connectionCount },
    { key: 'active', header: t('admin.common.status'), render: (c) => <span className={c.isActive ? 'badge-success' : 'badge-neutral'}>{c.isActive ? t('admin.common.active') : t('admin.common.inactive')}</span> },
    { key: 'actions', header: '', render: (c) => <RowActions onEdit={() => setEditing(c)} onDelete={() => setDeleting(c)} /> },
  ];

  async function confirmDelete() {
    const res = await run(() => deleteCenter(deleting.id), 'admin.common.deleted');
    setDeleting(null);
    if (res.ok) onChanged();
  }

  return (
    <>
      <div className="mb-4 flex justify-end">
        <button type="button" className="btn-primary btn-sm" onClick={() => setEditing({})}><IconPlus size={16} /> {t('admin.centers.new')}</button>
      </div>
      <DataTable columns={columns} rows={centers} onRowClick={setEditing} />
      {editing && <CenterForm center={editing} cities={cities} visaTypes={visaTypes} onClose={() => setEditing(null)} onSaved={() => { setEditing(null); onChanged(); }} />}
      {deleting && (
        <ConfirmDialog danger busy={busy} title={t('admin.centers.deleteTitle')} text={t('admin.centers.deleteText', { name: name(deleting) })}
          confirmLabel={t('admin.common.delete')} onConfirm={confirmDelete} onClose={() => setDeleting(null)} />
      )}
    </>
  );
}

// ------------------------------------------------------------------ the graph of roads between centers
const W = 760;
const H = 440;

function GraphMap({ centers, edges, selectedId, onSelect }) {
  const { t } = useTranslation();
  const { project } = fitProjection(centers.map((c) => ({ lat: c.latitude, lon: c.longitude })), W, H, 44);
  const at = new Map(centers.map((c) => [c.id, project({ lat: c.latitude, lon: c.longitude })]));
  return (
    <figure className="card overflow-hidden">
      <svg viewBox={`0 0 ${W} ${H}`} className="block w-full bg-gradient-to-br from-brand-50 to-slate-50 text-slate-600 dark:from-slate-900 dark:to-slate-950 dark:text-slate-300" role="img" aria-label={t('admin.centers.graphTitle')}>
        {edges.map((e) => {
          const a = at.get(e.fromCenterId);
          const b = at.get(e.toCenterId);
          if (!a || !b) return null;
          const on = e.id === selectedId;
          return (
            <g key={e.id} onClick={() => onSelect(e.id)} className="cursor-pointer">
              <line x1={a.x} y1={a.y} x2={b.x} y2={b.y} stroke="transparent" strokeWidth="14" />
              <line x1={a.x} y1={a.y} x2={b.x} y2={b.y} stroke={on ? '#2563eb' : 'currentColor'} strokeOpacity={on ? 1 : 0.35} strokeWidth={on ? 4 : 2} />
              {on && (
                <text x={(a.x + b.x) / 2} y={(a.y + b.y) / 2 - 6} textAnchor="middle" fontSize="12" fontWeight="700" fill="#2563eb">
                  {e.minutes}
                </text>
              )}
            </g>
          );
        })}
        {centers.map((c) => {
          const p = at.get(c.id);
          return (
            <g key={c.id}>
              <circle cx={p.x} cy={p.y} r="6" className={c.isActive ? 'fill-brand-600' : 'fill-slate-400'} stroke="white" strokeWidth="2" />
              <text x={p.x} y={p.y - 10} textAnchor="middle" fontSize="10" fill="currentColor">{c.code}</text>
            </g>
          );
        })}
      </svg>
    </figure>
  );
}

function GraphTab({ centers }) {
  const { t } = useTranslation();
  const conns = useAsync(getAdminConnections, []);
  const { busy, run } = useSave();
  const [selected, setSelected] = useState(null);
  const [from, setFrom] = useState('');
  const [to, setTo] = useState('');
  const [minutes, setMinutes] = useState('');
  const [errors, setErrors] = useState({});
  const [editing, setEditing] = useState(null); // { edge, minutes }
  const [deleting, setDeleting] = useState(null);

  if (conns.loading) return <Skeleton className="h-96" />;
  if (conns.error) return <ErrorState error={conns.error} onRetry={conns.reload} />;
  const { connections, unreachable, referenceCenter } = conns.data;
  const code = (id) => (centers.find((c) => c.id === id) || {}).code || id;

  async function add(e) {
    e.preventDefault();
    const found = {};
    if (!from) found.fromCenterId = 'admin.common.errRequired';
    if (!to) found.toCenterId = 'admin.common.errRequired';
    else if (from === to) found.toCenterId = 'admin.centers.errSelfRoad';
    const m = Number(minutes);
    if (!Number.isInteger(m) || m < 1 || m > 3000) found.minutes = 'admin.centers.errMinutes';
    setErrors(found);
    if (Object.keys(found).length) return;
    const res = await run(() => createConnection({ fromCenterId: Number(from), toCenterId: Number(to), minutes: m }), 'admin.centers.roadAdded');
    if (res.ok) {
      setFrom('');
      setTo('');
      setMinutes('');
      setSelected(res.data.id);
      conns.reload();
    } else setErrors(res.error.fieldErrors || {});
  }

  async function saveMinutes(e) {
    e.preventDefault();
    const m = Number(editing.minutes);
    if (!Number.isInteger(m) || m < 1 || m > 3000) {
      setEditing({ ...editing, error: 'admin.centers.errMinutes' });
      return;
    }
    const res = await run(() => updateConnection(editing.edge.id, m), 'admin.common.saved');
    if (res.ok) {
      setEditing(null);
      conns.reload();
    }
  }

  async function remove() {
    const res = await run(() => deleteConnection(deleting.id), 'admin.centers.roadDeleted');
    setDeleting(null);
    if (res.ok) {
      setSelected(null);
      conns.reload();
    }
  }

  const columns = [
    { key: 'road', header: t('admin.centers.road'), render: (e) => <span className="font-mono font-semibold" dir="ltr">{e.fromCode} ↔ {e.toCode}</span> },
    { key: 'minutes', header: t('admin.centers.minutes'), render: (e) => e.minutes },
    { key: 'actions', header: '', render: (e) => <RowActions onEdit={() => setEditing({ edge: e, minutes: String(e.minutes) })} onDelete={() => setDeleting(e)} /> },
  ];
  const active = centers.filter((c) => c.isActive);

  return (
    <div className="space-y-6">
      {unreachable.length > 0 ? (
        <div className="flex items-start gap-3 rounded-xl border border-amber-300 bg-amber-50 px-4 py-3 text-sm text-amber-900 dark:border-amber-800 dark:bg-amber-950/50 dark:text-amber-100" role="alert">
          <IconAlert size={18} className="mt-0.5 shrink-0" />
          <span>{t('admin.centers.unreachable', { codes: unreachable.join(', '), from: referenceCenter })}</span>
        </div>
      ) : (
        <p className="muted text-sm">{t('admin.centers.allConnected')}</p>
      )}

      <GraphMap centers={centers} edges={connections} selectedId={selected} onSelect={setSelected} />

      <form onSubmit={add} className="card grid gap-3 p-4 sm:grid-cols-2 xl:grid-cols-[1fr_1fr_160px_auto] xl:items-start" noValidate>
        <Field label={t('admin.centers.from')} error={errors.fromCenterId} htmlFor="e-from">
          <select id="e-from" className="input" value={from} onChange={(e) => setFrom(e.target.value)}>
            <option value="">{t('admin.applications.choose')}</option>
            {active.map((c) => <option key={c.id} value={c.id}>{c.code}</option>)}
          </select>
        </Field>
        <Field label={t('admin.centers.to')} error={errors.toCenterId} htmlFor="e-to">
          <select id="e-to" className="input" value={to} onChange={(e) => setTo(e.target.value)}>
            <option value="">{t('admin.applications.choose')}</option>
            {active.map((c) => <option key={c.id} value={c.id}>{c.code}</option>)}
          </select>
        </Field>
        <Field label={t('admin.centers.minutes')} error={errors.minutes} htmlFor="e-min">
          <input id="e-min" className={`input ${errors.minutes ? 'input-error' : ''}`} dir="ltr" inputMode="numeric" value={minutes} onChange={(e) => setMinutes(e.target.value)} />
        </Field>
        <div className="sm:self-end">
          <button type="submit" className="btn-primary w-full" disabled={busy}>{busy ? <Spinner className="h-4 w-4" /> : <IconPlus size={16} />} {t('admin.centers.addRoad')}</button>
        </div>
      </form>

      <DataTable columns={columns} rows={connections} onRowClick={(e) => setSelected(e.id)} />

      {editing && (
        <Modal title={t('admin.centers.editRoad', { road: `${code(editing.edge.fromCenterId)} ↔ ${code(editing.edge.toCenterId)}` })} onClose={() => setEditing(null)}
          footer={<><button type="button" className="btn-secondary" onClick={() => setEditing(null)} disabled={busy}>{t('common.back')}</button><button type="submit" form="road-form" className="btn-primary" disabled={busy}>{t('admin.common.save')}</button></>}>
          <form id="road-form" onSubmit={saveMinutes} noValidate>
            <Field label={t('admin.centers.minutes')} error={editing.error} htmlFor="r-min">
              <input id="r-min" className="input" dir="ltr" inputMode="numeric" value={editing.minutes} onChange={(e) => setEditing({ ...editing, minutes: e.target.value, error: '' })} />
            </Field>
          </form>
        </Modal>
      )}
      {deleting && (
        <ConfirmDialog danger busy={busy} title={t('admin.centers.deleteRoadTitle')} text={t('admin.centers.deleteRoadText', { road: `${deleting.fromCode} ↔ ${deleting.toCode}` })}
          confirmLabel={t('admin.common.delete')} onConfirm={remove} onClose={() => setDeleting(null)} />
      )}
    </div>
  );
}

export default function Centers() {
  const { t } = useTranslation();
  const ref = useRefData();
  const list = useAsync(getAdminCenters, []);
  const [tab, setTab] = useState('centers');

  const changed = () => {
    list.reload();
    ref.reload(); // the public map and the nearest-appointment search use the same centers
  };

  return (
    <>
      <PageHeader title={t('admin.centers.title')} subtitle={t('admin.centers.subtitle')} />
      <Tabs value={tab} onChange={setTab} tabs={[{ id: 'centers', label: t('admin.centers.tabCenters') }, { id: 'graph', label: t('admin.centers.tabGraph') }]} />
      {list.loading ? (
        <Skeleton className="h-72" />
      ) : list.error ? (
        <ErrorState error={list.error} onRetry={list.reload} />
      ) : list.data.length === 0 ? (
        <EmptyState icon={IconPin} title={t('admin.centers.emptyTitle')} text={t('admin.centers.emptyText')} />
      ) : tab === 'centers' ? (
        <CentersTab centers={list.data} onChanged={changed} />
      ) : (
        <GraphTab centers={list.data} />
      )}
    </>
  );
}
