import assert from 'node:assert/strict';
import { test } from 'node:test';

import { homeFor, isAdmin, isStaff } from '../src/lib/roles.js';

test('administrators land in the admin panel, everybody else on the home page', () => {
  assert.equal(homeFor({ role: 'Admin' }), '/admin');
  assert.equal(homeFor({ role: 'User' }), '/');
  assert.equal(homeFor({ role: 'Agent' }), '/agent');
  assert.equal(homeFor(null), '/');
  assert.equal(homeFor(undefined), '/');
});

test('isAdmin only accepts the exact role', () => {
  assert.equal(isAdmin({ role: 'Admin' }), true);
  assert.equal(isAdmin({ role: 'admin' }), false);
  assert.equal(isAdmin({ role: 'User' }), false);
  assert.equal(isAdmin(null), false);
});

test('staff are agents and admins', () => {
  assert.equal(isStaff({ role: 'Agent' }), true);
  assert.equal(isStaff({ role: 'Admin' }), true);
  assert.equal(isStaff({ role: 'User' }), false);
  assert.equal(isStaff(null), false);
});
