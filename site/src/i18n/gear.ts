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
// - The build page (/gear/build/): the V-dipole as above; the discone's
//   cone of a quarter wave at the lowest frequency and disc of 0.7 of that
//   (Wikipedia, "Discone antenna"); the QFH from John Coppens' calculator
//   formulas as transcribed by KF8EEZ (137.9 MHz, half a turn, 1 λ loops,
//   ratio 0.44, 5 mm conductor, 25 mm bend radius), the twist direction
//   from the AMSAT list, the reversed-polarisation report from IK1YRC.
//   Prices: what the parts cost in Romanian DIY and electronics shops,
//   December 2026, as ranges in lei; English shows them in euros at about
//   5 lei to the euro (the user's choice, 2026-12-11).
//
// Inline markup in text: [label](url) for a link, `text` for a value,
// {cost:<parts id>} for the price of a parts list (or all, for the four
// antennas and their cable).

import { routes, type Lang } from "./ui";

export type GearPageId = "gear" | "gear-fm-airband" | "gear-aircraft" | "gear-satellites" | "gear-scanning" | "gear-build";
export type SceneId = "overview" | "fm" | "aircraft" | "satellites" | "scanning" | "build";
export type FigureId = "lengths" | "polarisation" | "chain" | "dipole" | "ground-plane" | "v-dipole" | "bands" | "build-lineup" | "discone" | "qfh" | "mast";
export type PartsId = "common" | "gp" | "v" | "disc" | "qfh" | "tools";

export type Block =
  | { p: string }
  | { list: string[] }
  | { table: { head: string[]; rows: string[][] } }
  | { figure: FigureId; caption: string; labels?: string[] }
  | { note: string; label: string }
  | { h3: string }
  | { steps: string[] }
  | { parts: PartsId };

export interface Section { id: string; title: string; blocks: Block[] }
export interface Tag { title: string; sub: string; href?: GearPageId; /** A section of the same page. */ hash?: string }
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

// The build page's parts lists. Prices are ranges in lei (see the top of the
// file); where says which kind of shop has the part.
type Where = "diy" | "elec" | "online";
interface Part { en: string; ro: string; where: Where; lei: [number, number] }
export const buildParts: Record<PartsId, Part[]> = {
  common: [
    { en: "RG6 coaxial cable, 10 m", ro: "Cablu coaxial RG6, 10 m", where: "diy", lei: [25, 45] },
    { en: "F connectors for RG6, 4", ro: "Mufe F pentru RG6, 4 bucăți", where: "diy", lei: [8, 16] },
    { en: "Adapter, F female to SMA male", ro: "Adaptor F mamă → SMA tată", where: "elec", lei: [12, 25] },
    { en: "Self-amalgamating tape", ro: "Bandă autovulcanizantă", where: "diy", lei: [20, 35] },
    { en: "UV-resistant cable ties", ro: "Coliere rezistente la UV", where: "diy", lei: [8, 15] },
  ],
  gp: [
    { en: "F female–female feed-through with nut", ro: "Mufă F mamă–mamă de trecere, cu piuliță", where: "diy", lei: [3, 8] },
    { en: "Perforated galvanised steel plate, about 4 × 4 cm", ro: "Plăcuță metalică perforată zincată, cam 4 × 4 cm", where: "diy", lei: [3, 8] },
    { en: "4 M4 screws with nuts, 4 ring terminals", ro: "4 șuruburi M4 cu piulițe, 4 papuci inel", where: "diy", lei: [5, 12] },
    { en: "Solid copper wire 1.5 mm², 1 m", ro: "Conductor rigid de cupru 1,5 mm², 1 m", where: "diy", lei: [2, 4] },
    { en: "PVC pipe Ø32, 1 m, with a cap", ro: "Țeavă PVC Ø32, 1 m, cu dop", where: "diy", lei: [10, 20] },
  ],
  v: [
    { en: "Solid copper wire 4 mm², 1.2 m", ro: "Conductor rigid de cupru 4 mm², 1,2 m", where: "diy", lei: [5, 10] },
    { en: "Rigid electrical conduit Ø16, 2 m", ro: "Tub rigid PVC Ø16, 2 m", where: "diy", lei: [4, 8] },
    { en: "Small IP55 junction box", ro: "Doză de derivație aparentă IP55, mică", where: "diy", lei: [5, 12] },
    { en: "Lever connectors (Wago 221-412), 2", ro: "Conectori Wago 221-412, 2 bucăți", where: "diy", lei: [5, 10] },
    { en: "Board, about 20 × 20 cm: PVC foam, a plastic chopping board", ro: "Placă de vreo 20 × 20 cm: PVC expandat, un tocător de plastic", where: "diy", lei: [8, 20] },
    { en: "Clip-on ferrites for Ø7 mm cable, 2", ro: "Ferite cu clips pentru cablu de Ø7 mm, 2 bucăți", where: "elec", lei: [10, 20] },
    { en: "PVC pipe Ø32, 1 m, for the mast", ro: "Țeavă PVC Ø32, 1 m, pentru catarg", where: "diy", lei: [8, 15] },
  ],
  disc: [
    { en: "Solid copper wire 4 mm², 9 m", ro: "Conductor rigid de cupru 4 mm², 9 m", where: "diy", lei: [40, 70] },
    { en: "PVC pipe Ø32, 2 m, with a cap", ro: "Țeavă PVC Ø32, 2 m, cu dop", where: "diy", lei: [15, 25] },
    { en: "PE irrigation pipe Ø16, 2.5 m, and a coupler", ro: "Țeavă PE Ø16 de irigații, 2,5 m, și o mufă de îmbinare", where: "diy", lei: [8, 15] },
    { en: "Lever connectors (Wago 221-412), 2", ro: "Conectori Wago 221-412, 2 bucăți", where: "diy", lei: [5, 10] },
    { en: "Outdoor silicone", ro: "Silicon pentru exterior", where: "diy", lei: [15, 25] },
  ],
  qfh: [
    { en: "RG6 for the loops, 5 m", ro: "Cablu RG6 pentru bucle, 5 m", where: "diy", lei: [12, 25] },
    { en: "PVC pipe Ø50, 1 m, with a cap", ro: "Țeavă PVC Ø50, 1 m, cu dop", where: "diy", lei: [15, 25] },
    { en: "Rigid electrical conduit Ø16, 2 m, for the crossbars", ro: "Tub rigid PVC Ø16, 2 m, pentru traverse", where: "diy", lei: [4, 8] },
    { en: "Lever connectors (Wago 221-413), 2", ro: "Conectori Wago 221-413, 2 bucăți", where: "diy", lei: [6, 12] },
  ],
  tools: [
    { en: "Soldering iron, 40–60 W, and flux-cored solder", ro: "Letcon de 40–60 W și fludor cu flux", where: "online", lei: [50, 120] },
    { en: "Wire stripper and crimping tool", ro: "Clește de dezizolat și de sertizat", where: "diy", lei: [30, 70] },
    { en: "Basic multimeter", ro: "Multimetru simplu", where: "online", lei: [40, 80] },
  ],
};
const whereText: Record<Lang, Record<Where, string>> = {
  en: { diy: "DIY store", elec: "electronics shop", online: "electronics shop, online" },
  ro: { diy: "Dedeman", elec: "eMAG, Conex Electronic", online: "eMAG" },
};
export const partWhere = (lang: Lang, w: Where) => whereText[lang][w];
/** The price range of some parts lists, in lei; "all" is the four antennas with their cable. */
export const partsCost = (ids: PartsId[] | "all"): [number, number] =>
  (ids === "all" ? (["common", "gp", "v", "disc", "qfh"] as PartsId[]) : ids)
    .flatMap((id) => buildParts[id])
    .reduce<[number, number]>((a, p) => [a[0] + p.lei[0], a[1] + p.lei[1]], [0, 0]);
