# File formats

Zarescope's own file formats. Each format is documented here when the code that reads or writes it lands.

## Design tokens (read)

`design/tokens/zarescope.tokens.json` belongs to the design package (`design/README.md`), not to Zarescope. The app reads it from `Zarescope.app/Contents/Resources/` and requires:

- `color.dark` and `color.light` with the same token names, each `#RRGGBB`;
- `logo.dark` and `logo.light`, each with `rings` and `pass`;
- `typography.scale` entries with `font` (`ui` or `mono`), `weight`, `size` and `lineHeight` (optional `tracking`, `uppercase`);
- `size`, `spacing`, `radius` and `border` as named numbers;
- `imgui.style`, where each value is a number or a pair of numbers, keyed by `ImGuiStyle` field name;
- `imgui.colors`, keyed by `ImGuiCol` name without the prefix, with one of three values:
  - a token name;
  - `transparent`;
  - `#RRGGBB @NN%`, a colour with an opacity;
- `waterfall.lut256`: exactly 256 `#RRGGBB` entries, from the noise floor to the ceiling.

## IQ recordings (written and read)

A recording is two files with the same name, in `~/Library/Application Support/Zarescope/recordings/`:

```
2026-11-11T210705Z_100000000Hz.cu8    the samples
2026-11-11T210705Z_100000000Hz.json   the sidecar
```

The file name is the start time (UTC, to the second) and the centre frequency in hertz.

**`.cu8`.** Raw samples straight from the RTL2832U, with no header:

- interleaved I and Q, one unsigned byte each, I first;
- zero at 127.5, so a byte b means (b − 127.5) / 127.5;
- one complex sample per 2 bytes.

SatDump and most SDR tools read this format as "cu8" / "u8 IQ".

**Sidecar (`.json`).**

```json
{
  "zarescopeIq": 1,
  "format": "cu8",
  "centerFrequencyHz": 100000000,
  "sampleRateSps": 2400000,
  "startUtc": "2026-11-11T21:07:05.750Z",
  "gainTenthsDb": 297,
  "ppm": 0,
  "device": "RTL-SDR Blog V4 (Rafael Micro R828D)",
  "software": "Zarescope 0.2.0",
  "sampleCount": 24000000,
  "antenna": { "name": "Roof QFH", "type": "qfh" }
}
```

| Key | Type | Meaning |
|---|---|---|
| `zarescopeIq` | integer | format version, currently 1 |
| `format` | string | always `"cu8"` |
| `centerFrequencyHz` | integer | the frequency the stick was tuned to |
| `sampleRateSps` | integer | complex samples per second, > 0 |
| `startUtc` | string | time of the first sample, ISO 8601 UTC with milliseconds and `Z` |
| `gainTenthsDb` | integer or `null` | tuner gain in tenths of a dB; `null` = automatic |
| `ppm` | integer | frequency correction applied |
| `device` | string | the stick (model and tuner), or what produced the file |
| `software` | string | the program and version that wrote it |
| `sampleCount` | integer | number of complex samples. Missing while recording; written when the recording ends. |
| `antenna` | object, optional | the antenna the user said was connected when the recording began (antenna profile): its `name` and its `type` id from `antenna_types.json`. Missing when none was said. |

**Rules.**

- **Readers.** The required keys are `format`, `centerFrequencyHz`, `sampleRateSps` and `startUtc`; readers ignore keys they don't know.
- **No sidecar.** A recording without a sidecar is refused, because the bytes alone say nothing about frequency or rate.
- **One frequency per file.** A recording holds one frequency and one sample rate; retuning ends the recording.

## Presets (read)

`resources/presets.json`, copied into the app bundle:

```json
{
  "zarescopePresets": 1,
  "presets": [
    { "id": "fm-broadcast", "frequencyHz": 100000000, "mode": "wfm", "bandwidthHz": 180000 }
  ]
}
```

