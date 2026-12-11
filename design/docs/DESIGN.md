# Zarescope — Design Language v1.0

Source of truth for the UI. Values are in `tokens/zarescope.tokens.json`. This file explains how to use them.
Visual reference: the "Zarescope — Brand & Design Language" canvas (6 artboards).

## 1. Brand

- **Name:** Zarescope ("zare" = horizon in Romanian, "scope" = instrument). **Tagline:** "Listen to the sky." **Site:** zarescope.eu
- **Personality:** precise, calm, curious, nocturnal. A friendly scientific instrument, not a military gadget or a toy.
- **Logo:** *Polar Sky*. A sky plot seen from below:
  - outer ring = the horizon (0°)
  - inner ring = 45° elevation
  - tick = north
  - the pass track starts and ends on the horizon: solid = flown, dotted = predicted
  - the dot = the satellite, with a knockout gap around it
- **Logo colours:** rings use the text colour, pass and dot use Horizon Amber.
  - Dark: `#E8EBF4` / `#FFB547`
  - Light: `#121624` / `#C06A00` (`#C06A00` is for graphics only, never for text)
- **Logo files:**
  - Below 40 px, use `symbol-small-*` (the 16-grid drawing: one ring, solid track).
  - At 40 px and above, use `symbol-*`.
  - The horizontal lockup is at least 112 px wide.
- **Don't:** rotate the logo, add rings, fill the rings, add glow or gradients, remove the knockout, or colour the pass red (red means recording).
- **App icon:** background `#0E1320`, sky dome `#161C2C`, symbol at 78%. Built on Apple's 1024 template: 824 content, 100 inset, ~185 corner.

## 2. Colour

Dark is the default theme. Every token is an opaque hex value, with no alpha stacking, so each one maps 1:1 to an `ImGuiCol_` entry.

| Role | Dark | Light | Use |
|---|---|---|---|
| bg/base | #080B14 | #F4F5F9 | window background |
| bg/surface | #0E1320 | #FFFFFF | panels, bars |
| bg/raised | #161C2C | #ECEEF4 | cards, inputs, secondary buttons |
| bg/hover | #1E2538 | #E2E5EE | hover, slider/meter tracks |
| text/primary | #E8EBF4 | #121624 | |
| text/secondary | #9AA3B8 | #4A5268 | labels, units, axes |
| text/disabled | #5C6479 | #9097A8 | disabled only (exempt from AA) |
| border/subtle · strong · input | #252C40 · #343C55 · #5C6479 | #E2E5EE · #D8DCE6 · #7D8597 | input border ≥ 3:1 |
| accent (Horizon Amber) | #FFB547 | #9A5B00 | primary action, selection, plot line, focus |
| accent hover · pressed · soft | #FFC56E · #F0A030 · #2E2414 | #864F00 · #714300 · #FBF0DF | |
| on-accent | #0B0E1A | #FFFFFF | text on accent buttons |

**Status colours.** Each status has a foreground colour and a `/soft` background colour, used together in banners and chips.

| Status | Dark fg / soft | Light fg / soft | Meaning |
|---|---|---|---|
| live | #2FD4C4 / #0F2A2D | #007274 / #E0F3F3 | receiving, device streaming |
| recording | #FF5577 / #2E1420 | #C81E4A / #FBE6EC | recording in progress (REC) |
| pass-imminent | #A99BFF / #211D3D | #5B4BC4 / #EEEBFB | a pass starts soon, recorder armed |
| success | #5CD68A / #12291D | #17773F / #E3F2E8 | image decoded, saved |
| warning | #F2D04B / #2B2812 | #7A6200 / #F6F0D6 | sample drops, low SNR |
| error | #FF6A4D / #2E1712 | #C2370F / #FBE9E3 | device lost, decode failed |

**Rules:**

- Status colour is never the only signal. Always pair it with an icon or a label: REC dot plus "REC", the LIVE chip text, the banner icon.
- Warning yellow sits close to the amber accent on the dark theme. Warning must always appear with its icon and its soft background, and the accent never sits on a soft yellow background.
- Every text pair meets WCAG AA. Measured ratios are in `docs/contrast.md`.

