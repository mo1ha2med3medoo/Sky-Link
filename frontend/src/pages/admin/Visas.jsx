import { useState } from 'react';
import { useTranslation } from 'react-i18next';

import { createVisa, createVisaDocument, deleteVisa, deleteVisaDocument, getAdminCountries, getAdminVisas, getVisaDocuments, updateVisa, updateVisaDocument } from '../../api/endpoints.js';
import { DataTable, RowActions, useSave } from '../../components/admin/AdminUi.jsx';
import { IconFile, IconPlus } from '../../components/icons.jsx';
import { ConfirmDialog, EmptyState, ErrorState, Field, Modal, PageHeader, Skeleton, Spinner } from '../../components/ui.jsx';
import { formatMoney } from '../../lib/format.js';
import { useAsync } from '../../lib/useAsync.js';
import { useLocalized } from '../../lib/useLocalized.js';
import { useRefData } from '../../store/refdata.jsx';

const NUMBER_FIELDS = ['fee', 'processingDays', 'validityDays', 'maxStayDays'];

function VisaForm({ visa, countries, visaTypes, onClose, onSaved }) {
  const { t } = useTranslation();
  const { name } = useLocalized();
  const { busy, run } = useSave();
  const isNew = !visa.id;
  const [v, setV] = useState({
    countryId: visa.countryId || '',
    visaTypeId: visa.visaTypeId || '',
    fee: visa.fee ?? '',
    currency: visa.currency || 'USD',
    processingDays: visa.processingDays ?? '',
    validityDays: visa.validityDays ?? '',
    maxStayDays: visa.maxStayDays ?? '',
    isActive: visa.isActive ?? true,
  });
  const [errors, setErrors] = useState({});
  const set = (key) => (e) => setV((s) => ({ ...s, [key]: e.target.type === 'checkbox' ? e.target.checked : e.target.value }));

  async function submit(e) {
    e.preventDefault();
    const found = {};
    for (const k of NUMBER_FIELDS) if (v[k] === '' || Number.isNaN(Number(v[k]))) found[k] = 'admin.common.errNumber';
    if (isNew && !v.countryId) found.countryId = 'admin.common.errRequired';
    if (isNew && !v.visaTypeId) found.visaTypeId = 'admin.common.errRequired';
    setErrors(found);
    if (Object.keys(found).length) return;
    const body = {
      fee: Number(v.fee),
      currency: v.currency.trim().toUpperCase(),
      processingDays: Number(v.processingDays),
      validityDays: Number(v.validityDays),
      maxStayDays: Number(v.maxStayDays),
      isActive: v.isActive,
    };
    const res = await run(() => (isNew ? createVisa({ countryId: Number(v.countryId), visaTypeId: Number(v.visaTypeId), ...body }) : updateVisa(visa.id, body)), 'admin.common.saved');
    if (res.ok) onSaved();
    else setErrors(res.error.fieldErrors || {});
  }

  const num = (key, label, hint) => (
    <Field label={label} hint={hint} error={errors[key]} htmlFor={`v-${key}`} required>
      <input id={`v-${key}`} className={`input ${errors[key] ? 'input-error' : ''}`} dir="ltr" inputMode="decimal" value={v[key]} onChange={set(key)} />
    </Field>
  );

  return (
    <Modal
      title={isNew ? t('admin.visas.new') : t('admin.visas.edit')}
      onClose={onClose}
      footer={
        <>
          <button type="button" className="btn-secondary" onClick={onClose} disabled={busy}>{t('common.back')}</button>
          <button type="submit" form="visa-form" className="btn-primary" disabled={busy}>{busy && <Spinner className="h-4 w-4" />} {t('admin.common.save')}</button>
        </>
      }
    >
      <form id="visa-form" onSubmit={submit} className="space-y-4" noValidate>
        {isNew ? (
          <div className="grid gap-4 sm:grid-cols-2">
            <Field label={t('admin.visas.country')} error={errors.countryId} htmlFor="v-country" required>
              <select id="v-country" className="input" value={v.countryId} onChange={set('countryId')}>
                <option value="">{t('admin.applications.choose')}</option>
                {countries.map((c) => <option key={c.id} value={c.id}>{name(c)}</option>)}
              </select>
            </Field>
            <Field label={t('admin.visas.type')} error={errors.visaTypeId} htmlFor="v-type" required>
              <select id="v-type" className="input" value={v.visaTypeId} onChange={set('visaTypeId')}>
                <option value="">{t('admin.applications.choose')}</option>
                {visaTypes.map((x) => <option key={x.id} value={x.id}>{name(x)}</option>)}
              </select>
            </Field>
          </div>
        ) : (
          <p className="font-semibold">{name({ nameEn: visa.typeNameEn, nameAr: visa.typeNameAr })} — {name({ nameEn: visa.countryNameEn, nameAr: visa.countryNameAr })}</p>
        )}
        <div className="grid gap-4 sm:grid-cols-2">
          {num('fee', t('visas.fee'))}
          <Field label={t('admin.visas.currency')} error={errors.currency} htmlFor="v-currency" required>
            <input id="v-currency" className={`input uppercase ${errors.currency ? 'input-error' : ''}`} dir="ltr" maxLength={3} value={v.currency} onChange={set('currency')} />
          </Field>
          {num('processingDays', t('admin.visas.processingDays'))}
          {num('validityDays', t('admin.visas.validityDays'))}
          {num('maxStayDays', t('admin.visas.maxStayDays'))}
        </div>
        <label className="flex cursor-pointer items-center gap-2 text-sm">
          <input type="checkbox" className="h-4 w-4 rounded border-slate-300 text-brand-600" checked={v.isActive} onChange={set('isActive')} />
          {t('admin.visas.activeHint')}
        </label>
      </form>
    </Modal>
  );
}

