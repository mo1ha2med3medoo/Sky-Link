import { useCallback, useEffect, useRef, useState } from 'react';

import { depsEqual } from './deps.js';

// Loads data when `deps` change and exposes { data, error, loading, reload }.
//  - `enabled: false` waits (nothing is loaded) until it becomes true.
//  - A response that arrives after a newer request started (or after unmount) is ignored.
//  - `loading` is already true in the very first render in which a request is due (when `enabled` flips
//    to true or the dependencies change), before the effect has started it. Without this, a page could
//    briefly see { loading: false, data: null } and crash while reading `data`.
export function useAsync(fn, deps = [], { enabled = true } = {}) {
  const [state, setState] = useState({ data: null, error: null, loading: enabled });
  const fnRef = useRef(fn);
  fnRef.current = fn;
  const counter = useRef(0);
  const started = useRef(null); // dependency values of the request that was started last
  const key = [enabled, ...deps];

  const run = useCallback(async () => {
    const id = ++counter.current;
    setState((s) => ({ ...s, loading: true, error: null }));
    try {
      const data = await fnRef.current();
      if (id === counter.current) setState({ data, error: null, loading: false });
    } catch (error) {
      if (id === counter.current) setState({ data: null, error, loading: false });
    }
  }, []);

  useEffect(() => {
    started.current = key;
    if (enabled) run();
    else setState({ data: null, error: null, loading: false });
    return () => {
      counter.current += 1; // cancel: ignore a response that arrives after unmount or a dependency change
    };
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, key);

  const requestDue = enabled && !depsEqual(started.current, key);
  return { ...state, loading: state.loading || requestDue, reload: run };
}
