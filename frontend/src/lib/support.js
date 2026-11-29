// Pure helpers of the human-support chat (kept free of React so they can be tested).

// How often the browser asks for new messages. Nothing is asked once the conversation is closed.
export const POLL = { active: 3000, waiting: 4000, hidden: 12000 };

export function nextPollDelay(conversation, tabHidden = false) {
  if (!conversation || conversation.status === 'Closed') return null;
  if (tabHidden) return POLL.hidden;
  return conversation.status === 'Escalated' ? POLL.waiting : POLL.active;
}

// Adds new messages to the ones already shown: no duplicates, oldest first.
export function mergeMessages(current, incoming) {
  const byId = new Map((current || []).map((m) => [m.id, m]));
  for (const m of incoming || []) byId.set(m.id, m);
  return [...byId.values()].sort((a, b) => a.id - b.id);
}

export const lastMessageId = (messages) => (messages || []).reduce((max, m) => Math.max(max, m.id), 0);

// What the status line above the messages says.
//   { kind: 'waiting', position, agentsOnline } | { kind: 'active', agent } | { kind: 'closed' }
export function bannerFor(conversation, agentsOnline = 0) {
  if (!conversation) return null;
  if (conversation.status === 'Closed') return { kind: 'closed' };
  if (conversation.status === 'HumanActive') return { kind: 'active', agent: conversation.agentName };
  return { kind: 'waiting', position: conversation.queuePosition || 1, agentsOnline };
}

// Who wrote a message, seen from the person looking at it: me | other | bot | system.
export function sideOf(message, viewer) {
  if (message.sender === 'system') return 'system';
  if (message.sender === 'bot') return 'bot';
  const mine = viewer === 'agent' ? 'agent' : 'user';
  return message.sender === mine ? 'me' : 'other';
}

// Text of a system line ("an agent joined"). `viewer` is "user" or "agent"; `t` is the i18next function.
export function systemText(message, t, viewer = 'user') {
  switch (message.event) {
    case 'joined':
      return t('support.events.joined', { agent: message.arg });
    case 'closed':
      if (message.arg === viewer) return t('support.events.closedByYou');
      return message.arg === 'user' ? t('support.events.closedByApplicant') : t('support.events.closedByAgent');
    default:
      return message.event || '';
  }
}

// The applicant can write while waiting and while an agent is active; an agent only after claiming it.
export function canSend(conversation, viewer) {
  if (!conversation || conversation.status === 'Closed') return false;
  return viewer === 'agent' ? conversation.status === 'HumanActive' : true;
}

export const RATINGS = [1, 2, 3, 4, 5];

// "3 min", "1 h 5 min": how long a conversation has been waiting (for the agents' inbox).
export function waitingMinutes(escalatedAt, now = Date.now()) {
  const t = new Date(escalatedAt).getTime();
  if (Number.isNaN(t)) return 0;
  return Math.max(0, Math.floor((now - t) / 60000));
}
