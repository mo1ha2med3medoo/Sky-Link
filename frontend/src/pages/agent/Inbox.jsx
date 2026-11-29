import { useEffect, useState } from 'react';
import { useTranslation } from 'react-i18next';

import { getSupportInbox, setAgentAvailability } from '../../api/endpoints.js';
import { Tabs } from '../../components/admin/AdminUi.jsx';
import AgentConversation from '../../components/agent/AgentConversation.jsx';
import { IconHeadset } from '../../components/icons.jsx';
import { EmptyState, ErrorState, PageHeader, Skeleton } from '../../components/ui.jsx';
import { errorMessage } from '../../lib/errors.js';
import { waitingMinutes } from '../../lib/support.js';
import { usePolled } from '../../lib/usePolled.js';
import { useToast } from '../../store/toast.jsx';

const POLL_MS = 5000;

export default function Inbox() {
  const { t } = useTranslation();
  const toast = useToast();
  const [scope, setScope] = useState('waiting');
  const [selected, setSelected] = useState(null);
  const [online, setOnline] = useState(null);
  const inbox = usePolled(() => getSupportInbox(scope), [scope], POLL_MS);
  const waitingCount = usePolled(() => getSupportInbox('waiting').then((r) => r.waiting), [], POLL_MS);

  useEffect(() => {
    if (inbox.data) setOnline(inbox.data.online);
  }, [inbox.data]);

  async function toggleOnline() {
    const next = !online;
    try {
      await setAgentAvailability(next);
      setOnline(next);
    } catch (err) {
      toast.error(errorMessage(t, err));
    }
  }

  function changed(nextScope) {
    if (nextScope) setScope(nextScope);
    inbox.reload();
    waitingCount.reload();
  }

  const tabs = [
    { id: 'waiting', label: `${t('agent.tabWaiting')}${waitingCount.data ? ` (${waitingCount.data})` : ''}` },
    { id: 'mine', label: t('agent.tabMine') },
    { id: 'closed', label: t('agent.tabClosed') },
  ];

  return (
    <div className="container-page py-6 lg:py-10">
      <PageHeader title={t('agent.title')} subtitle={t('agent.subtitle')}>
        {online !== null && (
          <button type="button" className="btn-secondary btn-sm" onClick={toggleOnline} aria-pressed={online}>
            <span className={`h-2.5 w-2.5 rounded-full ${online ? 'bg-emerald-500' : 'bg-slate-400'}`} />
            {online ? t('agent.online') : t('agent.offline')}
          </button>
        )}
      </PageHeader>
      {online === false && <p className="mb-4 rounded-xl border border-amber-300 bg-amber-50 px-4 py-2 text-sm text-amber-900 dark:border-amber-800 dark:bg-amber-950/50 dark:text-amber-100">{t('agent.offlineNote')}</p>}

      <Tabs tabs={tabs} value={scope} onChange={(s) => { setScope(s); setSelected(null); }} />

      <div className="grid gap-4 lg:grid-cols-[340px_minmax(0,1fr)]">
        <section className={selected ? 'hidden lg:block' : ''} aria-label={t('agent.list')}>
          {inbox.loading ? (
            <div className="space-y-2">{[1, 2, 3].map((i) => <Skeleton key={i} className="h-20" />)}</div>
          ) : inbox.error ? (
            <ErrorState error={inbox.error} onRetry={inbox.reload} />
          ) : inbox.data.items.length === 0 ? (
            <EmptyState icon={IconHeadset} title={t(`agent.empty.${scope}`)} text={t('agent.emptyText')} />
          ) : (
            <ul className="space-y-2">
              {inbox.data.items.map((c) => (
                <li key={c.id}>
                  <button
                    type="button"
                    onClick={() => setSelected(c.id)}
                    className={`card card-hover w-full p-3 text-start ${selected === c.id ? 'border-brand-500 ring-2 ring-brand-200 dark:ring-brand-800' : ''}`}
                  >
                    <span className="flex items-start justify-between gap-2">
                      <span className="truncate font-semibold">{c.userName}</span>
                      {c.status === 'Escalated' && <span className="badge-warning shrink-0">{t('agent.waitingMinutes', { count: waitingMinutes(c.escalatedAt) })}</span>}
                      {c.status === 'Closed' && c.rating > 0 && <span className="shrink-0 text-xs text-amber-600">{'★'.repeat(c.rating)}</span>}
                    </span>
                    <span dir="auto" className="mt-0.5 block truncate text-sm">{c.subject}</span>
                    <span dir="auto" className="muted mt-0.5 block truncate text-xs">{c.lastMessage}</span>
                    {c.bookingReference && <span className="badge-neutral mt-1.5 font-mono" dir="ltr">{c.bookingReference}</span>}
                  </button>
                </li>
              ))}
            </ul>
          )}
        </section>

        <section className={selected ? '' : 'hidden lg:block'}>
          {selected ? (
            <AgentConversation key={selected} id={selected} onChanged={changed} onBack={() => setSelected(null)} />
          ) : (
            <EmptyState icon={IconHeadset} title={t('agent.pickTitle')} text={t('agent.pickText')} />
          )}
        </section>
      </div>
    </div>
  );
}
