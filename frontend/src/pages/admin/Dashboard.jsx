import { useTranslation } from 'react-i18next';
import { Area, AreaChart, Bar, BarChart, CartesianGrid, Cell, Legend, Line, LineChart, Pie, PieChart, ResponsiveContainer, Tooltip, XAxis, YAxis } from 'recharts';

import { downloadBookingsCsv, downloadPaymentsCsv, getAdminStats } from '../../api/endpoints.js';
import { ChartCard, StatCard, useSave } from '../../components/admin/AdminUi.jsx';
import { IconDownload } from '../../components/icons.jsx';
import { ErrorState, PageHeader, Skeleton, Spinner } from '../../components/ui.jsx';
import { cumulativeUsers, fillDays, shortDate } from '../../lib/charts.js';
import { formatMoney, formatNumber } from '../../lib/format.js';
import { useAsync } from '../../lib/useAsync.js';
import { useLocalized } from '../../lib/useLocalized.js';

const COLORS = ['#2563eb', '#0d9488', '#d97706', '#7c3aed', '#dc2626', '#0891b2', '#65a30d'];
const GRID = <CartesianGrid strokeDasharray="3 3" stroke="currentColor" strokeOpacity={0.15} />;
const tick = { fill: 'currentColor', fontSize: 12 };

