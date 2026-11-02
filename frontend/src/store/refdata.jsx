import { createContext, useContext, useMemo } from 'react';

import { getCenters, getCities, getCountries, getVisaTypes } from '../api/endpoints.js';
import { useAsync } from '../lib/useAsync.js';

const RefDataContext = createContext(null);

// Countries, visa types, cities and centers rarely change: load them once for the whole app.
export function RefDataProvider({ children }) {
  const { data, error, loading, reload } = useAsync(async () => {
    const [countries, visaTypes, cities, centers] = await Promise.all([getCountries(), getVisaTypes(), getCities(), getCenters()]);
    return { countries, visaTypes, cities, centers };
  }, []);

  const value = useMemo(() => {
    const d = data || { countries: [], visaTypes: [], cities: [], centers: [] };
    return {
      ...d,
      loading,
      error,
      reload,
      cityById: (id) => d.cities.find((c) => c.id === Number(id)),
      centerById: (id) => d.centers.find((c) => c.id === Number(id)),
      visaTypeByCode: (code) => d.visaTypes.find((v) => v.code === code),
    };
  }, [data, error, loading, reload]);

  return <RefDataContext.Provider value={value}>{children}</RefDataContext.Provider>;
}

export function useRefData() {
  const ctx = useContext(RefDataContext);
  if (!ctx) throw new Error('useRefData must be used inside RefDataProvider');
  return ctx;
}
