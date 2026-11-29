import assert from 'node:assert/strict';
import { test } from 'node:test';

import { POLL, RATINGS, bannerFor, canSend, lastMessageId, mergeMessages, nextPollDelay, sideOf, systemText, waitingMinutes } from '../src/lib/support.js';

const t = (key, opts) => (opts ? `${key} ${JSON.stringify(opts)}` : key);

test('polling speed depends on the state and stops when the conversation is closed', () => {
  assert.equal(nextPollDelay({ status: 'Escalated' }), POLL.waiting);
  assert.equal(nextPollDelay({ status: 'HumanActive' }), POLL.active);
  assert.equal(nextPollDelay({ status: 'HumanActive' }, true), POLL.hidden); // slower when the tab is in the background
  assert.equal(nextPollDelay({ status: 'Closed' }), null);
  assert.equal(nextPollDelay(null), null);
  assert.ok(POLL.active < POLL.waiting && POLL.waiting < POLL.hidden);
});

test('mergeMessages removes duplicates and keeps the order', () => {
  const a = [{ id: 1, text: 'one' }, { id: 3, text: 'three' }];
  const merged = mergeMessages(a, [{ id: 2, text: 'two' }, { id: 3, text: 'three again' }, { id: 4, text: 'four' }]);
  assert.deepEqual(merged.map((m) => m.id), [1, 2, 3, 4]);
  assert.equal(merged[2].text, 'three again'); // the newer copy wins
  assert.deepEqual(mergeMessages(undefined, undefined), []);
  assert.equal(a.length, 2); // the input is not changed
  assert.equal(lastMessageId(merged), 4);
  assert.equal(lastMessageId([]), 0);
});

test('the status banner', () => {
  assert.deepEqual(bannerFor({ status: 'Escalated', queuePosition: 3 }, 2), { kind: 'waiting', position: 3, agentsOnline: 2 });
  assert.deepEqual(bannerFor({ status: 'Escalated' }, 0), { kind: 'waiting', position: 1, agentsOnline: 0 });
  assert.deepEqual(bannerFor({ status: 'HumanActive', agentName: 'Mona' }), { kind: 'active', agent: 'Mona' });
  assert.deepEqual(bannerFor({ status: 'Closed' }), { kind: 'closed' });
  assert.equal(bannerFor(null), null);
});

test('who wrote a message, from the point of view of the viewer', () => {
  assert.equal(sideOf({ sender: 'user' }, 'user'), 'me');
  assert.equal(sideOf({ sender: 'agent' }, 'user'), 'other');
  assert.equal(sideOf({ sender: 'agent' }, 'agent'), 'me');
  assert.equal(sideOf({ sender: 'user' }, 'agent'), 'other');
  assert.equal(sideOf({ sender: 'bot' }, 'agent'), 'bot');
  assert.equal(sideOf({ sender: 'system' }, 'user'), 'system');
});

test('system lines depend on who is looking', () => {
  assert.match(systemText({ event: 'joined', arg: 'Mona' }, t, 'user'), /support\.events\.joined.*Mona/);
  assert.equal(systemText({ event: 'closed', arg: 'user' }, t, 'user'), 'support.events.closedByYou');
  assert.equal(systemText({ event: 'closed', arg: 'user' }, t, 'agent'), 'support.events.closedByApplicant');
  assert.equal(systemText({ event: 'closed', arg: 'agent' }, t, 'agent'), 'support.events.closedByYou');
  assert.equal(systemText({ event: 'closed', arg: 'agent' }, t, 'user'), 'support.events.closedByAgent');
  assert.equal(systemText({ event: 'something' }, t), 'something');
});

test('who can write', () => {
  assert.equal(canSend({ status: 'Escalated' }, 'user'), true);
  assert.equal(canSend({ status: 'HumanActive' }, 'user'), true);
  assert.equal(canSend({ status: 'Closed' }, 'user'), false);
  assert.equal(canSend({ status: 'Escalated' }, 'agent'), false); // an agent must claim it first
  assert.equal(canSend({ status: 'HumanActive' }, 'agent'), true);
  assert.equal(canSend(null, 'user'), false);
  assert.deepEqual(RATINGS, [1, 2, 3, 4, 5]);
});

test('waiting time in minutes', () => {
  const now = Date.parse('2026-11-19T10:30:00Z');
  assert.equal(waitingMinutes('2026-11-19T10:00:00Z', now), 30);
  assert.equal(waitingMinutes('2026-11-19T10:30:30Z', now), 0);
  assert.equal(waitingMinutes('not a date', now), 0);
});
