// Pure helpers of the chat widget (kept free of React so they can be tested).
export const STORAGE_KEY = 'skylink_chat';
export const MAX_STORED = 20; // messages kept in the browser
export const MAX_SENT = 8;    // earlier messages sent with a question
export const MAX_INPUT = 500; // characters in one message
const SOURCES = new Set(['groq', 'ollama', 'faq', 'tracking', 'handoff']);

export const SUGGESTIONS = {
  en: ['How do I book an appointment?', 'How much is a tourist visa for Turkey?', 'How do I pay?', 'Where is the nearest center?'],
  ar: ['ازاي أحجز موعد؟', 'كام رسوم تأشيرة السياحة لتركيا؟', 'ازاي أدفع؟', 'فين أقرب مركز؟'],
};
export const suggestionsFor = (lang) => SUGGESTIONS[lang === 'ar' ? 'ar' : 'en'];

// Cuts by characters (not UTF-16 units), so Arabic and emoji are never split.
export function limitInput(text, max = MAX_INPUT) {
  const chars = Array.from(String(text ?? ''));
  return chars.length > max ? chars.slice(0, max).join('') : chars.join('');
}

// What is sent to the server: the last few real turns, nothing else (no ids, no sources).
export function toRequestMessages(messages, max = MAX_SENT) {
  return (messages || [])
    .filter((m) => m && (m.role === 'user' || m.role === 'assistant') && typeof m.content === 'string' && m.content.trim() !== '')
    .slice(-max)
    .map((m) => ({ role: m.role, content: m.content }));
}

// The label key for the "answered by" line, or null for an unknown source.
export const sourceKey = (source) => (SOURCES.has(source) ? `chat.source.${source}` : null);

// Reads the saved conversation; anything that does not look right is dropped (old versions, tampering).
export function loadChat(storage) {
  try {
    const raw = storage.getItem(STORAGE_KEY);
    if (!raw) return [];
    const data = JSON.parse(raw);
    if (!Array.isArray(data)) return [];
    const out = [];
    for (const m of data) {
      if (!m || (m.role !== 'user' && m.role !== 'assistant') || typeof m.content !== 'string' || m.content.length > 4000) continue;
      out.push({
        id: String(m.id ?? out.length),
        role: m.role,
        content: m.content,
        source: SOURCES.has(m.source) ? m.source : undefined,
        redacted: Number.isInteger(m.redacted) && m.redacted > 0 ? m.redacted : 0,
        suggestHuman: m.suggestHuman === true,
      });
    }
    return out.slice(-MAX_STORED);
  } catch {
    return [];
  }
}

export function saveChat(storage, messages) {
  try {
    storage.setItem(STORAGE_KEY, JSON.stringify((messages || []).slice(-MAX_STORED)));
  } catch {
    /* private mode or full storage: the chat still works, it is just not remembered */
  }
}

export function clearChat(storage) {
  try {
    storage.removeItem(STORAGE_KEY);
  } catch {
    /* ignore */
  }
}