**Waterfall / spectrum ramp "Zare Deep":**

- Stops: `#070A12 #141B3D #20306E #2A4FA0 #2A78B8 #23A3B8 #4FC9A8 #A6E28C #F2F5C8`.
- L\* rises monotonically from 3 to 95, so the ramp reads correctly for colour-blind users.
- The ramp is the same in both themes. The waterfall stays dark even in the light theme.
- Use the ready-made 256-entry LUT, interpolated in OKLab: `tokens/waterfall-lut.csv`, also in the tokens JSON.
- Mapping: the floor (default −120 dBFS) is index 0, and the ceiling (default −20 dBFS, user-adjustable) is index 255.

## 3. Typography

- **UI font:** Inter, weights 400/500/600. Mono font: JetBrains Mono, 400/500; its digits are tabular by design.
  - Both are OFL. Download the official static TTFs from rsms.me/inter and jetbrains.com/lp/mono.
- **Glyph ranges:**
  - Basic Latin, Latin-1, Latin Extended-A
  - U+0218–U+021B: Romanian Ș ș Ț ț, **comma-below**, never the cedilla forms
  - Symbols: U+2009 thin space, U+2212 minus, U+2013–2014 dashes, U+00B0 degree sign, U+2191–2193 arrows
- **Wordmark:** Space Grotesk 500. It is already outlined in the SVGs; do not load it in the app.

| Token | Font | Size/line (px) | Use |
|---|---|---|---|
| display | Inter 600 | 32/38, −1% | onboarding, empty states |
| title | Inter 600 | 22/28 | dialog titles |
| heading | Inter 600 | 17/24 | panel and card headings |
| body | Inter 400 | 15/22 | **default** |
| label | Inter 500 | 14/18 | buttons, field labels, tabs |
| caption | Inter 500 | 12/16, +6%, UPPERCASE | overlines, column headers |
| mono/freq | JB Mono 500 | 40/44 | frequency display |
| mono/freq-compact | JB Mono 500 | 30/34 | frequency in the top bar |
| mono/data | JB Mono 400 | 14/20 | table numbers, coordinates, timers |
| mono/small | JB Mono 400 | 12/16 | axis ticks |

**Size (revised 2026-11-12).** The first scale (body 13, caption 11) read too small on a 27-inch 1440p monitor at 1×, and on a 13-inch laptop. Every role moved up one clear step, and controls and rows grew to match. The Settings › Text size choice (Standard 100 %, Large 110 %, Larger 120 %) scales the whole interface on top of this, so text, controls and spacing keep their proportions.

**Number formats:**

- Frequency: `137.900 000 MHz`. MHz with 6 decimals, a thin space after the kHz group. Leading digits use text/primary, trailing zeros use text/secondary.
- Countdown: `T−04:32`, with the true minus sign.
- Altitude: `10 973 m` or `36 000 ft`, with a thin space.
- Other units: `837 km/h`, `452 kt`, `18.4 km`, `9.9 NM`, `67°`, `−42.3 dBFS`.
- Altitude, speed and distance follow Settings › Units: metric (m, km/h, km, the default), aviation (ft, kt, NM) or imperial (ft, mph, mi). Everything else stays SI.
- Units are always rendered in text/secondary.

**Retina:** load fonts at size × framebuffer scale and set `FontGlobalScale = 1/scale`.

## 4. Spacing, shape, elevation

- **Spacing (4-px base):** 2, 4, 8, 12, 16, 24, 32, 48.
  - Panel padding is 16, item spacing is 8, section gaps are 24.
- **Sizes:**
  - Controls: 36 tall (compact: 28). Table rows: 44 (compact: 40).
  - Hit area: at least 44 for standalone controls.
  - Table rows: 40 (compact: 36).
- **Radius:**
  - xs 3: meter segments, slider grab
  - sm 4: inputs, checkbox
  - md 6: buttons, tabs
  - lg 10: cards, panels
  - xl 14: dialogs
  - pill: toggles, chips
