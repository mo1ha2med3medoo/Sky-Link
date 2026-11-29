import { useEffect, useRef, useState } from 'react';
import { useTranslation } from 'react-i18next';
import { Link, useLocation } from 'react-router-dom';

import { getCurrentSupport, sendChat } from '../api/endpoints.js';
import { MAX_INPUT, clearChat, limitInput, loadChat, saveChat, sourceKey, suggestionsFor, toRequestMessages } from '../lib/chat.js';
import { errorMessage } from '../lib/errors.js';
import { useAuth } from '../store/auth.jsx';
import { IconChat, IconHeadset, IconSend, IconShield, IconTrash, IconX } from './icons.jsx';
import SupportPanel from './support/SupportPanel.jsx';
import { Spinner } from './ui.jsx';

let counter = 0;
const nextId = () => `${Date.now()}-${++counter}`;

export const OPEN_CHAT_EVENT = 'skylink:open-chat'; // fired by a support notification: opens the chat with the agent

function Bubble({ message, t, onHuman, showHuman }) {
  const mine = message.role === 'user';
  const label = !mine && sourceKey(message.source);
  return (
    <div className={`flex flex-col gap-1 ${mine ? 'items-end' : 'items-start'}`}>
      <p
        dir="auto"
        className={`max-w-[85%] whitespace-pre-wrap break-words rounded-2xl px-3.5 py-2.5 text-sm leading-relaxed ${
          mine ? 'rounded-ee-md bg-brand-600 text-white' : 'rounded-es-md bg-slate-100 text-slate-800 dark:bg-slate-800 dark:text-slate-100'
        }`}
      >
        {message.content}
      </p>
      {label && <span className="muted px-1 text-[11px]">{t(label)}</span>}
      {!mine && message.redacted > 0 && (
        <span className="flex max-w-[85%] items-start gap-1 px-1 text-[11px] text-amber-700 dark:text-amber-300">
          <IconShield size={12} className="mt-0.5 shrink-0" /> {t('chat.redacted', { count: message.redacted })}
        </span>
      )}
      {showHuman && (
        <button type="button" onClick={onHuman} className="btn-secondary btn-sm mt-1">
          <IconHeadset size={14} /> {t('support.talk')}
        </button>
      )}
    </div>
  );
}