| Key | Type | Meaning |
|---|---|---|
| `zarescopePresets` | integer | format version, currently 1 |
| `id` | string | unique. The UI looks up the name by id in the string table, so names exist in every language. |
| `frequencyHz` | integer | the frequency to listen to, > 0 |
| `mode` | string | `wfm`, `nfm`, `am` or `off` (`off` for data signals such as ADS-B and Meteor, decoded in later milestones) |
| `bandwidthHz` | number, optional | channel width; missing or 0 = the mode's default |
| `sampleRateSps` | integer, optional | sample rate the stick switches to; missing or 0 = keep the current one (ADS-B uses 2000000) |
| `gain` | string, optional | `max` = the tuner's highest gain while the stick stays on the preset; the previous gain comes back when it leaves (unless the user picked another gain by hand). Missing = keep the current gain. Any other value is refused. |
| `antennaTypes` | array of strings, optional | the antenna types (ids from `antenna_types.json`) that suit the preset, best first. Discover uses them with the antenna profile ("Connected now: …, which suits this" or "Works best with your …"). Missing or empty = no advice. |

## Band plan (read)

`resources/bandplan.json`, copied into the app bundle. The scanner uses it to name what it finds, to pick the mode for listening, and to say when a signal can't be listened to.

```json
{
  "zarescopeBandPlan": 1,
  "region": "Europe (CEPT, ITU Region 1)",
  "bands": [
    { "id": "pmr446", "startHz": 446000000, "stopHz": 446200000, "kind": "voice", "mode": "nfm" }
  ]
}
```

| Key | Type | Meaning |
|---|---|---|
| `zarescopeBandPlan` | integer | format version, currently 1 |
| `region` | string, optional | where the plan applies; informative |
| `id` | string | unique. The UI looks up the band's name by id in the string table. |
| `startHz`, `stopHz` | integer | the band's edges, `0 < startHz < stopHz` |
| `kind` | string | `voice` (analogue voice: listen with `mode`), `broadcast` (FM radio), `data` (sensors, beacons, satellites, aircraft: seen, not heard), `digital` (digital radio, TV or voice: not decoded) or `encrypted` (mobile phones, TETRA: never decoded) |
| `mode` | string, optional | `wfm`, `nfm`, `am` or `off` (the default). `digital` and `encrypted` bands always use `off`. |

Bands may overlap: a frequency takes the narrowest band that holds it (433.92 MHz is in the 70 cm amateur band, LPD433 and the 433 MHz sensor band; the sensor band wins).

## Channel lists (read)

`resources/channels.json`, copied into the app bundle. The scanner's channel watch offers these lists; each fits in one tuning of the stick, so all its channels are watched at once.

```json
{
  "zarescopeChannels": 1,
  "lists": [
    { "id": "pmr446", "mode": "nfm", "bandwidthHz": 12500,
      "series": { "firstHz": 446006250, "spacingHz": 12500, "count": 16, "firstLabel": 1 } },
    { "id": "marine", "mode": "nfm", "bandwidthHz": 16000,
      "channels": [ { "label": "16", "frequencyHz": 156800000 },
                    { "label": "70", "frequencyHz": 156525000, "listen": false } ] }
  ]
}
```

| Key | Type | Meaning |
|---|---|---|
| `zarescopeChannels` | integer | format version, currently 1 |
| `id` | string | unique. The UI looks up the list's name by id in the string table. `found` is reserved (the scanner's own list of what a band sweep found). |
| `mode` | string | `nfm` or `am` |
| `bandwidthHz` | number | channel width, within the mode's range (3–25 kHz) |
| `series` | object | channels at `firstHz + i · spacingHz` for `i` in 0…`count − 1`, labelled from `firstLabel` (default 1) |
| `channels` | array | instead of `series`: each with `label` (text), `frequencyHz` and optional `listen` (default true; false for data, such as marine channel 70, digital selective calling: measured and counted, never played) |

A list holds 1 to 128 channels within the stick's range. Whether it fits in one tuning depends on the sample rate: at 2.4 MS/s the channels must lie within about 1.9 MHz.

## Satellite catalog (read)

