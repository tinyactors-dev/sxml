export type Coordinate = [number, number]
export type Shape =
  | { kind: 'point'; point: Coordinate }
  | { kind: 'line'; points: Coordinate[] }
  | { kind: 'polygon'; rings: Coordinate[][] }
export type Row = Record<string, unknown>
export type ResultView = 'map' | 'chart' | 'graph' | 'svg' | 'table' | 'source' | 'raw'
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
export type PlotPoint = { index: number; label: string; x: number; y: number }
export type Plot = { kind: 'bars' | 'points'; points: PlotPoint[] }
export type GraphNode = { id: string; label: string; caption: string; group: string; index: number }
export type GraphEdge = { source: string; target: string; label: string; alert: boolean }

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
  if (!isRow(geometry)) return []
  if (geometry.type === 'GeometryCollection' && Array.isArray(geometry.geometries)) return geometry.geometries.flatMap(shapesFor)
  if (!Array.isArray(geometry.coordinates)) return []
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
    ? result.features : isRow(result) && result.type === 'Graph' && Array.isArray(result.nodes)
      ? result.nodes : Array.isArray(result) ? result : [result]
  return values.map(value => {
    if (isRow(value) && value.type === 'Feature') {
      return { row: isRow(value.properties) ? value.properties : { type: 'Feature' }, shapes: shapesFor(value.geometry) }
    }
    const row: Row = isRow(value) ? value : { value }
    const point = coordinate([row.longitude ?? row.lon, row.latitude ?? row.lat])
    return { row, shapes: point ? [{ kind: 'point', point }] : shapesFor(row.geometry ?? value) }
  })
}

function finite(value: unknown): value is number {
  return typeof value === 'number' && Number.isFinite(value)
}

export function plotFor(entries: { row: Row }[]): Plot | undefined {
  if (!entries.length || entries.length > 200) return
  if (entries.every(({ row }) => typeof row.label === 'string' && finite(row.value))) {
    return { kind: 'bars', points: entries.map(({ row }, index) => ({ index, label: row.label as string, x: index, y: row.value as number })) }
  }
  if (entries.every(({ row }) => finite(row.x) && finite(row.y))) {
    return { kind: 'points', points: entries.map(({ row }, index) => ({ index, label: String(row.label ?? row.x), x: row.x as number, y: row.y as number })) }
  }
}

export function graphFor(result: unknown) {
  if (!isRow(result) || result.type !== 'Graph' || !Array.isArray(result.nodes) || !Array.isArray(result.edges) ||
      !result.nodes.length || result.nodes.length > 80 || result.edges.length > 300) return
  const nodes: GraphNode[] = []
  const ids = new Set<string>()
  for (const [index, node] of result.nodes.entries()) {
    if (!isRow(node) || typeof node.id !== 'string' || !node.id || ids.has(node.id)) return
    ids.add(node.id)
    const label = String(node.label ?? node.id)
    nodes.push({ id: node.id, label, caption: String(node.caption ?? label), group: String(node.group ?? ''), index })
  }
  const edges: GraphEdge[] = []
  for (const edge of result.edges) {
    if (!isRow(edge) || typeof edge.source !== 'string' || typeof edge.target !== 'string' ||
        !ids.has(edge.source) || !ids.has(edge.target)) return
    edges.push({ source: edge.source, target: edge.target, label: String(edge.label ?? ''), alert: edge.alert === true })
  }
  return { nodes, edges }
}

export function xmlResult(raw: string): ViewerResult {
  const svgRoot = /^\s*(?:<\?[\s\S]*?\?>\s*|<!--[\s\S]*?-->\s*)*<(?:[\w.-]+:)?svg(?=[\s/>])/.test(raw.slice(0, 2048))
  return {
    raw,
    truncated: raw.endsWith('\n… (output truncated)'),
    documents: [{ name: svgRoot ? 'result.svg' : 'result.xml', text: raw, language: 'xml' }],
  }
}

export function displayValue(value: unknown): string {
  if (value === undefined) return '—'
  return typeof value === 'string' ? value : JSON.stringify(value) ?? String(value)
}