// The floating help assistant (bottom corner of every page except the admin panel and the agents' inbox).
// It answers with AI; "Talk to a human" switches the same window to a live conversation with a support agent.
export default function ChatWidget() {
  const { t, i18n } = useTranslation();
  const { pathname } = useLocation();
  const { user } = useAuth();
  const [open, setOpen] = useState(false);
  const [mode, setMode] = useState('ai'); // ai | human
  const [messages, setMessages] = useState(() => loadChat(window.sessionStorage));
  const [input, setInput] = useState('');
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState('');
  const [needLogin, setNeedLogin] = useState(false);
  const endRef = useRef(null);
  const inputRef = useRef(null);
  const alive = useRef(true);
  const checkedFor = useRef(null);
  const userId = user ? user.id : null;

  useEffect(() => {
    alive.current = true;
    return () => {
      alive.current = false;
    };
  }, []);

  useEffect(() => {
    saveChat(window.sessionStorage, messages);
  }, [messages]);

  useEffect(() => {
    if (open && mode === 'ai' && endRef.current && endRef.current.scrollIntoView) endRef.current.scrollIntoView({ block: 'end' });
  }, [messages, busy, error, open, mode, needLogin]);

  useEffect(() => {
    if (open && mode === 'ai' && inputRef.current) inputRef.current.focus();
  }, [open, mode]);

  useEffect(() => {
    if (!open) return undefined;
    const onKey = (e) => {
      if (e.key === 'Escape') setOpen(false);
    };
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  }, [open]);

  // A signed-in applicant who already has an open conversation with an agent lands in it.
  useEffect(() => {
    if (!open || !userId || checkedFor.current === userId) return;
    checkedFor.current = userId;
    getCurrentSupport()
      .then((res) => {
        if (alive.current && res.conversation) setMode('human');
      })
      .catch(() => {});
  }, [open, userId]);

  // A support notification (the bell) opens the chat with the agent.
  useEffect(() => {
    const onOpen = () => {
      setOpen(true);
      setMode('human');
    };
    window.addEventListener(OPEN_CHAT_EVENT, onOpen);
    return () => window.removeEventListener(OPEN_CHAT_EVENT, onOpen);
  }, []);

  function startHuman() {
    if (!user) {
      setNeedLogin(true);
      return;
    }
    setNeedLogin(false);
    setMode('human');
  }

  async function send(text) {
    const content = limitInput(text).trim();
    if (!content || busy) return;
    setError('');
    setNeedLogin(false);
    const history = [...messages, { id: nextId(), role: 'user', content }];
    setMessages(history);
    setInput('');
    setBusy(true);
    try {
      const res = await sendChat(toRequestMessages(history), i18n.language);
      if (alive.current) setMessages((cur) => [...cur, { id: nextId(), role: 'assistant', content: res.reply, source: res.source, redacted: res.redacted || 0, suggestHuman: res.suggestHuman === true }]);
    } catch (err) {
      if (alive.current) setError(errorMessage(t, err));
    } finally {
      if (alive.current) setBusy(false);
    }
  }

  function reset() {
    clearChat(window.sessionStorage);
    setMessages([]);
    setError('');
    setNeedLogin(false);
    if (inputRef.current) inputRef.current.focus();
  }

  if (pathname.startsWith('/admin') || pathname.startsWith('/agent') || (user && user.role === 'Agent')) return null;

  const onKeyDown = (e) => {
    if (e.key === 'Enter' && !e.shiftKey && !e.nativeEvent.isComposing) {
      e.preventDefault();
      send(input);
    }
  };
  const human = mode === 'human';
  const lastIndex = messages.length - 1;

  return (
    <div className="print:hidden">
      {open && (
        <section
          id="chat-panel"
          role="dialog"
          aria-label={human ? t('support.title') : t('chat.title')}
          className="fixed bottom-24 end-5 z-40 flex h-[min(34rem,calc(100vh-8rem))] w-[min(24rem,calc(100vw-2.5rem))] flex-col overflow-hidden rounded-2xl border border-slate-200 bg-white shadow-2xl dark:border-slate-700 dark:bg-slate-900"
        >
          <header className="flex items-center justify-between gap-2 bg-gradient-to-r from-brand-700 to-accent-600 px-4 py-3 text-white">
            <div className="min-w-0">
              <h2 className="truncate text-base font-bold text-white">{human ? t('support.title') : t('chat.title')}</h2>
              <p className="truncate text-xs text-brand-100">{human ? t('support.subtitle') : t('chat.subtitle')}</p>
            </div>
            <div className="flex shrink-0 items-center gap-1">
              {!human && (
                <button type="button" onClick={startHuman} className="rounded-lg p-2 hover:bg-white/15" aria-label={t('support.talk')} title={t('support.talk')}>
                  <IconHeadset size={16} />
                </button>
              )}
              {!human && messages.length > 0 && (
                <button type="button" onClick={reset} className="rounded-lg p-2 hover:bg-white/15" aria-label={t('chat.clear')} title={t('chat.clear')}>
                  <IconTrash size={16} />
                </button>
              )}
              <button type="button" onClick={() => setOpen(false)} className="rounded-lg p-2 hover:bg-white/15" aria-label={t('chat.close')} title={t('chat.close')}>
                <IconX size={16} />
              </button>
            </div>
          </header>

          {human ? (
            <SupportPanel transcript={toRequestMessages(messages, 12)} onBack={() => setMode('ai')} />
          ) : (
            <>
              <div className="flex-1 space-y-3 overflow-y-auto p-4" role="log" aria-live="polite">
                {messages.length === 0 && (
                  <div className="space-y-3">
                    <p dir="auto" className="max-w-[85%] rounded-2xl rounded-es-md bg-slate-100 px-3.5 py-2.5 text-sm leading-relaxed text-slate-800 dark:bg-slate-800 dark:text-slate-100">
                      {t('chat.welcome')}
                    </p>
                    <div className="flex flex-wrap gap-2">
                      {suggestionsFor(i18n.language).map((s) => (
                        <button key={s} type="button" onClick={() => send(s)} className="rounded-full border border-brand-200 px-3 py-1.5 text-start text-xs text-brand-700 hover:bg-brand-50 dark:border-brand-800 dark:text-brand-200 dark:hover:bg-brand-950">
                          {s}
                        </button>
                      ))}
                    </div>
                  </div>
                )}
                {messages.map((m, i) => <Bubble key={m.id} message={m} t={t} onHuman={startHuman} showHuman={i === lastIndex && m.role === 'assistant' && m.suggestHuman} />)}
                {busy && (
                  <div className="flex items-center gap-2 text-sm text-slate-500" role="status">
                    <Spinner className="h-4 w-4" /> {t('chat.thinking')}
                  </div>
                )}
                {needLogin && (
                  <div className="rounded-xl border border-amber-200 bg-amber-50 px-3 py-2 text-xs text-amber-900 dark:border-amber-800 dark:bg-amber-950/50 dark:text-amber-100" role="alert">
                    <p>{t('support.loginRequired')}</p>
                    <Link to="/login" state={{ from: { pathname } }} className="btn-primary btn-sm mt-2" onClick={() => setOpen(false)}>{t('nav.login')}</Link>
                  </div>
                )}
                {error && (
                  <p className="rounded-xl border border-red-200 bg-red-50 px-3 py-2 text-xs text-red-800 dark:border-red-900 dark:bg-red-950/50 dark:text-red-100" role="alert">
                    {error}
                  </p>
                )}
                <div ref={endRef} />
              </div>

              <div className="border-t border-slate-200 p-3 dark:border-slate-800">
                <p className="muted mb-2 flex items-start gap-1.5 text-[11px] leading-snug">
                  <IconShield size={12} className="mt-0.5 shrink-0" /> {t('chat.privacy')}
                </p>
                <form
                  onSubmit={(e) => {
                    e.preventDefault();
                    send(input);
                  }}
                  className="flex items-end gap-2"
                >
                  <textarea
                    ref={inputRef}
                    rows={1}
                    dir="auto"
                    className="input max-h-28 min-h-[2.5rem] flex-1 resize-none py-2"
                    placeholder={t('chat.placeholder')}
                    aria-label={t('chat.placeholder')}
                    value={input}
                    maxLength={MAX_INPUT}
                    onChange={(e) => setInput(e.target.value)}
                    onKeyDown={onKeyDown}
                  />
                  <button type="submit" className="btn-primary h-10 w-10 shrink-0 !p-0" disabled={busy || input.trim() === ''} aria-label={t('chat.send')} title={t('chat.send')}>
                    <IconSend size={16} className="rtl:-scale-x-100" />
                  </button>
                </form>
                {input.length > MAX_INPUT - 100 && <p className="muted mt-1 text-end text-[11px]">{input.length}/{MAX_INPUT}</p>}
              </div>
            </>
          )}
        </section>
      )}

      <button
        type="button"
        onClick={() => setOpen(!open)}
        className="fixed bottom-5 end-5 z-40 flex h-14 w-14 items-center justify-center rounded-full bg-brand-600 text-white shadow-lg transition hover:bg-brand-700 focus:outline-none focus-visible:ring-4 focus-visible:ring-brand-300"
        aria-label={open ? t('chat.close') : t('chat.open')}
        aria-expanded={open}
        aria-controls="chat-panel"
      >
        {open ? <IconX size={22} /> : <IconChat size={24} />}
      </button>
    </div>
  );
}