`resources/sat_catalog.json`, copied into the app bundle. Frequencies live here and never in code.

```json
{
  "zarescopeCatalog": 1,
  "satellites": [
    {
      "noradId": 59051,
      "name": "Meteor-M N2-4",
      "active": true,
      "downlinks": [ { "frequencyHz": 137900000, "mode": "lrpt", "bandwidthHz": 150000 } ],
      "satdumpPipeline": "meteor_m2-x_lrpt",
      "satdumpArgs": ["--dc_block"],
      "recordSampleRateSps": 1024000
    }
  ]
}
```

| Key | Meaning |
|---|---|
| `noradId` | NORAD catalogue number, unique; the TLE is fetched by it |
| `name` | display name |
| `active` | false = known but not scheduled |
| `downlinks` | frequency (Hz), mode (`lrpt`, …) and channel width (Hz) of each transmitter |
| `satdumpPipeline` | the SatDump pipeline that decodes a recording (checked against SatDump 1.2.2: `meteor_m2-x_lrpt`). Empty = not recorded. |
| `satdumpArgs` | extra SatDump options, appended after `--samplerate N --baseband_format cu8` (optional) |
| `recordSampleRateSps` | sample rate for pass recordings: 1024000 (docs/DECISIONS.md, 2026-11-12) |
| `antennaTypes` | the antenna types (ids from `antenna_types.json`) that suit the satellite (optional). Meteor: `["qfh", "v-dipole"]`; vertical antennas hear least overhead. Missing or empty = the antenna isn't checked before its passes. |

A satellite is recorded automatically when it is `active`, has a downlink with mode `lrpt`, a `satdumpPipeline` and a `recordSampleRateSps`.

## Antenna types (read)

`resources/antenna_types.json`, copied into the app bundle. The kinds of antenna the antenna profile offers (M5); the user's own antennas are in `settings.json`.

```json
{
  "zarescopeAntennaTypes": 1,
  "types": [
    {
      "id": "qfh",
      "name": { "en": "QFH", "ro": "QFH" },
      "note": { "en": "Quadrifilar helix, circular: …", "ro": "Elice cvadrifilară, circulară: …" },
      "minHz": 130000000, "maxHz": 145000000,
      "polarisation": "circular", "dcShort": true
    },
    {
      "id": "ground-plane",
      "name": { "en": "Ground plane", "ro": "Ground plane" },
      "note": { "en": "…", "ro": "…" },
      "cutHz": 1090000000, "cutSpread": 0.1,
      "polarisation": "vertical", "dcShort": false
    }
  ]
}
```

| Key | Meaning |
|---|---|
| `zarescopeAntennaTypes` | format version, currently 1 |
| `id` | unique; referred to by `antennaTypes` in the satellite catalog and the presets, and by each antenna in `settings.json` |
| `name`, `note` | the type's name and a sentence about it, in English and Romanian (`en`, `ro`); the note is shown under the antenna's fields |
| `minHz`, `maxHz` | the useful range a new antenna of this type starts with |
| `cutHz`, `cutSpread` | instead of a range, for antennas cut for one frequency: the default cut, and the fraction either side that is useful (0.1 = 10 %). The user sets the cut; the range follows. |
| `polarisation` | `vertical`, `horizontal`, `circular` or `unknown` |
| `dcShort` | the antenna is a short circuit for direct current (a QFH): bias-tee is refused while it is connected |

The shipped types are `discone`, `qfh`, `v-dipole`, `ground-plane`, `kit-dipole` and `other`. The `other` type is required: an antenna of that type is never judged, so it never brings a warning, only a line saying Zarescope can't tell. A file with a duplicate id, an empty range, a cut without a spread or no `other` is refused, and the antenna profile is then off.

**The rule.** An antenna suits a satellite or preset when its type is in the list and the frequency lies in its range; a type outside the list is the wrong type; the right type with the frequency outside the range is out of range. An empty list accepts any type but still checks the range.

## TLE cache (written and read)

`~/Library/Application Support/Zarescope/tle_cache/<noradId>.json`, one per satellite:

```json
{
  "fetchedUtc": "2026-11-11T21:42:43.824Z",
  "tle": "METEOR-M2 4\n1 59051U 24039A   26315.61954905 …\n2 59051  98.7240 …\n"
}
```

- **`fetchedUtc`.** When it was downloaded. It decides the 12-hour refresh and the age the UI shows.
- **`tle`.** CelesTrak's text, as received.

A damaged file is ignored, and the TLE is fetched again.

## Online service cache (written and read)

`~/Library/Application Support/Zarescope/online_cache/space_weather.json` and `…/satnogs.json`, written by `src/online/OnlineService` (atomically, `.tmp` then rename):

```json
{
 "zarescopeOnlineCache": 1,
 "fetchedUtc": "2026-12-10T20:43:06.000Z",
 "bodies": { "scales": "{…noaa-scales.json…}", "kp": "[…noaa-planetary-k-index.json…]" }
}
```

- **`fetchedUtc`.** When the answers arrived. It decides the next request (space weather after 30 minutes, SatNOGS after 24 hours) and the age the UI shows.
- **`bodies`.** The services' answers as received, by name: `scales` and `kp` for space weather; the NORAD id (`"59051"`) for each satellite's SatNOGS transmitter list.

A damaged or unknown file is ignored and fetched again. The sky check (adsb.lol) is never cached: it is about now.

## Map tile cache (written and read)

