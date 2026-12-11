// SPDX-License-Identifier: GPL-3.0-or-later
//
// The string table. See Strings.h.

#include "ui/Strings.h"

#include <array>

namespace zarescope::ui {

namespace {

struct Entry {
    StringId id;
    std::string_view english;
    std::string_view romanian;
};

// One row per StringId, in enum order. The static_assert below fails the
// build if a row is missing or out of place.
constexpr std::array<Entry, kStringCount> kStrings{{
    // Empty state
    {StringId::EmptyTitle, "Nothing to show yet", "Nimic de afișat încă"},
    {StringId::EmptyBody, "Connect an RTL-SDR stick to see the live spectrum, or open a recording.",
     "Conectează un stick RTL-SDR ca să vezi spectrul live sau deschide o înregistrare."},
    {StringId::ConnectReceiver, "Connect receiver", "Conectează receptorul"},
    {StringId::OpenRecording, "Open recording…", "Deschide o înregistrare…"},
    // Top bar
    {StringId::ReceiverChipNone, "No receiver", "Niciun receptor"},
    {StringId::ReceiverChipOpening, "Opening…", "Se deschide…"},
    {StringId::ChipLive, "LIVE", "LIVE"},
    {StringId::ChipReplay, "REPLAY", "REDARE"},
    {StringId::ThemeLabel, "Theme", "Temă"},
    {StringId::ThemeDark, "Dark", "Întunecată"},
    {StringId::ThemeLight, "Light", "Luminoasă"},
    {StringId::GainLabel, "Gain", "Câștig"},
    {StringId::GainAuto, "Auto", "Automat"},
    {StringId::GainAutomaticTuner, "Automatic (the tuner decides)", "Automat (decide tunerul)"},
    {StringId::GainOverload, "Overload", "Saturat"},
    {StringId::GainClipped, "Clipped samples", "Eșantioane saturate"},
    {StringId::GainOverloadHint,
     "Too much gain for the strongest signal here. Lower it until the warning goes away.",
     "Câștig prea mare pentru cel mai puternic semnal de aici. Scade-l până dispare "
     "avertismentul."},
    {StringId::GainOverloadHintAuto,
     "The automatic gain is too high for the strongest signal here. Turn it off, then lower the "
     "gain "
     "until the warning goes away.",
     "Câștigul automat e prea mare pentru cel mai puternic semnal de aici. Dezactivează-l, apoi "
     "scade "
     "câștigul până dispare avertismentul."},
    {StringId::Record, "Record", "Înregistrează"},
    {StringId::StopRecording, "Stop recording", "Oprește înregistrarea"},
    {StringId::SettingsLabel, "Settings", "Setări"},
    {StringId::LanguageLabel, "Language", "Limbă"},
    {StringId::ModeLabel, "How the signal becomes sound (demodulation)",
     "Cum devine semnalul sunet (demodulare)"},
    {StringId::ModeOff, "Off", "Oprit"},
    {StringId::AudioLabel, "Sound", "Sunet"},
    {StringId::VolumeLabel, "Volume", "Volum"},
    {StringId::SquelchLabel, "Squelch: silence below this signal level",
     "Squelch: liniște sub acest nivel de semnal"},
    {StringId::SquelchOffValue, "off", "oprit"},
    {StringId::SignalLevel, "Signal in the channel: {}", "Semnal în canal: {}"},
    {StringId::BandwidthLabel, "Channel width", "Lățimea canalului"},
    {StringId::DeemphasisLabel, "De-emphasis", "De-emfază"},
    {StringId::Deemphasis50, "50 µs (Europe)", "50 µs (Europa)"},
    {StringId::Deemphasis75, "75 µs (Americas)", "75 µs (Americi)"},
    {StringId::NoSoundOutput, "No sound: {}", "Fără sunet: {}"},
    {StringId::PresetsLabel, "Presets", "Presetări"},
    {StringId::PresetFmBroadcast, "FM radio", "Radio FM"},
    {StringId::PresetAirband, "Airband (AM)", "Bandă aeronautică (AM)"},
    {StringId::PresetAmateur2m, "2 m amateur band", "Banda de 2 m (radioamatori)"},
    {StringId::PresetPmr446, "PMR446 walkie-talkies", "Stații PMR446"},
    {StringId::PresetAdsb, "Aircraft (ADS-B)", "Avioane (ADS-B)"},
    {StringId::PresetMeteor, "Meteor-M weather satellites", "Sateliți meteo Meteor-M"},
    {StringId::FrequencyHelp,
     "Scroll over a digit, or click it and use ↑ ↓, to change that digit. Type digits to enter a "
     "frequency.",
     "Derulează peste o cifră sau dă clic pe ea și folosește ↑ ↓ ca s-o schimbi. Tastează cifre "
     "ca să introduci o frecvență."},
    {StringId::FrequencyFixedHelp, "A recording stays on the frequency it was made on.",
     "O înregistrare rămâne pe frecvența la care a fost făcută."},
    // Device panel
    {StringId::ReceiversTitle, "Receivers", "Receptoare"},
    {StringId::Searching, "Looking for RTL-SDR sticks…", "Se caută stickuri RTL-SDR…"},
    {StringId::NoReceiverFound, "No RTL-SDR stick found. Plug one in, then search again.",
     "Niciun stick RTL-SDR găsit. Conectează unul, apoi caută din nou."},
    {StringId::SearchAgain, "Search again", "Caută din nou"},
    {StringId::Open, "Open", "Deschide"},
    {StringId::SerialNumber, "Serial {}", "Serie {}"},
    {StringId::CloseReceiver, "Close receiver", "Închide receptorul"},
    {StringId::CloseRecording, "Close recording", "Închide înregistrarea"},
    {StringId::TunerLabel, "Tuner", "Tuner"},
    {StringId::IdentityConsistent, "The tuner matches the model the stick reports.",
     "Tunerul corespunde modelului raportat de stick."},
    {StringId::IdentityMismatch,
     "The stick reports itself as an {}, but its tuner isn't the one that model uses. It may be "
     "a counterfeit.",
     "Stickul se declară {}, dar tunerul nu este cel folosit de acest model. Poate fi o "
     "contrafacere."},
    {StringId::IdentityUnverifiable, "A generic stick: it reports no model to check.",
     "Stick generic: nu raportează un model de verificat."},
    {StringId::SampleRateLabel, "Sample rate", "Rată de eșantionare"},
    {StringId::PpmLabel, "Frequency correction (ppm)", "Corecție de frecvență (ppm)"},
    {StringId::BiasTeeLabel, "Bias-tee (antenna power)", "Bias-tee (alimentarea antenei)"},
    {StringId::BiasTeeWarning,
     "The bias-tee sends 4.5 V up the antenna cable to power an LNA or an active antenna. With a "
     "plain antenna, or one that shorts DC, it can damage the stick or the antenna.",
     "Bias-tee trimite 4,5 V pe cablul antenei, ca să alimenteze un LNA sau o antenă activă. Cu o "
     "antenă simplă sau una care scurtcircuitează curentul continuu poate strica stickul sau "
     "antena."},
    {StringId::BiasTeeTurnOn, "Turn on bias-tee", "Pornește bias-tee"},
    {StringId::Cancel, "Cancel", "Renunță"},
    {StringId::RecordingFromFile, "Recording · {} · {}", "Înregistrare · {} · {}"},
    // Banners
    {StringId::RecordingBanner, "Recording {} — {} · {}", "Înregistrare {} — {} · {}"},
    {StringId::RecordingEndedRetune, "Recording ended because the frequency changed. Saved {}.",
     "Înregistrarea s-a oprit pentru că s-a schimbat frecvența. Salvată: {}."},
    {StringId::RecordingFailed, "Recording failed: {}", "Înregistrarea a eșuat: {}"},
    {StringId::ReceiverFailed, "Couldn't open the receiver: {}",
     "Receptorul nu a putut fi deschis: {}"},
    {StringId::Dismiss, "Dismiss", "Închide"},
    // Spectrum
    {StringId::TabSpectrum, "Spectrum", "Spectru"},
    {StringId::FftInfo, "FFT {} · {}/bin", "FFT {} · {}/bin"},
    {StringId::FftSizeLabel, "FFT size", "Mărime FFT"},
    {StringId::SmoothingLabel, "Spectrum smoothing", "Netezirea spectrului"},
    {StringId::WaterfallFloorLabel, "Waterfall floor", "Pragul de jos al waterfall-ului"},
    {StringId::WaterfallCeilingLabel, "Waterfall ceiling", "Pragul de sus al waterfall-ului"},
    {StringId::FitToSignal, "Fit to signal", "Potrivește după semnal"},
    {StringId::TuneHint, "Click to listen here, scroll to step",
     "Clic ca să asculți aici, derulează ca să pășești"},
    // Aircraft
    {StringId::TabAircraft, "Aircraft", "Avioane"},
    {StringId::ColCallsign, "Callsign", "Indicativ"},
    {StringId::ColAltitude, "Altitude", "Altitudine"},
    {StringId::ColSpeed, "Speed", "Viteză"},
    {StringId::ColDistance, "Distance", "Distanță"},
    {StringId::ColSeen, "Seen", "Văzut"},
    {StringId::AdsbHint,
     "Aircraft appear when the receiver listens to 1090 MHz at 2 MS/s. The Aircraft (ADS-B) preset "
     "sets both.",
     "Avioanele apar când receptorul ascultă 1090 MHz la 2 MS/s. Presetarea Avioane (ADS-B) le "
     "setează pe amândouă."},
    {StringId::TuneAdsb, "Tune to ADS-B", "Acordează pe ADS-B"},
    {StringId::AdsbListening,
     "Listening on 1090 MHz. Aircraft show up here as soon as one is heard; an outdoor antenna "
     "helps a lot.",
     "Se ascultă pe 1090 MHz. Avioanele apar aici imediat ce unul e recepționat; o antenă afară "
     "ajută mult."},
    {StringId::NeedStation,
     "Set your station's location in Settings to place aircraft on the radar.",
     "Setează locația stației în Setări ca să apară avioanele pe radar."},
    {StringId::StationLabel, "Station location", "Locația stației"},
    {StringId::LatitudeLabel, "Latitude (° north)", "Latitudine (° nord)"},
    {StringId::LongitudeLabel, "Longitude (° east)", "Longitudine (° est)"},
    {StringId::UseLocation, "Use this location", "Folosește această locație"},
    {StringId::CompassNorth, "N", "N"},
    {StringId::CompassEast, "E", "E"},
    {StringId::CompassSouth, "S", "S"},
    {StringId::CompassWest, "W", "V"},
    // Satellites
    {StringId::TabSatellites, "Satellites", "Sateliți"},
    {StringId::NeedStationSatellites,
     "Set your station's location in Settings to see when the satellites pass over you.",
     "Setează locația stației în Setări ca să vezi când trec sateliții deasupra ta."},
    {StringId::WaitingForTle, "Getting the satellites' orbits (TLE) from CelesTrak…",
     "Se descarcă orbitele sateliților (TLE) de la CelesTrak…"},
    {StringId::TleError, "Couldn't update the orbits: {}",
     "Orbitele nu au putut fi actualizate: {}"},
    {StringId::TleAge, "Orbits from CelesTrak, {} old", "Orbite de la CelesTrak, vechi de {}"},
    {StringId::NextPass, "NEXT PASS", "URMĂTORUL PASAJ"},
    {StringId::PassInProgress, "Overhead, {} left", "Deasupra, mai are {}"},
    {StringId::MaxElevationShort, "Max el", "El. max"},
    {StringId::NoPasses, "No passes above {}° in the next 48 hours.",
     "Niciun pasaj peste {}° în următoarele 48 de ore."},
    {StringId::ColSatellite, "Satellite", "Satelit"},
    {StringId::ColStart, "Starts", "Începe"},
    {StringId::ColDuration, "Duration", "Durată"},
    {StringId::ColDirection, "Direction", "Direcție"},
    {StringId::Northbound, "northbound", "spre nord"},
    {StringId::Southbound, "southbound", "spre sud"},
    {StringId::MinElevationLabel, "Minimum pass elevation", "Elevația minimă a pasajului"},
    {StringId::AltitudeLabel, "Altitude ({})", "Altitudine ({})"},
    {StringId::NotifyTitle, "{} passes in 5 minutes", "{} trece în 5 minute"},
    {StringId::NotifyBody, "Up to {}°, rising at {} in the {}.",
     "Până la {}°, răsare la {} spre {}."},
    // Automatic pass recording (M5)
    {StringId::AutoRecordLabel, "Record and decode passes automatically",
     "Înregistrează și decodează automat pasajele"},
    {StringId::AutoRecordHelp,
     "At each pass the receiver tunes to the satellite, records until it sets, then SatDump turns "
     "the recording into images.",
     "La fiecare pasaj receptorul se acordează pe satelit, înregistrează până apune, apoi SatDump "
     "transformă înregistrarea în imagini."},
    {StringId::AutoRecordAwake,
     "Keep the Mac awake and the receiver connected: a sleeping Mac misses passes.",
     "Ține Mac-ul treaz și receptorul conectat: un Mac în repaus ratează pasajele."},
    {StringId::SatDumpReady, "SatDump is installed", "SatDump e instalat"},
    {StringId::SatDumpReadyVersion, "SatDump {} is installed", "SatDump {} e instalat"},
    {StringId::SatDumpMissing,
     "SatDump isn't installed, so recordings can't be turned into images. Install it in Terminal, "
     "then check again:",
     "SatDump nu e instalat, deci înregistrările nu pot fi transformate în imagini. Instalează-l "
     "din Terminal, apoi verifică din nou:"},
    {StringId::SatDumpInstallCommand, "brew install --cask satdump", "brew install --cask satdump"},
    {StringId::SatDumpLooking, "Looking for SatDump…", "Caut SatDump…"},
    {StringId::CheckAgain, "Check again", "Verifică din nou"},
    {StringId::WillRecord, "Recorded automatically", "Se înregistrează automat"},
    {StringId::PassPreparing, "Tuning to {} for {}…", "Acord pe {} pentru {}…"},
    {StringId::PassRecording, "Recording the {} pass — {} left · {}",
     "Înregistrez pasajul {} — {} rămase · {}"},
    {StringId::PassSaving, "Saving the {} recording…", "Salvez înregistrarea {}…"},
    {StringId::PassDecoding, "Decoding {} with SatDump…", "Decodez {} cu SatDump…"},
    {StringId::PassDecodingPercent, "Decoding {} with SatDump — {} %",
     "Decodez {} cu SatDump — {} %"},
    {StringId::PassImagesSaved, "{}: images saved ({})", "{}: imagini salvate ({})"},
    {StringId::ShowInFinder, "Show in Finder", "Arată în Finder"},
    {StringId::ShowLog, "Show log", "Arată logul"},
    {StringId::PassFailStopped, "{}: stopped before the recording began",
     "{}: oprit înainte să înceapă înregistrarea"},
    {StringId::PassFailEnded, "{}: the pass ended before the receiver was ready",
     "{}: pasajul s-a încheiat înainte ca receptorul să fie gata"},
    {StringId::PassFailOffFrequency,
     "{}: the recording being played isn't on the satellite's frequency",
     "{}: înregistrarea redată nu e pe frecvența satelitului"},
    {StringId::PassFailReceiver, "{}: the receiver couldn't be used ({})",
     "{}: receptorul nu a putut fi folosit ({})"},
    {StringId::PassFailTune, "{}: the receiver didn't tune in time",
     "{}: receptorul nu s-a acordat la timp"},
    {StringId::PassFailRecorder, "{}: the recording failed ({})", "{}: înregistrarea a eșuat ({})"},
    {StringId::PassFailTooShort, "{}: too little was recorded to decode",
     "{}: s-a înregistrat prea puțin pentru decodare"},
    {StringId::PassFailNoSatDump, "{}: recorded, but SatDump isn't installed to decode it",
     "{}: înregistrat, dar SatDump nu e instalat pentru decodare"},
    {StringId::PassFailSatDump, "{}: SatDump failed ({})", "{}: SatDump a eșuat ({})"},
    {StringId::PassFailNoImage, "{}: SatDump found no image; the signal was probably too weak",
     "{}: SatDump nu a găsit nicio imagine; semnalul a fost probabil prea slab"},
    {StringId::ControlsLocked, "A pass is being recorded: tuning is back when it ends.",
     "Se înregistrează un pasaj: acordul revine când se termină."},
    // Discovery, journal, tooltips, settings (M6)
    {StringId::TabDiscover, "Discover", "Descoperă"},
    {StringId::TabJournal, "Journal", "Jurnal"},
    {StringId::TipTabDiscover, "Where to start: what you can receive, and how.",
     "De unde să începi: ce poți recepționa și cum."},
    {StringId::TipTabSpectrum,
     "The radio spectrum around the tuned frequency, and its history in the waterfall.",
     "Spectrul radio din jurul frecvenței acordate și istoricul lui în cascadă."},
    {StringId::TipTabAircraft, "Aircraft decoded from their ADS-B broadcasts at 1090 MHz.",
     "Avioane decodate din emisiile lor ADS-B pe 1090 MHz."},
    {StringId::TipTabSatellites,
     "Weather satellite passes over your location, and automatic recording.",
     "Pasajele sateliților meteo deasupra locației tale și înregistrarea automată."},
    {StringId::TipTabJournal, "Everything received: passes, images, aircraft and your recordings.",
     "Tot ce s-a recepționat: pasaje, imagini, avioane și înregistrările tale."},
    {StringId::TipGain,
     "Tuner gain. Higher hears weaker signals but overloads near strong ones; Auto lets the tuner "
     "decide.",
     "Câștigul tunerului. Mai mare aude semnale slabe, dar se saturează lângă cele puternice; Auto "
     "lasă tunerul să decidă."},
    {StringId::TipGainOverload,
     "{} of the samples hit the converter's limit: the signal is too strong for this gain, and "
     "false "
     "signals appear across the spectrum. Click to lower the gain.",
     "{} din eșantioane ating limita convertorului: semnalul e prea puternic pentru acest câștig "
     "și "
     "apar semnale false în tot spectrul. Clic pentru a scădea câștigul."},
    {StringId::TipMode,
     "How the signal becomes sound: WFM for broadcast radio, NFM for walkie-talkies and amateurs, "
     "AM for aircraft.",
     "Cum devine semnalul sunet: WFM pentru radio, NFM pentru stații portabile și radioamatori, AM "
     "pentru avioane."},
    {StringId::TipRecord,
     "Save the raw signal (IQ) to a file you can play back later, here or in other SDR software.",
     "Salvează semnalul brut (IQ) într-un fișier pe care îl poți reda mai târziu, aici sau în alte "
     "programe SDR."},
    {StringId::TipDevice,
     "The receiver in use. Click to pick another, open a recording, or set its sample rate and "
     "correction.",
     "Receptorul folosit. Clic pentru altul, pentru a deschide o înregistrare sau pentru rata de "
     "eșantionare și corecție."},
    {StringId::TipLive, "Showing what the receiver hears right now.",
     "Arată ce aude receptorul chiar acum."},
    {StringId::TipReplay, "Playing back a recording, not live.",
     "Redă o înregistrare, nu în direct."},
    {StringId::TipFft,
     "How finely the spectrum is split: more points show narrower signals but update more slowly.",
     "Cât de fin e împărțit spectrul: mai multe puncte arată semnale mai înguste, dar se "
     "actualizează mai rar."},
    {StringId::TipAutoRecord,
     "When on, every Meteor pass above the minimum elevation is recorded and decoded without you.",
     "Când e pornit, fiecare pasaj Meteor peste elevația minimă e înregistrat și decodat fără "
     "tine."},
    {StringId::TipExport, "Save the events shown, with the current filter, to a file.",
     "Salvează evenimentele afișate, cu filtrul curent, într-un fișier."},
    {StringId::TipShow, "Show it in Finder.", "Arată în Finder."},
    {StringId::JournalAll, "All", "Toate"},
    {StringId::JournalPasses, "Passes", "Pasaje"},
    {StringId::JournalImages, "Images", "Imagini"},
    {StringId::JournalAircraft, "Aircraft", "Avioane"},
    {StringId::JournalRecordings, "Recordings", "Înregistrări"},
    {StringId::JournalSearch, "Search", "Caută"},
    {StringId::ExportCsv, "Export CSV", "Exportă CSV"},
    {StringId::ExportJson, "Export JSON", "Exportă JSON"},
    {StringId::JournalEmpty,
     "Nothing here yet. Satellite passes, decoded images, the aircraft seen each day and your "
     "recordings appear as they happen.",
     "Nimic deocamdată. Pasajele, imaginile decodate, avioanele văzute în fiecare zi și "
     "înregistrările tale apar pe măsură ce se întâmplă."},
    {StringId::JournalNoMatch, "No events match this filter.",
     "Niciun eveniment nu se potrivește filtrului."},
    {StringId::JournalUnavailable, "The journal isn't available: {}",
     "Jurnalul nu e disponibil: {}"},
    {StringId::JournalExported, "Saved {}", "Salvat {}"},
    {StringId::ColTime, "Time", "Ora"},
    {StringId::ColKind, "Kind", "Tip"},
    {StringId::ColEvent, "Event", "Eveniment"},
    {StringId::ColDetail, "Details", "Detalii"},
    {StringId::Show, "Show", "Arată"},
    {StringId::KindPass, "Pass", "Pasaj"},
    {StringId::KindImages, "Images", "Imagini"},
    {StringId::KindAircraft, "Aircraft", "Avion"},
    {StringId::KindRecording, "Recording", "Înregistrare"},
    {StringId::DiscoverTitle, "Start here", "Începe aici"},
    {StringId::DiscoverIntro,
     "Three steps to your first signal. Everything below works with any RTL-SDR stick.",
     "Trei pași până la primul semnal. Tot ce urmează merge cu orice stick RTL-SDR."},
    {StringId::StepLocation,
     "Set your location, so Zarescope knows which satellites pass over you and how far away "
     "aircraft are.",
     "Setează-ți locația, ca Zarescope să știe ce sateliți trec deasupra ta și cât de departe sunt "
     "avioanele."},
    {StringId::StepLocationAction, "Set location", "Setează locația"},
    {StringId::StepReceiver,
     "Connect your receiver, or open a recording to look around without one.",
     "Conectează receptorul sau deschide o înregistrare ca să explorezi fără el."},
    {StringId::StepReceiverAction, "Connect", "Conectează"},
    {StringId::StepPick, "Pick something to listen to or watch below.",
     "Alege mai jos ceva de ascultat sau de urmărit."},
    {StringId::StepDone, "Done", "Gata"},
    {StringId::CatBroadcast, "Broadcast radio", "Radio"},
    {StringId::CatAviation, "Aviation", "Aviație"},
    {StringId::CatAmateur, "Radio amateurs and walkie-talkies", "Radioamatori și stații portabile"},
    {StringId::CatSatellites, "Weather satellites", "Sateliți meteo"},
    {StringId::DiscFmTitle, "FM radio", "Radio FM"},
    {StringId::DiscFmText,
     "FM stations between 88 and 108 MHz: the easiest first signal, strong almost everywhere. Each "
     "station shows as a wide band on the waterfall; click one to tune it.",
     "Posturile FM între 88 și 108 MHz: cel mai ușor prim semnal, puternic aproape peste tot. "
     "Fiecare post apare ca o bandă lată în cascadă; dă clic pe unul ca să-l acordezi."},
    {StringId::DiscFmAntenna,
     "Antenna: the telescopic dipole from the kit, arms about 75 cm each, vertical.",
     "Antenă: dipolul telescopic din kit, brațe de circa 75 cm fiecare, vertical."},
    {StringId::DiscAirbandTitle, "Air traffic control", "Controlul traficului aerian"},
    {StringId::DiscAirbandText,
     "Pilots and controllers talk in AM between 118 and 137 MHz. Calls are short, so leave squelch "
     "on and wait; near an airport you'll hear the tower and ground.",
     "Piloții și controlorii vorbesc în AM între 118 și 137 MHz. Mesajele sunt scurte, deci lasă "
     "squelch-ul pornit și așteaptă; lângă un aeroport vei auzi turnul și solul."},
    {StringId::DiscAirbandAntenna,
     "Antenna: the dipole with arms about 55 cm, vertical, as high and clear of buildings as you "
     "can.",
     "Antenă: dipolul cu brațe de circa 55 cm, vertical, cât mai sus și departe de clădiri."},
    {StringId::DiscAdsbTitle, "Aircraft on radar (ADS-B)", "Avioane pe radar (ADS-B)"},
    {StringId::DiscAdsbText,
     "Aircraft broadcast their identity, position, altitude and speed at 1090 MHz. Zarescope "
     "decodes them and draws them on a radar around your location.",
     "Avioanele își transmit identitatea, poziția, altitudinea și viteza pe 1090 MHz. Zarescope le "
     "decodează și le desenează pe un radar în jurul locației tale."},
    {StringId::DiscAdsbAntenna,
     "Antenna: short dipole arms (about 7 cm), vertical, by a window; range grows a lot with "
     "height.",
     "Antenă: brațe scurte ale dipolului (circa 7 cm), vertical, lângă o fereastră; raza crește "
     "mult cu înălțimea."},
    {StringId::Disc2mTitle, "Amateur radio, 2 m band", "Radioamatori, banda de 2 m"},
    {StringId::Disc2mText,
     "Radio amateurs talk in narrowband FM between 144 and 146 MHz, often through repeaters near "
     "145.6–145.8 MHz. Activity peaks in the evening and at weekends.",
     "Radioamatorii vorbesc în FM îngust între 144 și 146 MHz, adesea prin repetoare în jur de "
     "145,6–145,8 MHz. Activitatea e mai mare seara și în weekend."},
    {StringId::Disc2mAntenna, "Antenna: the dipole with arms about 50 cm, vertical.",
     "Antenă: dipolul cu brațe de circa 50 cm, vertical."},
    {StringId::DiscPmrTitle, "PMR446 walkie-talkies", "Stații PMR446"},
    {StringId::DiscPmrText,
     "Licence-free walkie-talkies used across Europe, on 16 channels from 446.006 to 446.194 MHz. "
     "Their range is short, so what you hear is nearby.",
     "Stații fără licență folosite în toată Europa, pe 16 canale între 446,006 și 446,194 MHz. "
     "Raza lor e mică, deci ce auzi e în apropiere."},
    {StringId::DiscPmrAntenna, "Antenna: the dipole with arms about 16 cm, vertical.",
     "Antenă: dipolul cu brațe de circa 16 cm, vertical."},
    {StringId::DiscMeteorTitle, "Meteor-M weather images", "Imagini meteo Meteor-M"},
    {StringId::DiscMeteorText,
     "Russia's Meteor-M satellites send pictures of the Earth at 137.9 MHz as they pass over, a "
     "few times a day. Zarescope plans the passes and, with SatDump installed, records and decodes "
     "them by itself.",
     "Sateliții rusești Meteor-M trimit imagini ale Pământului pe 137,9 MHz când trec deasupra, de "
     "câteva ori pe zi. Zarescope planifică pasajele și, cu SatDump instalat, le înregistrează și "
     "le decodează singur."},
    {StringId::DiscMeteorAntenna,
     "Antenna: the dipole as a V (arms 53 cm, 120° apart), horizontal, pointing north–south, under "
     "open sky.",
     "Antenă: dipolul în V (brațe de 53 cm, la 120°), orizontal, orientat nord–sud, sub cerul "
     "liber."},
    {StringId::ActionListen, "Listen", "Ascultă"},
    {StringId::ActionShowAircraft, "Show aircraft", "Arată avioanele"},
    {StringId::ActionPlanPasses, "Plan passes", "Planifică pasaje"},
    {StringId::ActionConnectFirst, "Connect a receiver", "Conectează un receptor"},
    {StringId::SettingsReceiver, "Receiver", "Receptor"},
    {StringId::DefaultRateLabel, "Sample rate when a receiver opens",
     "Rata de eșantionare la deschiderea receptorului"},
    {StringId::DataFolderLabel, "Data folder (recordings, images, journal)",
     "Dosarul de date (înregistrări, imagini, jurnal)"},
    {StringId::DataFolderDefault, "Default: Application Support", "Implicit: Application Support"},
    {StringId::Choose, "Choose…", "Alege…"},
    {StringId::UseDefault, "Use default", "Folosește implicit"},
    {StringId::RestartNote, "Takes effect when Zarescope restarts.",
     "Se aplică după repornirea Zarescope."},
    {StringId::SatellitesSection, "Satellites", "Sateliți"},
    {StringId::KeepRecordings, "Keep pass recordings after decoding (about 2 MB/s)",
     "Păstrează înregistrările pasajelor după decodare (circa 2 MB/s)"},
    // Text size and location (Settings)
    {StringId::TextSizeLabel, "Text size", "Mărimea textului"},
    {StringId::TextSizeStandard, "Standard", "Standard"},
    {StringId::TextSizeLarge, "Large", "Mare"},
    {StringId::TextSizeLarger, "Larger", "Foarte mare"},
    {StringId::UnitsLabel, "Units", "Unități de măsură"},
    {StringId::UnitsMetric, "Metric", "Metrice"},
    {StringId::UnitsAviation, "Aviation", "Aviatice"},
    {StringId::UnitsImperial, "Imperial", "Imperiale"},
    {StringId::UseMyLocation, "Use my current location", "Folosește locația mea actuală"},
    {StringId::Locating, "Finding your location…", "Caut locația ta…"},
    {StringId::LocationFound, "Found, within about {}.", "Găsită, cu o precizie de circa {}."},
    {StringId::LocationDenied,
     "Zarescope isn't allowed to use your location. Turn it on in System Settings › Privacy & "
     "Security › Location Services, or type the coordinates.",
     "Zarescope nu are voie să folosească locația. Activeaz-o în System Settings › Privacy & "
     "Security › Location Services sau scrie coordonatele."},
    {StringId::LocationDisabled,
     "Location Services are off on this Mac. Turn them on in System Settings › Privacy & Security, "
     "or type the coordinates.",
     "Serviciile de localizare sunt oprite pe acest Mac. Pornește-le în System Settings › Privacy "
     "& Security sau scrie coordonatele."},
    {StringId::LocationFailed, "The location couldn't be found ({}). Type the coordinates instead.",
     "Locația nu a putut fi găsită ({}). Scrie coordonatele."},
    // Menu bar, Help and About
    {StringId::MenuAbout, "About Zarescope", "Despre Zarescope"},
    {StringId::MenuSettings, "Settings…", "Setări…"},
    {StringId::MenuHide, "Hide Zarescope", "Ascunde Zarescope"},
    {StringId::MenuHideOthers, "Hide Others", "Ascunde celelalte"},
    {StringId::MenuShowAll, "Show All", "Arată tot"},
    {StringId::MenuQuit, "Quit Zarescope", "Închide Zarescope"},
    {StringId::MenuFile, "File", "Fișier"},
    {StringId::MenuConnect, "Connect Receiver…", "Conectează receptorul…"},
    {StringId::MenuOpenRecording, "Open Recording…", "Deschide o înregistrare…"},
    {StringId::MenuStartRecording, "Start Recording", "Începe înregistrarea"},
    {StringId::MenuStopRecording, "Stop Recording", "Oprește înregistrarea"},
    {StringId::MenuCloseReceiver, "Close Receiver", "Închide receptorul"},
    {StringId::MenuCloseRecording, "Close Recording", "Închide înregistrarea"},
    {StringId::MenuExportCsv, "Export Journal as CSV…", "Exportă jurnalul ca CSV…"},
    {StringId::MenuExportJson, "Export Journal as JSON…", "Exportă jurnalul ca JSON…"},
    {StringId::MenuCloseWindow, "Close Window", "Închide fereastra"},
    {StringId::MenuEdit, "Edit", "Editare"},
    {StringId::MenuUndo, "Undo", "Anulează"},
    {StringId::MenuRedo, "Redo", "Refă"},
    {StringId::MenuCut, "Cut", "Taie"},
    {StringId::MenuCopy, "Copy", "Copiază"},
    {StringId::MenuPaste, "Paste", "Lipește"},
    {StringId::MenuSelectAll, "Select All", "Selectează tot"},
    {StringId::MenuView, "View", "Vizualizare"},
    {StringId::MenuBiggerText, "Bigger Text", "Text mai mare"},
    {StringId::MenuSmallerText, "Smaller Text", "Text mai mic"},
    {StringId::MenuActualText, "Standard Text Size", "Mărimea standard a textului"},
    {StringId::MenuDarkTheme, "Dark Theme", "Tema întunecată"},
    {StringId::MenuLightTheme, "Light Theme", "Tema luminoasă"},
    {StringId::MenuFullScreen, "Enter Full Screen", "Intră în ecran complet"},
    {StringId::MenuReceiver, "Receiver", "Receptor"},
    {StringId::MenuTuneTo, "Tune To", "Acordează pe"},
    {StringId::MenuAutoRecord, "Record and Decode Passes Automatically",
     "Înregistrează și decodează automat pasajele"},
    {StringId::MenuCheckSatDump, "Look for SatDump Again", "Caută din nou SatDump"},
    {StringId::MenuWindow, "Window", "Fereastră"},
    {StringId::MenuMinimize, "Minimize", "Minimizează"},
    {StringId::MenuZoom, "Zoom", "Zoom"},
    {StringId::MenuBringAll, "Bring All to Front", "Adu toate în față"},
    {StringId::MenuHelp, "Help", "Ajutor"},
    {StringId::MenuGuide, "Zarescope Help", "Ajutor Zarescope"},
    {StringId::MenuShortcuts, "Keyboard Shortcuts", "Scurtături de tastatură"},
    {StringId::MenuWebsite, "Zarescope Website", "Site-ul Zarescope"},
    {StringId::MenuSourceCode, "Source Code on GitHub", "Codul sursă pe GitHub"},
    {StringId::MenuReportProblem, "Report a Problem…", "Raportează o problemă…"},
    {StringId::TabHelp, "Help", "Ajutor"},
    {StringId::TipTabHelp, "The user guide: how everything works, shortcuts, troubleshooting.",
     "Ghidul de utilizare: cum funcționează totul, scurtături, probleme frecvente."},
    {StringId::HelpOnThisPage, "On this page", "Pe această pagină"},
    {StringId::HelpUnavailable,
     "The user guide couldn't be loaded. It is also on GitHub, in resources/help.",
     "Ghidul nu a putut fi încărcat. Îl găsești și pe GitHub, în resources/help."},
    {StringId::AboutVersion, "Version {}", "Versiunea {}"},
    {StringId::AboutTagline,
     "Spectrum, aircraft and weather satellites from an RTL-SDR stick, in one window.",
     "Spectru, avioane și sateliți meteo de la un stick RTL-SDR, într-o singură fereastră."},
    {StringId::AboutReceiveOnly, "Receive-only. Zarescope never transmits.",
     "Doar recepție. Zarescope nu transmite niciodată."},
    {StringId::AboutProjectPage, "Project page", "Pagina proiectului"},
    {StringId::AboutCopyInfo, "Copy version info", "Copiază informațiile versiunii"},
    {StringId::AboutCopied, "Copied", "Copiat"},
    {StringId::AboutLicence,
     "Free software under the GNU General Public License, version 3 or later.",
     "Software liber, sub licența GNU General Public License, versiunea 3 sau ulterioară."},
    {StringId::AboutCredits,
     "Built with Dear ImGui, ImPlot, GLFW, librtlsdr (RTL-SDR Blog), libusb, KissFFT, miniaudio, "
     "sgp4 and nlohmann/json. Orbits from CelesTrak. Space weather from NOAA SWPC, satellite "
     "frequencies from SatNOGS DB (CC BY-SA 4.0), aircraft nearby from adsb.lol (ODbL), flight "
     "routes from adsb.im. Satellite images by SatDump, installed separately. Fonts: Inter and "
     "JetBrains Mono (SIL Open Font License).",
     "Construit cu Dear ImGui, ImPlot, GLFW, librtlsdr (RTL-SDR Blog), libusb, KissFFT, miniaudio, "
     "sgp4 și nlohmann/json. Orbite de la CelesTrak. Vremea spațială de la NOAA SWPC, frecvențele "
     "sateliților din SatNOGS DB (CC BY-SA 4.0), aeronavele din apropiere de la adsb.lol (ODbL), "
     "rutele zborurilor de la adsb.im. Imaginile din sateliți le face SatDump, instalat separat. "
     "Fonturi: Inter și JetBrains Mono (SIL Open Font License)."},
    {StringId::AboutCopyright, "© {} Liviu Hariton and contributors",
     "© {} Liviu Hariton și contribuitorii"},
    {StringId::Close, "Close", "Închide"},
    // Status bar
    {StringId::StatusVersion, "Zarescope", "Zarescope"},
    {StringId::StatusUtc, "UTC", "UTC"},
    {StringId::StatusLocal, "Local", "Local"},
    {StringId::StatusNoReceiver, "No receiver", "Niciun receptor"},
    {StringId::StatusReplaying, "Replaying", "Redare"},
    {StringId::StatusDropped, "Dropped {} blocks", "{} blocuri pierdute"},
    // The update check
    {StringId::MenuCheckUpdates, "Check for Updates…", "Caută actualizări…"},
    {StringId::UpdatesLabel, "Updates", "Actualizări"},
    {StringId::UpdatesAutomatic, "Check for a new version once a day",
     "Caută o versiune nouă o dată pe zi"},
    {StringId::UpdatesPrivacy,
     "Zarescope asks zarescope.eu for the newest version number. Nothing about you or your station "
     "is sent, and nothing is installed.",
     "Zarescope întreabă zarescope.eu care este cea mai nouă versiune. Nu se trimite nimic despre "
     "tine sau stația ta și nu se instalează nimic."},
    {StringId::UpdatesCheckNow, "Check now", "Verifică acum"},
    {StringId::UpdatesChecking, "Checking…", "Se verifică…"},
    {StringId::UpdatesLastChecked, "Last checked {}.", "Ultima verificare: {}."},
    {StringId::UpdatesNeverChecked, "Not checked yet.", "Nu s-a verificat încă."},
    {StringId::UpdatesUpToDate, "You have the latest version, Zarescope {}.",
     "Ai cea mai nouă versiune, Zarescope {}."},
    {StringId::UpdatesAvailable, "Zarescope {} is available. You have {}.",
     "Zarescope {} este disponibil. Tu ai versiunea {}."},
    {StringId::UpdatesFailed, "Couldn't reach zarescope.eu ({}). Try again later.",
     "zarescope.eu nu a putut fi contactat ({}). Încearcă mai târziu."},
    {StringId::UpdatesDownload, "Download", "Descarcă"},
    {StringId::StatusUpdate, "Version {} available", "Versiunea {} e disponibilă"},
    {StringId::TipStatusUpdate, "A newer Zarescope is out. Click to open the download page.",
     "A apărut o versiune nouă a Zarescope. Clic pentru pagina de descărcare."},
    {StringId::AboutUpdateAvailable, "Version {} is available.",
     "Versiunea {} este disponibilă."},  // Online services
    {StringId::StatusSpaceWeather, "Space weather", "Vreme spațială"},
    {StringId::TipSpaceWeather,
     "Space weather from NOAA, updated {}.\nR: radio blackouts (HF fades on the sunlit side of the "
     "Earth). S: solar radiation storms. G: geomagnetic storms (HF disturbed, aurora possible). "
     "Each runs from 0 (none) to 5.\nKp: the planetary disturbance index, 0 to 9; a storm from "
     "5.\nFM, ADS-B and the Meteor satellites are rarely affected; shortwave is.",
     "Vremea spațială de la NOAA, actualizată {}.\nR: întreruperi radio (unda scurtă slăbește pe "
     "partea luminată a Pământului). S: furtuni de radiație solară. G: furtuni geomagnetice (unda "
     "scurtă perturbată, aurore posibile). Fiecare merge de la 0 (deloc) la 5.\nKp: indicele "
     "planetar de perturbare, de la 0 la 9; furtună de la 5 în sus.\nFM, ADS-B și sateliții Meteor "
     "sunt rareori afectați; unda scurtă, da."},
    {StringId::AgeJustNow, "just now", "chiar acum"},
    {StringId::AgeMinutes, "{} min ago", "acum {} min"},
    {StringId::AgeHours, "{} h ago", "acum {} h"},
    {StringId::SkySees, "adsb.lol sees {} aircraft within {} · you receive {} of them",
     "adsb.lol vede {} aeronave pe o rază de {} · tu recepționezi {} dintre ele"},
    {StringId::SkyNone, "adsb.lol sees no aircraft within {} right now",
     "adsb.lol nu vede nicio aeronavă pe o rază de {} acum"},
    {StringId::SkyChecking, "Checking what's flying nearby…",
     "Se verifică ce zboară în apropiere…"},
    {StringId::SkyFailed, "Sky check failed ({}). Trying again in 15 minutes.",
     "Verificarea cerului a eșuat ({}). Se reîncearcă peste 15 minute."},
    {StringId::SkyNeedStation,
     "Set the station's location in Settings to compare with what's flying nearby.",
     "Setează locația stației în Setări ca să compari cu ce zboară în apropiere."},
    {StringId::SkyChecked, "checked {}", "verificat {}"},
    {StringId::TipSky,
     "Grey rings on the radar are aircraft adsb.lol sees that you aren't receiving. Many more than "
     "you receive usually means the antenna, its position or the gain.\nData © adsb.lol "
     "contributors, ODbL.",
     "Cercurile gri de pe radar sunt aeronave pe care adsb.lol le vede, dar tu nu le recepționezi. "
     "Multe mai multe decât recepționezi tu înseamnă de obicei antena, poziția ei sau "
     "câștigul.\nDate © contribuitorii adsb.lol, ODbL."},
    {StringId::SkyOffHint,
     "Not sure anything is flying nearby? Turn on Sky check in Settings › Online services to "
     "compare with adsb.lol.",
     "Nu știi dacă zboară ceva în apropiere? Pornește Verificarea cerului în Setări › Servicii "
     "online ca să compari cu adsb.lol."},
    {StringId::TipOnlineAircraft, "{}: seen by adsb.lol, not received here",
     "{}: văzut de adsb.lol, nerecepționat aici"},
    {StringId::OnlineLabel, "Online services", "Servicii online"},
    {StringId::OnlineSpaceWeather, "Space weather from NOAA", "Vreme spațială de la NOAA"},
    {StringId::OnlineSpaceWeatherNote,
     "Radio conditions in the status bar, refreshed every 30 minutes. Sends nothing about you.",
     "Condițiile radio în bara de stare, reîmprospătate la 30 de minute. Nu trimite nimic despre "
     "tine."},
    {StringId::OnlineCatalog, "Compare satellite frequencies with SatNOGS",
     "Compară frecvențele sateliților cu SatNOGS"},
    {StringId::OnlineCatalogNote,
     "Once a day. Sends only the satellites' catalog numbers. Data CC BY-SA 4.0, Libre Space "
     "Foundation.",
     "O dată pe zi. Trimite doar numerele de catalog ale sateliților. Date CC BY-SA 4.0, Libre "
     "Space Foundation."},
    {StringId::OnlineSky, "Sky check with adsb.lol", "Verificarea cerului cu adsb.lol"},
    {StringId::OnlineSkyNote,
     "While the Aircraft tab is open, every 5 minutes: what's flying near the station. Sends the "
     "station's location rounded to about 10 km. Data © adsb.lol contributors, ODbL.",
     "Cât timp e deschis tabul Avioane, la 5 minute: ce zboară lângă stație. Trimite locația "
     "stației rotunjită la aproximativ 10 km. Date © contribuitorii adsb.lol, ODbL."},
    {StringId::CatalogMatches, "SatNOGS lists the catalog's frequencies as active · checked {}",
     "SatNOGS listează frecvențele din catalog ca active · verificat {}"},
    {StringId::CatalogMissing,
     "SatNOGS doesn't list {} as active. Check recent reports before relying on it.",
     "SatNOGS nu listează {} ca activ. Verifică rapoartele recente înainte să te bazezi pe el."},
    {StringId::TipCatalogOthers,
     "Also listed by SatNOGS in the same band:\n{}\nSatNOGS keeps every frequency a satellite has "
     "used; the catalog holds the one in use now. Data CC BY-SA 4.0.",
     "SatNOGS listează și, în aceeași bandă:\n{}\nSatNOGS păstrează toate frecvențele folosite de "
     "un satelit; catalogul o ține pe cea folosită acum. Date CC BY-SA 4.0."},
    {StringId::CatalogFailed, "SatNOGS check failed ({}).", "Verificarea SatNOGS a eșuat ({})."},
    {StringId::NoAircraftReceived, "No aircraft received yet.",
     "Nicio aeronavă recepționată încă."},
    {StringId::OnlineRoutes, "Flight routes from adsb.im", "Rutele zborurilor de la adsb.im"},
    {StringId::OnlineRoutesNote,
     "Where the aircraft on screen fly from and to, in their tooltips and on the radar. Sends "
     "their callsigns and positions, unencrypted, as adsb.im asks. For non-commercial use; adsb.im "
     "publishes no other terms.",
     "De unde și până unde zboară aeronavele de pe ecran, în descrierile lor și pe radar. Trimite "
     "indicativele și pozițiile lor, necriptat, cum cere adsb.im. Pentru uz necomercial; adsb.im "
     "nu publică alte condiții."},
    {StringId::RouteLine, "Route {} · {} (adsb.im)", "Ruta {} · {} (adsb.im)"},
    {StringId::RouteDoubtful, "adsb.im isn't sure this route fits where the aircraft is.",
     "adsb.im nu e sigur că ruta se potrivește cu poziția aeronavei."},
    {StringId::TabScanner, "Scanner", "Scanare"},
    {StringId::TipTabScanner,
     "Sweeps a range of frequencies and lists what is on the air nearby: walkie-talkies, sensors, "
     "radio and more.",
     "Parcurge un interval de frecvențe și arată ce emite în jur: stații portabile, senzori, radio "
     "și altele."},
    {StringId::ScanRangePmr446, "PMR446", "PMR446"},
    {StringId::ScanRange433, "433 MHz", "433 MHz"},
    {StringId::ScanRange868, "868 MHz", "868 MHz"},
    {StringId::ScanRangeAirband, "Airband", "Aviație"},
    {StringId::ScanRangeMarine, "Marine", "Maritim"},
    {StringId::ScanRangeVhf, "VHF", "VHF"},
    {StringId::ScanRangeUhf, "UHF", "UHF"},
    {StringId::ScanRangeAll, "Everything", "Tot"},
    {StringId::TipScanRange,
     "What to sweep. A narrow range takes a second or two; Everything (24–1766 MHz) about a "
     "minute.",
     "Ce să parcurgă. Un interval îngust durează o secundă-două; Tot (24–1766 MHz), cam un minut."},
    {StringId::ScanStart, "Start scan", "Pornește scanarea"},
    {StringId::ScanStop, "Stop scan", "Oprește scanarea"},
    {StringId::ScanClear, "Clear", "Golește"},
    {StringId::TipScanClear, "Forget what was found and start the peak hold afresh.",
     "Uită ce s-a găsit și pornește de la zero reținerea vârfurilor."},
    {StringId::ScanProgress, "Sweep {} · step {} of {}", "Trecerea {} · pasul {} din {}"},
    {StringId::ScanPausesOthers, "While it scans, the waterfall, listening and aircraft pause.",
     "Cât timp scanează, cascada, ascultarea și avioanele stau pe loc."},
    {StringId::ScanIdle,
     "Pick a range and start the scan. The receiver hops across it, 1.8 MHz at a time, and lists "
     "what stands out above the noise.",
     "Alege un interval și pornește scanarea. Receptorul îl parcurge în salturi de 1,8 MHz și "
     "arată ce iese deasupra zgomotului."},
    {StringId::ScanNothingYet,
     "Nothing above the noise yet. Walkie-talkies and sensors transmit in short bursts: let the "
     "scan run for a while.",
     "Nimic deasupra zgomotului încă. Stațiile portabile și senzorii emit scurt, din când în când: "
     "lasă scanarea să ruleze un timp."},
    {StringId::ScanNeedsReceiver, "Scanning needs a receiver: a recording can't be retuned.",
     "Scanarea are nevoie de un receptor: o înregistrare nu poate fi reacordată."},
    {StringId::ScanLegendLatest, "latest sweep", "ultima trecere"},
    {StringId::ScanLegendPeak, "highest seen", "maximul văzut"},
    {StringId::ColFrequency, "Frequency", "Frecvență"},
    {StringId::ColBand, "Band", "Bandă"},
    {StringId::ColLevel, "Level", "Nivel"},
    {StringId::ColHeard, "Heard", "Auzit"},
    {StringId::ColLastHeard, "Last heard", "Ultima dată"},
    {StringId::ScanOnAir, "on air", "în emisie"},
    {StringId::ScanListen, "Listen", "Ascultă"},
    {StringId::TipScanListen, "Stop the scan, tune here and listen in {}.",
     "Oprește scanarea, acordează aici și ascultă în {}."},
    {StringId::ScanNotInPlan, "Not in the band plan", "În afara planului de benzi"},
    {StringId::TipScanNotInPlan,
     "Not in Zarescope's European band plan. Listen in NFM to find out what it is.",
     "Nu e în planul european de benzi al aplicației. Ascultă în NFM ca să afli ce este."},
    {StringId::ScanKindData, "data, not heard", "date, nu se aud"},
    {StringId::ScanKindDigital, "digital, not decoded", "digital, nu se decodează"},
    {StringId::ScanKindEncrypted, "encrypted, never decoded", "criptat, nu se decodează niciodată"},
    {StringId::TipScanKindData,
     "Sensors, beacons and data links send short digital bursts. Zarescope shows them but doesn't "
     "decode them.",
     "Senzorii, balizele și legăturile de date emit rafale digitale scurte. Zarescope le arată, "
     "dar nu le decodează."},
    {StringId::TipScanKindDigital,
     "Digital radio, TV and digital voice aren't decoded: there is nothing to listen to in FM or "
     "AM.",
     "Radioul digital, televiziunea și vocea digitală nu se decodează: nu ai ce asculta în FM sau "
     "AM."},
    {StringId::TipScanKindEncrypted,
     "Mobile phones and TETRA (emergency services) are encrypted and private. Zarescope never "
     "tries to decode them.",
     "Telefonia mobilă și TETRA (serviciile de urgență) sunt criptate și private. Zarescope nu "
     "încearcă niciodată să le decodeze."},
    {StringId::TipScanLevel, "How far its strongest moment stood above the noise around it.",
     "Cât de sus a ieșit, în momentul cel mai puternic, deasupra zgomotului din jur."},
    {StringId::TipScanHeard,
     "In how many steps it stood out; each sweep looks at it once or twice.",
     "În câți pași a ieșit în evidență; fiecare trecere se uită la el o dată sau de două ori."},
    {StringId::BandCb, "CB radio", "Radio CB"},
    {StringId::BandAmateur10m, "Amateur 10 m", "Radioamatori 10 m"},
    {StringId::BandAmateur6m, "Amateur 6 m", "Radioamatori 6 m"},
    {StringId::BandFmBroadcast, "FM radio", "Radio FM"},
    {StringId::BandAirNavigation, "Air navigation beacons", "Radiofaruri aeronautice"},
    {StringId::BandAirband, "Air traffic", "Trafic aerian"},
    {StringId::BandWeatherSatellites, "Weather satellites", "Sateliți meteo"},
    {StringId::BandAmateur2m, "Amateur 2 m", "Radioamatori 2 m"},
    {StringId::BandAprs, "APRS (amateur data)", "APRS (date radioamatori)"},
    {StringId::BandMarine, "Marine VHF", "VHF maritim"},
    {StringId::BandAis, "AIS (ship positions)", "AIS (pozițiile navelor)"},
    {StringId::BandDab, "DAB digital radio", "Radio digital DAB"},
    {StringId::BandTetra, "TETRA (emergency services)", "TETRA (servicii de urgență)"},
    {StringId::BandAmateur70cm, "Amateur 70 cm", "Radioamatori 70 cm"},
    {StringId::BandLpd433, "LPD433 walkie-talkies", "Stații LPD433"},
    {StringId::BandSensors433, "433 MHz sensors", "Senzori 433 MHz"},
    {StringId::BandPmr446, "PMR446 walkie-talkies", "Stații PMR446"},
    {StringId::BandDvbT, "Digital TV (DVB-T)", "Televiziune digitală (DVB-T)"},
    {StringId::BandMobile800, "Mobile phones (800 MHz)", "Telefonie mobilă (800 MHz)"},
    {StringId::BandSensors868, "868 MHz sensors and meters", "Senzori și contoare 868 MHz"},
    {StringId::BandMobile900, "Mobile phones (900 MHz)", "Telefonie mobilă (900 MHz)"},
    {StringId::BandAdsb, "Aircraft (ADS-B)", "Avioane (ADS-B)"},
    {StringId::BandAmateur23cm, "Amateur 23 cm", "Radioamatori 23 cm"},
    {StringId::BandInmarsat, "Inmarsat satellites", "Sateliți Inmarsat"},
    {StringId::BandGnss, "Satellite navigation (GPS, Galileo)",
     "Navigație prin satelit (GPS, Galileo)"},
    {StringId::ScanBlocked, "Not while recording, or while a satellite pass holds the receiver.",
     "Nu în timpul unei înregistrări sau cât timp un pasaj de satelit ține receptorul."},
    {StringId::ScanPageBands, "Bands", "Benzi"},
    {StringId::ScanPageChannels, "Channels", "Canale"},
    {StringId::TipScanPage,
     "Bands: sweep a range to find what is on the air. Channels: watch a list of channels at once "
     "and hear the busy one. Devices: the sensors around, decoded by rtl_433.",
     "Benzi: parcurge un interval ca să găsești ce emite. Canale: urmărește o listă de canale "
     "deodată și ascultă-l pe cel ocupat. Dispozitive: senzorii din jur, decodați de rtl_433."},
    {StringId::WatchListPmr446, "PMR446", "PMR446"},
    {StringId::WatchListLpd433, "LPD433", "LPD433"},
    {StringId::WatchListMarine, "Marine", "Maritim"},
    {StringId::WatchListFound, "Found", "Găsite"},
    {StringId::TipWatchList,
     "PMR446 and LPD433: licence-free walkie-talkies. Marine: ship-to-ship VHF, channel 16 for "
     "distress and calling. Found: the voice signals the band sweep found.",
     "PMR446 și LPD433: stații portabile fără licență. Maritim: VHF între nave, canalul 16 pentru "
     "pericol și apel. Găsite: semnalele de voce găsite la parcurgerea benzilor."},
    {StringId::WatchStart, "Start watching", "Pornește urmărirea"},
    {StringId::WatchStop, "Stop watching", "Oprește urmărirea"},
    {StringId::TipWatchStart, "Tunes so that every channel fits, then plays whichever one is busy.",
     "Acordează astfel încât să încapă toate canalele, apoi redă canalul ocupat."},
    {StringId::WatchSummary, "{} channels · {} · {} kHz", "{} canale · {} · {} kHz"},
    {StringId::WatchOnAirCount, "{} on air", "{} în emisie"},
    {StringId::WatchIdle,
     "Every channel is watched at once, from one tuning: the busy one plays, and each call is "
     "counted and logged in the journal.",
     "Toate canalele sunt urmărite deodată, dintr-o singură acordare: cel ocupat se aude, iar "
     "fiecare apel e numărat și trecut în jurnal."},
    {StringId::WatchWaiting, "Waiting for a call", "Se așteaptă un apel"},
    {StringId::WatchChannel, "Channel {}", "Canalul {}"},
    {StringId::WatchOnAirFor, "on air · {}", "în emisie · {}"},
    {StringId::WatchLastHeard, "last heard {}", "auzit ultima dată {}"},
    {StringId::WatchHold, "Hold", "Fixează"},
    {StringId::WatchRelease, "Watch all", "Urmărește toate"},
    {StringId::TipWatchHold, "Listen to this channel only. A click on a channel does the same.",
     "Ascultă doar acest canal. La fel face și un clic pe canal."},
    {StringId::WatchSkip, "Skip", "Sari peste"},
    {StringId::WatchUnskip, "Don't skip", "Nu mai sări"},
    {StringId::TipWatchSkip,
     "Never play this channel; it is still counted. A right-click on a channel does the same.",
     "Nu reda niciodată acest canal; e numărat în continuare. La fel face și un clic dreapta pe "
     "canal."},
    {StringId::WatchSkipped, "skipped", "sărit"},
    {StringId::WatchData, "data", "date"},
    {StringId::TipWatchData, "Data, not voice (digital selective calling): counted, never played.",
     "Date, nu voce (apel selectiv digital): numărat, niciodată redat."},
    {StringId::WatchTileStats, "{} calls · {} on air in all", "{} apeluri · {} în emisie în total"},
    {StringId::TipWatchTile, "Click: this channel only (again: all of them). Right-click: skip it.",
     "Clic: doar acest canal (din nou: toate). Clic dreapta: sari peste el."},
    {StringId::WatchNotCovered, "This recording doesn't cover these channels.",
     "Înregistrarea nu acoperă aceste canale."},
    {StringId::WatchFoundNone,
     "Sweep a band on the Bands page first: the voice signals it finds can be watched here as "
     "channels.",
     "Parcurge întâi o bandă în pagina Benzi: semnalele de voce găsite pot fi urmărite aici, ca "
     "niște canale."},
    {StringId::WatchWhile, "Tuning elsewhere ends the watch.",
     "Acordarea în altă parte încheie urmărirea."},
    {StringId::ScanWatchThese, "Watch these", "Urmărește-le"},
    {StringId::TipScanWatchThese,
     "Watch the voice signals found as channels, as many as fit in one tuning.",
     "Urmărește semnalele de voce găsite, ca niște canale, câte încap într-o acordare."},
    {StringId::KindChannel, "Channel", "Canal"},
    {StringId::JournalChannels, "Channels", "Canale"},
    {StringId::JournalChannelTitle, "{} · channel {}", "{} · canalul {}"},
    {StringId::JournalChannelDetail, "{} · {} calls · {} on air", "{} · {} apeluri · {} în emisie"},
    {StringId::ScanPageDevices, "Devices", "Dispozitive"},
    {StringId::TipDevicesBand,
     "433.92 MHz: weather stations, thermometers, doorbells, tyre-pressure sensors, remote "
     "controls. 868.3 MHz: newer sensors, alarms and smart meters.",
     "433,92 MHz: stații meteo, termometre, sonerii, senzori de presiune în pneuri, telecomenzi. "
     "868,3 MHz: senzori mai noi, alarme și contoare inteligente."},
    {StringId::DevicesStart, "Listen for devices", "Ascultă dispozitivele"},
    {StringId::DevicesStop, "Stop listening", "Oprește ascultarea"},
    {StringId::TipDevicesStart,
     "Tunes near this frequency and hands a narrow slice around it to rtl_433, which decodes the "
     "sensors it knows (hundreds of kinds).",
     "Acordează lângă această frecvență și îi dă lui rtl_433 o felie îngustă din jurul ei; rtl_433 "
     "decodează senzorii pe care îi cunoaște (sute de tipuri)."},
    {StringId::DevicesMissingShort, "rtl_433 isn't installed.", "rtl_433 nu e instalat."},
    {StringId::DevicesMissing,
     "Devices are decoded by rtl_433, a free program installed separately. Install it with "
     "Homebrew in Terminal, then look again:",
     "Dispozitivele sunt decodate de rtl_433, un program gratuit, instalat separat. Instalează-l "
     "cu Homebrew în Terminal, apoi caută din nou:"},
    {StringId::DevicesLookAgain, "Look again", "Caută din nou"},
    {StringId::TipDevicesLookAgain, "Looks for rtl_433 again, after it was installed.",
     "Caută din nou rtl_433, după ce a fost instalat."},
    {StringId::DevicesNoSource, "No receiver is running.", "Niciun receptor nu funcționează."},
    {StringId::DevicesNotCovered, "This recording doesn't cover this frequency.",
     "Înregistrarea nu acoperă această frecvență."},
    {StringId::DevicesIdle,
     "Sensors around you send short messages now and then: weather stations, thermometers, "
     "doorbells, tyre-pressure sensors, meters. rtl_433 decodes them, and each one appears here "
     "with its latest readings. What is heard stays on this Mac.",
     "Senzorii din jur trimit din când în când mesaje scurte: stații meteo, termometre, sonerii, "
     "senzori de presiune în pneuri, contoare. rtl_433 le decodează, iar fiecare apare aici cu "
     "ultimele citiri. Ce se aude rămâne pe acest Mac."},
    {StringId::DevicesFailed, "rtl_433 didn't run: {}", "rtl_433 nu a funcționat: {}"},
    {StringId::DevicesPaused, "Paused: {} is outside the receiver's span",
     "În pauză: {} e în afara benzii receptorului"},
    {StringId::DevicesTuneThere, "Tune there", "Acordează acolo"},
    {StringId::DevicesListening, "Listening", "Ascultare"},
    {StringId::DevicesWaiting, "Most sensors send a message every 30 to 90 seconds.",
     "Majoritatea senzorilor trimit un mesaj la 30–90 de secunde."},
    {StringId::DevicesLastMessage, "last message {}", "ultimul mesaj {}"},
    {StringId::DevicesWhile, "Tuning elsewhere pauses it.", "Acordarea în altă parte o întrerupe."},
    {StringId::DevicesCounts, "devices {} · messages {}", "dispozitive {} · mesaje {}"},
    {StringId::DevicesChannel, "ch {}", "can. {}"},
    {StringId::DevicesBatteryOk, "battery ok", "baterie bună"},
    {StringId::DevicesBatteryLow, "battery low", "baterie slabă"},
    {StringId::DevicesJustNow, "just now", "chiar acum"},
    {StringId::ColDevice, "Device", "Dispozitiv"},
    {StringId::ColDeviceId, "ID", "ID"},
    {StringId::ColReadings, "Readings", "Citiri"},
    {StringId::ColSnr, "SNR", "SNR"},
    {StringId::TipDevicesModel, "The kind of device, as rtl_433 names its message format.",
     "Tipul dispozitivului, după cum numește rtl_433 formatul mesajului."},
    {StringId::TipDevicesId,
     "The device's own number and channel. Many sensors pick a new number when their batteries are "
     "changed.",
     "Numărul propriu al dispozitivului și canalul. Mulți senzori își aleg un număr nou când li se "
     "schimbă bateriile."},
    {StringId::TipDevicesReadings, "Its latest message. Hover a row for every reading.",
     "Ultimul său mesaj. Ține mouse-ul pe un rând pentru toate citirile."},
    {StringId::TipDevicesSnr, "How far its last message stood above the noise.",
     "Cât de mult s-a ridicat ultimul mesaj peste zgomot."},
    {StringId::TipDevicesHeard, "Messages decoded from it.", "Mesaje decodate de la el."},
    {StringId::TipDevicesLastHeard, "When its last message came.",
     "Când a venit ultimul său mesaj."},
    {StringId::KindDevice, "Device", "Dispozitiv"},
    {StringId::JournalDevices, "Devices", "Dispozitive"},
    {StringId::JournalChannelDetailOne, "{} · 1 call · {} on air", "{} · 1 apel · {} în emisie"},
    {StringId::JournalDeviceDetail, "{} · {} messages", "{} · {} mesaje"},
    {StringId::JournalDeviceDetailOne, "{} · 1 message", "{} · 1 mesaj"},
    {StringId::RdsWaiting, "Listening for the station's name (RDS)…",
     "Aștept numele postului (RDS)…"},
    {StringId::RdsNone, "No RDS heard: this station may not send it, or its signal is too weak.",
     "Niciun semnal RDS: postul poate nu-l transmite sau semnalul e prea slab."},
    {StringId::RdsClock, "station clock {}", "ceasul postului {}"},
    {StringId::RdsTrafficReport, "Traffic report", "Informații rutiere"},
    {StringId::RdsTrafficProgramme, "Carries traffic reports", "Transmite informații rutiere"},
    {StringId::RdsCode, "Station code {}", "Codul postului {}"},
    {StringId::RdsAlsoOn, "Also on {} MHz", "Și pe {} MHz"},
    {StringId::TipRds,
     "RDS is the data an FM station sends along with its sound: its name, a line of text (often "
     "the song), the kind of programme and the time. It shows once the whole name has arrived.",
     "RDS sunt datele pe care un post FM le transmite odată cu sunetul: numele lui, un rând de "
     "text (adesea melodia), genul programului și ora. Apare după ce a sosit tot numele."},
    {StringId::Pty1, "News", "Știri"},
    {StringId::Pty2, "Current affairs", "Actualitate"},
    {StringId::Pty3, "Information", "Informații"},
    {StringId::Pty4, "Sport", "Sport"},
    {StringId::Pty5, "Education", "Educație"},
    {StringId::Pty6, "Drama", "Teatru"},
    {StringId::Pty7, "Culture", "Cultură"},
    {StringId::Pty8, "Science", "Știință"},
    {StringId::Pty9, "Varied", "Variate"},
    {StringId::Pty10, "Pop music", "Muzică pop"},
    {StringId::Pty11, "Rock music", "Muzică rock"},
    {StringId::Pty12, "Easy listening", "Muzică ușoară"},
    {StringId::Pty13, "Light classical", "Clasică ușoară"},
    {StringId::Pty14, "Serious classical", "Muzică clasică"},
    {StringId::Pty15, "Other music", "Altă muzică"},
    {StringId::Pty16, "Weather", "Vremea"},
    {StringId::Pty17, "Finance", "Finanțe"},
    {StringId::Pty18, "Children's programmes", "Pentru copii"},
    {StringId::Pty19, "Social affairs", "Social"},
    {StringId::Pty20, "Religion", "Religie"},
    {StringId::Pty21, "Phone-in", "Cu ascultătorii"},
    {StringId::Pty22, "Travel", "Călătorii"},
    {StringId::Pty23, "Leisure", "Timp liber"},
    {StringId::Pty24, "Jazz music", "Jazz"},
    {StringId::Pty25, "Country music", "Muzică country"},
    {StringId::Pty26, "National music", "Muzică națională"},
    {StringId::Pty27, "Oldies music", "Muzică de altădată"},
    {StringId::Pty28, "Folk music", "Muzică populară"},
    {StringId::Pty29, "Documentary", "Documentar"},
    {StringId::Pty30, "Alarm test", "Test de alarmă"},
    {StringId::Pty31, "Alarm", "Alarmă"},
    {StringId::KindStation, "FM station", "Post FM"},
    {StringId::JournalStations, "FM", "FM"},
    {StringId::OnlineMap, "Map under the radar from OpenStreetMap",
     "Hartă sub radar de la OpenStreetMap"},
    {StringId::OnlineMapNote,
     "Downloads the map tiles around the station when the Aircraft tab is open, so OpenStreetMap's "
     "servers can tell roughly where the station is. Tiles are kept on this Mac and asked for "
     "again only when they're out of date. Map data © OpenStreetMap contributors, ODbL.",
     "Descarcă bucățile de hartă din jurul stației când e deschis tabul Avioane, așa că serverele "
     "OpenStreetMap pot afla aproximativ unde e stația. Bucățile se păstrează pe acest Mac și se "
     "cer din nou doar când s-au învechit. Date hartă © contribuitorii OpenStreetMap, ODbL."},
    {StringId::MapCredit, "© OpenStreetMap contributors", "© contribuitorii OpenStreetMap"},
    {StringId::TipMap,
     "Map data from OpenStreetMap, under the Open Database License. Click to read the licence.",
     "Datele hărții sunt de la OpenStreetMap, sub licența Open Database License. Clic pentru "
     "licență."},
    {StringId::MapError,
     "Some map tiles couldn't be loaded ({}). Tiles already on this Mac are still shown.",
     "Unele bucăți de hartă nu s-au putut încărca ({}). Cele deja pe acest Mac se afișează în "
     "continuare."},
}};

constexpr bool rowsMatchIds() {
    for (size_t i = 0; i < kStrings.size(); ++i) {
        if (static_cast<size_t>(kStrings[i].id) != i || kStrings[i].english.empty() ||
            kStrings[i].romanian.empty()) {
            return false;
        }
    }
    return true;
}
static_assert(rowsMatchIds(), "kStrings needs one row per StringId, in enum order, both languages");

}  // namespace

std::string_view text(StringId id, Language language) {
    const Entry& entry = kStrings[static_cast<size_t>(id)];
    return language == Language::Romanian ? entry.romanian : entry.english;
}

}  // namespace zarescope::ui
