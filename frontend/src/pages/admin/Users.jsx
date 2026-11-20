import { useState } from 'react';
import { useTranslation } from 'react-i18next';

import { createAgent, getAdminUsers, setUserActive } from '../../api/endpoints.js';
import { DataTable, useSave } from '../../components/admin/AdminUi.jsx';
import { IconPlus, IconUsers } from '../../components/icons.jsx';
import { EmptyState, ErrorState, Field, Modal, PageHeader, Skeleton, Spinner } from '../../components/ui.jsx';
import { formatDateTime } from '../../lib/format.js';
import { useAsync } from '../../lib/useAsync.js';
import { useAuth } from '../../store/auth.jsx';

const ROLE_BADGE = { Admin: 'badge-danger', Agent: 'badge-info', User: 'badge-neutral' };

function AgentForm({ onClose, onSaved }) {
  const { t } = useTranslation();
  const { busy, run } = useSave();
  const [v, setV] = useState({ fullName: '', email: '', password: '', phone: '' });
  const [errors, setErrors] = useState({});
  const set = (key) => (e) => setV((s) => ({ ...s, [key]: e.target.value }));

  async function submit(e) {
    e.preventDefault();
    const found = {};
    if (v.fullName.trim().length < 2) found.fullName = 'validation.name';
    if (!/^[^\s@]+@[^\s@]+\.[^\s@]+$/.test(v.email.trim())) found.email = 'validation.email';
    if (v.password.length < 8 || !/[A-Za-z]/.test(v.password) || !/\d/.test(v.password)) found.password = 'validation.password';
    setErrors(found);
    if (Object.keys(found).length) return;
    const body = { fullName: v.fullName.trim(), email: v.email.trim(), password: v.password };
    if (v.phone.trim()) body.phone = v.phone.trim();
    const res = await run(() => createAgent(body), 'admin.users.agentCreated');
    if (res.ok) onSaved();
    else setErrors(res.error.fieldErrors || {});
  }

  return (
    <Modal
      title={t('admin.users.newAgent')}
      onClose={onClose}
      footer={
        <>
          <button type="button" className="btn-secondary" onClick={onClose} disabled={busy}>{t('common.back')}</button>
          <button type="submit" form="agent-form" className="btn-primary" disabled={busy}>{busy && <Spinner className="h-4 w-4" />} {t('admin.common.save')}</button>
        </>
      }
    >
      <form id="agent-form" onSubmit={submit} className="space-y-4" noValidate>
        <p className="muted text-sm">{t('admin.users.agentHint')}</p>
        <Field label={t('admin.users.fullName')} error={errors.fullName} htmlFor="u-name" required>
          <input id="u-name" className={`input ${errors.fullName ? 'input-error' : ''}`} value={v.fullName} onChange={set('fullName')} autoComplete="off" />
        </Field>
        <Field label={t('admin.users.email')} error={errors.email} htmlFor="u-email" required>
          <input id="u-email" type="email" className={`input ${errors.email ? 'input-error' : ''}`} dir="ltr" value={v.email} onChange={set('email')} autoComplete="off" />
        </Field>
        <Field label={t('admin.users.password')} hint={t('admin.users.passwordHint')} error={errors.password} htmlFor="u-pass" required>
          <input id="u-pass" type="password" className={`input ${errors.password ? 'input-error' : ''}`} dir="ltr" value={v.password} onChange={set('password')} autoComplete="new-password" />
        </Field>
        <Field label={t('admin.users.phone')} error={errors.phone} htmlFor="u-phone">
          <input id="u-phone" className={`input ${errors.phone ? 'input-error' : ''}`} dir="ltr" value={v.phone} onChange={set('phone')} />
        </Field>
      </form>
    </Modal>
  );
}

export default function Users() {
  const { t, i18n } = useTranslation();
  const { user: me } = useAuth();
  const list = useAsync(getAdminUsers, []);
  const { busy, run } = useSave();
  const [creating, setCreating] = useState(false);
  const [role, setRole] = useState('');

  async function toggle(u) {
    const res = await run(() => setUserActive(u.id, !u.isActive), u.isActive ? 'admin.users.deactivated' : 'admin.users.activated');
    if (res.ok) list.reload();
  }

  const columns = [
    { key: 'name', header: t('admin.users.fullName'), render: (u) => <span className="font-semibold">{u.fullName}</span> },
    { key: 'email', header: t('admin.users.email'), render: (u) => <span dir="ltr">{u.email}</span> },
    { key: 'role', header: t('admin.users.role'), render: (u) => <span className={ROLE_BADGE[u.role] || 'badge-neutral'}>{t(`profile.role.${u.role}`, { defaultValue: u.role })}</span> },
    { key: 'bookings', header: t('admin.users.bookings'), render: (u) => u.bookingCount },
    { key: 'created', header: t('admin.users.created'), render: (u) => formatDateTime(u.createdAt + 'Z', i18n.language) },
    { key: 'active', header: t('admin.common.status'), render: (u) => <span className={u.isActive ? 'badge-success' : 'badge-neutral'}>{u.isActive ? t('admin.common.active') : t('admin.common.inactive')}</span> },
    {
      key: 'actions',
      header: '',
      className: 'text-end',
      render: (u) =>
        u.role === 'Admin' || (me && u.id === me.id) ? null : (
          <button type="button" className="btn-secondary btn-sm" disabled={busy} onClick={() => toggle(u)}>
            {u.isActive ? t('admin.users.deactivate') : t('admin.users.activate')}
          </button>
        ),
    },
  ];

  const rows = list.data ? list.data.filter((u) => !role || u.role === role) : [];
  return (
    <>
      <PageHeader title={t('admin.users.title')} subtitle={t('admin.users.subtitle')}>
        <select className="input !w-auto" value={role} onChange={(e) => setRole(e.target.value)} aria-label={t('admin.users.role')}>
          <option value="">{t('admin.users.allRoles')}</option>
          {['User', 'Agent', 'Admin'].map((r) => <option key={r} value={r}>{t(`profile.role.${r}`)}</option>)}
        </select>
        <button type="button" className="btn-primary btn-sm" onClick={() => setCreating(true)}><IconPlus size={16} /> {t('admin.users.newAgent')}</button>
      </PageHeader>

      {list.loading ? (
        <div className="space-y-2">{[1, 2, 3, 4, 5].map((i) => <Skeleton key={i} className="h-12" />)}</div>
      ) : list.error ? (
        <ErrorState error={list.error} onRetry={list.reload} />
      ) : rows.length === 0 ? (
        <EmptyState icon={IconUsers} title={t('admin.users.emptyTitle')} text={t('admin.users.emptyText')} />
      ) : (
        <DataTable columns={columns} rows={rows} />
      )}
      {creating && <AgentForm onClose={() => setCreating(false)} onSaved={() => { setCreating(false); list.reload(); }} />}
    </>
  );
}
