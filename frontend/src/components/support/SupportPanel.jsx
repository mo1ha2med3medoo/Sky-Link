import { useEffect, useRef, useState } from 'react';
import { useTranslation } from 'react-i18next';

import { closeSupport, getCurrentSupport, getSupportMessages, getSupportStatus, openSupport, postSupportMessage } from '../../api/endpoints.js';
import { MAX_INPUT, limitInput } from '../../lib/chat.js';
import { errorMessage } from '../../lib/errors.js';
import { RATINGS, bannerFor, canSend, lastMessageId, mergeMessages, nextPollDelay } from '../../lib/support.js';
import { IconSend } from '../icons.jsx';
import { Spinner } from '../ui.jsx';
import SupportMessages from './SupportMessages.jsx';

// The conversation with a support agent, shown inside the chat window.
// `transcript` is the recent chat with the assistant: it is copied in so the agent has the context.
export default function SupportPanel({ transcript, onBack }) {
  const { t, i18n } = useTranslation();
  const [phase, setPhase] = useState('loading'); // loading | ready | failed
  const [conversation, setConversation] = useState(null);
  const [messages, setMessages] = useState([]);
  const [agentsOnline, setAgentsOnline] = useState(0);
  const [input, setInput] = useState('');
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState('');
  const [ending, setEnding] = useState(false);
  const [rating, setRating] = useState(0);
  const [comment, setComment] = useState('');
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

  // Open the applicant's conversation (the server returns the existing one if there is one).
  useEffect(() => {
    let cancelled = false;
    (async () => {
      try {
        let data = await getCurrentSupport();
        if (!data.conversation) data = await openSupport({ transcript, language: i18n.language });
        if (cancelled) return;
        setConversation(data.conversation);
        setMessages(data.messages);
        setPhase('ready');
      } catch (err) {
        if (cancelled) return;
        setError(errorMessage(t, err));
        setPhase('failed');
      }
    })();
    return () => {
      cancelled = true;
    };
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, []);

  // Ask for new messages every few seconds (slower in a background tab, never once closed).
  const id = conversation ? conversation.id : null;
  const status = conversation ? conversation.status : null;
  useEffect(() => {
    if (phase !== 'ready' || !id || status === 'Closed') return undefined;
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
          /* a short network problem: try again on the next round */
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

  // While waiting, show whether any agent is online.
  useEffect(() => {
    if (phase !== 'ready' || status !== 'Escalated') return undefined;
    let stopped = false;
    const load = () => getSupportStatus().then((s) => !stopped && setAgentsOnline(s.agentsOnline)).catch(() => {});
    load();
    const timer = setInterval(load, 15000);
    return () => {
      stopped = true;
      clearInterval(timer);
    };
  }, [phase, status]);

  useEffect(() => {
    if (endRef.current && endRef.current.scrollIntoView) endRef.current.scrollIntoView({ block: 'end' });
  }, [messages, ending, phase]);

  async function refresh() {
    const res = await getSupportMessages(conversation.id, lastMessageId(latest.current.messages));
    if (!alive.current) return;
    setConversation(res.conversation);
    setMessages((cur) => mergeMessages(cur, res.messages));
  }

  async function send(e) {
    e.preventDefault();
    const text = limitInput(input).trim();
    if (!text || busy || !canSend(conversation, 'user')) return;
    setBusy(true);
    setError('');
    try {
      await postSupportMessage(conversation.id, text);
      setInput('');
      await refresh();
    } catch (err) {
      setError(errorMessage(t, err));
    } finally {
      if (alive.current) setBusy(false);
    }
  }

  async function endChat() {
    setBusy(true);
    setError('');
    try {
      await closeSupport(conversation.id, rating, comment.trim());
      setEnding(false);
      await refresh();
    } catch (err) {
      setError(errorMessage(t, err));
    } finally {
      if (alive.current) setBusy(false);
    }
  }

  if (phase === 'loading') {
    return (
      <div className="flex flex-1 items-center justify-center gap-2 text-sm text-slate-500" role="status">
        <Spinner className="h-5 w-5" /> {t('support.loading')}
      </div>
    );
  }
  if (phase === 'failed') {
    return (
      <div className="flex flex-1 flex-col items-center justify-center gap-3 p-6 text-center">
        <p className="text-sm text-red-700 dark:text-red-300" role="alert">{error}</p>
        <button type="button" className="btn-secondary btn-sm" onClick={onBack}>{t('support.backToAssistant')}</button>
      </div>
    );
  }

  const banner = bannerFor(conversation, agentsOnline);
  const closed = banner.kind === 'closed';
  return (
    <>
      <div className={`px-4 py-2 text-xs ${banner.kind === 'active' ? 'bg-emerald-50 text-emerald-900 dark:bg-emerald-950/50 dark:text-emerald-100' : 'bg-amber-50 text-amber-900 dark:bg-amber-950/50 dark:text-amber-100'}`} role="status">
        {banner.kind === 'active' && t('support.active', { agent: banner.agent })}
        {banner.kind === 'closed' && t('support.closed')}
        {banner.kind === 'waiting' && (
          <>
            {t('support.waiting', { position: banner.position })} {banner.agentsOnline === 0 ? t('support.noAgents') : t('support.agentsOnline', { count: banner.agentsOnline })}
          </>
        )}
      </div>

      <div className="flex-1 space-y-3 overflow-y-auto p-4" role="log" aria-live="polite">
        <SupportMessages messages={messages} viewer="user" t={t} />
        {error && <p className="rounded-xl border border-red-200 bg-red-50 px-3 py-2 text-xs text-red-800 dark:border-red-900 dark:bg-red-950/50 dark:text-red-100" role="alert">{error}</p>}
        <div ref={endRef} />
      </div>

      <div className="border-t border-slate-200 p-3 dark:border-slate-800">
        {closed ? (
          <button type="button" className="btn-primary w-full" onClick={onBack}>{t('support.backToAssistant')}</button>
        ) : ending ? (
          <div className="space-y-2">
            <p className="text-sm font-semibold">{t('support.rateTitle')}</p>
            <div className="flex gap-1" role="radiogroup" aria-label={t('support.rateTitle')}>
              {RATINGS.map((n) => (
                <button key={n} type="button" role="radio" aria-checked={rating === n} aria-label={t('support.stars', { count: n })} onClick={() => setRating(n)}
                  className={`h-9 w-9 rounded-lg border text-lg ${rating >= n ? 'border-amber-400 bg-amber-100 text-amber-600' : 'border-slate-300 text-slate-400 dark:border-slate-600'}`}>
                  ★
                </button>
              ))}
            </div>
            <textarea className="input min-h-[60px] text-sm" dir="auto" maxLength={500} placeholder={t('support.commentPlaceholder')} value={comment} onChange={(e) => setComment(e.target.value)} />
            <div className="flex gap-2">
              <button type="button" className="btn-secondary btn-sm flex-1" onClick={() => setEnding(false)} disabled={busy}>{t('support.keepChatting')}</button>
              <button type="button" className="btn-primary btn-sm flex-1" onClick={endChat} disabled={busy}>{busy && <Spinner className="h-4 w-4" />} {t('support.endChat')}</button>
            </div>
          </div>
        ) : (
          <>
            <form onSubmit={send} className="flex items-end gap-2">
              <textarea
                rows={1}
                dir="auto"
                className="input max-h-28 min-h-[2.5rem] flex-1 resize-none py-2"
                placeholder={t('support.placeholder')}
                aria-label={t('support.placeholder')}
                value={input}
                maxLength={MAX_INPUT}
                onChange={(e) => setInput(e.target.value)}
                onKeyDown={(e) => {
                  if (e.key === 'Enter' && !e.shiftKey && !e.nativeEvent.isComposing) {
                    e.preventDefault();
                    send(e);
                  }
                }}
              />
              <button type="submit" className="btn-primary h-10 w-10 shrink-0 !p-0" disabled={busy || input.trim() === ''} aria-label={t('chat.send')} title={t('chat.send')}>
                <IconSend size={16} className="rtl:-scale-x-100" />
              </button>
            </form>
            <div className="mt-2 flex justify-between text-[11px]">
              <button type="button" className="muted underline" onClick={onBack}>{t('support.backToAssistant')}</button>
              <button type="button" className="text-red-700 underline dark:text-red-300" onClick={() => setEnding(true)}>{t('support.endChatLink')}</button>
            </div>
          </>
        )}
      </div>
    </>
  );
}
