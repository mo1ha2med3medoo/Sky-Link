import { useCallback, useState } from 'react';

const KEY = 'vb_theme';

// Light/dark mode: toggles the "dark" class on <html> and remembers the choice.
export function useTheme() {
  const [dark, setDark] = useState(() => document.documentElement.classList.contains('dark'));
  const toggle = useCallback(() => {
    const next = !document.documentElement.classList.contains('dark');
    document.documentElement.classList.toggle('dark', next);
    try {
      localStorage.setItem(KEY, next ? 'dark' : 'light');
    } catch {
      /* storage unavailable */
    }
    setDark(next);
  }, []);
  return { dark, toggle };
}
