import { useState } from 'react';
import { useTranslation } from 'react-i18next';

import { createCountry, deleteCountry, getAdminCountries, updateCountry } from '../../api/endpoints.js';
import { DataTable, RowActions, useSave } from '../../components/admin/AdminUi.jsx';
import { IconGlobe, IconPlus } from '../../components/icons.jsx';
import { ConfirmDialog, EmptyState, ErrorState, Field, Modal, PageHeader, Skeleton, Spinner } from '../../components/ui.jsx';
import { useAsync } from '../../lib/useAsync.js';
import { useLocalized } from '../../lib/useLocalized.js';
import { useRefData } from '../../store/refdata.jsx';

const EMPTY = { code: '', nameEn: '', nameAr: '', region: '', isActive: true };

function CountryForm({ country, onClose, onSaved }) {
  const { t } = useTranslation();
  const { busy, run } = useSave();
  const isNew = !country.id;
  const [v, setV] = useState({ ...EMPTY, ...country });
  const [errors, setErrors] = useState({});
  const set = (key) => (e) => setV((s) => ({ ...s, [key]: e.target.type === 'checkbox' ? e.target.checked : e.target.value }));

  async function submit(e) {
    e.preventDefault();
    setErrors({});
    const body = { nameEn: v.nameEn, nameAr: v.nameAr, region: v.region, isActive: v.isActive };
    const res = await run(() => (isNew ? createCountry({ code: v.code, ...body }) : updateCountry(country.id, body)), 'admin.common.saved');
    if (res.ok) onSaved();
    else setErrors(res.error.fieldErrors || {});
  }

  return (
    <Modal
      title={isNew ? t('admin.countries.new') : t('admin.countries.edit')}
      onClose={onClose}
      footer={
        <>
          <button type="button" className="btn-secondary" onClick={onClose} disabled={busy}>{t('common.back')}</button>
          <button type="submit" form="country-form" className="btn-primary" disabled={busy}>{busy && <Spinner className="h-4 w-4" />} {t('admin.common.save')}</button>
        </>
      }
    >
      <form id="country-form" onSubmit={submit} className="space-y-4" noValidate>
        {isNew && (
          <Field label={t('admin.countries.code')} hint={t('admin.countries.codeHint')} error={errors.code} htmlFor="c-code" required>
            <input id="c-code" className={`input uppercase ${errors.code ? 'input-error' : ''}`} dir="ltr" maxLength={2} value={v.code} onChange={set('code')} />
          </Field>
        )}
        <Field label={t('admin.common.nameEn')} error={errors.nameEn} htmlFor="c-en" required>
          <input id="c-en" className={`input ${errors.nameEn ? 'input-error' : ''}`} dir="ltr" value={v.nameEn} onChange={set('nameEn')} />
        </Field>
        <Field label={t('admin.common.nameAr')} error={errors.nameAr} htmlFor="c-ar" required>
          <input id="c-ar" className={`input ${errors.nameAr ? 'input-error' : ''}`} dir="rtl" value={v.nameAr} onChange={set('nameAr')} />
        </Field>
        <Field label={t('admin.countries.region')} error={errors.region} htmlFor="c-region" required>
          <input id="c-region" className={`input ${errors.region ? 'input-error' : ''}`} value={v.region} onChange={set('region')} />
        </Field>
        <label className="flex cursor-pointer items-center gap-2 text-sm">
          <input type="checkbox" className="h-4 w-4 rounded border-slate-300 text-brand-600" checked={v.isActive} onChange={set('isActive')} />
          {t('admin.common.active')}
        </label>
      </form>
    </Modal>
  );
}

export default function Countries() {
  const { t } = useTranslation();
  const { name } = useLocalized();
  const ref = useRefData();
  const list = useAsync(getAdminCountries, []);
  const { busy, run } = useSave();
  const [editing, setEditing] = useState(null);
  const [deleting, setDeleting] = useState(null);

  const refresh = () => {
    list.reload();
    ref.reload(); // the public pages use this list too
  };

  const columns = [
    { key: 'code', header: t('admin.countries.code'), render: (c) => <span className="font-mono font-semibold" dir="ltr">{c.code}</span> },
    { key: 'name', header: t('admin.common.name'), render: (c) => name(c) },
    { key: 'region', header: t('admin.countries.region'), render: (c) => c.region },
    { key: 'visaCount', header: t('admin.countries.visas'), render: (c) => c.visaCount },
    { key: 'active', header: t('admin.common.status'), render: (c) => <span className={c.isActive ? 'badge-success' : 'badge-neutral'}>{c.isActive ? t('admin.common.active') : t('admin.common.inactive')}</span> },
    { key: 'actions', header: '', render: (c) => <RowActions onEdit={() => setEditing(c)} onDelete={() => setDeleting(c)} /> },
  ];

  async function confirmDelete() {
    const res = await run(() => deleteCountry(deleting.id), 'admin.common.deleted');
    setDeleting(null);
    if (res.ok) refresh();
  }

  return (
    <>
      <PageHeader title={t('admin.countries.title')} subtitle={t('admin.countries.subtitle')}>
        <button type="button" className="btn-primary btn-sm" onClick={() => setEditing({})}><IconPlus size={16} /> {t('admin.countries.new')}</button>
      </PageHeader>

      {list.loading ? (
        <div className="space-y-2">{[1, 2, 3, 4].map((i) => <Skeleton key={i} className="h-12" />)}</div>
      ) : list.error ? (
        <ErrorState error={list.error} onRetry={list.reload} />
      ) : list.data.length === 0 ? (
        <EmptyState icon={IconGlobe} title={t('admin.countries.emptyTitle')} text={t('admin.countries.emptyText')} />
      ) : (
        <DataTable columns={columns} rows={list.data} />
      )}

      {editing && <CountryForm country={editing} onClose={() => setEditing(null)} onSaved={() => { setEditing(null); refresh(); }} />}
      {deleting && (
        <ConfirmDialog
          danger
          busy={busy}
          title={t('admin.countries.deleteTitle')}
          text={t('admin.countries.deleteText', { name: name(deleting) })}
          confirmLabel={t('admin.common.delete')}
          onConfirm={confirmDelete}
          onClose={() => setDeleting(null)}
        />
      )}
    </>
  );
}
