export type Coordinate = [number, number]
export type Shape =
  | { kind: 'point'; point: Coordinate }
  | { kind: 'line'; points: Coordinate[] }
  | { kind: 'polygon'; rings: Coordinate[][] }
export type Row = Record<string, unknown>
export type ResultView = 'map' | 'table' | 'source' | 'raw'
export type SourceLanguage = 'typescript' | 'xml' | 'xquery' | 'diff' | 'text'
export type SourceSpan = { start: number; end: number }
export type SourceAnnotation = { id: string; offset: number; label: string }
export type ResultDocument = {
  name: string
  text: string
  language?: SourceLanguage
  highlight?: SourceSpan
  annotations?: SourceAnnotation[]
}
export type ViewerResult = { raw: string; structured?: unknown; truncated?: boolean; documents?: ResultDocument[] }

export function isRow(value: unknown): value is Row {
  return typeof value === 'object' && value !== null && !Array.isArray(value)
}

function coordinate(value: unknown): Coordinate | undefined {
  if (!Array.isArray(value) || typeof value[0] !== 'number' || typeof value[1] !== 'number' ||
      !Number.isFinite(value[0]) || !Number.isFinite(value[1]) ||
      Math.abs(value[0]) > 180 || Math.abs(value[1]) > 90) return
  return [value[0], value[1]]
}

function line(value: unknown): Coordinate[] {
  return Array.isArray(value) ? value.map(coordinate).filter((point): point is Coordinate => point !== undefined) : []
}

export function shapesFor(geometry: unknown): Shape[] {
  if (!isRow(geometry) || !Array.isArray(geometry.coordinates)) return []
  const coords = geometry.coordinates
  const toPoints = (points: unknown[]): Shape[] => line(points).map(point => ({ kind: 'point', point }))
  const toLines = (lines: unknown[]): Shape[] => lines.map(line).filter(points => points.length >= 2)
    .map(points => ({ kind: 'line', points }))
  const toPolygons = (polygons: unknown[]): Shape[] => polygons.filter(Array.isArray)
    .map(polygon => polygon.map(line).filter(ring => ring.length >= 4))
    .filter(rings => rings.length > 0).map(rings => ({ kind: 'polygon', rings }))
  switch (geometry.type) {
    case 'Point': return toPoints([coords])
    case 'MultiPoint': return toPoints(coords)
    case 'LineString': return toLines([coords])
    case 'MultiLineString': return toLines(coords)
    case 'Polygon': return toPolygons([coords])
    case 'MultiPolygon': return toPolygons(coords)
    default: return []
  }
}

export function resultRows(result: unknown): { row: Row; shapes: Shape[] }[] {
  if (result === undefined) return []
  const values = isRow(result) && result.type === 'FeatureCollection' && Array.isArray(result.features)
    ? result.features : Array.isArray(result) ? result : [result]
  return values.map(value => {
    if (isRow(value) && value.type === 'Feature') {
      return { row: isRow(value.properties) ? value.properties : { type: 'Feature' }, shapes: shapesFor(value.geometry) }
    }
    const row: Row = isRow(value) ? value : { value }
    const point = coordinate([row.longitude ?? row.lon, row.latitude ?? row.lat])
    return { row, shapes: point ? [{ kind: 'point', point }] : shapesFor(value) }
  })
}

export function displayValue(value: unknown): string {
  if (value === undefined) return '—'
  return typeof value === 'string' ? value : JSON.stringify(value) ?? String(value)
}
