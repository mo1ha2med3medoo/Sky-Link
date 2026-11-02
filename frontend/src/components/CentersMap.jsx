import { useTranslation } from 'react-i18next';

import { fitProjection } from '../lib/geo.js';
import { useLocalized } from '../lib/useLocalized.js';

const W = 640;
const H = 380;
const COLORS = ['#2563eb', '#0d9488', '#d97706'];

// A simple schematic map of the centers graph: the user's city (star), the nearest centers with a
// free slot (numbered) and the route the shortest-path search took to each of them.
//   centers: all centers [{ id, code, latitude, longitude, nameEn, nameAr }]
//   origin:  { latitude, longitude, nameEn, nameAr }
//   results: API results [{ rank, center, routeMinutes, path: [{ id, ... }] }]
export default function CentersMap({ centers, origin, results }) {
  const { t } = useTranslation();
  const { name } = useLocalized();
  const byId = new Map(centers.map((c) => [c.id, c]));

  const routeNodes = [];
  for (const r of results) for (const p of r.path) if (byId.has(p.id)) routeNodes.push(byId.get(p.id));
  const fitPoints = [{ lat: origin.latitude, lon: origin.longitude }, ...routeNodes.map((c) => ({ lat: c.latitude, lon: c.longitude }))];
  const { project } = fitProjection(fitPoints, W, H, 56);
  const at = (c) => project({ lat: c.latitude, lon: c.longitude });
  const o = project({ lat: origin.latitude, lon: origin.longitude });
  const onRoute = new Set(routeNodes.map((c) => c.id));

  return (
    <figure className="card overflow-hidden">
      <svg viewBox={`0 0 ${W} ${H}`} className="block w-full bg-gradient-to-br from-brand-50 to-slate-50 dark:from-slate-900 dark:to-slate-950" role="img" aria-label={t('map.title')}>
        <defs>
          <pattern id="grid" width="32" height="32" patternUnits="userSpaceOnUse">
            <path d="M32 0H0V32" fill="none" stroke="currentColor" strokeOpacity="0.08" />
          </pattern>
          <clipPath id="mapClip">
            <rect width={W} height={H} />
          </clipPath>
        </defs>
        <rect width={W} height={H} fill="url(#grid)" className="text-slate-500" />
        <g clipPath="url(#mapClip)">
          {/* every other center, small and gray */}
          {centers
            .filter((c) => !onRoute.has(c.id))
            .map((c) => {
              const p = at(c);
              return <circle key={c.id} cx={p.x} cy={p.y} r="4" className="fill-slate-300 dark:fill-slate-700" />;
            })}

          {/* routes, drawn from the farthest to the nearest so rank 1 stays on top */}
          {[...results].reverse().map((r) => {
            const pts = r.path.filter((p) => byId.has(p.id)).map((p) => at(byId.get(p.id)));
            const all = [o, ...pts];
            const color = COLORS[(r.rank - 1) % COLORS.length];
            return (
              <polyline
                key={`route-${r.rank}`}
                points={all.map((p) => `${p.x},${p.y}`).join(' ')}
                fill="none"
                stroke={color}
                strokeWidth={r.rank === 1 ? 4 : 3}
                strokeDasharray={r.rank === 1 ? undefined : '8 6'}
                strokeLinecap="round"
                strokeLinejoin="round"
                opacity="0.9"
              />
            );
          })}

          {/* intermediate stops */}
          {routeNodes
            .filter((c) => !results.some((r) => r.center.id === c.id))
            .map((c) => {
              const p = at(c);
              return <circle key={`via-${c.id}`} cx={p.x} cy={p.y} r="5" className="fill-white stroke-slate-500 dark:fill-slate-900" strokeWidth="2" />;
            })}

          {/* the nearest centers with a free slot */}
          {results.map((r) => {
            const c = byId.get(r.center.id) || r.center;
            const p = at(c);
            const color = COLORS[(r.rank - 1) % COLORS.length];
            return (
              <g key={`target-${r.rank}`}>
                <circle cx={p.x} cy={p.y} r="14" fill={color} stroke="white" strokeWidth="3" />
                <text x={p.x} y={p.y + 5} textAnchor="middle" fontSize="14" fontWeight="700" fill="white">
                  {r.rank}
                </text>
                <text x={p.x} y={p.y + 32} textAnchor="middle" fontSize="12" fontWeight="600" className="fill-slate-700 dark:fill-slate-200" paintOrder="stroke" stroke="white" strokeWidth="3" strokeOpacity="0.8">
                  {name(c)}
                </text>
              </g>
            );
          })}

          {/* the user's city */}
          <g>
            <circle cx={o.x} cy={o.y} r="11" className="fill-amber-400 stroke-white" strokeWidth="3" />
            <path d={`M${o.x} ${o.y - 5} l1.6 3.3 3.6.5-2.6 2.5.6 3.6-3.2-1.7-3.2 1.7.6-3.6-2.6-2.5 3.6-.5z`} fill="white" />
            <text x={o.x} y={o.y - 18} textAnchor="middle" fontSize="12" fontWeight="700" className="fill-slate-800 dark:fill-white" paintOrder="stroke" stroke="white" strokeWidth="3" strokeOpacity="0.8">
              {name(origin)}
            </text>
          </g>
        </g>
      </svg>
      <figcaption className="flex flex-wrap items-center gap-x-5 gap-y-1 border-t border-slate-200 px-4 py-3 text-xs dark:border-slate-800">
        <span className="flex items-center gap-1.5"><i className="inline-block h-3 w-3 rounded-full bg-amber-400" /> {t('map.you')}</span>
        <span className="flex items-center gap-1.5"><i className="inline-block h-3 w-3 rounded-full bg-brand-600" /> {t('map.nearest')}</span>
        <span className="flex items-center gap-1.5"><i className="inline-block h-3 w-3 rounded-full bg-slate-300 dark:bg-slate-700" /> {t('map.other')}</span>
      </figcaption>
    </figure>
  );
}
