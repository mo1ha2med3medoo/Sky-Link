import assert from 'node:assert/strict';
import { test } from 'node:test';

import { homeFor, isAdmin } from '../src/lib/roles.js';

test('administrators land in the admin panel, everybody else on the home page', () => {
  assert.equal(homeFor({ role: 'Admin' }), '/admin');
  assert.equal(homeFor({ role: 'User' }), '/');
  assert.equal(homeFor({ role: 'Agent' }), '/');
  assert.equal(homeFor(null), '/');
  assert.equal(homeFor(undefined), '/');
});

test('isAdmin only accepts the exact role', () => {
  assert.equal(isAdmin({ role: 'Admin' }), true);
  assert.equal(isAdmin({ role: 'admin' }), false);
  assert.equal(isAdmin({ role: 'User' }), false);
  assert.equal(isAdmin(null), false);
});
