import assert from 'node:assert/strict';
import { test } from 'node:test';

import { addDaysIso, addMonthsIso, parseIso, todayIso } from '../src/lib/dates.js';
import { formatDate, formatMinutes, formatMoney, formatTime } from '../src/lib/format.js';
import { fitProjection } from '../src/lib/geo.js';
import { decodeJwtPayload, isTokenValid, tokenExpiresAt } from '../src/lib/jwt.js';
import { canCancel, canReschedule, statusTone } from '../src/lib/status.js';
import { isEmail, isPassport, isPassword, isPersonName, isPhone, validateApplicant, validateLogin, validateRegister } from '../src/lib/validation.js';

const b64url = (s) => Buffer.from(s).toString('base64').replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
const makeToken = (payload) => `${b64url('{"alg":"HS256","typ":"JWT"}')}.${b64url(JSON.stringify(payload))}.sig`;

test('dates: parse, add months and days', () => {
  assert.deepEqual(parseIso('2026-02-28'), { y: 2026, m: 2, d: 28 });
  assert.equal(parseIso('2026-02-29'), null);
  assert.ok(parseIso('2028-02-29'));
  assert.equal(parseIso('2026-13-01'), null);
  assert.equal(parseIso('2026-1-1'), null);
  assert.equal(parseIso(''), null);
  assert.equal(addMonthsIso('2026-08-31', 6), '2027-02-28');
  assert.equal(addMonthsIso('2027-08-31', 6), '2028-02-29');
  assert.equal(addMonthsIso('2026-10-31', -12 * 120), '1906-10-31');
  assert.equal(addDaysIso('2026-12-31', 1), '2027-01-01');
  assert.equal(addDaysIso('2026-03-01', -1), '2026-02-28');
  assert.equal(todayIso(new Date(2026, 0, 5)), '2026-01-05');
});

test('jwt: expiry reading', () => {
  const now = 1_800_000_000_000;
  const token = makeToken({ sub: 1, role: 'User', iat: 1, exp: now / 1000 + 3600 });
  assert.equal(tokenExpiresAt(token), now + 3_600_000);
  assert.equal(isTokenValid(token, now), true);
  assert.equal(isTokenValid(token, now + 3_600_000 - 1000), false); // inside the 5 s safety margin
  assert.equal(isTokenValid(token, now + 4_000_000), false);
  assert.equal(isTokenValid('garbage', now), false);
  assert.equal(isTokenValid('', now), false);
  assert.equal(decodeJwtPayload('a.b'), null);
  assert.equal(decodeJwtPayload(makeToken({ role: 'Admin' })).role, 'Admin');
});

test('format: dates, time, money, minutes', () => {
  assert.match(formatDate('2026-11-02', 'en'), /2 Nov 2026/);
  assert.equal(formatDate('bad', 'en'), 'bad');
  assert.equal(formatTime('09:00:00', 'en'), '09:00');
  assert.equal(formatMoney(42, 'USD', 'en'), 'US$42');
  assert.equal(formatMoney(42.5, 'USD', 'en'), 'US$42.50');
  assert.equal(formatMinutes(170, 'en'), '2 h 50 min');
  assert.equal(formatMinutes(120, 'en'), '2 h');
  assert.equal(formatMinutes(25, 'en'), '25 min');
  assert.match(formatMinutes(170, 'ar'), /س/);
});

test('geo: projection stays inside the box and keeps the north up', () => {
  const pts = [{ lat: 30.04, lon: 31.23 }, { lat: 31.2, lon: 29.92 }, { lat: 25.2, lon: 55.27 }];
  const { project } = fitProjection(pts, 600, 360, 40);
  for (const p of pts) {
    const q = project(p);
    assert.ok(q.x >= 39.999 && q.x <= 560.001, `x ${q.x}`);
    assert.ok(q.y >= 39.999 && q.y <= 320.001, `y ${q.y}`);
  }
  assert.ok(project(pts[1]).y < project(pts[0]).y); // Alexandria is north of Cairo
  assert.ok(project(pts[2]).x > project(pts[0]).x); // Dubai is east of Cairo
  const single = fitProjection([{ lat: 30, lon: 31 }], 600, 360).project({ lat: 30, lon: 31 });
  assert.deepEqual(single, { x: 300, y: 180 });
  assert.deepEqual(fitProjection([], 600, 360).project({ lat: 1, lon: 1 }), { x: 300, y: 180 });
});

