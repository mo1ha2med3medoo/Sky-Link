import { sideOf, systemText } from '../../lib/support.js';

// The messages of a support conversation. `viewer` is "user" (the applicant) or "agent".
export default function SupportMessages({ messages, viewer, t }) {
  return (
    <ul className="space-y-3">
      {messages.map((m) => {
        const side = sideOf(m, viewer);
        if (side === 'system') {
          return (
            <li key={m.id} className="muted text-center text-xs">
              {systemText(m, t, viewer)}
            </li>
          );
        }
        const mine = side === 'me';
        const bot = side === 'bot';
        return (
          <li key={m.id} className={`flex flex-col gap-1 ${mine ? 'items-end' : 'items-start'}`}>
            {!mine && (
              <span className="muted px-1 text-[11px]">
                {bot ? t('support.fromAssistant') : m.sender === 'agent' ? m.agentName || t('support.agent') : t('support.applicant')}
              </span>
            )}
            <p
              dir="auto"
              className={`max-w-[85%] whitespace-pre-wrap break-words rounded-2xl px-3.5 py-2.5 text-sm leading-relaxed ${
                mine
                  ? 'rounded-ee-md bg-brand-600 text-white'
                  : bot
                    ? 'rounded-es-md bg-slate-100 italic text-slate-600 dark:bg-slate-800 dark:text-slate-300'
                    : m.sender === 'agent'
                      ? 'rounded-es-md bg-emerald-100 text-emerald-950 dark:bg-emerald-900/50 dark:text-emerald-50'
                      : 'rounded-es-md bg-slate-100 text-slate-800 dark:bg-slate-800 dark:text-slate-100'
              }`}
            >
              {m.text}
            </p>
          </li>
        );
      })}
    </ul>
  );
}
