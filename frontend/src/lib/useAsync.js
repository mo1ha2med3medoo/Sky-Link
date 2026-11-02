import { useCallback, useEffect, useRef, useState } from 'react';

// Loads data when `deps` change and exposes { data, error, loading, reload }.
// Stale responses (an older request finishing after a newer one) are ignored.
export function useAsync(fn, deps = [], { enabled = true } = {}) {
  const [state, setState] = useState({ data: null, error: null, loading: enabled });
  const fnRef = useRef(fn);
  fnRef.current = fn;
  const counter = useRef(0);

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
    if (enabled) run();
    else setState({ data: null, error: null, loading: false });
    return () => {
      counter.current += 1; // cancel: ignore a response that arrives after unmount or a dependency change
    };
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [enabled, ...deps]);

  return { ...state, reload: run };
}