- **Borders:** 1 px. The focus ring is 2 px in focus-ring colour, offset 2 px, and shows only for keyboard navigation.
- **Elevation:** one shadow, for popups and menus only. If it can't be drawn, use a border/strong outline instead.
  - No gradients, no blur, no translucent layering, no elaborate animation.
- **Motif ("horizon rule"):** a 2-px accent line under the active tab, echoing the logo's horizon.

## 5. Components (see artboard 5)

- **Frequency display:**
  - mono/freq digits; each digit is its own hit target.
  - Scroll or ↑↓ over a digit changes that decimal place; typing enters a new value.
  - The focused digit gets a 2-px accent underline.
  - A LIVE chip sits to the right.
- **Signal meter:**
  - 30 segments (24 in the top bar), 3-px gap, radius xs.
  - Lit segments use `live`, unlit use `bg/hover`, and the peak-hold segment uses text/primary.
  - Scale labels underneath: S1…S9, +20, +40.
  - Readout: `−42.3 dBFS`, plus SNR, peak and noise.
- **Next-pass card:**
  - Caption "NEXT PASS" in pass-imminent colour, then the satellite name (heading) and frequency/mode (mono/data).
  - Countdown `T−MM:SS` in 32-px mono, in pass-imminent colour.
  - A 6-px progress bar showing time until AOS.
  - Three tiles: Max el, AOS (time · azimuth), LOS.
- **Pass polar plot:**
  - Rings at 0°, 30° and 60°, with N/E/S/W labels.
  - The track is accent-coloured: solid for flown, dotted (0.1/6) for predicted.
  - Satellite dot is accent with a knockout gap; there is a marker at AOS and a label at max elevation.
  - The plot is north-up with east on the right.
- **Aircraft row:**
  - Columns: heading arrow (rotated), callsign, altitude (ft), speed (kt), distance (km).
  - Numbers are right-aligned mono, units in secondary.
  - Selected row uses accent/soft; stale rows (more than 30 s since the last update) use text/disabled.
- **Status banner:**
  - 48 px tall, soft background with a 1-px border in the status colour.
  - Layout: icon or dot, the message, an optional progress bar (4 px) and an optional action.
  - Recording example: `● REC  Recording Meteor-M N2-4 — 7 min left  [progress]  [■ Stop recording]`.
- **Buttons:**
  - Primary: accent background, on-accent text.
  - Secondary: bg/raised background, border/strong border, text/primary.
  - Danger: error background, on-error text.
  - Disabled: text/disabled.
  - Labels use the label style; icons are 16 px with an 8-px gap.
- **Toggle:** 36×20 pill with a 14-px knob. On: accent background, on-accent knob. Off: bg/hover background, border/input border, text/secondary knob.
- **Slider:** 4-px track (bg/hover, filled part in accent) with a 14×14 grab at radius 3. The value is shown in the label row.
- **Text field:** 36 tall, bg/raised, 1-px border/input, radius 4. Units are a mono suffix.
  - Error state: border in error colour, plus an error message underneath.
- **Tabs:** label style with a 16-px icon. The active tab gets text/primary and the 2-px accent underline; inactive tabs use text/secondary.

**Icons:**

- Line icons on a 24 grid, 1.75 stroke, round caps and joins, drawn in `currentColor`. Use them at 16, 20 or 24 px.
- Set: spectrum, aircraft, satellite, log, settings, record, antenna, pass, stop, alert, check-circle, heading-arrow.
- The settings icon is a cog (six teeth, a centre hole), not sliders: it reads as "settings" at a glance (changed 2026-11-12). Icon-only buttons use the 20-px size; icons next to a label use 16.
- For ImGui, rasterize them into the font atlas in merge mode, or into a texture atlas at 2×.

## 6. Main window (artboard 6, 1440×900)

From top to bottom:

