export const presets = [
  {
    id: 'settlements',
    label: 'Cities & towns',
    description: 'Filter settlement nodes and turn their coordinates into map points.',
    view: 'map',
    query: `(: Longitude comes first in GeoJSON. :)
map {
  "type": "FeatureCollection",
  "features": array {
    for $place in /estonia/place[@kind = ("city", "town")]
    order by string($place/@name)
    return map {
      "type": "Feature",
      "geometry": map {
        "type": "Point",
        "coordinates": [xs:decimal($place/@lon), xs:decimal($place/@lat)]
      },
      "properties": map {
        "name": string($place/@name),
        "kind": string($place/@kind),
        "osm_id": string($place/@id)
      }
    }
  }
}`,
  },
  {
    id: 'coast',
    label: 'Lighthouses',
    description: 'Follow Estonia’s coastline and islands through mapped lighthouses.',
    view: 'map',
    query: `map {
  "type": "FeatureCollection",
  "features": array {
    for $light in /estonia/place[@kind = "lighthouse"]
    order by xs:decimal($light/@lon)
    return map {
      "type": "Feature",
      "geometry": map {
        "type": "Point",
        "coordinates": [xs:decimal($light/@lon), xs:decimal($light/@lat)]
      },
      "properties": map {
        "name": string($light/@name), "kind": "lighthouse",
        "osm_id": string($light/@id)
      }
    }
  }
}`,
  },
  {
    id: 'rail',
    label: 'Main railways',
    description: 'Turn ordered OSM way coordinates into lines and follow the rail network.',
    view: 'map',
    query: `map {
  "type": "FeatureCollection",
  "features": array {
    for $way in /estonia/rail
    return map {
      "type": "Feature",
      "geometry": map {
        "type": "LineString",
        "coordinates": array {
          for $point in $way/pt
          return [xs:decimal($point/@lon), xs:decimal($point/@lat)]
        }
      },
      "properties": map {
        "name": string($way/@name), "kind": "rail",
        "osm_id": string($way/@id)
      }
    }
  }
}`,
  },
  {
    id: 'lookouts',
    label: 'Viewpoints',
    description: 'Return ordinary records. The viewer can plot rows with longitude and latitude.',
    view: 'table',
    query: `array {
  for $point in /estonia/place[@kind = "viewpoint"]
  order by string($point/@name)
  return map {
    "name": string($point/@name),
    "latitude": xs:decimal($point/@lat),
    "longitude": xs:decimal($point/@lon),
    "osm_id": string($point/@id)
  }
}`,
  },
  {
    id: 'counts',
    label: 'Count by kind',
    description: 'Group points by their OSM category. Return a label and a count for each bar.',
    view: 'chart',
    query: `array {
  for $place in /estonia/place
  group by $kind := string($place/@kind)
  order by count($place) descending, $kind
  return map { "label": $kind, "value": count($place) }
}`,
  },
] as const
