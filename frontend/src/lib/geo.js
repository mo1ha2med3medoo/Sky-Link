// Fits latitude/longitude points into an SVG box (equirectangular projection, corrected for latitude).
export function fitProjection(points, width, height, padding = 40) {
  if (!points.length) return { project: () => ({ x: width / 2, y: height / 2 }), scale: 1 };
  const lats = points.map((p) => p.lat);
  const lons = points.map((p) => p.lon);
  const minLat = Math.min(...lats), maxLat = Math.max(...lats);
  const minLon = Math.min(...lons), maxLon = Math.max(...lons);
  const k = Math.cos((((minLat + maxLat) / 2) * Math.PI) / 180);
  const spanX = (maxLon - minLon) * k;
  const spanY = maxLat - minLat;
  const availW = width - 2 * padding;
  const availH = height - 2 * padding;
  let scale;
  if (spanX === 0 && spanY === 0) scale = 1;
  else if (spanX === 0) scale = availH / spanY;
  else if (spanY === 0) scale = availW / spanX;
  else scale = Math.min(availW / spanX, availH / spanY);
  const offsetX = (width - spanX * scale) / 2;
  const offsetY = (height - spanY * scale) / 2;
  return {
    scale,
    project: (p) => ({
      x: offsetX + (p.lon - minLon) * k * scale,
      y: offsetY + (maxLat - p.lat) * scale,
    }),
  };
}