/** A range in lei for Romanian, in euros (about 5 lei each, rounded outwards) for English. */
export const formatPrice = (lang: Lang, [lo, hi]: [number, number]) => {
  if (lang === "ro") return `${lo}–${hi} lei`;
  const a = Math.max(1, Math.floor(lo / 5));
  return `€${a}–${Math.max(a + 1, Math.ceil(hi / 5))}`;
};

const dipoleGuide = "https://www.rtl-sdr.com/using-our-new-dipole-antenna-kit/";
const vDipoleGuide = "https://www.rtl-sdr.com/simple-noaameteor-weather-satellite-antenna-137-mhz-v-dipole/";
const v4Page = "https://www.rtl-sdr.com/v4/";
// The set the project bought (a plain product link: no price, no affiliate code).
const ourKit = "https://www.emag.ro/set-dispozitiv-analiza-spectru-rtl-sdr-blog-v4-tuner-r828d-tcxo-1ppm-sdr-receptie-semnal-rf-scanner-radio-identificare-transmisii-wireless-kit-antena-cablu-3-metri-2-protectii-rfid-undershop-432411186/pd/DFHNPF3BM/";

const en: Record<GearPageId, GearContent> & { ui: { gear: string; onThisPage: string; goals: string; more: string; basics: string; basicsSub: string; build: string; buildSub: string; part: string; where: string; price: string; total: string } } = {
  ui: { gear: "Gear", onThisPage: "On this page", goals: "Pick what you want to receive", more: "More gear", basics: "Basics for every antenna", basicsSub: "lengths · cable · amplifiers · safety", build: "Build your own antennas", buildSub: "ground plane · V-dipole · discone · QFH", part: "Part", where: "Where", price: "Price", total: "Total" },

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
          { p: "A discone, a wideband vertical antenna shaped like an umbrella over a cone, covers all of this and much more without any adjustment, and is the usual choice for a fixed outdoor antenna. For air traffic alone, a quarter-wave ground plane cut for 125 MHz (a `60 cm` vertical rod and four `60 cm` rods sloping down) is a cheap and effective build. Both are on [build your own antennas](" + routes.en["gear-build"] + "), with sizes, parts and steps." },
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
          { p: "The next step is easy to build: a quarter-wave ground plane. One `6.9 cm` wire stands straight up from a chassis connector, and four `6.9 cm` wires slope down at about 45°. It needs no tuning and works well on a mast. Parts and steps: [build a ground plane](" + routes.en["gear-build"] + "#ground-plane)." },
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
          { p: "Antennas made for circular polarisation hear the whole signal and the low sky better. The quadrifilar helix (QFH), four twisted loops on a mast, and the turnstile, two crossed dipoles over a reflector, are both popular builds, with many guides online. Built carefully, either beats the V-dipole on low passes; built roughly, the V-dipole often wins. A V-dipole made to stay outdoors, and a QFH with every dimension: [build your own antennas](" + routes.en["gear-build"] + "#v-dipole)." },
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
          { p: "For exploring, a discone is the classic: one antenna from about 25 MHz to well over 1 GHz, vertical, no adjustment. Indoors it works for nearby signals; on the roof it hears much further. One you can make in an afternoon: [build a discone](" + routes.en["gear-build"] + "#discone)." },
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
  "gear-build": {
    title: "Build your own antennas",
    description: "Four RTL-SDR antennas from DIY-store parts: a ground plane for aircraft, a V-dipole and a QFH for Meteor-M, and a discone. Sizes, parts, prices, steps.",
    crumb: "Build your own",
    h1: "Build your own antennas",
    lede: "The kit dipole is fine indoors and for trying things out. These four antennas, built from DIY-store parts, stay outdoors for good, hear much further, and between them cover everything Zarescope does.",
    scene: "build",
    sceneAlt: "A house with a mast on the roof carrying a small ground plane at the top and a discone below it. In the garden a V-dipole lies flat on a short post and a quadrifilar helix stands on its own mast. An FM mast on a far hill, an aircraft and a satellite each send a line to their antenna.",
    tags: [
      { title: "Ground plane", sub: "1090 MHz · top of the mast", hash: "ground-plane" },
      { title: "Discone", sub: "100 MHz–1 GHz · on the roof", hash: "discone" },
      { title: "V-dipole, flat", sub: "137.9 MHz · garden or balcony", hash: "v-dipole" },
      { title: "QFH", sub: "137.9 MHz · circular", hash: "qfh" },
    ],
    caption: "Each antenna where it works best: the aircraft antenna as high as it goes, the wideband one on the roof, the satellite antennas under open sky.",
    sections: [
      {
        id: "which", title: "Which antenna for what",
        blocks: [
          { p: "No antenna is best at everything. Aircraft and walkie-talkies want an upright antenna; satellites pass overhead and want one that looks up; the scanner wants one that covers everything without tuning." },
          { figure: "build-lineup", caption: "The four, to the same scale. The smallest, for aircraft, gains the most over the kit.", labels: ["Ground plane", "V-dipole", "Discone", "QFH", "6.9 cm", "2 × 53 cm", "Ø 75 cm", "73 cm tall"] },
          { table: { head: ["In Zarescope", "Frequency", "Kit", "Ground plane", "V-dipole", "Discone", "QFH"], rows: [
            ["FM radio and RDS", "`88–108 MHz`", "good", "—", "works", "good", "works"],
            ["Air traffic (AM)", "`118–137 MHz`", "good", "best", "works", "best", "works"],
            ["Meteor-M satellites", "`137.9 MHz`", "good", "—", "best", "works", "best"],
            ["Amateur 2 m, marine", "`144–163 MHz`", "good", "best", "works", "best", "works"],
            ["PMR446, LPD433", "`433–446 MHz`", "good", "best", "—", "best", "—"],
            ["Sensors (rtl_433)", "`433.92` and `868 MHz`", "good", "best", "—", "best", "—"],
            ["Aircraft (ADS-B)", "`1090 MHz`", "works", "best", "—", "good", "—"],
            ["The scanner, whole band", "`25 MHz–1.3 GHz`", "works", "—", "—", "best", "—"],
          ] } },
          { p: "A ground plane is cut for one band, so you build one for each band you care about. All four are passive: in Zarescope, Bias-tee stays off." },
          { table: { head: ["Antenna", "Time", "Soldering", "Parts"], rows: [
            ["[Ground plane](#ground-plane)", "half an hour", "no", "{cost:gp}"],
            ["[V-dipole](#v-dipole)", "about an hour", "no", "{cost:v}"],
            ["[Discone](#discone)", "an afternoon", "yes", "{cost:disc}"],
            ["[QFH](#qfh)", "a weekend", "no", "{cost:qfh}"],
          ] } },
          { p: "Prices are what the parts cost in Romanian DIY and electronics shops in December 2026, converted at about 5 lei to the euro; yours will differ. The cable and connectors, shared by all four, add {cost:common}." },
        ],
      },
      {
        id: "order", title: "Where to start",
        blocks: [
          { steps: [
            "The 1090 MHz ground plane: half an hour and a few euros, and the biggest step up. High and outside, it sees aircraft hundreds of km away instead of tens.",
            "A V-dipole that stays outdoors. Zarescope records passes on its own, at night too, so the satellite antenna has to live outside, and the kit isn't made for that.",
            "The discone: an afternoon with a soldering iron, and one antenna for the scanner, FM, air traffic, marine, PMR446 and sensors.",
            "The QFH, once the V-dipole has given you pictures and you want cleaner low passes.",
          ] },
        ],
      },
      {
        id: "cable", title: "Cable, connectors and tools",
        blocks: [
          { p: "Use RG6, the satellite TV cable, with F connectors: cheap, sold by the metre in any DIY store, and far less lossy than the kit's thin cable (see [cable](" + routes.en.gear + "#cable)). It is `75 Ω` instead of `50 Ω`; for receiving, the mismatch costs under `0.2 dB`. One F-female to SMA-male adapter joins it to the stick, so changing antennas means unscrewing one F connector." },
          { parts: "common" },
          { h3: "Fitting an F connector to RG6" },
          { steps: [
            "Cut the outer jacket back by `15 mm` without nicking the braid.",
            "Fold the braid back over the jacket and strip the white dielectric by `10 mm`, leaving the bare centre conductor.",
            "Screw the connector over the folded braid until the dielectric reaches its floor; the centre conductor sticks out `1–2 mm`.",
            "Check that no strand of braid touches the centre conductor: one stray strand shorts the antenna.",
          ] },
          { h3: "Tools" },
          { p: "A cutter, side cutters and a wire stripper, a crimping tool for ring terminals, a 40–60 W soldering iron with flux-cored solder (only for the discone), a drill with `3`, `4` and `10 mm` bits, a tape measure and a protractor. A multimeter checks that the centre conductor and the braid aren't shorted. If you have none of them:" },
          { parts: "tools" },
          { p: "Everything except the adapter and the ferrite clips is in any DIY store: RG6 and F connectors, solid copper building wire (H07V-U), PVC drain pipe and caps, rigid electrical conduit, junction boxes, lever connectors (Wago 221), cable ties, ring terminals, self-amalgamating tape and silicone. The adapter and the ferrites are at electronics shops." },
        ],
      },
      {
        id: "ground-plane", title: "Ground plane: one wire up, four down",
        blocks: [
          { p: "A quarter-wave wire stands straight up from an F connector, and four more slope down at 45° from the plate around it. The sloping radials bring its impedance close to the cable's, so it needs no tuning. The same build works on any band: only the lengths change." },
          { figure: "ground-plane", caption: "Seen from the front. Every length is measured from the centre of the connector: the vertical up, each radial to its tip. The fourth radial is behind.", labels: ["6.9 cm", "4 × 6.9 cm", "45°", "RG6 to the stick"] },
          { table: { head: ["For", "Frequency", "Vertical and each radial", "Wire"], rows: [
            ["Aircraft (ADS-B)", "`1090 MHz`", "`6.9 cm`", "RG6 centre conductor, radials `1.5 mm²`"],
            ["Sensors, smart meters", "`868 MHz`", "`8.6 cm`", "the same"],
            ["Sensors, LPD433", "`433.92 MHz`", "`17.3 cm`", "the same"],
            ["PMR446 walkie-talkies", "`446.1 MHz`", "`16.8 cm`", "the same"],
            ["Marine, amateur 2 m", "`156.8 MHz`", "`47.8 cm`", "`4 mm²`, the vertical in conduit"],
            ["Air traffic", "`125 MHz`", "`60 cm`", "`4 mm²`, the vertical in conduit"],
          ] } },
          { h3: "Parts, for 1090 MHz" },
          { parts: "gp" },
          { h3: "Steps" },
          { steps: [
            "Drill a `10 mm` hole in the middle of the plate, push the F feed-through through it and tighten the nut. The connector's body must touch the plate well: the plate is the ground.",
            "Drill four `4 mm` holes around the connector, about `1 cm` from it, 90° apart.",
            "Cut four radials of `7.9 cm` (the final length plus `1 cm`), strip one end, crimp on a ring terminal and bolt them to the plate.",
            "Strip a `15 cm` piece of RG6 down to its `1 mm` centre conductor (copper-clad steel, quite stiff), straighten it and push `1 cm` into the top of the connector. Cut it to `6.9 cm` above the plate.",
            "Trim each radial so it measures exactly `6.9 cm` from the centre of the connector to its tip, then bend all four down to 45°.",
            "Put a drop of silicone at the foot of the vertical. Once the cable is screwed on underneath, wrap the connector tightly in self-amalgamating tape, each turn half over the last.",
            "Screw the plate onto the cap of the PVC pipe, with a hole in the cap for the cable, and mount the pipe upright, as high as you can.",
          ] },
          { p: "For marine or air traffic the vertical is too long and too thick for the F socket: push `1 cm` of RG6 centre conductor into the socket, join it to a `4 mm²` wire with a lever connector, and run the wire up a rigid conduit so it stays straight. Make the radials from `4 mm²` wire too." },
          { h3: "Where to put it, and the check" },
          { p: "Height beats everything else: see [how far you can see](" + routes.en["gear-aircraft"] + "#placement). Keep the cable short; at 1090 MHz, `10 m` of RG6 loses about `2 dB`. In Zarescope, run the Aircraft preset for a quarter of an hour with the kit and then with the ground plane, at the same time of day, and compare how many aircraft you receive and the farthest one on the radar. The sky check (Settings › Online services) tells you how many were there to receive." },
        ],
      },
      {
        id: "v-dipole", title: "V-dipole for Meteor-M, outdoors for good",
        blocks: [
          { p: "The same V-dipole as on [the satellites page](" + routes.en["gear-satellites"] + "#v-dipole), `53 cm` arms `120°` apart, lying flat, built from copper wire in conduit so it can stay outside for months. It costs little more than a meal out and is the antenna most Meteor pictures are taken with." },
          { figure: "v-dipole", caption: "Seen from above: arms of 53 cm, 120° apart, tips to the north and the south. Seen from the side: flat, on a short mast.", labels: ["53 cm", "120°", "N", "S", "from above", "from the side", "flat"] },
          { h3: "Parts" },
          { parts: "v" },
          { h3: "Steps" },
          { steps: [
            "Cut two pieces of `4 mm²` wire, `56 cm` each: `53 cm` of arm plus `3 cm` for the joint. Leave the insulation on.",
            "Slide each into a `52 cm` length of conduit and seal the outer end with silicone.",
            "Draw a `120°` angle on the board with the protractor and fix the junction box at its point. Drill holes in two neighbouring sides of the box so the conduits leave exactly along the lines, and strap the conduits to the board with cable ties through holes.",
            "Bring the RG6 in through the bottom of the box. Strip `3 cm`, tear off the foil, twist the braid into a pigtail and bare the last centimetre of the centre conductor.",
            "The centre conductor goes into one lever connector with one arm, the braid pigtail into the other with the other arm. The two must not touch.",
            "Measure: `53 cm` from the centre of the box to the tip of each wire. Trim before sealing the conduit ends.",
            "Clip both ferrites onto the cable right under the box; they stop current running down the outside of the cable and spoiling the pattern. Without ferrites, coil 5 turns of cable about `12 cm` across, tied with cable ties, right under the antenna.",
            "Close the box, seal the cable entry with silicone and drill a `3 mm` drain hole at its lowest corner.",
          ] },
          { h3: "Where to put it, and the check" },
          { p: "The board lies level, facing the sky, clear of walls and metal roofs, with the arms along the north–south line, so the point of the V faces east or west. On a balcony, a short mast lifts it above the railing. Height matters less than open sky and distance from noise: routers, LED lamps, power supplies." },
          { p: "In Zarescope, set your location, open the Satellites tab and turn on automatic recording for a pass above `40°`. During the pass the LRPT signal shows in the waterfall as a hump about `120 kHz` wide; the decoded picture lands in the journal without you." },
        ],
      },
      {
        id: "discone", title: "Discone: one antenna for the rest",
        blocks: [
          { p: "A disc over a cone, both made of wires. This one hears well from about `100 MHz` to past `1 GHz` without any tuning: air traffic, amateur 2 m, marine, PMR446, sensors at 433 and 868 MHz, and aircraft at 1090 MHz less well. FM, from 88 MHz, is strong enough to come in fine too. The sizes follow the classic rules: the cone is a quarter wave at the lowest frequency, and the disc is `0.7` of that across." },
          { figure: "discone", caption: "Seen from the side. The disc and the cone never touch; the gap between them, about 1.5 cm, sets how high in frequency the antenna goes.", labels: ["Ø 52 cm · 8 × 26 cm", "75 cm", "30°", "1.5 cm", "65 cm", "ring of PE pipe, Ø 75 cm", "PVC pipe, cable inside"] },
          { h3: "Parts" },
          { parts: "disc" },
          { h3: "Steps" },
          { steps: [
            "Near the top of the PVC pipe, mark two rows of 8 holes, `3 mm`, 45° apart: the disc row `1 cm` under the cap, the cone row `2.5 cm` below it.",
            "Disc: cut 8 wires of `29 cm` and push them straight through the top row, so `26 cm` stand out from the pipe's centre. Inside, strip the ends by `2 cm`, twist them together with a short tail of `1.5 mm²` wire and solder.",
            "Cone: cut 8 wires of `78 cm` and push them through the lower row, `75 cm` outside. Inside, solder their ends to each other in a ring around the path of the cable, again with a tail.",
            "Bring the RG6 up the pipe. Join the centre conductor to the disc's tail and the braid to the cone's tail with lever connectors. With a multimeter there must be no continuity between the centre conductor and the braid.",
            "Bend the cone wires down to `30°` from the mast. Close the PE pipe into a ring `75 cm` across (`2.36 m` around) and tie the wire tips to it with cable ties; the ring ends up about `65 cm` below the top of the cone.",
            "Fit the cap and fill the holes and the cap with silicone. The wires keep their insulation outside; it doesn't hurt reception.",
          ] },
          { h3: "Where to put it, and the check" },
          { p: "Upright, as high as you can and away from metal. On a roof or a balcony mast it hears stations and the airport tens of km away; indoors it is only good for nearby signals. In Zarescope, run the scanner over the whole band and compare what it finds with the kit, then listen to the air traffic and 2 m presets. If the noise line in the spectrum rises when you bring the antenna near the house, the noise comes from the house, not the antenna." },
        ],
      },
      {
        id: "qfh", title: "QFH: the next step for Meteor",
        blocks: [
          { p: "Meteor-M transmits with circular polarisation. A dipole, being linear, loses about `3 dB` of it by design and fades when the satellite is low. The quadrifilar helix (QFH), two loops of slightly different size twisted half a turn around a mast, hears the circular signal whole and sees the whole sky about equally. Build it once the V-dipole has given you pictures." },
          { table: { head: ["Dimension", "Large loop", "Small loop"], rows: [
            ["Conductor length, to cut", "`2387 mm`", "`2268 mm`"],
            ["D: between the holes in the crossbar, centre to centre", "`323 mm`", "`307 mm`"],
            ["H: between the crossbars", "`734 mm`", "`698 mm`"],
            ["Inside diameter", "`318 mm`", "`302 mm`"],
            ["Straight run along the crossbar", "`273 mm`", "`257 mm`"],
            ["Helical run, between the bends", "`842 mm`", "`798 mm`"],
          ] } },
          { p: "Worked out with John Coppens' (ON6JC) calculator formulas, as transcribed by [KF8EEZ](https://kf8eez.github.io/qfh-antenna/live/qfhcalc.html), for `137.9 MHz`, half a turn, one-wavelength loops, a width-to-height ratio of `0.44`, a `5 mm` conductor (the RG6 braid) and a `25 mm` bend radius. Another conductor means new numbers: run the calculator again." },
          { figure: "qfh", caption: "Schematic, from the side: the large loop solid, the small loop dashed. At the top the crossbars sit at the same height, crossed; at the bottom the small loop ends higher.", labels: ["H₁ 734 mm", "H₂ 698 mm", "D₁ 323 · D₂ 307 mm", "cable down the mast"] },
          { h3: "Parts" },
          { parts: "qfh" },
          { h3: "Building it, in short" },
          { steps: [
            "At the top, two crossbars go through the mast, crossed at 90° and `2 cm` apart in height. Drill each with two holes at its loop's D.",
            "At the bottom, the large loop's crossbar sits `734 mm` under the top ones and the small loop's `698 mm`, turned the same way as above.",
            "Each loop is one piece of RG6, with the centre conductor and the braid joined at both ends. It starts by the mast at the top, goes out through its crossbar, spirals down half a turn, crosses through the mast at the bottom, and climbs back up the other side with the same half turn.",
            "For Meteor both loops twist to the left, against an ordinary screw thread, as most builds and [the AMSAT list](https://mailman.amsat.org/hyperkitty/list/amsat-bb@amsat.org/message/5EJH5MQGGC5EKA5KG7TNAS2EWGMD7PT7/) describe.",
            "At the top, connect the centre conductor and the braid of the feed cable to the loop ends following [John Coppens' feed diagram](https://jcoppens.com/ant/qfh/index.en.php), exactly: a swapped connection reverses the polarisation.",
          ] },
          { note: "Descriptions of the twist direction often contradict each other, and one builder got the reverse polarisation while following a diagram ([IK1YRC](https://www.qsl.net/ik1yrc/modifiche-all-antenna-qfh.html)). Compare the QFH with the V-dipole on a high pass: if the QFH is clearly weaker, swap the connections at the top.", label: "Check the polarisation" },
          { note: "Each loop joins the centre conductor to the braid: the QFH is a short circuit for direct current. With it connected, keep Bias-tee off in Zarescope.", label: "Careful" },
        ],
      },
      {
        id: "mast", title: "All antennas on a single mast",
        blocks: [
          { p: "One mast, on the roof or in the garden, can carry the antennas that stay outdoors. You need two of them, three at most, and the V-dipole isn't one of them." },
          { h3: "How many antennas" },
          { list: [
            "The discone, the base antenna for the spectrum and for listening: FM, air traffic, 2 m, PMR446, sensors at 433 and 868 MHz, and aircraft at 1090 MHz over short distances.",
            "The QFH, the final antenna for Meteor-M.",
            "The V-dipole, the first step for Meteor and the reference to test the QFH against. It goes on the balcony, not on the shared mast, and can come down once the QFH works.",
            "A 1090 MHz ground plane, optional: only if the discone receives aircraft over too short a range.",
          ] },
          { note: "Don't use the discone for satellites. A vertical antenna hears least straight above it, which is where the best passes go.", label: "Not for satellites" },
          { h3: "Top to bottom" },
          { figure: "mast", caption: "Schematic, from the side, roughly to scale. The cables run down the mast and through an earthed arrester before they enter the house.", labels: ["QFH", "73 cm", "discone", "Ø 75 cm", "ground plane, 1090 MHz", "arm 30–50 cm", "≥ 1 m", "λ/2 ≈ 1.1 m", "≥ 1 m", "no metal", "non-metal mast", "PVC, fibreglass, wood", "metal is fine here", "one RG6 per antenna", "to the stick", "lightning arrester, earthed"] },
          { list: [
            "The QFH at the top. It needs open sky more than any of the others, and nothing may shade it from above.",
            "At least `1 m` of mast between the QFH and the discone, and more is better. Both work at 137 MHz, where half a wavelength is about `1.1 m` (λ = 300 / 137.9 ≈ `2.18 m`).",
            "The discone below it.",
            "The 1090 MHz ground plane, if you have one, on a side arm of `30–50 cm` or under the discone. At 1090 MHz λ ≈ `27.5 cm`, so a short distance is enough.",
          ] },
          { h3: "Mounting" },
          { list: [
            "A non-metal mast where the antennas are: PVC, fibreglass or wood. If the base is metal, keep at least the last metre under each antenna plastic: metal next to a vertical antenna bends its pattern.",
            "A separate RG6 cable for each antenna. They can all run down the same pipe if they fit.",
            "The QFH is about `73 cm` tall and the discone's cone `75 cm` across, so the mast must be rigid, ideally guyed, and checked in the wind.",
            "A lightning arrester on each cable where it enters the house, connected to earth. For a mast on the roof it is mandatory, not optional.",
          ] },
          { h3: "One stick, one antenna at a time" },
          { p: "With one stick, only one antenna is connected at any moment. The simple answer is a manual A/B coaxial switch indoors: the discone on one side, the QFH on the other." },
          { p: "Since version 0.16.0, Zarescope has an antenna profile: you tell it which antenna is connected, in the receiver panel, and before a satellite pass it warns you if it isn't the right one; while a QFH is connected, it keeps Bias-tee off." },
        ],
      },
      {
        id: "safety", title: "Outdoors, safely",
        blocks: [
          { list: [
            "Never near power lines: if a mast falls, it must not be able to reach a wire. Never on a roof alone, in wind or in rain.",
            "A roof antenna attracts lightning. Ground the cable with a coaxial grounding block where it enters the house, or unplug it from the stick when a storm comes, and don't make your antenna the highest point around.",
            "On a balcony, clamp the mast to the railing; don't just stand it in a flower pot.",
            "Zarescope only receives, and none of these antennas needs a licence. More in [the basics](" + routes.en.gear + "#safety).",
          ] },
        ],
      },
    ],
  },
};