1. **Native title bar:** 28 px.
2. **Top bar (64):** logo (small symbol, 28) · frequency (mono/freq-compact) · mode segmented control · compact meter · gain · spacer · device chip · LIVE chip · settings button.
3. **Recording banner (44):** full width, shown only while recording.
4. **Body.** The main area on the left holds, from top to bottom:
   - the tabs (Spectrum / Aircraft map / Satellites / Log) with FFT info right-aligned
   - the spectrum plot (210 px, accent line and accent/soft fill, dashed marker at the tuned frequency)
   - the waterfall, filling the remaining height, with time labels on the left
   - the frequency axis

   On the right, a 420-px side panel holds Passes (live polar plot plus the list) and Aircraft (table).
5. **Status bar (28):** mono/small text — device states, coordinates, drops/CPU, UTC and local time.

## 7. Localisation (EN / RO)

- Leave about 30% slack for Romanian. For example, "Recording Meteor-M N2-4 — 7 min left" becomes "Înregistrare Meteor-M N2-4 — 7 min rămase".
- Never use fixed-width buttons for text labels. Let them grow, and truncate with an ellipsis only in banners and table cells.
- Times and numbers are not translated. Unit symbols are never translated either (m, km/h, ft, kt, NM, mph, mi), only the names of the unit systems.

## 8. Accessibility

- Text contrast is AA or better in both themes, and non-text UI is at least 3:1.
- Everything is reachable with the keyboard, with a visible focus ring.
- Status is never conveyed by colour alone.
- The waterfall ramp is safe for colour vision deficiency.
- Hit targets are at least 44 px where a control stands alone.

## 11. Menu bar, Help and About (added 2026-11-12)

- **Menu bar (macOS):** native, at the top of the screen like any Mac app's, so every command and its shortcut can be found there.
  - **Zarescope:** About, Check for Updates…, Settings… ⌘,, Hide, Hide Others, Show All, Quit ⌘Q.
  - **File:** Connect Receiver… ⇧⌘K, Open Recording… ⌘O, Start/Stop Recording ⇧⌘R, Close Receiver/Recording, Export Journal as CSV… / JSON…, Close Window ⌘W.
  - **Edit:** Undo, Redo, Cut, Copy, Paste, Select All, for the text fields.
  - **View:** the six tabs ⌘1–⌘6 (the current one checked), Bigger / Smaller / Standard Text ⌘+ ⌘- ⌘0, Dark / Light Theme, Enter Full Screen ⌃⌘F.
  - **Receiver:** Tune To › the presets, Record and Decode Passes Automatically (checked when on), Look for SatDump Again.
  - **Window:** Minimize ⌘M, Zoom, Bring All to Front.
  - **Help:** Zarescope Help ⌘?, Keyboard Shortcuts, the website, the source code, Report a Problem….
  - Items are disabled, not hidden, when they can't run; during a pass the receiver commands are disabled. Title Case in English, as macOS menus are; sentence case in Romanian.
- **Help (the last tab; ⌘?):** a reading page with one 580-px measure (about 75 characters).
  - An "On this page" rail (240 px, caption label, items in the label style) stays fixed on the left and marks the section being read with accent/soft; clicking scrolls there.
  - Sections open with 48 px above a heading and 12 below. Steps are numbered because their order matters; other lists are bullets. Label/explanation rows (180-px label) have hairlines between them.
  - The version and a Zarescope Website button close the page under a hairline.
  - Scrolls from the keyboard: arrows, Page Up/Down, Space, Home/End.
  - The text comes from `resources/help/guide.<language>.md`.
- **About Zarescope (Zarescope menu):** a 400-px modal with a 32-px padding and the lg radius, centred over the app, the rest dimmed. Close, Esc or ⌘W close it.
  - A centred column: the full logo at 80 px, "Zarescope" in the title style, the version, a faint mono build line (macOS version, arm64, Dear ImGui).
  - One sentence on what the app is, and the receive-only note with its success-coloured check.
  - "Project page" and "Copy version info" (which confirms with "Copied" and a check).
  - Under a hairline, the licence, the credits and "© 2026 Liviu Hariton and contributors" in caption-size faint text, each wrapped line centred on its own. The copyright becomes a range, such as "2026–2028", from the build year.
  - A primary Close button.

## 12. Update check (added 2026-11-12)