`online_cache/tiles/<z>/<x>/<y>.png` is a tile as the server sent it (OpenStreetMap's standard 256-px tiles), and `<y>.json` beside it says how long it may be used, written by `src/online/Tiles` (atomically, `.part` then rename):

```json
{
  "etag": "\"615a26e059de49a6b2a9a8b90eb7597c\"",
  "fetched": "2026-12-11T00:43:37Z",
  "freshUntil": "2026-12-12T03:05:24Z",
  "lastModified": ""
}
```

- **`freshUntil`.** Until then the tile is used without asking: from the answer's Cache-Control max-age, else Expires (measured from Date), else 7 days.
- **`etag`, `lastModified`.** Sent back (If-None-Match, If-Modified-Since) once the tile is stale; a 304 answer renews `freshUntil` and keeps the file.

A tile without its `.json`, or a file that isn't a PNG, counts as missing. Nothing prunes the folder: a view at the radar's ranges is a few dozen tiles of 10–40 KB.

## Pass products (written)

One folder per pass in `~/Library/Application Support/Zarescope/products/`, named by AOS (UTC) and satellite: `2026-11-12_0330Z_Meteor-M_N2-4/`.

- **Images.** SatDump's PNGs with their sub-folders (`MSU-MR/…png`).
- **`satdump.log`.** SatDump's output with the ANSI colours removed.
- **`pass.json`.** What was recorded and what came out of it:

```json
{
  "satellite": "Meteor-M N2-3",
  "noradId": 57166,
  "aosUtc": "2026-11-12T07:05:30.712Z",
  "losUtc": "2026-11-12T07:06:30.712Z",
  "maxElevationDeg": 60.0,
  "frequencyHz": 137900000,
  "sampleRateSps": 1024000,
  "recordedFromUtc": "2026-11-12T07:05:30.736Z",
  "recordedUntilUtc": "2026-11-12T07:06:30.759Z",
  "recordingBytes": 122814464,
  "stoppedByUser": false,
  "recording": "2026-11-12T070530Z_137900000Hz.cu8",
  "antenna": { "name": "Roof QFH", "type": "qfh" },
  "antennaAtStart": { "name": "Discone", "type": "discone" },
  "decode": {
    "satdumpVersion": "1.2.2",
    "pipeline": "meteor_m2-x_lrpt",
    "exitCode": 0,
    "timedOut": false,
    "error": "",
    "images": ["MSU-MR/msu_mr_rgb_221.png"]
  }
}
```

`antenna` is the antenna the user said was connected when the recording ended, `null` if none was said; `antennaAtStart` is written only when it differs (the user switched antennas during the pass, after the warning).

The baseband recording (in `recordings/`, the usual `.cu8` + sidecar) is deleted when `images` isn't empty, and kept otherwise. The journal (M6) will index these folders.

## Settings (written and read)

`~/Library/Application Support/Zarescope/settings.json`, written by the app (atomically: a `.tmp` file renamed over it).

```json
{
  "zarescopeSettings": 1,
  "theme": "dark",
  "language": "en",
  "textSize": "standard",
  "units": "metric",
  "station": { "latDeg": 44.4268, "lonDeg": 26.1025, "altitudeM": 80.0 },
  "minElevationDeg": 20.0,
  "autoRecord": false,
  "keepBaseband": false,
  "defaultSampleRateSps": 2400000,
  "ppm": 0,
  "dataFolder": "",
  "discoverySeen": true,
  "checkUpdates": false,
  "updateCheckedUtc": "2026-11-12T14:56:31.000Z",
  "latestVersion": "0.11.0",
  "onlineSpaceWeather": true,
  "onlineCatalogCheck": true,
  "onlineSkyCheck": false,
  "onlineRoutes": false,
  "onlineMap": false,
  "mapTileUrl": "https://tile.openstreetmap.org/{z}/{x}/{y}.png",
  "antennas": [
    { "id": "a1", "name": "Roof QFH", "type": "qfh", "minHz": 130000000, "maxHz": 145000000,
      "cutHz": 0, "polarisation": "circular", "dcShort": true },
    { "id": "a2", "name": "Ground plane", "type": "ground-plane", "minHz": 981000000,
      "maxHz": 1199000000, "cutHz": 1090000000, "polarisation": "vertical", "dcShort": false }
  ],
  "connectedAntenna": "a1"
}
```

| Key | Meaning |
|---|---|
| `theme` | `dark` or `light` |
| `language` | `en` or `ro` |
| `textSize` | `standard`, `large` or `larger`: the whole interface at 100 %, 110 % or 120 % |
| `units` | `metric`, `aviation` or `imperial`: how altitudes, speeds and distances are shown (display only; `altitudeM` stays in metres) |
| `station` | the station, or `null` when not set; latitude ±90, longitude ±180, altitude −500…9000 m |
| `minElevationDeg` | passes below this are not listed or recorded (0–60) |
| `autoRecord` | the pass scheduler is on at start-up |
| `keepBaseband` | keep pass recordings after a successful decode |
| `defaultSampleRateSps` | the rate a stick opens with; one of the rates in `RtlSdrSource.h` |
| `ppm` | frequency correction, −200…200 |
| `dataFolder` | where recordings, products, the TLE cache and the journal go; empty = Application Support. Applies after a restart. |
| `discoverySeen` | false on the first run, which opens on Discover |
| `checkUpdates` | the daily update check is on (off by default) |
| `updateCheckedUtc` | when an update check last got through, UTC; empty = never |
| `latestVersion` | the newest version zarescope.eu announced, `x.y.z`; empty = none known |
| `onlineSpaceWeather` | fetch NOAA space weather (on by default; sends nothing about the user) |
| `onlineCatalogCheck` | compare the catalog with SatNOGS DB (on by default; sends only the catalog's NORAD ids) |
| `onlineSkyCheck` | ask adsb.lol what is flying near the station (off by default; sends the station rounded to 0.1°) |
| `onlineRoutes` | ask adsb.im for the routes of the aircraft on screen (off by default; sends their callsigns and positions over plain HTTP) |
| `onlineMap` | OpenStreetMap under the radar (off by default; the tiles around the station tell the tile server roughly where it is) |
| `mapTileUrl` | the tile server's address, with `{z}`, `{x}` and `{y}`; HTTPS only, else the default. No control in the app |
| `antennas` | the antenna profile: the user's antennas, each with a unique `id` (`a1`, `a2`, …), a `name`, a `type` id from `antenna_types.json`, its useful range `minHz`–`maxHz`, `cutHz` (the frequency it is cut for, 0 if not a cut type), `polarisation` and `dcShort`. An entry without an id, a type or a valid range is dropped. Empty = the profile is off. |
| `connectedAntenna` | the `id` of the antenna connected now; empty, or an id not in `antennas`, = not said |

Unknown keys are ignored; a missing or invalid value keeps its default.

## The version file (served by zarescope.eu)

`https://zarescope.eu/latest.json`, written by the website build (`site/src/pages/latest.json.ts`) from the version in `CMakeLists.txt`, and read by the update check (`src/app/UpdateCheck.h`):

```json
{"version":"0.11.0"}
```

Only `version` is read: three numbers, `major.minor.patch`. Other keys are ignored, and an answer over 4 KB is refused. The app never takes an address from this file; its download page is fixed in the app.

## Journal (written and read)

`journal.sqlite` in the data folder (SQLite 3, WAL mode). The schema version is `PRAGMA user_version`, currently 1:

```sql
CREATE TABLE events (
    id       INTEGER PRIMARY KEY,
    time_utc TEXT NOT NULL,              -- ISO 8601 UTC with milliseconds; sorts as text
    kind     TEXT NOT NULL,              -- pass, images, aircraft, recording, channel, device, station
    title    TEXT NOT NULL,
    detail   TEXT NOT NULL DEFAULT '',
    path     TEXT NOT NULL DEFAULT '',   -- a file or folder, if any
    data     TEXT NOT NULL DEFAULT '{}', -- JSON object
    key      TEXT UNIQUE                 -- one row per key when set
);
CREATE INDEX events_time ON events (time_utc);
CREATE INDEX events_kind_time ON events (kind, time_utc);
```

| Kind | Title | Detail | Path | Data | Key |
|---|---|---|---|---|---|
| `pass` | satellite | the outcome, in the UI's language, then ` · ` and the antenna's name when one was said | the SatDump log when it failed | `ok`, `images`, `failure`, `error`, `folder`; `antenna` (`name`, `type`) and `antennaChanged` when an antenna was said | — |
| `images` | satellite | `N PNG`, then ` · ` and the antenna's name | the products folder | as for the pass | — |
| `aircraft` | callsign, or ICAO | `ICAO 4B1806` | — | `icao`, `callsign` | `aircraft:<UTC day>:<ICAO>` |
| `recording` | file name | size, then ` · ` and the antenna's name when one was said | the `.cu8` | `antenna` (`name`, `type`) when one was said | — |
| `channel` | `PMR446 · channel 3` (or the frequency, for Found), in the UI's language | frequency, calls and airtime that day (`446.031 250 MHz · 3 calls · 00:42 on air`) | — | `list`, `channel`, `frequencyHz`, `calls`, `airtimeSeconds` | `channel:<UTC day>:<list>:<label>` |
| `device` | rtl_433's model and the device's id (`Nexus-TH 165`); the row's time is when it was first heard that day | its latest readings and the messages heard that day (`21.4 °C · 56 % · battery ok · 12 messages`) | — | `model`, `id`, `channel`, `frequencyHz`, `readings` (rtl_433's fields, `-C si` units), `messages` | `device:<UTC day>:<model>[/<subtype>][/<channel>][/<id>]` |
| `station` | the name the station sends by RDS (`ZARE FM`); the row's time is when the name first arrived that day | frequency, programme type and the latest radiotext (`99.600 000 MHz · Pop music · Now playing…`) | — | `pi` (four hex digits), `frequencyHz`, `name`, `pty` (0–31), `radiotext` | `station:<UTC day>:<frequency in Hz>:<PI>` |

A new kind or a new `data` field needs no migration (`kind` is text, `data` is JSON; the antenna profile added fields this way); an older Zarescope reading a `channel`, `device` or `station` row shows it as a pass.

**Exports.** CSV has the columns `time_utc,kind,title,detail,path,data`, every field quoted, CRLF line ends (RFC 4180). JSON is an array of objects with the same fields, with `data` embedded as an object. Both follow the filter shown, newest first.

## Coming next
