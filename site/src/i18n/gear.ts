// SPDX-License-Identifier: GPL-3.0-or-later
//
// The gear pages: the hub (/gear/) and one page per goal, in English and
// Romanian. Every word lives here; the components only lay it out.
//
// Facts and where they come from:
// - The dipole kit (element lengths, the 2 cm inside the base, cables,
//   mounts, "not for permanent outdoor use", SWR 5 ≈ 2.5 dB), polarisation
//   losses (20 dB crossed, 3 dB linear vs circular) and the V-dipole (120°,
//   horizontal, arms north–south, about 53.4 cm): RTL-SDR Blog,
//   "Using our new dipole antenna kit" and "Simple NOAA/Meteor weather
//   satellite antenna: a 137 MHz V-dipole".
// - The V3/V4 bias tee (4.5 V, up to 180 mA, only into powered devices):
//   RTL-SDR Blog's V4 page.
// - Quarter-wave lengths: 299.79 / f(MHz) / 4 metres. Radio horizon:
//   d ≈ 4.12 (√h₁ + √h₂) km, heights in metres (standard 4/3-earth model).
// - Cable losses: rounded from typical manufacturers' datasheets.
// - What Zarescope is tested with: the V4 set from eMAG (its listing's
//   contents: V4, the dipole kit above, RG174 cables, tripod, suction cup);
//   what was checked live: docs/MILESTONES.md (M1, M2: 2026-12-10, gain
//   12.5 dB clean, automatic gain clipped 48–73 % of samples on strong FM).
// - Band plans: PMR446 (16 analogue channels, 446.00625–446.19375 MHz,
//   ECC Decision (15)05), LPD433 (69 channels, 433.075–434.775 MHz),
//   SRD 863–870 MHz, marine VHF channel 16 on 156.800 MHz.
//
// Inline markup in text: [label](url) for a link, `text` for a value.

import type { Lang } from "./ui";

export type GearPageId = "gear" | "gear-fm-airband" | "gear-aircraft" | "gear-satellites" | "gear-scanning";
export type SceneId = "overview" | "fm" | "aircraft" | "satellites" | "scanning";
export type FigureId = "lengths" | "polarisation" | "chain" | "dipole" | "ground-plane" | "v-dipole" | "bands";

export type Block =
  | { p: string }
  | { list: string[] }
  | { table: { head: string[]; rows: string[][] } }
  | { figure: FigureId; caption: string; labels?: string[] }
  | { note: string; label: string };

export interface Section { id: string; title: string; blocks: Block[] }
export interface Tag { title: string; sub: string; href?: GearPageId }
export interface GearContent {
  title: string;
  description: string;
  crumb: string;
  h1: string;
  lede: string;
  scene: SceneId;
  sceneAlt: string;
  tags: Tag[];
  caption: string;
  sections: Section[];
}

const dipoleGuide = "https://www.rtl-sdr.com/using-our-new-dipole-antenna-kit/";
const vDipoleGuide = "https://www.rtl-sdr.com/simple-noaameteor-weather-satellite-antenna-137-mhz-v-dipole/";
const v4Page = "https://www.rtl-sdr.com/v4/";
// The set the project bought (a plain product link: no price, no affiliate code).
const ourKit = "https://www.emag.ro/set-dispozitiv-analiza-spectru-rtl-sdr-blog-v4-tuner-r828d-tcxo-1ppm-sdr-receptie-semnal-rf-scanner-radio-identificare-transmisii-wireless-kit-antena-cablu-3-metri-2-protectii-rfid-undershop-432411186/pd/DFHNPF3BM/";

