import { useState } from 'react';
import { useTranslation } from 'react-i18next';
import { useNavigate } from 'react-router-dom';

import { getNotifications, markAllNotificationsRead, markNotificationRead } from '../api/endpoints.js';
import { IconBell, IconCheck } from '../components/icons.jsx';
import { EmptyState, ErrorState, PageHeader, Skeleton } from '../components/ui.jsx';
import { errorMessage } from '../lib/errors.js';
import { formatDateTime } from '../lib/format.js';
import { OPEN_CHAT_EVENT } from '../components/ChatWidget.jsx';
import { describeNotification, isSupportNotification, notificationLink } from '../lib/notifications.js';
import { useAsync } from '../lib/useAsync.js';
import { useNotifications } from '../store/notifications.jsx';
import { useToast } from '../store/toast.jsx';

const DOT = {
  success: 'bg-emerald-500',
  danger: 'bg-red-500',
  warning: 'bg-amber-500',
  info: 'bg-brand-500',
  neutral: 'bg-slate-400',
};

export default function Notifications() {
  const { t, i18n } = useTranslation();
  const navigate = useNavigate();
  const toast = useToast();
  const { setUnread, refresh } = useNotifications();
  const [unreadOnly, setUnreadOnly] = useState(false);
  const list = useAsync(() => getNotifications({ limit: 100, unread: unreadOnly }), [unreadOnly]);

  async function open(item) {
    const link = notificationLink(item);
    if (!item.isRead) {
      try {
        const res = await markNotificationRead(item.id);
        setUnread(res.unread);
      } catch (err) {
        toast.error(errorMessage(t, err));
      }
    }
    if (isSupportNotification(item)) window.dispatchEvent(new Event(OPEN_CHAT_EVENT));
    else if (link) navigate(link);
    else list.reload();
  }

  async function readAll() {
    try {
      await markAllNotificationsRead();
      setUnread(0);
      list.reload();
    } catch (err) {
      toast.error(errorMessage(t, err));
      refresh();
    }
  }

  const unread = list.data ? list.data.unread : 0;
  return (
    <div className="container-page max-w-3xl py-10">
      <PageHeader title={t('notifications.title')} subtitle={t('notifications.subtitle')}>
        <label className="flex cursor-pointer items-center gap-2 text-sm">
          <input type="checkbox" className="h-4 w-4 rounded border-slate-300 text-brand-600" checked={unreadOnly} onChange={(e) => setUnreadOnly(e.target.checked)} />
          {t('notifications.unreadOnly')}
        </label>
        <button type="button" className="btn-secondary btn-sm" onClick={readAll} disabled={unread === 0}>
          <IconCheck size={16} /> {t('notifications.markAll')}
        </button>
      </PageHeader>

      {list.loading ? (
        <div className="space-y-3">{[1, 2, 3, 4].map((i) => <Skeleton key={i} className="h-20" />)}</div>
      ) : list.error ? (
        <ErrorState error={list.error} onRetry={list.reload} />
      ) : list.data.items.length === 0 ? (
        <EmptyState icon={IconBell} title={t('notifications.emptyTitle')} text={t('notifications.emptyText')} />
      ) : (
        <ul className="space-y-3">
          {list.data.items.map((item) => {
            const d = describeNotification(item, t, i18n.language);
            return (
              <li key={item.id}>
                <button type="button" onClick={() => open(item)}
                  className={`card card-hover flex w-full items-start gap-4 p-4 text-start ${item.isRead ? '' : 'border-brand-300 bg-brand-50/60 dark:border-brand-800 dark:bg-brand-950/30'}`}>
                  <span className={`mt-1.5 h-3 w-3 shrink-0 rounded-full ${DOT[d.tone] || DOT.info}`} />
                  <span className="min-w-0 flex-1">
                    <span className="flex flex-wrap items-baseline justify-between gap-x-3">
                      <span className={`font-semibold ${item.isRead ? '' : 'text-slate-900 dark:text-white'}`}>{d.title}</span>
                      <time className="muted text-xs" dateTime={item.createdAt}>{formatDateTime(item.createdAt, i18n.language)}</time>
                    </span>
                    <span className="muted mt-1 block text-sm">{d.body}</span>
                  </span>
                  {!item.isRead && <span className="badge-info shrink-0">{t('notifications.new')}</span>}
                </button>
              </li>
            );
          })}
        </ul>
      )}
    </div>
  );
}