export default function Dashboard() {
  const { t, i18n } = useTranslation();
  const { pick } = useLocalized();
  const { busy, run } = useSave();
  const stats = useAsync(getAdminStats, []);

  if (stats.loading) {
    return (
      <div className="space-y-4">
        <Skeleton className="h-10 w-64" />
        <div className="grid gap-4 sm:grid-cols-2 xl:grid-cols-5">{[1, 2, 3, 4, 5].map((i) => <Skeleton key={i} className="h-28" />)}</div>
        <Skeleton className="h-72" />
      </div>
    );
  }
  if (stats.error) return <ErrorState error={stats.error} onRetry={stats.reload} />;

  const s = stats.data;
  const lang = i18n.language;
  const money = (v) => formatMoney(v, 'USD', lang);
  const revenue = fillDays(s.revenueByDay, 30);
  const byStatus = s.bookingsByStatus.map((r) => ({ name: t(`status.${r.status}`, { defaultValue: r.status }), count: r.count }));
  const perCenter = s.bookingsPerCenter.map((r) => ({ label: r.code, name: pick(r.nameEn, r.nameAr), count: r.count }));
  const countries = s.topCountries.map((r) => ({ name: pick(r.nameEn, r.nameAr), count: r.count }));
  const types = s.topVisaTypes.map((r) => ({ name: pick(r.nameEn, r.nameAr), count: r.count }));
  const growth = cumulativeUsers(s.userGrowth);

  return (
    <>
      <PageHeader title={t('admin.dashboard.title')} subtitle={t('admin.dashboard.subtitle')}>
        <button type="button" className="btn-secondary btn-sm" disabled={busy} onClick={() => run(() => downloadBookingsCsv())}>
          {busy ? <Spinner className="h-4 w-4" /> : <IconDownload size={16} />} {t('admin.dashboard.exportBookings')}
        </button>
        <button type="button" className="btn-secondary btn-sm" disabled={busy} onClick={() => run(() => downloadPaymentsCsv())}>
          <IconDownload size={16} /> {t('admin.dashboard.exportPayments')}
        </button>
      </PageHeader>

      <div className="grid gap-4 sm:grid-cols-2 xl:grid-cols-5">
        <StatCard label={t('admin.dashboard.users')} value={formatNumber(s.totals.users, lang)} />
        <StatCard label={t('admin.dashboard.bookings')} value={formatNumber(s.totals.bookings, lang)} hint={t('admin.dashboard.activeHint', { count: s.totals.activeBookings })} />
        <StatCard label={t('admin.dashboard.revenue')} value={money(s.totals.revenue)} hint={t('admin.dashboard.simulatedHint')} />
        <StatCard label={t('admin.dashboard.payments')} value={formatNumber(s.totals.successfulPayments, lang)} hint={t('admin.dashboard.failedHint', { count: s.totals.failedPayments })} />
        <StatCard label={t('admin.dashboard.freeSlots')} value={formatNumber(s.totals.freeSlots, lang)} hint={t('admin.dashboard.centersHint', { centers: s.totals.centers, countries: s.totals.countries })} />
      </div>

      <div className="mt-6 grid gap-6 lg:grid-cols-2">
        <ChartCard title={t('admin.dashboard.revenueChart')} subtitle={t('admin.dashboard.last30')} className="lg:col-span-2">
          <ResponsiveContainer width="100%" height="100%">
            <AreaChart data={revenue} margin={{ top: 8, right: 8, left: 0, bottom: 0 }}>
              {GRID}
              <XAxis dataKey="date" tickFormatter={shortDate} tick={tick} interval={4} />
              <YAxis tick={tick} width={48} />
              <Tooltip formatter={(v) => [money(v), t('admin.dashboard.revenue')]} labelFormatter={(d) => d} />
              <Area type="monotone" dataKey="amount" stroke="#2563eb" fill="#2563eb" fillOpacity={0.2} strokeWidth={2} />
            </AreaChart>
          </ResponsiveContainer>
        </ChartCard>

        <ChartCard title={t('admin.dashboard.byStatus')}>
          <ResponsiveContainer width="100%" height="100%">
            <BarChart data={byStatus} margin={{ top: 8, right: 8, left: 0, bottom: 0 }}>
              {GRID}
              <XAxis dataKey="name" tick={tick} interval={0} angle={-25} textAnchor="end" height={70} />
              <YAxis tick={tick} allowDecimals={false} width={32} />
              <Tooltip />
              <Bar dataKey="count" name={t('admin.dashboard.bookings')} radius={[6, 6, 0, 0]}>
                {byStatus.map((_, i) => <Cell key={i} fill={COLORS[i % COLORS.length]} />)}
              </Bar>
            </BarChart>
          </ResponsiveContainer>
        </ChartCard>

        <ChartCard title={t('admin.dashboard.byCenter')}>
          <ResponsiveContainer width="100%" height="100%">
            <BarChart data={perCenter} layout="vertical" margin={{ top: 8, right: 8, left: 8, bottom: 0 }}>
              {GRID}
              <XAxis type="number" tick={tick} allowDecimals={false} />
              <YAxis type="category" dataKey="label" tick={tick} width={72} />
              <Tooltip labelFormatter={(label, items) => (items && items[0] ? items[0].payload.name : label)} />
              <Bar dataKey="count" name={t('admin.dashboard.bookings')} fill="#0d9488" radius={[0, 6, 6, 0]} />
            </BarChart>
          </ResponsiveContainer>
        </ChartCard>

        <ChartCard title={t('admin.dashboard.topCountries')}>
          <ResponsiveContainer width="100%" height="100%">
            <BarChart data={countries} margin={{ top: 8, right: 8, left: 0, bottom: 0 }}>
              {GRID}
              <XAxis dataKey="name" tick={tick} interval={0} />
              <YAxis tick={tick} allowDecimals={false} width={32} />
              <Tooltip />
              <Bar dataKey="count" name={t('admin.dashboard.bookings')} fill="#d97706" radius={[6, 6, 0, 0]} />
            </BarChart>
          </ResponsiveContainer>
        </ChartCard>

        <ChartCard title={t('admin.dashboard.topTypes')}>
          <ResponsiveContainer width="100%" height="100%">
            <PieChart>
              <Pie data={types} dataKey="count" nameKey="name" innerRadius="45%" outerRadius="75%" paddingAngle={2}>
                {types.map((_, i) => <Cell key={i} fill={COLORS[i % COLORS.length]} />)}
              </Pie>
              <Tooltip />
              <Legend />
            </PieChart>
          </ResponsiveContainer>
        </ChartCard>

        <ChartCard title={t('admin.dashboard.userGrowth')} subtitle={t('admin.dashboard.perWeek')} className="lg:col-span-2" height="h-56">
          <ResponsiveContainer width="100%" height="100%">
            <LineChart data={growth} margin={{ top: 8, right: 8, left: 0, bottom: 0 }}>
              {GRID}
              <XAxis dataKey="week" tickFormatter={shortDate} tick={tick} />
              <YAxis tick={tick} allowDecimals={false} width={32} />
              <Tooltip />
              <Line type="monotone" dataKey="total" name={t('admin.dashboard.users')} stroke="#7c3aed" strokeWidth={2} dot />
            </LineChart>
          </ResponsiveContainer>
        </ChartCard>
      </div>
    </>
  );
}