- **Status bar pill:** when a newer version is known, a pill follows the version in the status bar: accent text on accent/soft, a 1-px accent border, pill radius, inset 4 px from the bar's edges, in the bar's mono/small type. It says "Version 0.11.0 available" in words, so the colour is never the only signal. A click opens the download page; hover uses bg/hover and the hand cursor; a tooltip explains it.
- **Banner:** only for a check the user asked for. While it runs: neutral, "Checking…". Then: success with a check for "You have the latest version"; neutral with Download (right) and Dismiss for a newer version; warning with its icon for a failure, naming the reason. Automatic checks never show a banner.
- **Settings › Updates** (the last section): the daily-check checkbox, one secondary sentence on what is sent, then the state (the newer version in accent, or when the last check ran), then the actions: Download first when there is something to download, then Check now ("Checking…" and disabled while one runs).
- **About:** under the build line, "Version 0.11.0 is available." in accent, and a secondary Download button on its own row (the 400-px column can't hold three buttons in Romanian).

## 13. Online services (added 2026-12-10)

- **Status bar, space weather:** one more label/value pair, left of the clocks, in the bar's mono/small type: `Space weather` (text/secondary) `R0 S0 G0 · Kp 2.0` (text/primary). Disturbed (any scale ≥ 1 or Kp ≥ 5): the alert icon leads the values and both use warning. Left out when it would reach the left side. The tooltip (with the usual delay) explains R, S, G and Kp in plain words, says what they mean for reception, and gives the data's age.
- **Aircraft tab, sky check:** one row of the control height over the table and radar. Left: what adsb.lol sees and how much of it is received (Body, text/secondary); an error gets the alert icon and warning. Right: `checked 2 min ago` (mono/small, secondary), then Check now (secondary button), and Tune to ADS-B (primary) while nothing is received and the stick isn't on ADS-B. The attribution is in the row's tooltip.
- **Radar:** aircraft only adsb.lol sees are 3.5-px rings in text/disabled, 1 px, no label (busy airspace holds dozens), drawn under the received aircraft; never selectable. The radar range grows to hold them.
- **Table:** a received aircraft that adsb.lol knows shows its ICAO type after the callsign in mono/small, text/secondary; its registration is in the row's tooltip, and so is its route when adsb.im knows it (`Route OTP → IST · Bucharest → Istanbul (adsb.im)`, plus a line when adsb.im doubts it fits).
- **Radar label, routes:** a received aircraft's label gets a third line, the route's IATA codes (`OTP → IST`), only when adsb.im thinks the route fits the position. Grey rings carry their route in the tooltip only. An empty table says "No aircraft received yet." in its first row.
- **Satellites tab:** a mono/small line above the TLE line. Matches: text/secondary, with when it was checked. A catalog frequency SatNOGS doesn't list as active: the alert icon and warning. The other listed frequencies are in its tooltip.
- **Settings › Online services:** before Updates. Four checkboxes (space weather, SatNOGS, sky check, flight routes), one per service, each followed by one secondary sentence saying what it sends and whose data it is (the Updates pattern).

## 14. Website gear pages (added 2026-12-10)

zarescope.eu/gear/ (and /ro/echipament/) wears the same tokens as the app. Each page opens on a **cross-section plate**: a 1200 × 420 line drawing of the horizon, a house and where the signal comes from.
- **Colour roles in the drawings:** the antenna (what the reader sets up) in accent; transmitters, aircraft and signal paths in live; the satellite and its pass in pass, with the pass dotted as on the home page; structures in text-3 over raised; hatched ground below the horizon line in border-strong. A path that doesn't arrive is a faint dotted line ending in a small cross.
- **Tags:** JetBrains Mono 12 px, title over value, on the page ground with a border-strong hairline. The title takes its role colour; a dashed border means "lost". On the hub the tags are links, with the arrow icon. When the plate is narrower than about 940 px, the tags become a list under it with role-coloured dots. On phones the plate runs edge to edge.
- **Motion:** the only animation. Each signal path draws once, from the transmitter to the antenna (1.3 s, expo ease-out, staggered). The paths are drawn by default and stay static under reduced motion.
- **Diagrams in the text** (arm lengths, polarisation, the signal chain, the dipole, the ground plane, the V-dipole, the band ruler) sit on a surface panel with a hairline and a 14 px caption. They use the same roles, with dimension lines in text-2. Their words grow on phones so they stay near 12 px.
- **Values in the text** (lengths, dB) are set in mono, without a chip; grouped numbers use a no-break space.

## 15. Scanner tab (added 2026-12-11)

The band survey (DECISIONS.md, 2026-12-11), between Satellites and Journal (⌘5). An Operate surface built from the existing parts.

- **Controls row (control height):** the range as a segmented control on the left (PMR446 · 433 MHz · 868 MHz · Airband · Marine · VHF · UHF · Everything); Clear (secondary) and Start scan (primary) on the right. While scanning, Start becomes Stop scan (secondary, stop icon). Start is disabled while recording or while a pass holds the receiver, with the reason in its tooltip.
- **Status line (mono/small):** the range in MHz and the legend in text/secondary on the left; on the right, while scanning, "While it scans, the waterfall, listening and aircraft pause." in secondary and `Sweep 3 · step 12 of 39` in text/primary.
- **Wide spectrum:** a level gutter and grid as in the Spectrum tab (dBFS labels, border/subtle lines and frame). The highest level seen is an accent/soft fill with a 1-px text/secondary outline (so a one-pixel burst still shows); the latest sweep is the 1.5-px accent line over it. Each pixel column takes the strongest bin under it. Found signals get an 8-px text/secondary tick along the top; the selected one a dashed accent line, as the VFO. The current hop's usable width is the 2-px accent horizon rule along the top edge, moving as the receiver hops. Hover: a border/strong hairline and a tooltip with the frequency, band and both levels; a click picks the nearest signal.
- **Band strip (compact control height) under it:** bands as bg/raised blocks with a border/strong hairline and radius xs, wide bands under the narrow ones they contain; names in Label, text/secondary, centred where they fit without overlapping.
- **Signals table (compact rows):** Frequency (mono), Band (body; data, digital or encrypted bands add "· data, not heard" etc. in secondary, explained on hover), Level `+24 dB` and Heard `12×` right-aligned mono, Last heard (a live dot with "on air" in live, or "2 min ago" in secondary), and a compact secondary Listen button where there is something to hear. The selected row uses accent/soft. Empty: one secondary sentence (how to start, or that bursts need time).
- **Without a tunable source:** a recording shows one centred sentence and Connect receiver.
- **Pages:** a three-way segmented control (Bands · Channels · Devices) leads the controls row; each page's own controls follow it after a 24-px gap.
- **Channels page** (the channel watch): the list as a segmented control (PMR446 · LPD433 · Marine · Found) and Start watching (primary) / Stop watching (secondary, stop icon); a mono/small status line (span, channel count, mode, width; on the right "Tuning elsewhere ends the watch." in secondary and "2 on air" in live, or text/primary at 0).
  - **Now playing (control height):** a 4-px dot (live while on air, text/disabled otherwise), "Channel 7" in Heading, the frequency in mono/data secondary (primary for Found, which has no channel names), then "on air · 00:12" in live or "last heard 2 min ago" in secondary; Hold / Watch all and Skip / Don't skip as secondary buttons on the right. Before watching, one sentence says what the page does (warning colour when a recording doesn't cover the list).
  - **Channel tiles:** a grid that fills the width, each tile as wide as its longest frequency; bg/surface (bg/hover on hover, accent/soft when held), radius sm, a border/subtle hairline. The channel in Heading (mono/data for Found), its short frequency (`446.006 25`) in mono/small secondary, the calls counted (`4×`) top right in mono/small, or a DATA / SKIPPED caption; a 4-px level bar on a border/subtle track, from 3 dB over the channel's floor to 30 dB, live while on air and text/disabled otherwise. On air: a live hairline edge. Playing: a 2-px accent edge. Skipped: text in text/disabled. Click holds, right-click skips; the tooltip has the counts and says so.