const en: Record<GearPageId, GearContent> & { ui: { gear: string; onThisPage: string; goals: string; more: string; basics: string; basicsSub: string } } = {
  ui: { gear: "Gear", onThisPage: "On this page", goals: "Pick what you want to receive", more: "More gear", basics: "Basics for every antenna", basicsSub: "lengths · cable · amplifiers · safety" },

  gear: {
    title: "Antennas and gear",
    description: "Which antenna for FM, air traffic, aircraft at 1090 MHz, Meteor weather satellites and nearby signals: lengths, which way up, where to put it, cables, amplifiers and filters.",
    crumb: "Gear",
    h1: "Antennas and gear",
    lede: "The stick is the easy part. What you receive depends mostly on the antenna: how long its arms are, which way up it stands, and where you put it. Start from what you want to hear.",
    scene: "overview",
    sceneAlt: "A house with an antenna on the horizon. An FM mast stands on a far hill, an aircraft flies high on the right, a weather satellite crosses overhead, and a neighbour's sensor sits close by. A line runs from each to the antenna.",
    tags: [
      { title: "FM and airband", sub: "88–137 MHz · towers and aircraft", href: "gear-fm-airband" },
      { title: "Aircraft", sub: "1090 MHz · line of sight", href: "gear-aircraft" },
      { title: "Weather satellites", sub: "137.9 MHz · overhead", href: "gear-satellites" },
      { title: "Nearby signals", sub: "433–868 MHz · next door", href: "gear-scanning" },
    ],
    caption: "Every signal arrives from its own direction and distance. That decides the antenna and where it goes.",
    sections: [
      {
        id: "kit", title: "The kit you probably have",
        blocks: [
          { p: "Most sticks come with the RTL-SDR Blog dipole kit, and it is enough for everything on these pages. It holds two long telescopic arms (`23 cm` to `1 m`), two short ones (`5` to `13 cm`), a base with `60 cm` of thin cable, a `3 m` extension, a small tripod and a suction cup for a window." },
          { p: "Each arm also has about `2 cm` of metal hidden inside the base: add it when you measure. The long arms cover FM, air traffic and satellites; the short ones cover walkie-talkies, sensors and aircraft at 1090 MHz. RTL-SDR Blog explains the kit in detail in [its dipole guide](" + dipoleGuide + ")." },
          { note: "The kit isn't made to stay outdoors: it isn't waterproof and it isn't grounded against lightning. Put it outside for a session, then bring it in.", label: "Careful" },
        ],
      },
      {
        id: "tested-with", title: "What Zarescope is tested with",
        blocks: [
          { p: "Zarescope is built and checked with exactly this kit: an RTL-SDR Blog V4 with its dipole, [the set we bought on eMAG](" + ourKit + "). Nothing on these pages assumes better gear." },
          { table: { head: ["Part", "What it is"], rows: [
            ["Receiver", "RTL-SDR Blog V4: R828D tuner, `1 ppm` TCXO, bias tee, SMA socket, aluminium case"],
            ["Antenna", "the kit's dipole: two arms of `23 cm` to `1 m`, two of `5` to `13 cm`, a base with `60 cm` of RG174 cable"],
            ["Cable and mounts", "a `3 m` RG174 extension, a small flexible tripod, a suction cup for a window"],
            ["Computer", "MacBook Air M4, macOS"],
          ] } },
          { p: "Checked live so far, indoors with the dipole at a window: the spectrum, the waterfall and FM listening, clean at a gain of `12.5 dB`. On a strong station, automatic gain overloaded the stick (most samples clipped), which is why Zarescope warns when it happens. Aircraft, a real Meteor pass and the scanner are next; this list grows as each is checked." },
          { p: "The V4 is no longer made, so the set may disappear from shops. The V3 works the same in Zarescope and is the one to buy today: see [what you need](/download/#req)." },
        ],
      },
      {
        id: "length", title: "How long the arms should be",
        blocks: [
          { p: "A dipole works best when each arm is a quarter of the wavelength. In centimetres that is about `7 500 ÷ frequency in MHz`. The exact length isn't critical for listening: RTL-SDR Blog measured that even a poor match costs only about `2.5 dB`." },
          { figure: "lengths", caption: "Each arm, to scale, for the things on these pages. The higher the frequency, the shorter the antenna.", labels: ["FM radio", "airband", "Meteor", "PMR446", "aircraft"] },
          { table: { head: ["To receive", "Frequency", "Each arm"], rows: [
            ["FM radio", "88–108 MHz", "about 75 cm"],
            ["Air traffic voice", "118–137 MHz", "about 60 cm"],
            ["Meteor-M satellites", "137.9 MHz", "about 53 cm"],
            ["Sensors, LPD433", "433.9 MHz", "17.3 cm"],
            ["PMR446 walkie-talkies", "446.1 MHz", "16.8 cm"],
            ["Sensors, smart meters", "868 MHz", "8.6 cm"],
            ["Aircraft (ADS-B)", "1090 MHz", "6.9 cm"],
          ] } },
        ],
      },
      {
        id: "polarisation", title: "Which way up",
        blocks: [
          { p: "Radio waves have a direction, called polarisation. A vertical antenna hears vertical waves; turned flat, it loses about `20 dB`, a hundredth of the signal. Most transmitters on the ground and in aircraft are vertical, so the antenna stands upright." },
          { figure: "polarisation", caption: "Same signal, same antenna: upright it hears the vertical wave fully, flat it hears about a hundredth of it.", labels: ["vertical wave", "upright", "flat", "−20 dB"] },
          { p: "Satellites are different: their signal turns as it travels (circular polarisation). Any flat antenna then loses only about `3 dB`, half the signal, and gains something better: it ignores most of the vertical signals from the ground. That is why the satellite antenna lies flat." },
        ],
      },
      {
        id: "placement", title: "Where to put it",
        blocks: [
          { p: "Placement does more than any antenna you can buy. In order of what helps most:" },
          { list: [
            "Higher. Every floor and every metre above the roofs pushes the horizon further away.",
            "Outside, or at least at a window. Walls, concrete and roofs absorb signal, and coated double glazing can block it almost entirely.",
            "Away from noise. Computers, USB hubs, LED lamps and phone chargers spray interference; keep the antenna a metre or two away from them.",
            "Away from metal. Gutters, railings and radiators bend and block the signal near the antenna.",
          ] },
          { p: "If the antenna is far from the Mac, move the stick to the antenna with a USB extension cable instead of running a long thin antenna cable: USB carries the signal without loss." },
        ],
      },
      {
        id: "cable", title: "Cable",
        blocks: [
          { p: "Every antenna cable loses signal, and the loss grows with the frequency. `3 dB` lost is half the signal. Rounded values for 10 metres of cable:" },
          { table: { head: ["Cable", "At 100 MHz", "At 1090 MHz"], rows: [
            ["RG174 (the kit's thin cable)", "about 3 dB", "about 10 dB"],
            ["RG58", "about 1.6 dB", "about 7 dB"],
            ["RG6 (satellite TV cable)", "about 0.7 dB", "about 2 dB"],
            ["LMR-400", "about 0.4 dB", "about 1.4 dB"],
          ] } },
          { p: "For FM and air traffic the kit's cable is fine. For aircraft at 1090 MHz its `3 m` extension alone loses about half the signal: keep the cable short, or use thicker cable. RG6 is cheap and good; it needs F connectors and an adapter to the stick's SMA socket." },
        ],
      },
      {
        id: "amplifiers", title: "Amplifiers and filters",
        blocks: [
          { p: "A low-noise amplifier (LNA) helps when the cable is long or the signal weak. It belongs at the antenna end, before the cable loses anything; at the stick end it only amplifies what is already lost." },
          { figure: "chain", caption: "The amplifier goes at the antenna, so the cable's loss comes after it. The stick powers it through the cable.", labels: ["antenna", "LNA", "long cable", "stick", "Mac", "4.5 V up the cable"] },
          { p: "The RTL-SDR Blog V3 and V4 can power an amplifier through the antenna cable (the bias tee: `4.5 V`, up to `180 mA`, per [RTL-SDR Blog](" + v4Page + ")). In Zarescope it is Bias-tee in the receiver panel, off until you turn it on." },
          { note: "Turn the bias tee on only with an amplifier or an active antenna attached. Some antennas are a short circuit for direct current (folded dipoles, many loops and helices), and powering them can damage the stick.", label: "Careful" },
          { p: "A filter keeps strong signals out of the stick. Near an FM transmitter, an FM band-stop filter (for example RTL-SDR Blog's) stops the FM band from overloading everything else. For aircraft and satellites there are amplifiers with a filter built in for one band: RTL-SDR Blog's 1090 MHz ADS-B LNA, Nooelec's SAWbird+ NOAA for 137 MHz. When Zarescope shows the overload warning, lower the gain first; a filter is the next step." },
        ],
      },
      {
        id: "safety", title: "Outdoors, safely",
        blocks: [
          { list: [
            "Never put an antenna near power lines, and never climb onto a roof alone or in wind.",
            "A permanent outdoor antenna needs a weatherproof build and lightning protection: a grounding block on the cable where it enters the house, connected to earth. In a storm, disconnect it.",
            "Seal outdoor connectors with self-amalgamating tape; water in a connector slowly ruins the cable.",
            "Zarescope only receives, and so do these antennas: never connect a transmitter to the kit.",
          ] },
        ],
      },
    ],
  },

  "gear-fm-airband": {
    title: "Antenna for FM radio and air traffic",
    description: "Set the dipole kit for FM radio (88–108 MHz) and air traffic voice (118–137 MHz, AM): arm lengths, vertical or horizontal, where to place it, and what to do when FM is too strong.",
    crumb: "88–137 MHz",
    h1: "FM radio and air traffic",
    lede: "The two easiest signals. FM stations are strong almost everywhere; pilots and controllers talk in short bursts on 118–137 MHz. The kit's long arms, pulled out and stood upright, do both.",
    scene: "fm",
    sceneAlt: "A house with an upright antenna at a window. An FM mast stands on a hill far to the left; an aircraft flies over the right with a line down to the antenna; a building sits between the mast and the house.",
    tags: [
      { title: "Upright dipole", sub: "long arms · 60–75 cm each" },
      { title: "FM mast", sub: "88–108 MHz · tens of km" },
      { title: "Aircraft in flight", sub: "118–137 MHz AM · far from altitude" },
      { title: "Buildings", sub: "reflect and weaken, rarely block FM" },
    ],
    caption: "FM comes from a few big masts and is strong. Air traffic comes from aircraft high up, so it carries far; ground stations at an airport reach only a few tens of km.",
    sections: [
      {
        id: "antenna", title: "The antenna",
        blocks: [
          { p: "Use the kit's long arms. For FM pull each to about `73 cm` (with the `2 cm` inside the base, `75 cm`); for air traffic to about `58 cm`. One setting in between, about `65 cm`, works for both." },
          { figure: "dipole", caption: "The kit dipole stood upright, set for air traffic. For FM, pull each arm out to about 73 cm.", labels: ["58 cm", "+ 2 cm in the base", "each arm", "upright"] },
          { p: "Air traffic is vertical, so the antenna stands upright. FM broadcasters in Europe often transmit horizontally or both ways: if a station is weak, try the antenna flat as well. RTL-SDR Blog notes the arm on the cable's centre conductor works slightly better pointing up." },
        ],
      },
      {
        id: "placement", title: "Where to put it",
        blocks: [
          { p: "For FM, almost anywhere works; a window towards the nearest mast gives the cleanest sound. For air traffic, height and a view of the sky matter more: aircraft are heard from far away, often more than 100 km at cruising altitude, but the antenna has to see them." },
          { p: "To hear the tower, ground control or the weather broadcast of an airport, you need to be within a few tens of km of it with a clear view in its direction." },
        ],
      },
      {
        id: "overload", title: "When FM is too strong",
        blocks: [
          { p: "Near a big FM mast the stick can overload: stations appear where they shouldn't, often right in the air band, and Zarescope shows its overload warning. In that order:" },
          { list: [
            "Lower the gain until the warning goes away.",
            "Move or turn the antenna; a few metres change a lot.",
            "Add an FM band-stop filter between antenna and stick. It removes 88–108 MHz and lets air traffic through.",
          ] },
        ],
      },
      {
        id: "zarescope", title: "In Zarescope",
        blocks: [
          { list: [
            "FM radio preset: wide FM, with the European de-emphasis. Click a bright band in the waterfall to hear that station.",
            "Airband (AM) preset: AM on 118.1 MHz. Conversations are short, so set the squelch just above the noise: silence stays silent and a voice opens it.",
            "Air traffic frequencies are listed for each airport in its published aeronautical information; your national aviation authority publishes them.",
          ] },
        ],
      },
      {
        id: "better", title: "Better antennas",
        blocks: [
          { p: "A discone, a wideband vertical antenna shaped like an umbrella over a cone, covers all of this and much more without any adjustment, and is the usual choice for a fixed outdoor antenna. For air traffic alone, a quarter-wave ground plane cut for 125 MHz (a `60 cm` vertical rod and four `60 cm` rods sloping down) is a cheap and effective build." },
        ],
      },
    ],
  },

  "gear-aircraft": {
    title: "Antenna for aircraft (ADS-B, 1090 MHz)",
    description: "How to receive aircraft on 1090 MHz: a short vertical antenna, as high as possible, with short cable. Lengths, a ground-plane you can build, amplifiers, and how far you can expect to see.",
    crumb: "1090 MHz",
    h1: "Aircraft overhead",
    lede: "Aircraft send their position on 1090 MHz, in a straight line. The antenna doesn't need to be clever; it needs to see the horizon. Height beats everything else.",
    scene: "aircraft",
    sceneAlt: "A house with a short antenna on a mast above the roof. A line of sight runs to an aircraft high on the right; a second aircraft, lower and further away, is hidden behind a hill; an antenna inside the house has its view blocked by a building.",
    tags: [
      { title: "Vertical, 6.9 cm", sub: "quarter wave · above the roof" },
      { title: "Airliner · 11 000 m", sub: "in sight up to about 450 km" },
      { title: "Behind a hill", sub: "hills and the horizon hide it" },
      { title: "Indoors, by a window", sub: "walls and roofs cost range" },
    ],
    caption: "The range is set by the horizon: about 4.1 × (√antenna height + √aircraft height) km, with the heights in metres.",
    sections: [
      {
        id: "antenna", title: "The antenna",
        blocks: [
          { p: "Aircraft transmit from vertical antennas, so yours stands upright. With the kit, use the short arms pushed all the way in: about `5 cm` plus the `2 cm` inside the base, close to the `6.9 cm` quarter wave of 1090 MHz." },
          { p: "The next step is easy to build: a quarter-wave ground plane. One `6.9 cm` wire stands straight up from a chassis connector, and four `6.9 cm` wires slope down at about 45°. It needs no tuning and works well on a mast." },
          { figure: "ground-plane", caption: "A ground plane for 1090 MHz: one vertical element and four sloping radials, all 6.9 cm, on a panel connector.", labels: ["6.9 cm", "4 × 6.9 cm", "about 45°", "to the stick"] },
          { p: "The best are commercial 1090 MHz collinear antennas, a fibreglass tube about half a metre long (for example FlightAware's): several stacked elements that favour the horizon, where the distant aircraft are." },
        ],
      },
      {
        id: "placement", title: "Where to put it",
        blocks: [
          { p: "As high as you can, with as much open horizon as you can. Indoors by a window you will see aircraft within a few tens of km, mostly in the window's direction. In an attic under tiles, more; under a metal roof or foil insulation, almost nothing. On a mast above the roof, a few hundred km." },
          { table: { head: ["Antenna height", "Aircraft at 3 000 m", "Aircraft at 11 000 m"], rows: [
            ["2 m (a window)", "about 230 km", "about 440 km"],
            ["10 m (a roof)", "about 240 km", "about 450 km"],
            ["30 m (a tower)", "about 250 km", "about 455 km"],
          ] } },
          { p: "These are the geometric limits over flat ground. Hills, buildings and trees cut them, and in practice a home station reaches 150–300 km in its open directions." },
        ],
      },
      {
        id: "cable", title: "Cable and amplifier",
        blocks: [
          { p: "At 1090 MHz cable losses are large: the kit's thin cable loses about `1 dB` per metre. Keep it under a couple of metres, put the stick at the antenna on a USB extension, or use RG6 or LMR-400 for long runs." },
          { p: "A 1090 MHz amplifier with a built-in filter (RTL-SDR Blog's ADS-B LNA, for example) at the antenna, powered by the bias tee, makes up for a long cable and keeps phone masts and other strong signals out." },
        ],
      },
      {
        id: "zarescope", title: "In Zarescope",
        blocks: [
          { list: [
            "Aircraft (ADS-B) preset: 1090 MHz, 2 MS/s and the tuner's highest gain; the Aircraft tab opens.",
            "Not sure anything is flying? Turn on the sky check (Settings › Online services): it shows how many aircraft adsb.lol sees around you, and how many you receive.",
            "Few received, many seen: it is the antenna, its place or the cable, in that order.",
          ] },
        ],
      },
    ],
  },

  "gear-satellites": {
    title: "Antenna for Meteor-M weather satellites (137 MHz)",
    description: "Build a V-dipole for Meteor-M LRPT on 137.9 MHz from the kit: 53 cm arms, 120° apart, flat, pointing north–south. Where to put it, what helps, and better antennas.",
    crumb: "137.9 MHz",
    h1: "Weather satellites",
    lede: "Meteor-M satellites pass about 830 km overhead, north to south, a few times a day, sending pictures of the Earth on 137.9 MHz. Laid flat in a V and pointed north–south, the kit dipole catches them.",
    scene: "satellites",
    sceneAlt: "A V-shaped antenna lies flat in a garden under open sky. A satellite crosses overhead on an arc from one horizon to the other; trees and a house block the lowest part of the sky near the horizon.",
    tags: [
      { title: "V-dipole, flat", sub: "53 cm arms · 120° · north–south" },
      { title: "Meteor-M N2-4", sub: "137.9 MHz · about 830 km up" },
      { title: "Low sky", sub: "below 20° trees and roofs block" },
      { title: "One pass", sub: "about 10–15 minutes overhead" },
    ],
    caption: "A pass crosses from one horizon to the other. The higher it climbs, the closer and stronger it is: the best pictures come from passes high in the sky.",
    sections: [
      {
        id: "v-dipole", title: "The V-dipole",
        blocks: [
          { p: "Pull both long arms out to about `53 cm`, open them to `120°`, and lay the antenna flat, facing the sky. Turn it so the two arms point along the north–south line, the way the satellites travel. The design is explained in [RTL-SDR Blog's V-dipole guide](" + vDipoleGuide + ")." },
          { figure: "v-dipole", caption: "Seen from above: arms of 53 cm, 120° apart, along the north–south line. Seen from the side: flat, a little off the ground.", labels: ["53 cm", "120°", "N", "S", "from above", "from the side", "flat"] },
          { p: "Lying flat, it hears the sky in a broad pattern above, in front and behind, which is where a north–south pass goes. It loses about half of the satellite's circular signal, but ignores most of the vertical signals from the ground, which matters more near a city." },
        ],
      },
      {
        id: "placement", title: "Where to put it",
        blocks: [
          { list: [
            "Outside, under open sky: a garden, a balcony, a flat roof. Indoors rarely works at 137 MHz.",
            "A metre or so above the ground or the roof, away from walls and metal.",
            "Watch the low sky in the direction of the pass. Zarescope's minimum pass elevation (20° by default) skips passes that stay hidden behind roofs and trees.",
          ] },
          { p: "Higher passes give cleaner pictures. With a V-dipole, passes above about 40° usually decode well; low ones may give a partial image or none." },
        ],
      },
      {
        id: "extras", title: "What helps",
        blocks: [
          { list: [
            "A stick with a TCXO, a temperature-stable clock (the RTL-SDR Blog V3 and V4 have one): the signal is narrow and a drifting stick loses it as it warms up.",
            "Short or thick cable, as for any weak signal.",
            "Near FM transmitters or busy radio sites: an amplifier with a 137 MHz filter at the antenna (Nooelec's SAWbird+ NOAA, for example), powered by the bias tee.",
          ] },
        ],
      },
      {
        id: "better", title: "Better antennas",
        blocks: [
          { p: "Antennas made for circular polarisation hear the whole signal and the low sky better. The quadrifilar helix (QFH), four twisted loops on a mast, and the turnstile, two crossed dipoles over a reflector, are both popular builds, with many guides online. Built carefully, either beats the V-dipole on low passes; built roughly, the V-dipole often wins." },
        ],
      },
      {
        id: "zarescope", title: "In Zarescope",
        blocks: [
          { list: [
            "The Satellites tab lists the passes for your location, with a countdown and the path across the sky.",
            "Turn on automatic recording: at each pass Zarescope tunes, records and gives the receiver back; SatDump then turns the recording into pictures.",
            "The frequency comes from Zarescope's catalog: Meteor satellites have changed frequency before, and the catalog check (Settings › Online services) warns when SatNOGS doesn't list it as active.",
          ] },
        ],
      },
    ],
  },

  "gear-scanning": {
    title: "Antenna for nearby signals: walkie-talkies, sensors",
    description: "Which antenna to explore signals near you: PMR446 walkie-talkies, 433 and 868 MHz weather stations and sensors, marine and amateur radio. Bands, lengths, and what you may listen to.",
    crumb: "433–868 MHz",
    h1: "Signals next door",
    lede: "Around you, small devices talk in short bursts: walkie-talkies, weather stations, car keys, doorbells, meters. They are close and weak, and spread over many bands, so here a wideband antenna beats a tuned one.",
    scene: "scanning",
    sceneAlt: "A house with a cone-shaped wideband antenna on the roof. Nearby, a person holds a walkie-talkie, a weather sensor stands in the neighbour's garden, and a car is parked in the street; short lines join each to the antenna.",
    tags: [
      { title: "Discone on the roof", sub: "wideband · no tuning" },
      { title: "Walkie-talkie", sub: "PMR446 · 446.0–446.2 MHz" },
      { title: "Weather station", sub: "433.92 MHz · a burst a minute" },
      { title: "Car keys, tyre sensors", sub: "433.92 MHz · brief" },
    ],
    caption: "These transmitters are small and low-powered: expect hundreds of metres, a few km at most. The antenna only has to be reasonably clear and wideband.",
    sections: [
      {
        id: "bands", title: "What is out there",
        blocks: [
          { figure: "bands", caption: "Where the common signals sit between 80 MHz and 1.1 GHz. Short-range devices cluster around 433 and 868 MHz.", labels: ["FM", "airband", "Meteor", "marine", "2 m", "70 cm", "PMR446", "433", "868", "ADS-B"] },
          { table: { head: ["What", "Where (Europe)", "How it sounds"], rows: [
            ["PMR446 walkie-talkies", "446.00625–446.19375 MHz, 16 channels", "narrow FM voice; digital ones only buzz"],
            ["LPD433 handhelds", "433.075–434.775 MHz, 69 channels", "narrow FM voice"],
            ["Weather stations, thermometers, doorbells, car keys, tyre sensors", "433.92 MHz", "short data bursts"],
            ["Meters, alarms, smart-home sensors", "863–870 MHz", "short data bursts"],
            ["Marine VHF", "156–162 MHz, calling on 156.800 MHz", "narrow FM voice, near coasts and rivers"],
            ["Radio amateurs", "144–146 MHz, 430–440 MHz", "narrow FM voice, repeaters, data"],
          ] } },
        ],
      },
      {
        id: "antenna", title: "The antenna",
        blocks: [
          { p: "For one band, tune the kit: the short arms pulled fully out, about `14 cm` plus the `2 cm` inside the base, sit right on 433–446 MHz; for 868 MHz push them to about `7 cm`. Stand it upright: handhelds and sensors are vertical." },
          { p: "For exploring, a discone is the classic: one antenna from about 25 MHz to well over 1 GHz, vertical, no adjustment. Indoors it works for nearby signals; on the roof it hears much further." },
        ],
      },
      {
        id: "listening", title: "Finding and listening",
        blocks: [
          { list: [
            "PMR446 walkie-talkies preset: narrow FM on channel 1. The whole PMR446 band fits in the waterfall at once; when someone talks, a line appears on their channel.",
            "Set the squelch just above the noise, so the speaker stays quiet between transmissions.",
            "Sensors show as short dashes in the waterfall around 433.92 MHz, a burst every minute or so. Their data is digital: you see it, you don't hear words.",
          ] },
          { note: "Listening rules differ between countries. In many you may listen, but not record, pass on or use what you hear from private conversations. Check yours. Zarescope only receives, and never decodes encrypted communications.", label: "Careful" },
        ],
      },
    ],
  },
};

