# Localization

SCRP owns generic localization, UTF-8 handling and bitmap text rendering. FirstDawn
owns language catalogues, font decoding and JSON font/resource bindings. Language
selection does not affect game rules, entity IDs or saved state.

## Language selection

`assets/data/localization.json` defines the requested language, fallback language
and catalogue paths. `--language TAG` overrides the requested language for a launch.
Tags are case-insensitive; underscores normalize to hyphens. A regional tag tries
its configured base language before the configured fallback.

```json
{
  "schema_version": 1,
  "language": "en-GB",
  "fallback": "en",
  "catalogues": {"en": "data/locales/en.json"}
}
```

A missing message uses the fallback catalogue, with that catalogue's own grammar.
A key missing in both catalogues is shown as its key to make omissions visible.
Malformed configured resources fail without replacing a previously loaded catalogue.

English is currently supplied. To add a language, add its catalogue and path in
this configuration, then supply any extra glyphs required by its writing system.
Mods merge catalogue objects recursively; a partial mod can replace individual
messages without copying the complete base catalogue. Arrays replace earlier arrays.

## Messages and arguments

```json
{
  "schema_version": 1,
  "plural_rules": [
    {"form": "one", "conditions": [{"in": [[1, 1]]}]}
  ],
  "messages": {
    "notice.city_founded": "{city} founded",
    "example.cities": {"one": "{count} city", "other": "{count} cities"}
  }
}
```

Parameters are inserted once; argument contents are not treated as templates.
`{{` and `}}` produce literal braces. Missing parameters remain visible in braces.
When an exact unsigned count is supplied, `{count}` is filled automatically.
Plural messages require an `other` form. The first matching plural rule selects
a form; if that form is absent, the message's `other` form is used.

## Civilopedia and story text

Use `pedia.<group>.<id>.text` for an article narrative, `pedia.<group>.<id>.facts` for its data lines and `pedia.help.<topic>.text` for a command note. A caret starts a new line. A note can retain `$US` for the civilization name. Regional catalogues can override a single passage. When the configured catalogues omit it, FirstDawn reads the mounted DOS text.

The opening uses `story.INIT` and page keys `story.creation.N`. The ending passages use the corresponding KING.TXT section name under `story.`, including SPACE and SPACE2. Art, scene timing and game rules are independent of these messages.

## Integer plural rules

Each rule names a `form` and contains conditions that must all match. Each condition
may apply a positive `mod` before checking inclusive `in` and `not_in` ranges.
Rules may repeat a form to express alternatives. Without a matching rule, the form
is `other`. Counts are exact unsigned 64-bit integers; fractional grammar is not
part of this API.

For example, a Slavic-style integer `one` rule can use:

```json
{
  "form": "one",
  "conditions": [
    {"mod": 10, "in": [[1, 1]]},
    {"mod": 100, "not_in": [[11, 11]]}
  ]
}
```

Language-specific grammar stays in JSON rather than engine branches.

## Fonts and city names

`visuals.json` selects `body`, `menu` and `small` fonts by sprite registry atlas
and FONTS.CV set index. A registry ID cannot hold two different font sets.
Decoded header widths/spacing control advances and line height.

SCRP BitmapFont accepts Unicode glyph maps and decodes UTF-8 text. Optional
`codepoints` bindings map decimal Unicode values to a stored glyph slot:

```json
{"atlas": "custom_font", "index": 0, "codepoints": {"1046": 128}}
```

The referenced font must contain that slot. The bundled original English font
sets contain Latin glyphs; they cannot supply missing Cyrillic or other glyphs.
Provide an appropriate original/localized or independently made font resource
through a mod. Unsupported characters use the font's question-mark glyph.

City input and backspace operate on whole UTF-8 characters. `city_name_bytes` is
a byte cap, so an input character is accepted completely or not appended. Saves
preserve the exact UTF-8 name and reject invalid encodings.

Technical console diagnostics remain English. The hidden personal dedication and
trigger are deliberately built into the game and are excluded from translation data.
