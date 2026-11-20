import assert from 'node:assert/strict';
import { test } from 'node:test';

import { buildSlotRequest, cumulativeUsers, fillDays, groupBenchmarks, lastPoints, parseAuditDetails, parseTimes, shortDate } from '../src/lib/charts.js';

test('fillDays returns one row per day, oldest first, with zeros for days without payments', () => {
  const now = new Date(Date.UTC(2026, 10, 16, 15, 0)); // 16 Nov 2026
  const rows = fillDays([{ date: '2026-11-14', amount: 120.5, payments: 2 }, { date: '2026-11-16', amount: 30, payments: 1 }], 5, now);
  assert.deepEqual(rows.map((r) => r.date), ['2026-11-12', '2026-11-13', '2026-11-14', '2026-11-15', '2026-11-16']);
  assert.deepEqual(rows.map((r) => r.amount), [0, 0, 120.5, 0, 30]);
  assert.equal(rows[2].payments, 2);
});

test('fillDays crosses month and year borders and ignores rows outside the window', () => {
  const now = new Date(Date.UTC(2027, 0, 2));
  const rows = fillDays([{ date: '2026-12-30', amount: 5, payments: 1 }, { date: '2020-01-01', amount: 999, payments: 9 }], 4, now);
  assert.deepEqual(rows.map((r) => r.date), ['2026-12-30', '2026-12-31', '2027-01-01', '2027-01-02']);
  assert.equal(rows[0].amount, 5);
  assert.equal(rows.reduce((s, r) => s + r.amount, 0), 5);
  assert.equal(fillDays([], 3, now).length, 3);
  assert.equal(fillDays(null, 2, now).every((r) => r.amount === 0), true);
});

test('shortDate and cumulativeUsers', () => {
  assert.equal(shortDate('2026-11-05'), '11-05');
  assert.equal(shortDate(undefined), '');
  assert.deepEqual(cumulativeUsers([{ week: 'a', users: 3 }, { week: 'b', users: 2 }, { week: 'c', users: 0 }]).map((r) => r.total), [3, 5, 5]);
  assert.deepEqual(cumulativeUsers(null), []);
});

const report = {
  algorithms: [
    { name: 'mergeSort', category: 'sorting', complexity: 'O(n log n)', unit: 'ms', reference: false, points: [{ n: 1000, ms: 0.2 }, { n: 10000, ms: 2.5 }] },
    { name: 'std::sort (reference only)', category: 'sorting', complexity: 'O(n log n)', unit: 'ms', reference: true, points: [{ n: 1000, ms: 0.1 }, { n: 10000, ms: 1.1 }] },
    { name: 'binarySearch', category: 'searching', complexity: 'O(log n)', unit: 'ms', reference: false, points: [{ n: 1000, ms: 0 }, { n: 10000, ms: 0.01 }] },
    { name: 'dijkstra', category: 'graph', complexity: 'O((V+E) log V)', unit: 'ms', reference: false, points: [{ n: 500, ms: 0.4, edges: 1500 }] },
  ],
};

test('groupBenchmarks makes one chart per category with rows keyed by n', () => {
  const groups = groupBenchmarks(report);
  assert.deepEqual(groups.map((g) => g.category), ['sorting', 'searching', 'graph']);
  const sorting = groups[0];
  assert.equal(sorting.series.length, 2);
  assert.equal(sorting.series[1].reference, true);
  assert.deepEqual(sorting.rows.map((r) => r.n), [1000, 10000]);
  assert.equal(sorting.rows[1][sorting.series[0].key], 2.5);
  assert.equal(sorting.rows[0][sorting.series[1].key], 0.1);
});

test('groupBenchmarks keeps every value above zero so a log axis can draw it', () => {
  const searching = groupBenchmarks(report)[1];
  assert.ok(searching.rows[0].s0 > 0);
  assert.equal(searching.rows[1].s0, 0.01);
  assert.deepEqual(groupBenchmarks(null), []);
  assert.deepEqual(groupBenchmarks({}), []);
});

test('lastPoints returns the largest measured input of each algorithm', () => {
  const last = lastPoints(report);
  assert.equal(last.length, 4);
  assert.deepEqual([last[0].n, last[0].ms], [10000, 2.5]);
  assert.equal(last[3].n, 500);
});

test('audit details: changes, plain values, broken and empty text', () => {
  assert.deepEqual(parseAuditDetails('{"fee":{"from":60,"to":75.5},"code":"SA"}'), [{ key: 'fee', from: 60, to: 75.5 }, { key: 'code', value: 'SA' }]);
  assert.deepEqual(parseAuditDetails('{"visaTypeIds":[1,2]}'), [{ key: 'visaTypeIds', value: '[1,2]' }]);
  assert.deepEqual(parseAuditDetails('{"fee":{"from":6'), [{ key: '', value: '{"fee":{"from":6' }]); // cut at the size limit
  assert.deepEqual(parseAuditDetails(''), []);
  assert.deepEqual(parseAuditDetails(null), []);
  assert.deepEqual(parseAuditDetails('42'), [{ key: '', value: '42' }]);
});

test('parseTimes accepts HH:MM separated by commas, spaces or Arabic commas', () => {
  assert.deepEqual(parseTimes('09:00, 11:30'), ['09:00', '11:30']);
  assert.deepEqual(parseTimes('9:00 ، 14:05'), ['09:00', '14:05']);
  assert.equal(parseTimes(''), null);
  assert.equal(parseTimes('25:00'), null);
  assert.equal(parseTimes('09:60'), null);
  assert.equal(parseTimes('9am'), null);
  assert.equal(parseTimes('1:00,2:00,3:00,4:00,5:00,6:00,7:00,8:00,9:00'), null); // more than 8
});

test('buildSlotRequest validates the bulk slots form', () => {
  const ok = { centerId: '3', visaTypeId: '1', from: '2027-03-01', to: '2027-03-07', times: '09:00, 11:30', capacity: '4', skipWeekdays: [6, 5] };
  const res = buildSlotRequest(ok);
  assert.deepEqual(res.body, { centerId: 3, visaTypeId: 1, from: '2027-03-01', to: '2027-03-07', times: ['09:00', '11:30'], capacity: 4, skipWeekdays: [5, 6] });
  assert.equal(buildSlotRequest({ ...ok, to: '2027-02-01' }).errors.to, 'admin.slots.errRange');
  assert.equal(buildSlotRequest({ ...ok, capacity: '0' }).errors.capacity, 'admin.slots.errCapacity');
  assert.equal(buildSlotRequest({ ...ok, capacity: '2.5' }).errors.capacity, 'admin.slots.errCapacity');
  assert.equal(buildSlotRequest({ ...ok, times: 'noon' }).errors.times, 'admin.slots.errTimes');
  assert.equal(buildSlotRequest({ ...ok, centerId: '' }).errors.centerId, 'admin.slots.errCenter');
  assert.equal(buildSlotRequest({ ...ok, from: '1/3/2027' }).errors.from, 'admin.slots.errDate');
  assert.equal(Object.keys(buildSlotRequest({}).errors).length, 6);
  assert.deepEqual(buildSlotRequest({ ...ok, skipWeekdays: undefined }).body.skipWeekdays, []);
});