- **Devices page** (rtl_433, DECISIONS.md 2026-12-11): the frequency as a segmented control (433.92 MHz · 868.3 MHz) and Listen for devices (primary; disabled without rtl_433, a source or room for the slice, the reason in its tooltip) / Stop listening (secondary, stop icon); a mono/small status line (the frequency and `rtl_433 25.12` in secondary; while listening, "Tuning elsewhere pauses it." in secondary and `devices 3 · messages 41` in text/primary on the right).
  - **State (control height):** listening is a 4-px live dot, "Listening" in Heading and "last message 2 min ago" (or how often sensors send) in body secondary; paused is a text/disabled dot, "Paused: 433.920 000 MHz is outside the receiver's span" in Heading warning and Tune there (secondary). Before listening, one secondary sentence says what the page does and that what is heard stays on the Mac. rtl_433 missing: one body sentence, then `brew install rtl_433` in mono/data on a bg/raised block (radius xs, control height) and Look again (secondary). rtl_433 failing: one sentence in error with its reason.
  - **Device table (compact rows, as tall as its rows, then it scrolls):** Device (body, rtl_433's model), ID (mono/data: `165 · ch 1`, an em dash when it has none), Readings (body, `21.4 °C · 56 % · battery ok`, clipped to the cell, every reading in the tooltip), SNR `19 dB` and Heard `3×` right-aligned mono, Last heard (a live dot and "just now" in live for 10 s, then "2 min ago" in secondary). Most recently heard first; header captions have tooltips.
- **Watch these** (Bands page, secondary, left of Clear) hands the voice signals found to the Channels page as Found and starts watching them.
- **Captions** are upper-cased with `upperCase()`, which handles the Romanian letters (every table now uses it).

## 16. RDS on the Spectrum tab (added 2026-12-11)

- **One row of the control height over the spectrum, only in wideband FM while the receiver runs** (the sky-check pattern, 16-px side padding, 8 px under it).
- **Left:** the station's name in Heading, text/primary, exactly as sent (RDS has the cedilla Ş, so `ŞTIRI` keeps it); then its programme type in Label, text/secondary (translated, comma-below letters); then the radiotext in Body, text/secondary, clipped at the row's free width. 12 px between the three.
- **Before the name:** "Listening for the station's name (RDS)…" in Body, text/secondary; after 15 s on one station without it, why it may not come (not sent, or too weak).
- **Right:** a live chip with a dot, "Traffic report", while one is on air; a warning chip during an alarm (or its test); then `station clock 16:05` in mono/small, text/secondary.
- **Tooltip** on the row: the whole radiotext, what RDS is, the station's code (four hex digits), whether it carries traffic reports, and its other frequencies.
- **Journal:** the kind "FM station", a live dot like the other things heard on the air; the filter adds "FM".

## 17. Map under the radar (added 2026-12-11)

- **Where.** Inside the Aircraft tab's radar panel, under everything else, only with Settings › Online services › Map on and a station set. It fills the panel (inside its 1-px border; the corners keep the panel's lg rounding) and follows the radar's range; it has no controls of its own.
- **Colour.** Every tile is recoloured to the theme: its darkness (1 − lightness) mixes bg/surface towards text/disabled at 0.8. Land stays at the surface, water and roads are faint, place names legible but quieter than the aircraft labels (accent, text/primary). No hue from the tiles survives.
- **Over it.** Rings and the axes step up from border/subtle to border/input so they stay in front; aircraft, trails, labels and the sky check's grey rings are unchanged.
- **Credit.** "© OpenStreetMap contributors" (RO: "© contribuitorii OpenStreetMap") in mono/small, text/secondary, 8 px from the bottom-right corner, on a bg/surface plate with radius xs so it reads over any tile; hover: text/primary, underline, hand cursor; click opens openstreetmap.org/copyright. Tooltip: the licence, and why tiles are missing when some couldn't be loaded.
- **Settings.** A checkbox "Map under the radar from OpenStreetMap" with one secondary sentence on what it sends (the Online services pattern).
