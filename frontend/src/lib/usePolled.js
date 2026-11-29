import { useEffect, useRef, useState } from 'react';

// Loads data now and again every `intervalMs` (for live lists such as the agents' inbox).
// `loading` is true only for the first load of the current `deps`, so the list does not flicker on every refresh.
export function usePolled(fn, deps, intervalMs) {
  const key = JSON.stringify(deps);
  const [state, setState] = useState({ key: '', data: null, error: null });
  const [bump, setBump] = useState(0);
  const fnRef = useRef(fn);
  fnRef.current = fn;

  useEffect(() => {
    let stopped = false;
    let timer = null;
    async function load() {
      try {
        const data = await fnRef.current();
        if (!stopped) setState({ key, data, error: null });
      } catch (error) {
        if (!stopped) setState((s) => ({ key, data: s.key === key ? s.data : null, error }));
      }
      if (!stopped) timer = setTimeout(load, intervalMs);
    }
    load();
    return () => {
      stopped = true;
      clearTimeout(timer);
    };
  }, [key, intervalMs, bump]);

  const current = state.key === key;
  return { data: current ? state.data : null, error: current ? state.error : null, loading: !current, reload: () => setBump((b) => b + 1) };
}
