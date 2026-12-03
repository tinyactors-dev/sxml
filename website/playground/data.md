# Reproduce the Estonia playground dataset

The browser dataset is a projection of [Geofabrik’s Estonia OSM extract](https://download.geofabrik.de/europe/estonia.html) at replication timestamp 2026-12-01T20:58:13Z. The downloaded PBF had SHA-256 `d45cba4f7e1db8cabb02eb7b8765b3ea6e78d361ce11ff1ac9fe2ddf2b10a2`. Preserve the source snapshot when refreshing it. A moving download changes the dataset.

Data © OpenStreetMap contributors. The derived XML database is available under the [Open Data Commons Open Database License](https://opendatacommons.org/licenses/odbl/1-0/). The map background derives from the public-domain [Natural Earth 1:50m country boundaries](https://www.naturalearthdata.com/downloads/50m-cultural-vectors/50m-admin-0-countries-2/).

From the repository root, using Osmium 1.18 or later and SXML 0.5 or later:

```sh
osmium tags-filter estonia.osm.pbf 'n/place=city,town,village' 'n/man_made=lighthouse' \
  'n/tourism=viewpoint' 'w/usage=main' -o selected.osm.pbf
osmium cat selected.osm.pbf -o selected.osm
sxml xquery --context-item=selected.osm --output=website/public/playground/estonia.xml \
  website/playground/extract-estonia.xq
```

The XQuery keeps named points and main railway ways without a service tag. It expands each way’s ordered node references into coordinate pairs. The published extract has 512 points and 534 railway ways. Neither all Estonia OSM features nor a routable graph are included.

For the context basemap, select Estonia, Finland, Latvia, Russia, and Sweden:

```sh
jq -c '[.features[] | select(.properties.ADM0_A3 | IN("EST","LVA","RUS","FIN","SWE"))
  | {name:.properties.ADMIN,geometry}]' ne_50m_admin_0_countries.geojson \
  > website/public/playground/boundaries.json
```