const ro: typeof en = {
  ui: { gear: "Echipament", onThisPage: "Pe această pagină", goals: "Alege ce vrei să recepționezi", more: "Mai mult despre echipament", basics: "Bazele, pentru orice antenă", basicsSub: "lungimi · cablu · amplificatoare · siguranță", build: "Antene de construit acasă", buildSub: "ground plane · dipol în V · discone · QFH", part: "Ce", where: "De unde", price: "Preț", total: "Total" },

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
          { p: "Un discone, o antenă verticală de bandă largă în formă de umbrelă peste un con, acoperă tot ce e aici și mult mai mult, fără nicio reglare; e alegerea obișnuită pentru o antenă fixă afară. Doar pentru traficul aerian, un ground plane de un sfert de undă tăiat pentru 125 MHz (o tijă verticală de `60 cm` și patru tije de `60 cm` înclinate în jos) e o construcție ieftină și eficientă. Amândouă sunt pe pagina [antene de construit acasă](" + routes.ro["gear-build"] + "), cu cote, materiale și pași." },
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
          { p: "Pasul următor e ușor de construit: un ground plane de un sfert de undă. Un fir de `6,9 cm` stă drept în sus dintr-o mufă de panou, iar patru fire de `6,9 cm` coboară înclinate la circa 45°. Nu are nevoie de reglaj și merge bine pe un catarg. Materiale și pași: [construiește un ground plane](" + routes.ro["gear-build"] + "#ground-plane)." },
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
          { p: "Antenele făcute pentru polarizare circulară aud tot semnalul și cerul de jos mai bine. Elicea cvadrifilară (QFH), patru bucle răsucite pe un catarg, și turnstile-ul, doi dipoli încrucișați deasupra unui reflector, sunt construcții populare, cu multe ghiduri online. Făcute cu grijă, oricare bate dipolul în V la pasajele joase; făcute aproximativ, dipolul în V câștigă des. Un dipol în V făcut să stea afară și un QFH cu toate cotele: [antene de construit acasă](" + routes.ro["gear-build"] + "#v-dipole)." },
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
          { p: "Pentru explorat, discone-ul e clasicul: o singură antenă de la circa 25 MHz până peste 1 GHz, verticală, fără reglaj. În casă merge pentru semnalele apropiate; pe acoperiș aude mult mai departe. Unul pe care îl faci într-o după-amiază: [construiește un discone](" + routes.ro["gear-build"] + "#discone)." },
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
  "gear-build": {
    title: "Antene de construit acasă",
    description: "Patru antene pentru RTL-SDR din materiale de bricolaj: ground plane pentru avioane, dipol în V și QFH pentru Meteor-M, discone. Cote, materiale, prețuri, pași.",
    crumb: "Construiește-ți antena",
    h1: "Antene de construit acasă",
    lede: "Dipolul din kit e bun în casă și ca să încerci. Aceste patru antene, făcute din materiale de la magazinul de bricolaj, stau afară definitiv, aud mult mai departe și acoperă împreună tot ce face Zarescope.",
    scene: "build",
    sceneAlt: "O casă cu un catarg pe acoperiș, cu un ground plane mic în vârf și un discone sub el. În grădină, un dipol în V stă culcat pe un stâlp scurt, iar o elice cvadrifilară stă pe catargul ei. Un emițător FM pe un deal îndepărtat, un avion și un satelit trimit fiecare câte o linie spre antena lor.",
    tags: [
      { title: "Ground plane", sub: "1090 MHz · în vârful catargului", hash: "ground-plane" },
      { title: "Discone", sub: "100 MHz–1 GHz · pe acoperiș", hash: "discone" },
      { title: "Dipol în V, culcat", sub: "137,9 MHz · grădină sau balcon", hash: "v-dipole" },
      { title: "QFH", sub: "137,9 MHz · circulară", hash: "qfh" },
    ],
    caption: "Fiecare antenă acolo unde merge cel mai bine: cea pentru avioane cât mai sus, cea de bandă largă pe acoperiș, cele pentru sateliți sub cerul liber.",
    sections: [
      {
        id: "which", title: "Care antenă pentru ce",
        blocks: [
          { p: "Nicio antenă nu e cea mai bună la toate. Avioanele și stațiile portabile vor o antenă verticală; sateliții trec pe deasupra și vor una care se uită în sus; scanerul vrea una care acoperă totul fără reglaje." },
          { figure: "build-lineup", caption: "Cele patru, la aceeași scară. Cea mai mică, pentru avioane, câștigă cel mai mult față de kit.", labels: ["Ground plane", "Dipol în V", "Discone", "QFH", "6,9 cm", "2 × 53 cm", "Ø 75 cm", "73 cm înălțime"] },
          { table: { head: ["În Zarescope", "Frecvența", "Kit", "Ground plane", "Dipol în V", "Discone", "QFH"], rows: [
            ["Radio FM și RDS", "`88–108 MHz`", "bună", "—", "merge", "bună", "merge"],
            ["Trafic aerian (AM)", "`118–137 MHz`", "bună", "ideală", "merge", "ideală", "merge"],
            ["Sateliții Meteor-M", "`137,9 MHz`", "bună", "—", "ideală", "merge", "ideală"],
            ["Radioamatori 2 m, maritim", "`144–163 MHz`", "bună", "ideală", "merge", "ideală", "merge"],
            ["PMR446, LPD433", "`433–446 MHz`", "bună", "ideală", "—", "ideală", "—"],
            ["Senzori (rtl_433)", "`433,92` și `868 MHz`", "bună", "ideală", "—", "ideală", "—"],
            ["Avioane (ADS-B)", "`1090 MHz`", "merge", "ideală", "—", "bună", "—"],
            ["Scanerul, toată banda", "`25 MHz–1,3 GHz`", "merge", "—", "—", "ideală", "—"],
          ] } },
          { p: "Un ground plane se taie pentru o singură bandă, așa că faci câte unul pentru fiecare bandă care te interesează. Toate patru sunt pasive: în Zarescope, Bias-tee rămâne oprit." },
          { table: { head: ["Antena", "Timp", "Lipituri", "Materiale"], rows: [
            ["[Ground plane](#ground-plane)", "o jumătate de oră", "nu", "{cost:gp}"],
            ["[Dipol în V](#v-dipole)", "cam o oră", "nu", "{cost:v}"],
            ["[Discone](#discone)", "o după-amiază", "da", "{cost:disc}"],
            ["[QFH](#qfh)", "un weekend", "nu", "{cost:qfh}"],
          ] } },
          { p: "Prețurile sunt orientative, din magazinele de bricolaj și de electronice din decembrie 2026; verifică-le în magazin. La toate se adaugă cablul și conectorii, comuni pentru toate patru: {cost:common}." },
        ],
      },
      {
        id: "order", title: "Cu ce începi",
        blocks: [
          { steps: [
            "Ground plane-ul de 1090 MHz: o jumătate de oră, câțiva lei și cel mai mare câștig. Afară și sus, vede avioane la sute de kilometri în loc de zeci.",
            "Un dipol în V care stă afară. Zarescope înregistrează pasajele singur, și noaptea, deci antena pentru sateliți trebuie să stea afară, iar kitul nu e făcut pentru asta.",
            "Discone-ul: o după-amiază cu letconul și o singură antenă pentru scaner, FM, trafic aerian, maritim, PMR446 și senzori.",
            "QFH-ul, după ce dipolul în V ți-a dat primele imagini și vrei pasaje joase mai curate.",
          ] },
        ],
      },
      {
        id: "cable", title: "Cablu, conectori și unelte",
        blocks: [
          { p: "Folosește RG6, cablul de la antenele de satelit, cu mufe F: e ieftin, se vinde la metru în orice magazin de bricolaj și pierde mult mai puțin decât cablul subțire din kit (vezi [cablul](" + routes.ro.gear + "#cable)). Are `75 Ω` în loc de `50 Ω`; la recepție, diferența costă sub `0,2 dB`. Un adaptor F mamă → SMA tată îl leagă de stick, iar ca să schimbi antena deșurubezi o singură mufă F." },
          { parts: "common" },
          { h3: "Cum pui o mufă F pe RG6" },
          { steps: [
            "Taie mantaua pe `15 mm`, fără să crestezi tresa (împletitura).",
            "Întoarce tresa peste manta și scoate dielectricul alb pe `10 mm`, ca să rămână conductorul central gol.",
            "Înșurubează mufa peste tresa întoarsă până când dielectricul ajunge la fundul ei; conductorul central iese cu `1–2 mm` în față.",
            "Verifică să nu atingă niciun fir din tresă conductorul central: un singur fir rătăcit scurtcircuitează antena.",
          ] },
          { h3: "Unelte" },
          { p: "Un cutter, un clește de tăiat și unul de dezizolat, un clește de sertizat papuci, un letcon de 40–60 W cu fludor cu flux (doar pentru discone), o bormașină cu burghie de `3`, `4` și `10 mm`, o ruletă și un raportor. Cu un multimetru verifici că nu e scurtcircuit între conductorul central și tresă. Dacă nu le ai:" },
          { parts: "tools" },
          { p: "Le găsești la Dedeman, sau la Leroy Merlin, Hornbach ori Brico Depot: cablu RG6 la metru și mufe F, conductor rigid de cupru H07V-U (FY), țevi și dopuri PVC de scurgere, tub rigid pentru instalații electrice, doze de derivație, conectori Wago 221, coliere, papuci, bandă autovulcanizantă și silicon. Adaptorul F → SMA și feritele cu clips le iei de la eMAG sau de la un magazin de electronice ca Conex Electronic ori Optimus Digital." },
        ],
      },
      {
        id: "ground-plane", title: "Ground plane: un fir în sus, patru în jos",
        blocks: [
          { p: "Un fir de un sfert de undă stă drept în sus dintr-o mufă F, iar alte patru coboară la 45° din plăcuța din jurul ei. Radialele înclinate îi aduc impedanța aproape de a cablului, așa că nu are nevoie de reglaj. Aceeași construcție merge pe orice bandă; se schimbă doar lungimile." },
          { figure: "ground-plane", caption: "Văzut din față. Toate lungimile se măsoară din centrul mufei: elementul vertical în sus, fiecare radială până la vârf. A patra radială e în spate.", labels: ["6,9 cm", "4 × 6,9 cm", "45°", "RG6 spre stick"] },
          { table: { head: ["Pentru", "Frecvența", "Verticalul și fiecare radială", "Fir"], rows: [
            ["Avioane (ADS-B)", "`1090 MHz`", "`6,9 cm`", "conductorul central din RG6, radiale de `1,5 mm²`"],
            ["Senzori, contoare inteligente", "`868 MHz`", "`8,6 cm`", "la fel"],
            ["Senzori, LPD433", "`433,92 MHz`", "`17,3 cm`", "la fel"],
            ["Stații PMR446", "`446,1 MHz`", "`16,8 cm`", "la fel"],
            ["Maritim, radioamatori 2 m", "`156,8 MHz`", "`47,8 cm`", "`4 mm²`, verticalul în tub"],
            ["Trafic aerian", "`125 MHz`", "`60 cm`", "`4 mm²`, verticalul în tub"],
          ] } },
          { h3: "Materiale, pentru 1090 MHz" },
          { parts: "gp" },
          { h3: "Pași" },
          { steps: [
            "Dă o gaură de `10 mm` în mijlocul plăcuței, trece mufa F de trecere prin ea și strânge piulița. Corpul mufei trebuie să atingă bine plăcuța: plăcuța e masa.",
            "Dă patru găuri de `4 mm` în jurul mufei, la vreo `1 cm` de ea, la 90° una de alta.",
            "Taie patru radiale de `7,9 cm` (lungimea finală plus `1 cm`), dezizolează un capăt, sertizează un papuc inel și prinde-le cu șuruburi de plăcuță.",
            "Decojește o bucată de `15 cm` de RG6 până la conductorul central de `1 mm` (oțel cuprat, destul de rigid), îndreaptă-l și bagă-l `1 cm` în mufa de sus. Taie-l la `6,9 cm` deasupra plăcuței.",
            "Scurtează fiecare radială astfel încât să aibă exact `6,9 cm` din centrul mufei până la vârf, apoi îndoaie-le pe toate patru în jos, la 45°.",
            "Pune o picătură de silicon la baza verticalului. După ce înșurubezi cablul dedesubt, înfășoară mufa strâns în bandă autovulcanizantă, fiecare tură peste jumătate din cea de dinainte.",
            "Prinde plăcuța cu șuruburi pe dopul țevii PVC, cu o gaură în dop pentru cablu, și montează țeava vertical, cât mai sus.",
          ] },
          { p: "Pentru maritim sau trafic aerian, verticalul e prea lung și prea gros pentru mufa F: bagă în mufă `1 cm` de conductor central din RG6, leagă-l printr-un Wago de un fir de `4 mm²` și trage firul printr-un tub rigid, ca să stea drept. Fă și radialele din fir de `4 mm²`." },
          { h3: "Unde o pui și cum verifici" },
          { p: "Înălțimea contează mai mult decât orice: vezi [cât de departe vezi](" + routes.ro["gear-aircraft"] + "#placement). Ține cablul scurt; pe 1090 MHz, `10 m` de RG6 pierd cam `2 dB`. În Zarescope, pornește presetarea pentru avioane un sfert de oră cu kitul și apoi cu ground plane-ul, la aceeași oră din zi, și compară câte avioane primești și cât de departe e cel mai îndepărtat de pe radar. Verificarea cerului (Setări › Servicii online) îți spune câte erau de primit." },
        ],
      },
      {
        id: "v-dipole", title: "Dipol în V pentru Meteor-M, afară definitiv",
        blocks: [
          { p: "Același dipol în V ca pe [pagina despre sateliți](" + routes.ro["gear-satellites"] + "#v-dipole), cu brațe de `53 cm` la `120°`, culcat, făcut din fir de cupru în tub ca să poată sta afară luni întregi. Costă cât o masă în oraș și e antena cu care se fac cele mai multe imagini Meteor." },
          { figure: "v-dipole", caption: "Văzut de sus: brațe de 53 cm, la 120°, cu vârfurile spre nord și spre sud. Văzut din lateral: culcat, pe un catarg scurt.", labels: ["53 cm", "120°", "N", "S", "de sus", "din lateral", "culcat"] },
          { h3: "Materiale" },
          { parts: "v" },
          { h3: "Pași" },
          { steps: [
            "Taie două bucăți de fir de `4 mm²`, de câte `56 cm`: `53 cm` de braț plus `3 cm` pentru legătură. Lasă izolația pe ele.",
            "Bagă fiecare fir într-o bucată de tub de `52 cm` și astupă capătul exterior cu silicon.",
            "Desenează pe placă un unghi de `120°` cu raportorul și prinde doza în vârful lui. Dă găuri pe două laturi alăturate ale dozei, ca tuburile să iasă exact pe linii, și prinde tuburile de placă cu coliere trecute prin găuri.",
            "Bagă RG6 prin fundul dozei. Dezizolează `3 cm`, rupe folia, răsucește tresa într-o codiță și scoate dielectricul de pe ultimul centimetru al conductorului central.",
            "Conductorul central intră într-un Wago împreună cu un braț, codița de tresă în celălalt Wago împreună cu celălalt braț. Cele două nu trebuie să se atingă.",
            "Măsoară: `53 cm` din centrul dozei până la vârful fiecărui fir. Taie surplusul înainte să astupi capetele tuburilor.",
            "Prinde ambele ferite pe cablu chiar sub doză; ele opresc curentul care ar curge pe exteriorul cablului și ar strica diagrama antenei. Fără ferite, fă 5 spire din cablu, cu diametrul de vreo `12 cm`, strânse cu coliere chiar sub antenă.",
            "Închide doza, etanșează intrarea cablului cu silicon și dă o gaură de `3 mm` în colțul cel mai de jos, pentru condens.",
          ] },
          { h3: "Unde îl pui și cum verifici" },
          { p: "Placa stă orizontal, cu fața spre cer, departe de pereți și de acoperișuri metalice, cu brațele pe linia nord–sud, deci cu vârful V-ului spre est sau spre vest. Pe balcon, un catarg scurt îl ridică deasupra balustradei. Înălțimea contează mai puțin decât cerul liber și distanța față de zgomot: routere, becuri LED, surse de alimentare." },
          { p: "În Zarescope, setează locația, deschide fila de sateliți și pornește înregistrarea automată pentru un pasaj de peste `40°`. În timpul pasajului, semnalul LRPT apare în waterfall ca o cocoașă lată de vreo `120 kHz`; imaginea decodată ajunge în jurnal fără să faci nimic." },
        ],
      },
      {
        id: "discone", title: "Discone: o antenă pentru tot restul",
        blocks: [
          { p: "Un disc deasupra unui con, ambele din fire. Acesta aude bine de la circa `100 MHz` până peste `1 GHz`, fără niciun reglaj: trafic aerian, radioamatori pe 2 m, maritim, PMR446, senzori pe 433 și 868 MHz și, mai slab, avioane pe 1090 MHz. FM-ul, de la 88 MHz, e destul de puternic ca să se audă bine și el. Dimensiunile urmează regulile clasice: conul are un sfert de undă la frecvența cea mai joasă, iar discul are `0,7` din lungimea asta în diametru." },
          { figure: "discone", caption: "Văzut din lateral. Discul și conul nu se ating niciodată; distanța dintre ele, de vreo 1,5 cm, hotărăște cât de sus în frecvență merge antena.", labels: ["Ø 52 cm · 8 × 26 cm", "75 cm", "30°", "1,5 cm", "65 cm", "inel din țeavă PE, Ø 75 cm", "țeavă PVC, cablul în ea"] },
          { h3: "Materiale" },
          { parts: "disc" },
          { h3: "Pași" },
          { steps: [
            "Aproape de capătul de sus al țevii PVC, marchează două rânduri de câte 8 găuri de `3 mm`, la 45° una de alta: rândul pentru disc la `1 cm` sub dop, rândul pentru con cu `2,5 cm` mai jos.",
            "Discul: taie 8 fire de `29 cm` și bagă-le drept prin rândul de sus, ca să iasă `26 cm` din centrul țevii. În interior, dezizolează capetele pe `2 cm`, răsucește-le împreună cu o codiță de fir de `1,5 mm²` și lipește-le.",
            "Conul: taie 8 fire de `78 cm` și bagă-le prin rândul de jos, cu `75 cm` afară. În interior, lipește-le capetele între ele într-un inel în jurul locului pe unde trece cablul, tot cu o codiță.",
            "Urcă RG6 prin țeavă. Leagă conductorul central de codița discului și tresa de codița conului, cu Wago. Cu multimetrul, între conductorul central și tresă nu trebuie să fie continuitate.",
            "Îndoaie firele conului în jos, la `30°` față de catarg. Închide țeava PE într-un inel cu diametrul de `75 cm` (circumferința de `2,36 m`) și prinde de el vârfurile firelor cu coliere; inelul ajunge cam la `65 cm` sub vârful conului.",
            "Pune dopul și umple găurile și dopul cu silicon. Firele rămân izolate afară; izolația nu încurcă recepția.",
          ] },
          { h3: "Unde îl pui și cum verifici" },
          { p: "Vertical, cât mai sus și departe de metal. Pe acoperiș sau pe un catarg de balcon aude stațiile și aeroportul de la zeci de kilometri; în casă e bun doar pentru semnalele din apropiere. În Zarescope, pornește scanerul pe toată banda și compară ce găsește cu ce găsea kitul, apoi ascultă presetările de trafic aerian și de 2 m. Dacă linia de zgomot din spectru urcă atunci când apropii antena de casă, zgomotul vine din casă, nu din antenă." },
        ],
      },
      {
        id: "qfh", title: "QFH: pasul următor pentru Meteor",
        blocks: [
          { p: "Meteor-M emite cu polarizare circulară. Un dipol, fiind liniar, pierde din principiu cam `3 dB` din ea și are goluri când satelitul e jos. Elicea cvadrifilară (QFH), două bucle de mărimi puțin diferite răsucite o jumătate de tură în jurul unui catarg, aude semnalul circular întreg și vede tot cerul cam la fel. Construiește-o după ce dipolul în V ți-a dat primele imagini." },
          { table: { head: ["Cota", "Bucla mare", "Bucla mică"], rows: [
            ["Lungimea conductorului, de tăiat", "`2387 mm`", "`2268 mm`"],
            ["D: între găurile traversei, centru la centru", "`323 mm`", "`307 mm`"],
            ["H: între traverse", "`734 mm`", "`698 mm`"],
            ["Diametrul interior", "`318 mm`", "`302 mm`"],
            ["Porțiunea dreaptă pe traversă", "`273 mm`", "`257 mm`"],
            ["Porțiunea în elice, între curburi", "`842 mm`", "`798 mm`"],
          ] } },
          { p: "Calculat cu formulele calculatorului lui John Coppens (ON6JC), în transcrierea [KF8EEZ](https://kf8eez.github.io/qfh-antenna/live/qfhcalc.html), pentru `137,9 MHz`, jumătate de tură, bucle de o lungime de undă, raport lățime/înălțime `0,44`, conductor de `5 mm` (tresa RG6) și rază de curbură de `25 mm`. Alt conductor înseamnă alte cote: refă calculul." },
          { figure: "qfh", caption: "Schematic, din lateral: bucla mare cu linie plină, bucla mică punctată. Sus, traversele sunt la același nivel, în cruce; jos, bucla mică se termină mai sus.", labels: ["H₁ 734 mm", "H₂ 698 mm", "D₁ 323 · D₂ 307 mm", "cablul coboară prin catarg"] },
          { h3: "Materiale" },
          { parts: "qfh" },
          { h3: "Construcția, pe scurt" },
          { steps: [
            "Sus, două traverse trec prin catarg în cruce, la 90° și decalate cu `2 cm` pe înălțime. Pe fiecare dai câte două găuri la distanța D a buclei ei.",
            "Jos, traversa buclei mari vine la `734 mm` sub cele de sus, iar a buclei mici la `698 mm`, rotite la fel ca sus.",
            "Fiecare buclă e o singură bucată de RG6, cu conductorul central și tresa legate între ele la ambele capete. Pleacă de lângă catarg, sus, iese prin traversa ei, coboară o jumătate de tură în elice, trece prin catarg pe jos și urcă înapoi pe partea opusă, cu aceeași jumătate de tură.",
            "Pentru Meteor, ambele bucle se răsucesc spre stânga, invers decât filetul unui șurub obișnuit, cum le descriu majoritatea construcțiilor și [lista AMSAT](https://mailman.amsat.org/hyperkitty/list/amsat-bb@amsat.org/message/5EJH5MQGGC5EKA5KG7TNAS2EWGMD7PT7/).",
            "Sus, leagă conductorul central și tresa cablului de coborâre la capetele buclelor exact după [schema de alimentare a lui John Coppens](https://jcoppens.com/ant/qfh/index.en.php): o legătură inversată întoarce polarizarea.",
          ] },
          { note: "Descrierile sensului de răsucire se contrazic des, iar un constructor a primit polarizarea inversă chiar urmând o schemă ([IK1YRC](https://www.qsl.net/ik1yrc/modifiche-all-antenna-qfh.html)). Compară QFH-ul cu dipolul în V pe un pasaj înalt: dacă QFH-ul iese clar mai slab, inversează legăturile de sus.", label: "Verifică polarizarea" },
          { note: "Fiecare buclă leagă conductorul central de tresă: QFH-ul e scurtcircuit în curent continuu. Cu el conectat, Bias-tee rămâne oprit în Zarescope.", label: "Atenție" },
        ],
      },
      {
        id: "mast", title: "Toate antenele pe un singur stâlp",
        blocks: [
          { p: "Un singur stâlp, pe acoperiș sau în curte, poate duce antenele care stau afară. Îți trebuie două, cel mult trei, iar dipolul în V nu e printre ele." },
          { h3: "De câte antene ai nevoie" },
          { list: [
            "Discone‑ul, antena de bază pentru spectru și ascultare: FM, banda aeronautică, 2 m, PMR446, senzorii de 433 și 868 MHz și avioanele pe 1090 MHz, pe distanțe mici.",
            "QFH‑ul, antena finală pentru Meteor-M.",
            "Dipolul în V, primul pas pentru Meteor și referința cu care testezi QFH‑ul. Se pune pe balcon, nu pe stâlpul comun, și poate fi strâns după ce QFH‑ul merge.",
            "Un ground plane pentru 1090 MHz, opțional: doar dacă discone‑ul prinde avioane pe o rază prea mică.",
          ] },
          { note: "Nu folosi discone‑ul pentru sateliți. O antenă verticală aude cel mai slab exact deasupra ei, adică acolo unde trec pasajele cele mai bune.", label: "Nu pentru sateliți" },
          { h3: "Ordinea pe stâlp, de sus în jos" },
          { figure: "mast", caption: "Schematic, din lateral, aproximativ la scară. Cablurile coboară pe stâlp și trec printr-un descărcător legat la pământ înainte să intre în casă.", labels: ["QFH", "73 cm", "discone", "Ø 75 cm", "ground plane, 1090 MHz", "braț 30–50 cm", "≥ 1 m", "λ/2 ≈ 1,1 m", "≥ 1 m", "fără metal", "stâlp nemetalic", "PVC, fibră de sticlă, lemn", "aici poate fi metal", "câte un RG6 pe antenă", "spre stick", "descărcător, legat la pământ"] },
          { list: [
            "QFH‑ul în vârf. Are cea mai mare nevoie de cer liber, iar nimic nu trebuie să-l umbrească de sus.",
            "Cel puțin `1 m` de stâlp între QFH și discone, iar mai mult e mai bine. Amândouă lucrează pe 137 MHz, unde jumătate de lungime de undă are circa `1,1 m` (λ = 300 / 137,9 ≈ `2,18 m`).",
            "Discone‑ul dedesubt.",
            "Ground plane-ul de 1090 MHz, dacă îl ai, pe un braț lateral de `30–50 cm` sau sub discone. La 1090 MHz λ ≈ `27,5 cm`, așa că îi ajunge o distanță mică.",
          ] },
          { h3: "Reguli de montaj" },
          { list: [
            "Stâlp nemetalic în zona antenelor: PVC, fibră de sticlă sau lemn. Dacă baza e metalică, cel puțin ultimul metru de sub fiecare antenă trebuie să fie din plastic: metalul de lângă o antenă verticală îi deformează diagrama.",
            "Un cablu RG6 separat pentru fiecare antenă. Pot coborî toate prin același tub, dacă încap.",
            "QFH‑ul are cam `73 cm` înălțime, iar conul discone‑ului `75 cm` în diametru, așa că stâlpul trebuie să fie rigid, ideal ancorat, și verificat pe vânt.",
            "Un descărcător de trăsnet pe fiecare cablu, acolo unde intră în casă, legat la pământ. Pentru un stâlp pe acoperiș e obligatoriu, nu opțional.",
          ] },
          { h3: "Un singur stick, o singură antenă odată" },
          { p: "Cu un singur stick, doar o antenă e conectată la un moment dat. Soluția simplă e un comutator coaxial A/B manual, montat în casă: discone‑ul pe o parte, QFH‑ul pe cealaltă." },
          { p: "Din versiunea 0.16.0, Zarescope are un profil de antenă: îi spui în panoul receptorului ce antenă e conectată, iar înainte de un pasaj de satelit te avertizează dacă nu e cea potrivită; cât timp e conectat un QFH, ține Bias-tee oprit." },
        ],
      },
      {
        id: "safety", title: "Afară, în siguranță",
        blocks: [
          { list: [
            "Niciodată lângă linii electrice: dacă un catarg cade, nu trebuie să poată atinge un fir. Niciodată pe acoperiș singur, pe vânt sau pe ploaie.",
            "O antenă pe acoperiș atrage trăsnetul. Leagă cablul la pământ cu un descărcător coaxial acolo unde intră în casă, sau scoate-l din stick când vine furtuna, și nu face din antenă punctul cel mai înalt din jur.",
            "Pe balcon, prinde catargul de balustradă cu bride; nu-l pune doar într-un ghiveci.",
            "Zarescope doar recepționează, iar niciuna dintre aceste antene nu are nevoie de autorizație. Mai multe în [bazele](" + routes.ro.gear + "#safety).",
          ] },
        ],
      },
    ],
  },
};

export const gear = { en, ro };
export const gearText = (lang: Lang) => gear[lang];
export const gearGoals: GearPageId[] = ["gear-fm-airband", "gear-aircraft", "gear-satellites", "gear-scanning"];