// The documents an applicant must upload for one visa.
function DocumentsModal({ visa, onClose, onChanged }) {
  const { t } = useTranslation();
  const { pick, name } = useLocalized();
  const { busy, run } = useSave();
  const docs = useAsync(() => getVisaDocuments(visa.id), [visa.id]);
  const [form, setForm] = useState(null); // { id?, nameEn, nameAr, mandatory }
  const [errors, setErrors] = useState({});
  const [deleting, setDeleting] = useState(null);

  async function save(e) {
    e.preventDefault();
    setErrors({});
    const body = { nameEn: form.nameEn, nameAr: form.nameAr, mandatory: form.mandatory };
    const res = await run(() => (form.id ? updateVisaDocument(form.id, body) : createVisaDocument(visa.id, body)), 'admin.common.saved');
    if (res.ok) {
      setForm(null);
      docs.reload();
      onChanged();
    } else setErrors(res.error.fieldErrors || {});
  }

  async function remove() {
    const res = await run(() => deleteVisaDocument(deleting.id), 'admin.common.deleted');
    setDeleting(null);
    if (res.ok) {
      docs.reload();
      onChanged();
    }
  }

  return (
    <Modal title={`${t('admin.visas.documents')} — ${name({ nameEn: visa.typeNameEn, nameAr: visa.typeNameAr })} / ${name({ nameEn: visa.countryNameEn, nameAr: visa.countryNameAr })}`} onClose={onClose}>
      {docs.loading ? (
        <Skeleton className="h-24" />
      ) : docs.error ? (
        <ErrorState error={docs.error} onRetry={docs.reload} />
      ) : (
        <>
          {docs.data.length === 0 && <p className="muted mb-3 text-sm">{t('admin.visas.noDocuments')}</p>}
          <ul className="divide-y divide-slate-100 dark:divide-slate-800">
            {docs.data.map((d) => (
              <li key={d.id} className="flex items-center justify-between gap-3 py-2.5">
                <div className="min-w-0">
                  <p className="truncate text-sm font-semibold">{pick(d.nameEn, d.nameAr)}</p>
                  <span className={d.mandatory ? 'badge-warning' : 'badge-neutral'}>{d.mandatory ? t('admin.visas.mandatory') : t('admin.visas.optional')}</span>
                </div>
                <RowActions onEdit={() => { setErrors({}); setForm({ ...d }); }} onDelete={() => setDeleting(d)} />
              </li>
            ))}
          </ul>
          {form ? (
            <form onSubmit={save} className="mt-4 space-y-3 rounded-xl border border-slate-200 p-4 dark:border-slate-800" noValidate>
              <Field label={t('admin.common.nameEn')} error={errors.nameEn} htmlFor="d-en" required>
                <input id="d-en" className={`input ${errors.nameEn ? 'input-error' : ''}`} dir="ltr" value={form.nameEn} onChange={(e) => setForm({ ...form, nameEn: e.target.value })} />
              </Field>
              <Field label={t('admin.common.nameAr')} error={errors.nameAr} htmlFor="d-ar" required>
                <input id="d-ar" className={`input ${errors.nameAr ? 'input-error' : ''}`} dir="rtl" value={form.nameAr} onChange={(e) => setForm({ ...form, nameAr: e.target.value })} />
              </Field>
              <label className="flex cursor-pointer items-center gap-2 text-sm">
                <input type="checkbox" className="h-4 w-4 rounded border-slate-300 text-brand-600" checked={form.mandatory} onChange={(e) => setForm({ ...form, mandatory: e.target.checked })} />
                {t('admin.visas.mandatory')}
              </label>
              <div className="flex justify-end gap-2">
                <button type="button" className="btn-secondary btn-sm" onClick={() => setForm(null)} disabled={busy}>{t('common.back')}</button>
                <button type="submit" className="btn-primary btn-sm" disabled={busy}>{busy && <Spinner className="h-4 w-4" />} {t('admin.common.save')}</button>
              </div>
            </form>
          ) : (
            <button type="button" className="btn-secondary btn-sm mt-4" onClick={() => { setErrors({}); setForm({ nameEn: '', nameAr: '', mandatory: true }); }}>
              <IconPlus size={16} /> {t('admin.visas.addDocument')}
            </button>
          )}
        </>
      )}
      {deleting && (
        <ConfirmDialog danger busy={busy} title={t('admin.visas.deleteDocTitle')} text={t('admin.visas.deleteDocText', { name: pick(deleting.nameEn, deleting.nameAr) })}
          confirmLabel={t('admin.common.delete')} onConfirm={remove} onClose={() => setDeleting(null)} />
      )}
    </Modal>
  );
}

