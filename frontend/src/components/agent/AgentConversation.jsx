import { useEffect, useRef, useState } from 'react';
import { useTranslation } from 'react-i18next';

import { claimSupport, closeSupport, getSupportMessages, postSupportMessage, saveSupportNotes } from '../../api/endpoints.js';
import { MAX_INPUT, limitInput } from '../../lib/chat.js';
import { errorMessage } from '../../lib/errors.js';
import { formatDateTime } from '../../lib/format.js';
import { canSend, lastMessageId, mergeMessages, nextPollDelay } from '../../lib/support.js';
import { useAuth } from '../../store/auth.jsx';
import { useToast } from '../../store/toast.jsx';
import { IconCheck, IconSend } from '../icons.jsx';
import SupportMessages from '../support/SupportMessages.jsx';
import { ConfirmDialog, ErrorState, Skeleton, Spinner } from '../ui.jsx';

// One conversation in the agents' inbox: read, claim, answer, write internal notes, close.
export default function AgentConversation({ id, onChanged, onBack }) {
  const { t, i18n } = useTranslation();
  const { user } = useAuth();
  const toast = useToast();
  const [phase, setPhase] = useState('loading');
  const [error, setError] = useState(null);
  const [conversation, setConversation] = useState(null);
  const [messages, setMessages] = useState([]);
  const [input, setInput] = useState('');
  const [notes, setNotes] = useState('');
  const [notesSaved, setNotesSaved] = useState('');
  const [busy, setBusy] = useState(false);
  const [closing, setClosing] = useState(false);
  const endRef = useRef(null);
  const alive = useRef(true);
  const latest = useRef({ conversation: null, messages: [] });

  useEffect(() => {
    latest.current = { conversation, messages };
  });

  useEffect(() => {
    alive.current = true;
    return () => {
      alive.current = false;
    };
  }, []);

  useEffect(() => {
    let cancelled = false;
    getSupportMessages(id, 0)
      .then((res) => {
        if (cancelled) return;
        setConversation(res.conversation);
        setMessages(res.messages);
        setNotes(res.conversation.notes || '');
        setNotesSaved(res.conversation.notes || '');
        setPhase('ready');
      })
      .catch((err) => {
        if (cancelled) return;
        setError(err);
        setPhase('failed');
      });
    return () => {
      cancelled = true;
    };
  }, [id]);

  const status = conversation ? conversation.status : null;
  useEffect(() => {
    if (phase !== 'ready' || status === 'Closed') return undefined;
    let stopped = false;
    let timer = null;
    const loop = () => {
      const delay = nextPollDelay(latest.current.conversation, document.hidden);
      if (delay === null || stopped) return;
      timer = setTimeout(async () => {
        try {
          const res = await getSupportMessages(id, lastMessageId(latest.current.messages));
          if (!stopped && alive.current) {
            setConversation(res.conversation);
            setMessages((cur) => mergeMessages(cur, res.messages));
          }
        } catch {
          /* try again on the next round */
        }
        loop();
      }, delay);
    };
    loop();
    return () => {
      stopped = true;
      clearTimeout(timer);
    };
  }, [phase, id, status]);

  useEffect(() => {
    if (endRef.current && endRef.current.scrollIntoView) endRef.current.scrollIntoView({ block: 'end' });
  }, [messages]);

  async function refresh() {
    const res = await getSupportMessages(id, lastMessageId(latest.current.messages));
    if (!alive.current) return;
    setConversation(res.conversation);
    setMessages((cur) => mergeMessages(cur, res.messages));
  }

  async function run(fn) {
    setBusy(true);
    try {
      await fn();
      return true;
    } catch (err) {
      toast.error(errorMessage(t, err));
      return false;
    } finally {
      if (alive.current) setBusy(false);
    }
  }

  async function claim() {
    if (await run(() => claimSupport(id))) {
      await refresh();
      onChanged('mine');
    }
  }

  async function send(e) {
    e.preventDefault();
    const text = limitInput(input).trim();
    if (!text || busy) return;
    if (await run(() => postSupportMessage(id, text))) {
      setInput('');
      await refresh();
      onChanged();
    }
  }

  async function saveNotes() {
    if (await run(() => saveSupportNotes(id, notes))) {
      setNotesSaved(notes);
      toast.success(t('agent.notesSaved'));
    }
  }

  async function close() {
    const ok = await run(() => closeSupport(id, 0, ''));
    setClosing(false);
    if (ok) {
      await refresh();
      onChanged('closed');
    }
  }

  if (phase === 'loading') return <Skeleton className="h-96" />;
  if (phase === 'failed') return <ErrorState error={error} onRetry={() => setPhase('loading')} />;

  const c = conversation;
  const mine = c.status === 'HumanActive' && user && c.agentId === user.id;
  const writable = mine && canSend(c, 'agent');
  return (
    <div className="grid gap-4 xl:grid-cols-[minmax(0,1fr)_260px]">
      <section className="card flex h-[34rem] flex-col overflow-hidden">
        <header className="flex items-center justify-between gap-3 border-b border-slate-200 px-4 py-3 dark:border-slate-800">
          <div className="min-w-0">
            <p className="truncate font-bold">{c.userName}</p>
            <p className="muted truncate text-xs">{c.subject}</p>
          </div>
          <div className="flex shrink-0 items-center gap-2">
            <button type="button" className="btn-ghost btn-sm lg:hidden" onClick={onBack}>{t('agent.back')}</button>
            {c.status === 'Escalated' && <button type="button" className="btn-primary btn-sm" disabled={busy} onClick={claim}>{busy ? <Spinner className="h-4 w-4" /> : <IconCheck size={14} />} {t('agent.claim')}</button>}
            {c.status !== 'Closed' && (mine || (user && user.role === 'Admin')) && <button type="button" className="btn-secondary btn-sm" onClick={() => setClosing(true)}>{t('agent.close')}</button>}
          </div>
        </header>

        <div className="flex-1 overflow-y-auto p-4" role="log" aria-live="polite">
          <SupportMessages messages={messages} viewer="agent" t={t} />
          <div ref={endRef} />
        </div>

        <footer className="border-t border-slate-200 p-3 dark:border-slate-800">
          {c.status === 'Closed' ? (
            <p className="muted text-center text-sm">{t('agent.closedInfo')}</p>
          ) : writable ? (
            <form onSubmit={send} className="flex items-end gap-2">
              <textarea
                rows={2}
                dir="auto"
                className="input max-h-32 min-h-[2.5rem] flex-1 resize-none py-2"
                placeholder={t('agent.replyPlaceholder')}
                aria-label={t('agent.replyPlaceholder')}
                value={input}
                maxLength={MAX_INPUT * 2}
                onChange={(e) => setInput(e.target.value)}
                onKeyDown={(e) => {
                  if (e.key === 'Enter' && !e.shiftKey && !e.nativeEvent.isComposing) {
                    e.preventDefault();
                    send(e);
                  }
                }}
              />
              <button type="submit" className="btn-primary h-10 w-10 shrink-0 !p-0" disabled={busy || input.trim() === ''} aria-label={t('chat.send')}><IconSend size={16} className="rtl:-scale-x-100" /></button>
            </form>
          ) : c.status === 'Escalated' ? (
            <p className="muted text-center text-sm">{t('agent.claimFirst')}</p>
          ) : (
            <p className="muted text-center text-sm">{t('agent.assignedTo', { agent: c.agentName })}</p>
          )}
        </footer>
      </section>

      <aside className="space-y-4">
        <div className="card p-4 text-sm">
          <h3 className="mb-2 text-base font-bold">{t('agent.details')}</h3>
          <dl className="space-y-1.5">
            <div><dt className="muted text-xs">{t('agent.applicant')}</dt><dd className="font-semibold">{c.userName}</dd></div>
            <div><dt className="muted text-xs">{t('agent.started')}</dt><dd>{formatDateTime(c.createdAt, i18n.language)}</dd></div>
            <div><dt className="muted text-xs">{t('agent.language')}</dt><dd>{c.language === 'ar' ? 'العربية' : 'English'}</dd></div>
            {c.bookingReference && <div><dt className="muted text-xs">{t('agent.booking')}</dt><dd className="font-mono" dir="ltr">{c.bookingReference}</dd></div>}
            {c.rating > 0 && <div><dt className="muted text-xs">{t('agent.rating')}</dt><dd className="text-amber-600">{'★'.repeat(c.rating)}{'☆'.repeat(5 - c.rating)}</dd></div>}
          </dl>
        </div>
        <div className="card p-4">
          <h3 className="mb-1 text-base font-bold">{t('agent.notes')}</h3>
          <p className="muted mb-2 text-xs">{t('agent.notesHint')}</p>
          <textarea className="input min-h-[96px] text-sm" dir="auto" maxLength={1000} value={notes} onChange={(e) => setNotes(e.target.value)} />
          <button type="button" className="btn-secondary btn-sm mt-2 w-full" disabled={busy || notes === notesSaved} onClick={saveNotes}>{t('agent.saveNotes')}</button>
        </div>
      </aside>

      {closing && <ConfirmDialog busy={busy} title={t('agent.closeTitle')} text={t('agent.closeText')} confirmLabel={t('agent.close')} onConfirm={close} onClose={() => setClosing(false)} />}
    </div>
  );
}
