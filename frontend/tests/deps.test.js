import assert from 'node:assert/strict';
import { test } from 'node:test';

import { depsEqual } from '../src/lib/deps.js';

test('depsEqual compares dependency lists like React does', () => {
  assert.equal(depsEqual([1, 'a', true], [1, 'a', true]), true);
  assert.equal(depsEqual([], []), true);
  assert.equal(depsEqual([1, 2], [1, 3]), false);
  assert.equal(depsEqual([1], [1, 2]), false);
  assert.equal(depsEqual(null, [1]), false);          // nothing started yet
  assert.equal(depsEqual([1], null), false);
  assert.equal(depsEqual([NaN], [NaN]), true);        // Object.is treats NaN as equal to itself
  const q = { typeId: 1 };
  assert.equal(depsEqual([true, q], [true, q]), true);
  assert.equal(depsEqual([true, q], [true, { typeId: 1 }]), false); // a new object means a new request
  assert.equal(depsEqual([false, null], [true, { typeId: 1 }]), false); // enabled flipped on
});