export default function Visas() {
  const { t, i18n } = useTranslation();
  const { name } = useLocalized();
  const { visaTypes } = useRefData();
  const countries = useAsync(getAdminCountries, []);
  const [countryId, setCountryId] = useState('');
  const [typeId, setTypeId] = useState('');
  const list = useAsync(() => getAdminVisas({ countryId, visaTypeId: typeId }), [countryId, typeId]);
  const { busy, run } = useSave();
  const [editing, setEditing] = useState(null);
  const [docsFor, setDocsFor] = useState(null);
  const [deleting, setDeleting] = useState(null);

  const columns = [
    { key: 'country', header: t('admin.visas.country'), render: (v) => name({ nameEn: v.countryNameEn, nameAr: v.countryNameAr }) },
    { key: 'type', header: t('admin.visas.type'), render: (v) => name({ nameEn: v.typeNameEn, nameAr: v.typeNameAr }) },
    { key: 'fee', header: t('visas.fee'), render: (v) => <span className="font-semibold">{formatMoney(v.fee, v.currency, i18n.language)}</span> },
    { key: 'days', header: t('admin.visas.processingDays'), render: (v) => v.processingDays },
    { key: 'docs', header: t('admin.visas.documents'), render: (v) => <button type="button" className="btn-ghost btn-sm" onClick={(e) => { e.stopPropagation(); setDocsFor(v); }}><IconFile size={14} /> {v.documentCount}</button> },
    { key: 'active', header: t('admin.common.status'), render: (v) => <span className={v.isActive ? 'badge-success' : 'badge-neutral'}>{v.isActive ? t('admin.common.active') : t('admin.common.inactive')}</span> },
    { key: 'actions', header: '', render: (v) => <RowActions onEdit={() => setEditing(v)} onDelete={() => setDeleting(v)} /> },
  ];

  async function confirmDelete() {
    const res = await run(() => deleteVisa(deleting.id), 'admin.common.deleted');
    setDeleting(null);
    if (res.ok) list.reload();
  }

  return (
    <>
      <PageHeader title={t('admin.visas.title')} subtitle={t('admin.visas.subtitle')}>
        <button type="button" className="btn-primary btn-sm" disabled={!countries.data} onClick={() => setEditing({})}><IconPlus size={16} /> {t('admin.visas.new')}</button>
      </PageHeader>

      <div className="card mb-4 grid gap-3 p-4 sm:grid-cols-2">
        <select className="input" value={countryId} onChange={(e) => setCountryId(e.target.value)} aria-label={t('admin.visas.country')}>
          <option value="">{t('admin.visas.allCountries')}</option>
          {(countries.data || []).map((c) => <option key={c.id} value={c.id}>{name(c)}</option>)}
        </select>
        <select className="input" value={typeId} onChange={(e) => setTypeId(e.target.value)} aria-label={t('admin.visas.type')}>
          <option value="">{t('admin.visas.allTypes')}</option>
          {visaTypes.map((x) => <option key={x.id} value={x.id}>{name(x)}</option>)}
        </select>
      </div>

      {list.loading ? (
        <div className="space-y-2">{[1, 2, 3, 4, 5].map((i) => <Skeleton key={i} className="h-12" />)}</div>
      ) : list.error ? (
        <ErrorState error={list.error} onRetry={list.reload} />
      ) : list.data.length === 0 ? (
        <EmptyState icon={IconFile} title={t('admin.visas.emptyTitle')} text={t('admin.visas.emptyText')} />
      ) : (
        <DataTable columns={columns} rows={list.data} onRowClick={setEditing} />
      )}

      {editing && <VisaForm visa={editing} countries={countries.data || []} visaTypes={visaTypes} onClose={() => setEditing(null)} onSaved={() => { setEditing(null); list.reload(); }} />}
      {docsFor && <DocumentsModal visa={docsFor} onClose={() => setDocsFor(null)} onChanged={list.reload} />}
      {deleting && (
        <ConfirmDialog danger busy={busy} title={t('admin.visas.deleteTitle')}
          text={t('admin.visas.deleteText', { name: `${name({ nameEn: deleting.typeNameEn, nameAr: deleting.typeNameAr })} — ${name({ nameEn: deleting.countryNameEn, nameAr: deleting.countryNameAr })}` })}
          confirmLabel={t('admin.common.delete')} onConfirm={confirmDelete} onClose={() => setDeleting(null)} />
      )}
    </>
  );
}
