# Typed game data

`Rules` loads world, terrain, unit and city parameters from `data/rules.json`.
`Limits` loads independent optional caps from `data/limits.json`; explicit null
means no gameplay cap. Exact unsigned values may use decimal strings.
`Visuals` loads atlas/palette bindings and layered tile/city composition from
`data/visuals.json`. Resource registry paths are in `data/sprites.json`.

Game objects merge through SCRP configuration layers. Arrays and null replace the
earlier value. Parsing validates a candidate before replacing typed configuration.
These modules depend on SCRP Core, not SDL. Schemas live in `assets/data/schema/`.