const ro: typeof en = {
  ui: { gear: "Echipament", onThisPage: "Pe această pagină", goals: "Alege ce vrei să recepționezi", more: "Mai mult despre echipament", basics: "Bazele, pentru orice antenă", basicsSub: "lungimi · cablu · amplificatoare · siguranță" },

  gear: {
    title: "Antene și echipament",
    description: "Ce antenă pentru FM, trafic aerian, avioane pe 1090 MHz, sateliții meteo Meteor și semnalele din jur: lungimi, poziție, unde o pui, cabluri, amplificatoare și filtre.",
    crumb: "Echipament",
    h1: "Antene și echipament",
    lede: "Stickul e partea ușoară. Ce recepționezi depinde mai ales de antenă: cât de lungi îi sunt brațele, cum stă și unde o pui. Pornește de la ce vrei să asculți.",
    scene: "overview",
    sceneAlt: "O casă cu o antenă, la orizont. Un pilon FM stă pe un deal îndepărtat, un avion zboară sus în dreapta, un satelit meteo trece pe deasupra, iar senzorul unui vecin e aproape. Câte o linie pleacă de la fiecare spre antenă.",
    tags: [
      { title: "FM și trafic aerian", sub: "88–137 MHz · piloni și avioane", href: "gear-fm-airband" },
      { title: "Avioane", sub: "1090 MHz · în linie dreaptă", href: "gear-aircraft" },
      { title: "Sateliți meteo", sub: "137,9 MHz · deasupra", href: "gear-satellites" },
      { title: "Semnale din jur", sub: "433–868 MHz · la vecini", href: "gear-scanning" },
    ],
    caption: "Fiecare semnal vine din altă direcție și de la altă distanță. Asta decide antena și locul ei.",
    sections: [
      {
        id: "kit", title: "Kitul pe care probabil îl ai",
        blocks: [
          { p: "Cele mai multe stickuri vin cu kitul de dipol RTL-SDR Blog și e de ajuns pentru tot ce e pe aceste pagini. Are două brațe telescopice lungi (`23 cm` până la `1 m`), două scurte (`5` până la `13 cm`), o bază cu `60 cm` de cablu subțire, o prelungire de `3 m`, un trepied mic și o ventuză pentru geam." },
          { p: "Fiecare braț mai are aproximativ `2 cm` de metal ascuns în bază: adaugă-i când măsori. Brațele lungi acoperă FM, traficul aerian și sateliții; cele scurte, stațiile portabile, senzorii și avioanele pe 1090 MHz. RTL-SDR Blog explică pe larg kitul în [ghidul său despre dipol](" + dipoleGuide + ")." },
          { note: "Kitul nu e făcut să stea afară: nu e impermeabil și nu e protejat la trăsnet. Scoate-l afară pentru o sesiune, apoi adu-l înapoi.", label: "Atenție" },
        ],
      },
      {
        id: "tested-with", title: "Cu ce e testat Zarescope",
        blocks: [
          { p: "Zarescope e construit și verificat exact cu acest kit: un RTL-SDR Blog V4 cu dipolul lui, [setul cumpărat de noi de pe eMAG](" + ourKit + "). Nimic de pe aceste pagini nu presupune echipament mai bun." },
          { table: { head: ["Piesa", "Ce este"], rows: [
            ["Receptorul", "RTL-SDR Blog V4: tuner R828D, TCXO de `1 ppm`, bias tee, mufă SMA, carcasă de aluminiu"],
            ["Antena", "dipolul din kit: două brațe de `23 cm` până la `1 m`, două de `5` până la `13 cm`, o bază cu `60 cm` de cablu RG174"],
            ["Cablu și suporturi", "o prelungire RG174 de `3 m`, un trepied mic flexibil, o ventuză pentru geam"],
            ["Calculatorul", "MacBook Air M4, macOS"],
          ] } },
          { p: "Verificat live până acum, în casă, cu dipolul la geam: spectrul, waterfall-ul și ascultarea FM, curată la un câștig de `12,5 dB`. Pe un post puternic, câștigul automat a suprasolicitat stickul (cele mai multe eșantioane tăiate), de aceea Zarescope avertizează când se întâmplă. Urmează avioanele, un pasaj Meteor real și scanerul; lista crește pe măsură ce fiecare e verificat." },
          { p: "V4 nu se mai fabrică, așa că setul poate dispărea din magazine. V3 merge la fel în Zarescope și e cel de cumpărat azi: vezi [ce îți trebuie](/ro/descarca/#req)." },
        ],
      },
      {
        id: "length", title: "Cât de lungi să fie brațele",
        blocks: [
          { p: "Un dipol merge cel mai bine când fiecare braț are un sfert din lungimea de undă. În centimetri, asta înseamnă aproximativ `7 500 ÷ frecvența în MHz`. Lungimea exactă nu e critică la recepție: RTL-SDR Blog a măsurat că și o potrivire slabă costă doar în jur de `2,5 dB`." },
          { figure: "lengths", caption: "Fiecare braț, la scară, pentru ce e pe aceste pagini. Cu cât frecvența e mai mare, cu atât antena e mai scurtă.", labels: ["radio FM", "aviație", "Meteor", "PMR446", "avioane"] },
          { table: { head: ["Ca să recepționezi", "Frecvența", "Fiecare braț"], rows: [
            ["Radio FM", "88–108 MHz", "în jur de 75 cm"],
            ["Trafic aerian (voce)", "118–137 MHz", "în jur de 60 cm"],
            ["Sateliții Meteor-M", "137,9 MHz", "în jur de 53 cm"],
            ["Senzori, LPD433", "433,9 MHz", "17,3 cm"],
            ["Stații PMR446", "446,1 MHz", "16,8 cm"],
            ["Senzori, contoare inteligente", "868 MHz", "8,6 cm"],
            ["Avioane (ADS-B)", "1090 MHz", "6,9 cm"],
          ] } },
        ],
      },
      {
        id: "polarisation", title: "Cum stă antena",
        blocks: [
          { p: "Undele radio au o direcție, numită polarizare. O antenă verticală aude undele verticale; culcată, pierde în jur de `20 dB`, adică o sutime din semnal. Cele mai multe emițătoare de la sol și din avioane sunt verticale, așa că antena stă în picioare." },
          { figure: "polarisation", caption: "Același semnal, aceeași antenă: în picioare aude unda verticală întreagă, culcată aude cam o sutime din ea.", labels: ["undă verticală", "în picioare", "culcată", "−20 dB"] },
          { p: "Sateliții sunt altfel: semnalul lor se rotește pe drum (polarizare circulară). O antenă culcată pierde atunci doar în jur de `3 dB`, jumătate din semnal, și câștigă ceva mai bun: ignoră majoritatea semnalelor verticale de la sol. De aceea antena pentru sateliți stă culcată." },
        ],
      },
      {
        id: "placement", title: "Unde o pui",
        blocks: [
          { p: "Locul contează mai mult decât orice antenă poți cumpăra. În ordinea în care ajută:" },
          { list: [
            "Mai sus. Fiecare etaj și fiecare metru deasupra acoperișurilor împinge orizontul mai departe.",
            "Afară sau măcar la geam. Pereții, betonul și acoperișurile absorb semnalul, iar geamul termopan tratat îl poate opri aproape de tot.",
            "Departe de zgomot. Calculatoarele, hub-urile USB, becurile LED și încărcătoarele împrăștie interferențe; ține antena la un metru-doi de ele.",
            "Departe de metal. Burlanele, balustradele și caloriferele deviază și blochează semnalul lângă antenă.",
          ] },
          { p: "Dacă antena e departe de Mac, du stickul lângă antenă cu un prelungitor USB în loc să tragi un cablu de antenă lung și subțire: prin USB semnalul nu se pierde." },
        ],
      },
      {
        id: "cable", title: "Cablul",
        blocks: [
          { p: "Orice cablu de antenă pierde semnal, iar pierderea crește cu frecvența. `3 dB` pierduți înseamnă jumătate din semnal. Valori rotunjite pentru 10 metri de cablu:" },
          { table: { head: ["Cablu", "La 100 MHz", "La 1090 MHz"], rows: [
            ["RG174 (cablul subțire din kit)", "în jur de 3 dB", "în jur de 10 dB"],
            ["RG58", "în jur de 1,6 dB", "în jur de 7 dB"],
            ["RG6 (cablu de TV prin satelit)", "în jur de 0,7 dB", "în jur de 2 dB"],
            ["LMR-400", "în jur de 0,4 dB", "în jur de 1,4 dB"],
          ] } },
          { p: "Pentru FM și trafic aerian, cablul din kit e în regulă. Pentru avioane pe 1090 MHz, doar prelungirea de `3 m` pierde cam jumătate din semnal: ține cablul scurt sau folosește unul mai gros. RG6 e ieftin și bun; are nevoie de mufe F și de un adaptor la mufa SMA a stickului." },
        ],
      },
      {
        id: "amplifiers", title: "Amplificatoare și filtre",
        blocks: [
          { p: "Un amplificator de zgomot redus (LNA) ajută când cablul e lung sau semnalul slab. Locul lui e la antenă, înainte să piardă cablul ceva; la capătul dinspre stick ar amplifica doar ce s-a pierdut deja." },
          { figure: "chain", caption: "Amplificatorul stă la antenă, ca pierderea din cablu să vină după el. Stickul îl alimentează prin cablu.", labels: ["antenă", "LNA", "cablu lung", "stick", "Mac", "4,5 V pe cablu"] },
          { p: "RTL-SDR Blog V3 și V4 pot alimenta un amplificator prin cablul antenei (bias tee: `4,5 V`, până la `180 mA`, după [RTL-SDR Blog](" + v4Page + ")). În Zarescope e Bias-tee, în panoul receptorului, oprit până îl pornești." },
          { note: "Pornește bias tee doar cu un amplificator sau o antenă activă conectate. Unele antene sunt scurtcircuit pentru curent continuu (dipolii pliați, multe bucle și elice), iar alimentarea lor poate strica stickul.", label: "Atenție" },
          { p: "Un filtru ține semnalele puternice departe de stick. Lângă un emițător FM, un filtru opritor de bandă FM (de exemplu cel de la RTL-SDR Blog) împiedică banda FM să suprasolicite restul. Pentru avioane și sateliți există amplificatoare cu filtru încorporat pentru o singură bandă: ADS-B LNA de 1090 MHz de la RTL-SDR Blog, SAWbird+ NOAA de la Nooelec pentru 137 MHz. Când Zarescope arată avertismentul de suprasolicitare, scade întâi câștigul; filtrul e pasul următor." },
        ],
      },
      {
        id: "safety", title: "Afară, în siguranță",
        blocks: [
          { list: [
            "Nu pune niciodată o antenă lângă liniile electrice și nu urca pe acoperiș singur sau pe vânt.",
            "O antenă montată permanent afară are nevoie de o construcție rezistentă la intemperii și de protecție la trăsnet: un bloc de împământare pe cablu, la intrarea în casă, legat la pământ. Pe furtună, deconectează-o.",
            "Etanșează mufele de afară cu bandă autovulcanizantă; apa dintr-o mufă strică încet cablul.",
            "Zarescope doar recepționează, la fel și aceste antene: nu conecta niciodată un emițător la kit.",
          ] },
        ],
      },
    ],
  },

  "gear-fm-airband": {
    title: "Antenă pentru radio FM și trafic aerian",
    description: "Cum reglezi kitul de dipol pentru radio FM (88–108 MHz) și traficul aerian (118–137 MHz, AM): lungimea brațelor, vertical sau orizontal, unde îl pui și ce faci când FM e prea puternic.",
    crumb: "88–137 MHz",
    h1: "Radio FM și trafic aerian",
    lede: "Cele mai ușoare semnale. Posturile FM sunt puternice aproape peste tot; piloții și controlorii vorbesc scurt pe 118–137 MHz. Brațele lungi ale kitului, scoase și puse vertical, le prind pe amândouă.",
    scene: "fm",
    sceneAlt: "O casă cu o antenă verticală la geam. Un pilon FM stă pe un deal departe, în stânga; un avion zboară în dreapta, cu o linie până la antenă; între pilon și casă e o clădire.",
    tags: [
      { title: "Dipol vertical", sub: "brațe lungi · 60–75 cm fiecare" },
      { title: "Pilon FM", sub: "88–108 MHz · zeci de km" },
      { title: "Avion în zbor", sub: "118–137 MHz AM · departe, de la altitudine" },
      { title: "Clădiri", sub: "reflectă și slăbesc, rar opresc FM" },
    ],
    caption: "FM vine de la câțiva piloni mari și e puternic. Traficul aerian vine de la avioane aflate sus, deci ajunge departe; stațiile de la sol ale unui aeroport ajung doar câteva zeci de km.",
    sections: [
      {
        id: "antenna", title: "Antena",
        blocks: [
          { p: "Folosește brațele lungi ale kitului. Pentru FM scoate-le pe fiecare la aproximativ `73 cm` (cu cei `2 cm` din bază, `75 cm`); pentru traficul aerian, la aproximativ `58 cm`. O singură reglare între ele, în jur de `65 cm`, merge pentru amândouă." },
          { figure: "dipole", caption: "Dipolul din kit, vertical, reglat pentru traficul aerian. Pentru FM, scoate fiecare braț la aproximativ 73 cm.", labels: ["58 cm", "+ 2 cm în bază", "fiecare braț", "vertical"] },
          { p: "Traficul aerian e vertical, așa că antena stă în picioare. Posturile FM din Europa emit des orizontal sau în ambele feluri: dacă un post e slab, încearcă și antena culcată. RTL-SDR Blog notează că brațul legat la conductorul central al cablului merge puțin mai bine îndreptat în sus." },
        ],
      },
      {
        id: "placement", title: "Unde o pui",
        blocks: [
          { p: "Pentru FM merge aproape oriunde; un geam spre cel mai apropiat pilon dă sunetul cel mai curat. Pentru traficul aerian contează mai mult înălțimea și cerul liber: avioanele se aud de departe, des peste 100 km de la altitudinea de croazieră, dar antena trebuie să le vadă." },
          { p: "Ca să auzi turnul, controlul de la sol sau buletinul meteo al unui aeroport, trebuie să fii la câteva zeci de km de el, cu vedere liberă în direcția lui." },
        ],
      },
      {
        id: "overload", title: "Când FM e prea puternic",
        blocks: [
          { p: "Lângă un pilon FM mare, stickul se poate suprasolicita: apar posturi unde n-ar trebui, des chiar în banda aeronautică, iar Zarescope arată avertismentul de suprasolicitare. În ordinea asta:" },
          { list: [
            "Scade câștigul până dispare avertismentul.",
            "Mută sau rotește antena; câțiva metri schimbă mult.",
            "Pune un filtru opritor de bandă FM între antenă și stick. Taie 88–108 MHz și lasă să treacă traficul aerian.",
          ] },
        ],
      },
      {
        id: "zarescope", title: "În Zarescope",
        blocks: [
          { list: [
            "Presetarea Radio FM: FM larg, cu de-emfaza europeană. Un clic pe o bandă luminoasă din waterfall și auzi postul.",
            "Presetarea Bandă aeronautică (AM): AM pe 118,1 MHz. Conversațiile sunt scurte, așa că pune squelch-ul chiar deasupra zgomotului: liniștea rămâne liniște, iar o voce îl deschide.",
            "Frecvențele de trafic aerian ale fiecărui aeroport sunt în informațiile aeronautice publicate de autoritatea aeronautică națională.",
          ] },
        ],
      },
      {
        id: "better", title: "Antene mai bune",
        blocks: [
          { p: "Un discone, o antenă verticală de bandă largă în formă de umbrelă peste un con, acoperă tot ce e aici și mult mai mult, fără nicio reglare; e alegerea obișnuită pentru o antenă fixă afară. Doar pentru traficul aerian, un ground plane de un sfert de undă tăiat pentru 125 MHz (o tijă verticală de `60 cm` și patru tije de `60 cm` înclinate în jos) e o construcție ieftină și eficientă." },
        ],
      },
    ],
  },

  "gear-aircraft": {
    title: "Antenă pentru avioane (ADS-B, 1090 MHz)",
    description: "Cum recepționezi avioane pe 1090 MHz: o antenă verticală scurtă, cât mai sus, cu cablu scurt. Lungimi, un ground plane pe care îl poți construi, amplificatoare și cât de departe poți vedea.",
    crumb: "1090 MHz",
    h1: "Avioanele de deasupra",
    lede: "Avioanele își transmit poziția pe 1090 MHz, în linie dreaptă. Antena nu trebuie să fie deșteaptă; trebuie să vadă orizontul. Înălțimea bate orice altceva.",
    scene: "aircraft",
    sceneAlt: "O casă cu o antenă scurtă pe un catarg deasupra acoperișului. O linie de vedere duce la un avion sus, în dreapta; un al doilea avion, mai jos și mai departe, e ascuns după un deal; o antenă din casă are vederea blocată de o clădire.",
    tags: [
      { title: "Verticală, 6,9 cm", sub: "sfert de undă · deasupra acoperișului" },
      { title: "Avion de linie · 11 000 m", sub: "vizibil până la circa 450 km" },
      { title: "În spatele unui deal", sub: "dealurile și orizontul îl ascund" },
      { title: "În casă, la geam", sub: "pereții și acoperișul taie din rază" },
    ],
    caption: "Raza o dă orizontul: aproximativ 4,1 × (√înălțimea antenei + √înălțimea avionului) km, cu înălțimile în metri.",
    sections: [
      {
        id: "antenna", title: "Antena",
        blocks: [
          { p: "Avioanele emit din antene verticale, așa că a ta stă în picioare. Cu kitul, folosește brațele scurte complet strânse: în jur de `5 cm` plus cei `2 cm` din bază, aproape de sfertul de undă de `6,9 cm` pentru 1090 MHz." },
          { p: "Pasul următor e ușor de construit: un ground plane de un sfert de undă. Un fir de `6,9 cm` stă drept în sus dintr-o mufă de panou, iar patru fire de `6,9 cm` coboară înclinate la circa 45°. Nu are nevoie de reglaj și merge bine pe un catarg." },
          { figure: "ground-plane", caption: "Un ground plane pentru 1090 MHz: un element vertical și patru radiale înclinate, toate de 6,9 cm, pe o mufă de panou.", labels: ["6,9 cm", "4 × 6,9 cm", "circa 45°", "spre stick"] },
          { p: "Cele mai bune sunt antenele colineare comerciale de 1090 MHz, un tub de fibră de sticlă lung de circa jumătate de metru (de exemplu cea de la FlightAware): mai multe elemente suprapuse care favorizează orizontul, acolo unde sunt avioanele îndepărtate." },
        ],
      },
      {
        id: "placement", title: "Unde o pui",
        blocks: [
          { p: "Cât mai sus și cu cât mai mult orizont liber. În casă, la geam, vei vedea avioane pe câteva zeci de km, mai ales în direcția geamului. În pod, sub țiglă, mai mult; sub acoperiș de tablă sau izolație cu folie, aproape nimic. Pe un catarg deasupra acoperișului, câteva sute de km." },
          { table: { head: ["Înălțimea antenei", "Avion la 3 000 m", "Avion la 11 000 m"], rows: [
            ["2 m (un geam)", "circa 230 km", "circa 440 km"],
            ["10 m (un acoperiș)", "circa 240 km", "circa 450 km"],
            ["30 m (un turn)", "circa 250 km", "circa 455 km"],
          ] } },
          { p: "Acestea sunt limitele geometrice peste teren plat. Dealurile, clădirile și copacii le taie, iar în practică o stație de acasă ajunge la 150–300 km în direcțiile libere." },
        ],
      },
      {
        id: "cable", title: "Cablu și amplificator",
        blocks: [
          { p: "Pe 1090 MHz pierderile din cablu sunt mari: cablul subțire din kit pierde în jur de `1 dB` pe metru. Ține-l sub câțiva metri, du stickul la antenă cu un prelungitor USB sau folosește RG6 ori LMR-400 pe distanțe lungi." },
          { p: "Un amplificator de 1090 MHz cu filtru încorporat (de exemplu ADS-B LNA de la RTL-SDR Blog), pus la antenă și alimentat prin bias tee, compensează un cablu lung și ține departe antenele de telefonie și alte semnale puternice." },
        ],
      },
      {
        id: "zarescope", title: "În Zarescope",
        blocks: [
          { list: [
            "Presetarea Avioane (ADS-B): 1090 MHz, 2 MS/s și câștigul maxim al tunerului; se deschide tabul Avioane.",
            "Nu știi dacă zboară ceva? Pornește verificarea cerului (Setări › Servicii online): arată câte avioane vede adsb.lol în jurul tău și câte recepționezi tu.",
            "Puține recepționate, multe văzute: e antena, locul ei sau cablul, în ordinea asta.",
          ] },
        ],
      },
    ],
  },

  "gear-satellites": {
    title: "Antenă pentru sateliții meteo Meteor-M (137 MHz)",
    description: "Construiește din kit un dipol în V pentru Meteor-M LRPT pe 137,9 MHz: brațe de 53 cm, la 120°, culcat, pe direcția nord–sud. Unde îl pui, ce ajută și antene mai bune.",
    crumb: "137,9 MHz",
    h1: "Sateliții meteo",
    lede: "Sateliții Meteor-M trec la circa 830 km deasupra, de la nord la sud, de câteva ori pe zi, și trimit imagini ale Pământului pe 137,9 MHz. Culcat în V și orientat nord–sud, dipolul din kit îi prinde.",
    scene: "satellites",
    sceneAlt: "O antenă în formă de V stă culcată într-o grădină, sub cerul liber. Un satelit trece pe deasupra, pe un arc de la un orizont la celălalt; copacii și o casă blochează partea de jos a cerului, lângă orizont.",
    tags: [
      { title: "Dipol în V, culcat", sub: "brațe de 53 cm · 120° · nord–sud" },
      { title: "Meteor-M N2-4", sub: "137,9 MHz · la circa 830 km" },
      { title: "Cerul de jos", sub: "sub 20°, copacii și casele blochează" },
      { title: "Un pasaj", sub: "circa 10–15 minute deasupra" },
    ],
    caption: "Un pasaj trece de la un orizont la celălalt. Cu cât urcă mai sus, cu atât e mai aproape și mai puternic: cele mai bune imagini vin de la pasajele sus pe cer.",
    sections: [
      {
        id: "v-dipole", title: "Dipolul în V",
        blocks: [
          { p: "Scoate ambele brațe lungi la circa `53 cm`, deschide-le la `120°` și pune antena culcată, cu fața spre cer. Rotește-o astfel încât cele două brațe să fie pe linia nord–sud, pe unde merg sateliții. Construcția e explicată în [ghidul RTL-SDR Blog despre dipolul în V](" + vDipoleGuide + ")." },
          { figure: "v-dipole", caption: "Văzut de sus: brațe de 53 cm, la 120°, pe linia nord–sud. Văzut din lateral: culcat, puțin deasupra solului.", labels: ["53 cm", "120°", "N", "S", "de sus", "din lateral", "culcat"] },
          { p: "Culcat, aude cerul într-un model larg deasupra, în față și în spate, exact pe unde trece un pasaj nord–sud. Pierde cam jumătate din semnalul circular al satelitului, dar ignoră majoritatea semnalelor verticale de la sol, ceea ce contează mai mult lângă un oraș." },
        ],
      },
      {
        id: "placement", title: "Unde îl pui",
        blocks: [
          { list: [
            "Afară, sub cerul liber: o grădină, un balcon, o terasă. În casă, pe 137 MHz, merge rar.",
            "La un metru deasupra solului sau a acoperișului, departe de pereți și de metal.",
            "Urmărește cerul de jos în direcția pasajului. Elevația minimă din Zarescope (implicit 20°) sare peste pasajele ascunse după acoperișuri și copaci.",
          ] },
          { p: "Pasajele mai înalte dau imagini mai curate. Cu un dipol în V, pasajele de peste circa 40° se decodează de obicei bine; cele joase pot da o imagine parțială sau deloc." },
        ],
      },
      {
        id: "extras", title: "Ce ajută",
        blocks: [
          { list: [
            "Un stick cu TCXO, un ceas stabil la temperatură (RTL-SDR Blog V3 și V4 au): semnalul e îngust, iar un stick care derivă îl pierde pe măsură ce se încălzește.",
            "Cablu scurt sau gros, ca pentru orice semnal slab.",
            "Lângă emițătoare FM sau zone aglomerate radio: un amplificator cu filtru de 137 MHz la antenă (de exemplu SAWbird+ NOAA de la Nooelec), alimentat prin bias tee.",
          ] },
        ],
      },
      {
        id: "better", title: "Antene mai bune",
        blocks: [
          { p: "Antenele făcute pentru polarizare circulară aud tot semnalul și cerul de jos mai bine. Elicea cvadrifilară (QFH), patru bucle răsucite pe un catarg, și turnstile-ul, doi dipoli încrucișați deasupra unui reflector, sunt construcții populare, cu multe ghiduri online. Făcute cu grijă, oricare bate dipolul în V la pasajele joase; făcute aproximativ, dipolul în V câștigă des." },
        ],
      },
      {
        id: "zarescope", title: "În Zarescope",
        blocks: [
          { list: [
            "Tabul Sateliți arată pasajele pentru locația ta, cu numărătoare inversă și drumul pe cer.",
            "Pornește înregistrarea automată: la fiecare pasaj, Zarescope acordează, înregistrează și dă receptorul înapoi; SatDump transformă apoi înregistrarea în imagini.",
            "Frecvența vine din catalogul Zarescope: sateliții Meteor și-au mai schimbat frecvența, iar verificarea catalogului (Setări › Servicii online) avertizează când SatNOGS nu o listează ca activă.",
          ] },
        ],
      },
    ],
  },

  "gear-scanning": {
    title: "Antenă pentru semnalele din jur: stații, senzori",
    description: "Ce antenă ca să explorezi semnalele din jur: stații PMR446, stații meteo și senzori pe 433 și 868 MHz, radio maritim și radioamatori. Benzi, lungimi și ce ai voie să asculți.",
    crumb: "433–868 MHz",
    h1: "Semnalele de alături",
    lede: "În jurul tău, aparate mici vorbesc în rafale scurte: stații portabile, stații meteo, chei de mașină, sonerii, contoare. Sunt aproape și slabe, împrăștiate pe multe benzi, așa că aici o antenă de bandă largă bate una acordată.",
    scene: "scanning",
    sceneAlt: "O casă cu o antenă de bandă largă în formă de con pe acoperiș. În apropiere, o persoană ține o stație portabilă, un senzor meteo stă în grădina vecinului, iar o mașină e parcată pe stradă; linii scurte leagă fiecare de antenă.",
    tags: [
      { title: "Discone pe acoperiș", sub: "bandă largă · fără reglaj" },
      { title: "Stație portabilă", sub: "PMR446 · 446,0–446,2 MHz" },
      { title: "Stație meteo", sub: "433,92 MHz · o rafală pe minut" },
      { title: "Chei, senzori de presiune", sub: "433,92 MHz · scurt" },
    ],
    caption: "Aceste emițătoare sunt mici și slabe: așteaptă-te la sute de metri, cel mult câțiva km. Antena trebuie doar să fie destul de liberă și de bandă largă.",
    sections: [
      {
        id: "bands", title: "Ce e acolo",
        blocks: [
          { figure: "bands", caption: "Unde stau semnalele obișnuite între 80 MHz și 1,1 GHz. Aparatele cu rază scurtă se strâng în jurul lui 433 și 868 MHz.", labels: ["FM", "aviație", "Meteor", "maritim", "2 m", "70 cm", "PMR446", "433", "868", "ADS-B"] },
          { table: { head: ["Ce", "Unde (Europa)", "Cum se aude"], rows: [
            ["Stații PMR446", "446,00625–446,19375 MHz, 16 canale", "voce FM îngust; cele digitale doar bâzâie"],
            ["Stații LPD433", "433,075–434,775 MHz, 69 de canale", "voce FM îngust"],
            ["Stații meteo, termometre, sonerii, chei de mașină, senzori de presiune", "433,92 MHz", "rafale scurte de date"],
            ["Contoare, alarme, senzori de casă inteligentă", "863–870 MHz", "rafale scurte de date"],
            ["Radio maritim VHF", "156–162 MHz, apel pe 156,800 MHz", "voce FM îngust, lângă coastă și râuri"],
            ["Radioamatori", "144–146 MHz, 430–440 MHz", "voce FM îngust, repetoare, date"],
          ] } },
        ],
      },
      {
        id: "antenna", title: "Antena",
        blocks: [
          { p: "Pentru o singură bandă, reglează kitul: brațele scurte scoase complet, circa `14 cm` plus cei `2 cm` din bază, stau exact pe 433–446 MHz; pentru 868 MHz strânge-le la circa `7 cm`. Pune-o vertical: stațiile portabile și senzorii sunt verticali." },
          { p: "Pentru explorat, discone-ul e clasicul: o singură antenă de la circa 25 MHz până peste 1 GHz, verticală, fără reglaj. În casă merge pentru semnalele apropiate; pe acoperiș aude mult mai departe." },
        ],
      },
      {
        id: "listening", title: "Cum găsești și asculți",
        blocks: [
          { list: [
            "Presetarea Stații PMR446: FM îngust pe canalul 1. Toată banda PMR446 încape deodată în waterfall; când vorbește cineva, apare o linie pe canalul lui.",
            "Pune squelch-ul chiar deasupra zgomotului, ca difuzorul să tacă între transmisii.",
            "Senzorii apar ca liniuțe scurte în waterfall, în jurul lui 433,92 MHz, câte o rafală pe minut. Datele lor sunt digitale: le vezi, nu auzi cuvinte.",
          ] },
          { note: "Regulile de ascultare diferă de la o țară la alta. În multe ai voie să asculți, dar nu să înregistrezi, să transmiți mai departe sau să folosești ce auzi din conversațiile private. Verifică regulile din țara ta. Zarescope doar recepționează și nu decodează niciodată comunicații criptate.", label: "Atenție" },
        ],
      },
    ],
  },
};

export const gear = { en, ro };
export const gearText = (lang: Lang) => gear[lang];
export const gearGoals: GearPageId[] = ["gear-fm-airband", "gear-aircraft", "gear-satellites", "gear-scanning"];