test('status helpers match the server rules', () => {
  assert.equal(canCancel('PaymentPending'), true);
  assert.equal(canCancel('Approved'), false);
  assert.equal(canCancel('Cancelled'), false);
  assert.equal(canReschedule('Submitted'), false);
  assert.equal(canReschedule('AppointmentConfirmed'), true);
  assert.equal(statusTone('Approved'), 'success');
  assert.equal(statusTone('Rejected'), 'danger');
  assert.equal(statusTone('PaymentPending'), 'warning');
  assert.equal(statusTone('DocumentsUnderReview'), 'info');
});

test('validation: single fields', () => {
  assert.ok(isEmail('user1@visa-demo.example'));
  for (const bad of ['', 'plain', 'a@b', '@x.com', 'a@@x.com', 'a b@x.com', 'a..b@x.com', 'a@x.c']) assert.equal(isEmail(bad), false, bad);
  assert.ok(isPassword('abcdefg1'));
  assert.equal(isPassword('abcdefgh'), false);
  assert.equal(isPassword('12345678'), false);
  assert.ok(isPersonName('محمد وليد'));
  assert.equal(isPersonName('A'), false);
  assert.ok(isPassport('A12345678'));
  assert.equal(isPassport('a12345678'), false);
  assert.ok(isPhone('+20 100 000 0011'));
  assert.equal(isPhone('12ab56'), false);
});

test('validation: login and register forms', () => {
  assert.deepEqual(validateLogin({ email: 'a@b.com', password: 'x' }), {});
  assert.deepEqual(Object.keys(validateLogin({ email: '', password: '' })).sort(), ['email', 'password']);
  const ok = { fullName: 'Mona Ali', email: 'mona@example.com', password: 'Secret123', confirmPassword: 'Secret123', phone: '' };
  assert.deepEqual(validateRegister(ok), {});
  assert.equal(validateRegister({ ...ok, confirmPassword: 'nope' }).confirmPassword, 'validation.passwordMatch');
  assert.equal(validateRegister({ ...ok, password: 'short', confirmPassword: 'short' }).password, 'validation.password');
});

test('validation: applicant rules (6-month passport, travel window, age)', () => {
  const base = {
    fullName: 'Ahmed Hassan', passportNumber: 'a12345678', nationality: 'Egyptian', dateOfBirth: '1990-05-17',
    gender: 'M', passportExpiry: '2032-01-01', phone: '', email: '', travelDate: '',
  };
  const opts = { today: '2026-10-31', appointmentDate: '2026-11-05' };
  assert.deepEqual(validateApplicant(base, opts), {});
  assert.equal(validateApplicant({ ...base, passportExpiry: '2027-03-01' }, opts).passportExpiry, 'validation.passportExpiry'); // < 6 months after 2026-11-05
  assert.deepEqual(validateApplicant({ ...base, passportExpiry: '2027-05-05' }, opts), {});                                  // exactly 6 months
  assert.equal(validateApplicant({ ...base, travelDate: '2026-11-04' }, opts).travelDate, 'validation.travelDate');           // before the appointment
  assert.equal(validateApplicant({ ...base, travelDate: '2027-11-06' }, opts).travelDate, 'validation.travelDate');           // more than a year after
  assert.deepEqual(validateApplicant({ ...base, travelDate: '2027-01-15' }, opts), {});
  assert.equal(validateApplicant({ ...base, dateOfBirth: '2026-10-31' }, opts).dateOfBirth, 'validation.dob');                // not in the past
  assert.equal(validateApplicant({ ...base, dateOfBirth: '1890-01-01' }, opts).dateOfBirth, 'validation.date');
  assert.equal(validateApplicant({ ...base, dateOfBirth: '1900-01-01' }, opts).dateOfBirth, 'validation.dob');                // older than 120
  assert.equal(validateApplicant({ ...base, passportNumber: 'AB1' }, opts).passportNumber, 'validation.passport');
  assert.equal(validateApplicant({ ...base, fullName: '' }, opts).fullName, 'validation.name');
  assert.equal(validateApplicant({ ...base, gender: 'X' }, opts).gender, 'validation.gender');
});
