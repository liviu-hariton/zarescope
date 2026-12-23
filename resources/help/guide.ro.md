<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Ghidul de utilizare, afișat în tabul Ajutor al aplicației (Ajutor › Ajutor Zarescope, ⌘?).
     Markdown simplu; src/ui/Guide.h spune ce afișează aplicația. Ține-l în pas cu
     ghidul în engleză (guide.en.md): aceleași secțiuni, în aceeași ordine, cu aceleași id-uri. -->

# Ajutor Zarescope

Zarescope transformă un stick RTL-SDR într-o fereastră spre cerul radio: spectrul în direct, avioanele pe un radar și sateliții meteo Meteor-M, pe care îi înregistrează și îi decodează singur. Doar recepționează; nu transmite niciodată.

<!-- id: start -->
## Primii pași

Tabul Descoperă te poartă prin acești pași și îi bifează pe măsură ce îi faci.

1. Setează-ți locația. Deschide Setările (rotița din dreapta sus sau ⌘,), apoi scrie latitudinea și longitudinea sau apasă Folosește locația mea actuală. Locația decide ce pasaje de sateliți vezi și cât de departe sunt avioanele.
2. Conectează un receptor. Pune stickul în port, apasă eticheta receptorului din dreapta sus (Niciun receptor), apoi Deschide lângă el. Nu ai încă un stick? Deschide o înregistrare (⌘O).
3. Alege ce să recepționezi. În Descoperă, fiecare intrare spune ce vei auzi și ce antenă ajută: radioul FM e cel mai ușor prim semnal.

<!-- id: receiver -->
## Receptorul

Merge orice stick cu cipul RTL2832U: RTL-SDR Blog V3 și V4, Nooelec NESDR SMArt și stickurile generice R820T. Zarescope citește ce tuner are stickul de fapt; dacă nu se potrivește cu modelul pe care pretinde că îl are, panoul receptorului o spune, iar acesta e semnul obișnuit al unei contrafaceri.

| Control | Ce face |
|---|---|
| Câștig | Cât de tare amplifică tunerul. Mai mult aude semnale mai slabe, dar posturile puternice din apropiere îl saturează și se întind pe tot spectrul. Auto lasă tunerul să decidă; începe cu el. |
| Rata de eșantionare | Cât de lată e felia de spectru pe care o captează stickul, în milioane de eșantioane pe secundă (MS/s). 2,4 MS/s arată 2,4 MHz deodată. Avioanele au nevoie de 2 MS/s; presetarea ADS-B o setează. |
| Corecția frecvenței (ppm) | Corectează un stick al cărui ceas merge puțin prea repede sau prea încet, ca posturile să apară unde trebuie. Stickurile cu TCXO (V3, V4) rareori au nevoie de ea. |
| Bias-tee | Trimite curent pe cablul antenei, pentru un amplificator montat la antenă. Oprit dacă nu îl pornești tu, după un avertisment: pe o antenă obișnuită nu face nimic, iar unor echipamente le poate face rău. Cât timp e conectată o antenă marcată ca scurtcircuit în curent continuu (un QFH), nu se poate porni. |
| Antenă | Care dintre antenele tale e conectată acum (vezi Sateliții meteo › Antena). Editează antenele… le arată pe toate. |

<!-- id: spectrum -->
## Spectrul și waterfall-ul

Jumătatea de sus e spectrul: puterea semnalului pe frecvențele captate de stick, în dBFS (0 e cel mai puternic semnal pe care îl poate măsura stickul, deci semnalele reale sunt numere negative). Waterfall-ul de dedesubt e același lucru în timp: fiecare linie nouă e un moment, care coboară, mai luminoasă unde semnalul e mai puternic. Un post apare ca o bandă; un semnal scurt, ca o convorbire radio, ca o liniuță.

- Scrie o frecvență: dă clic pe frecvența de sus, scrie cifrele, apoi apasă Return.
- Schimbă o singură cifră: derulează deasupra ei sau dă clic pe ea și folosește tastele ↑ și ↓.
- Dă clic pe waterfall sau pe spectru ca să acordezi acolo; derulează deasupra lor ca să pășești în sus și în jos.
- Mărimea FFT (butonul de deasupra spectrului, în dreapta) decide cât de fin e împărțit spectrul: mai multe puncte arată semnale mai înguste, dar se actualizează mai rar.
- Pragurile de jos și de sus ale waterfall-ului decid ce niveluri apar întunecat și ce luminos. Potrivește după semnal le setează după ce e pe ecran.

O înregistrare se redă pe frecvența la care a fost făcută: poți acorda în interiorul ei, dar nu în afara ei.

<!-- id: listening -->
## Ascultarea

Alege cum devine semnalul sunet cu butoanele de mod de sus: WFM pentru radioul FM, NFM pentru stații portabile și radioamatori, AM pentru avioane. Off oprește sunetul.

Frecvența ascultată e marcajul de pe spectru. Butonul cu difuzorul deschide setările de sunet:

| Setare | Ce face |
|---|---|
| Volum | Cât de tare. |
| Squelch | Liniște cât timp semnalul e mai slab decât acest nivel, ca să auzi doar când vorbește cineva. Pune-l puțin peste zgomot. |
| Lățime de bandă | Cât de lată e felia transformată în sunet. Prea îngustă taie vocea; prea lată adaugă zgomot și postul de alături. |
| De-emfază | Doar WFM: 50 µs în Europa, 75 µs în cele două Americi. |

Presetările (săgeata de lângă frecvență sau Receptor › Acordează pe) setează deodată frecvența, modul și lățimea de bandă.

În WFM, majoritatea posturilor FM transmit odată cu sunetul și câteva date (RDS): numele lor, un rând de text (adesea melodia care rulează), genul programului și ora. Zarescope le arată pe un rând deasupra spectrului după ce a sosit tot numele, adică în câteva secunde pe un post clar. Un post slab poate să nu ajungă niciodată acolo. „Informații rutiere” se aprinde cât timp postul transmite așa ceva. Fiecare post auzit astfel primește un rând în jurnal, o dată pe zi.

<!-- id: recording -->
## Înregistrarea și redarea

Înregistrează (⇧⌘R) salvează semnalul brut primit de stick, ca eșantioane IQ: un fișier .cu8 și, alături, un mic fișier .json cu frecvența, rata de eșantionare, ora și câștigul. Îl poți reda mai târziu în Zarescope (⌘O) ca și cum stickul ar fi conectat sau îl poți deschide în alte programe SDR. Un minut la 2,4 MS/s înseamnă circa 290 MB, iar bannerul arată mărimea pe măsură ce crește.

Înregistrările merg în dosarul de date: Application Support › Zarescope › recordings, dacă nu ai ales alt dosar în Setări. Schimbarea frecvenței sau a ratei de eșantionare încheie înregistrarea, pentru că un fișier are doar câte una din fiecare.

<!-- id: scanner -->
## Scanarea

Tabul Scanare are trei pagini: Benzi găsește ce emite în jurul tău, Canale urmărește o listă de canale și îl redă pe cel ocupat, iar Dispozitive arată senzorii din jur.

În pagina Benzi, scanerul se uită pe mai mult decât cei 2,4 MHz pe care stickul îi vede deodată. Alege un interval și apasă Pornește scanarea: receptorul îl parcurge în salturi de 1,8 MHz și o ia de la capăt când ajunge sus. PMR446, 433 MHz și 868 MHz durează o secundă-două pe trecere; Tot (24–1766 MHz), cam un minut.

Graficul arată tot intervalul: linia e ultima trecere, zona umbrită e nivelul maxim văzut în fiecare loc. Stațiile portabile și senzorii emit câteva clipe, așa că nivelul maxim păstrează o emisie pe ecran și după ce s-a încheiat. Banda de sub grafic numește benzile, după un plan european de frecvențe; treci cu mouse-ul peste ea ca să vezi toate numele.

Tabelul arată ce a ieșit deasupra zgomotului, de la cel mai puternic: frecvența, banda, cât de sus a ieșit peste zgomot, de câte ori s-a auzit și când ultima dată. „În emisie” înseamnă că încă emite. Ascultă oprește scanarea, se acordează acolo în modul benzii și deschide spectrul.

Unele semnale nu se pot asculta, iar tabelul spune asta: senzorii și legăturile de date trimit rafale digitale scurte (se văd, nu se aud), radioul și televiziunea digitală nu se decodează, iar telefonia mobilă și TETRA sunt criptate și nu se decodează niciodată. Cât timp scanează, cascada, ascultarea și avioanele stau pe loc; o acordare de mână încheie scanarea, iar Oprește scanarea revine unde erai. O înregistrare nu poate fi scanată: nu poate fi reacordată.

### Urmărirea canalelor

În pagina Canale, alege o listă și apasă Pornește urmărirea: PMR446 (cele 16 canale ale stațiilor portabile fără licență), LPD433 (încă 69, pe 433 MHz) sau Maritim (canalele VHF între nave; 16 e pentru pericol și apel). Stickul le vede pe toate deodată, așa că niciun apel nu se pierde: fiecare pătrat arată nivelul canalului său, iar cel în emisie are marginea verde. Canalul ocupat se aude, cu marginea portocalie, iar afișajul frecvenței îl urmează. Când un apel se termină, canalul e păstrat două secunde, pentru că răspunsul vine de obicei tot pe el; apoi preia următorul canal ocupat.

Dă clic pe un canal ca să asculți doar acel canal (Fixează); încă un clic, și le urmărești din nou pe toate. Clic dreapta pe un canal ca să sari peste el: e numărat în continuare, dar nu se mai aude. Canalul maritim 70 poartă date și nu se aude niciodată. Pe LPD433, canalul 35 împarte 433,92 MHz cu senzorii meteo, ale căror rafale scurte sunt numărate acolo; sari peste el dacă te deranjează.

Pentru banda aeronautică sau orice altceva, parcurge banda în pagina Benzi și apasă Urmărește-le: semnalele de voce găsite, câte încap într-o acordare, devin lista Găsite. Fiecare apel e numărat pe pătratul lui și în jurnal, câte un rând pe canal pe zi. O acordare în altă parte încheie urmărirea.

### Dispozitive

Senzorii din jur trimit din când în când mesaje scurte: stații meteo, termometre, sonerii, senzori de presiune în pneuri, contoare. Pagina Dispozitive îi arată, cu citirile lor. Sunt decodați de rtl_433, un program gratuit pe care îl instalezi o singură dată, în Terminal: `brew install rtl_433`. Apoi apasă Caută din nou în pagină.

Alege 433,92 MHz (majoritatea senzorilor) sau 868,3 MHz (senzori mai noi, alarme, contoare inteligente) și apasă Ascultă dispozitivele. Stickul se acordează în apropiere și îi dă lui rtl_433 o felie îngustă din ce recepționează, așa că spectrul, waterfall-ul și ascultarea merg mai departe ca de obicei. Majoritatea senzorilor trimit la 30–90 de secunde, așa că lasă-i câteva minute. Fiecare dispozitiv apare cu numărul și canalul lui, ultimele citiri, cât s-a ridicat ultimul mesaj peste zgomot și câte s-au auzit; ține mouse-ul pe citiri ca să le vezi pe toate.

Te poți aștepta la senzorii vecinilor și la pneurile mașinilor care trec: ce se aude rămâne pe acest Mac, în jurnal, câte un rând pe dispozitiv pe zi. Acordarea în altă parte o întrerupe; Acordează acolo o reia.

<!-- id: aircraft -->
## Avioanele

Avioanele își transmit pe 1090 MHz (ADS-B) cine sunt, unde sunt, la ce înălțime și cu ce viteză zboară. Alege Avioane (ADS-B) din presetări: stickul se acordează pe 1090 MHz la 2 MS/s și se deschide tabul Avioane.

Tabelul arată fiecare avion: indicativul, altitudinea, viteza, distanța față de tine și de cât timp nu s-a mai auzit. Radarul le așază în jurul locației tale, cu urma lor în spate; dă clic pe unul ca să-l selectezi în tabel. Avioanele dispar la un minut după ultimul mesaj.

Raza depinde mai ales de antenă: sus și departe de clădiri, o antenă simplă vede o sută de kilometri sau mai mult.

<!-- id: satellites -->
## Sateliții meteo

Tabul Sateliți arată pasajele Meteor-M peste locația ta în următoarele două zile: când începe fiecare, cât de sus urcă (elevația maximă) și cât durează. Cardul arată numărătoarea inversă până la următorul; diagrama cerului arată drumul pasajului selectat pe cerul tău, cu nordul în sus. Cu cinci minute înainte de fiecare pasaj primești o notificare. Orbitele vin de la CelesTrak și se reîmprospătează cel mult de două ori pe zi; vârsta lor apare sub listă.

Pasajele sub elevația minimă (Setări, 20° la început) nu apar în listă: pasajele joase dau rareori o imagine bună.

### Înregistrarea automată

Pornește Înregistrează și decodează automat pasajele, iar Zarescope se ocupă singur de fiecare pasaj:

1. La începutul pasajului preia receptorul, se acordează pe satelit și înregistrează până când satelitul apune. Un banner arată timpul rămas; Oprește înregistrarea o încheie mai devreme.
2. Apoi îți dă receptorul înapoi exact cum îl aveai.
3. SatDump transformă înregistrarea în imagini, în Application Support › Zarescope › products, câte un dosar pentru fiecare pasaj. Bannerul și o notificare spun cum a mers; Arată în Finder deschide dosarul.

Pentru asta e nevoie de SatDump, instalat separat: în Terminal, brew install --cask satdump, apoi Caută din nou SatDump (meniul Receptor). Mac-ul trebuie să rămână treaz și receptorul conectat; un Mac în repaus ratează pasajele. După o decodare reușită înregistrarea se șterge (are circa 2 MB pe secundă), dacă Setările nu spun să fie păstrată.

### Antena

Cu un singur receptor e conectată o singură antenă odată, iar un pasaj înregistrat pe antena greșită iese prost. Pentru Meteor-M e nevoie de un QFH sau de un dipol în V; o antenă verticală, ca discone-ul sau ground plane-ul, aude cel mai slab exact deasupra, acolo unde sunt cele mai bune pasaje.

Spune-i lui Zarescope ce antene ai (Setări › Antene sau Antenă în panoul receptorului): un nume, tipul, frecvențele pentru care e bună, polarizarea și dacă e scurtcircuit în curent continuu. O antenă nouă pornește de la valorile obișnuite ale tipului ei. Apoi marcheaz-o pe cea conectată acum; schimbarea ei e un clic în panoul receptorului.

Cu cinci minute înainte de un pasaj, dacă antena conectată nu se potrivește satelitului, un banner îți spune, împreună cu pasul următor („Antena conectată este Discone. Pentru Meteor-M N2-4 comută pe QFH sau dipol în V.”), la fel și notificarea și cardul următorului pasaj. Nimic nu oprește înregistrarea. După ce ai schimbat-o, Am schimbat antena… te lasă să alegi antena conectată acum. Pentru o antenă de tipul Altă antenă, Zarescope nu poate spune, așa că doar spune asta și nu avertizează.

Antena se păstrează cu fiecare înregistrare, în dosarul pasajului și în jurnal, ca să poți compara rezultatele între antene. Și Descoperă îți spune care dintre antenele tale se potrivește fiecărei presetări. Fără nicio antenă în listă, nimic din toate astea nu apare.

<!-- id: journal -->
## Jurnalul

Tabul Jurnal păstrează ce s-a recepționat: fiecare pasaj de satelit și rezultatul lui, imaginile, fiecare avion o dată pe zi și înregistrările pe care le-ai făcut. Filtrează după tip sau caută după nume; Arată deschide un fișier sau un dosar în Finder. Exportă CSV și Exportă JSON salvează ce arată filtrul, pentru un tabel de calcul sau alt program.

<!-- id: settings -->
## Setările

| Setare | Ce face |
|---|---|
| Temă | Întunecată sau luminoasă. |
| Mărimea textului | Standard, Mare sau Foarte mare: crește toată interfața, textul și controalele împreună. Și cu ⌘+, ⌘- și ⌘0. |
| Unități de măsură | Cum se afișează altitudinile, vitezele și distanțele: Metrice (m, km/h, km), Aviatice (ft, kt, NM, cum folosesc piloții și controlorii de trafic) sau Imperiale (ft, mph, mi). Altitudinea stației le urmează și ea. |
| Locația stației | Latitudinea, longitudinea și altitudinea; Folosește locația mea actuală o cere de la macOS (îți cere permisiunea prima dată). |
| Elevația minimă a pasajelor | Pasajele mai joase nu apar în listă și nu se înregistrează. |
| Înregistrează și decodează automat pasajele | Același comutator ca în tabul Sateliți. |
| Păstrează înregistrările pasajelor după decodare | Păstrează înregistrarea brută a unui pasaj decodat, circa 2 MB pe secundă. |
| Receptor | Rata de eșantionare cu care se deschide un stick și corecția lui de frecvență. |
| Antene | Antenele tale și cea conectată acum: vezi Sateliții meteo › Antena. |
| Dosarul de date | Unde merg înregistrările, imaginile, cache-ul orbitelor și jurnalul. Se aplică după repornirea Zarescope. |
| Limba | Engleză sau română. |
| Servicii online | Vreme spațială de la NOAA: condițiile radio în bara de stare (R întreruperi radio, S radiație solară, G furtuni geomagnetice, fiecare 0–5, și indicele Kp); pornită, nu trimite nimic despre tine. Compară frecvențele sateliților cu SatNOGS: o dată pe zi, tabul Sateliți te avertizează când SatNOGS nu listează ca activă o frecvență din catalog; pornită, trimite doar numerele de catalog ale sateliților. Verificarea cerului cu adsb.lol: cât timp e deschis tabul Avioane, arată câte aeronave vede adsb.lol pe o rază de 185 km și câte dintre ele recepționezi, iar pe celelalte le pune pe radar drept cercuri gri; oprită până o pornești, pentru că trimite locația stației rotunjită la aproximativ 10 km. Rutele zborurilor de la adsb.im: de unde și până unde zboară aeronavele de pe ecran, în descrierile lor și (când adsb.im crede că se potrivește) pe radar; oprită până o pornești, pentru că trimite indicativele și pozițiile lor, necriptat, cum cere adsb.im. Hartă sub radar de la OpenStreetMap: orașe, drumuri și țărmuri sub radar, ca să vezi unde sunt aeronavele; oprită până o pornești, pentru că descărcarea hărții din jurul stației îi spune lui OpenStreetMap aproximativ unde e. Harta rămâne pe Mac-ul tău și merge și fără internet după ce ai văzut-o o dată. |
| Actualizări | Caută o versiune nouă o dată pe zi: oprită până o pornești. Verifică acum întreabă imediat, la fel ca Zarescope › Caută actualizări…. Zarescope cere de la zarescope.eu doar numărul celei mai noi versiuni; nu se trimite nimic despre tine și nu se descarcă și nu se instalează nimic. Când există o versiune nouă, bara de stare îți spune; un clic pe ea deschide pagina de descărcare. |

Setările se salvează pe măsură ce le schimbi.

<!-- id: shortcuts -->
## Scurtături de tastatură

| Taste | Acțiune |
|---|---|
| ⌘, | Setări |
| ⇧⌘K | Conectează un receptor |
| ⌘O | Deschide o înregistrare |
| ⇧⌘R | Începe sau oprește înregistrarea |
| ⌘1 până la ⌘7 | Descoperă, Spectru, Avioane, Sateliți, Scanare, Jurnal, Ajutor |
| ⌘+ și ⌘- | Text mai mare sau mai mic |
| ⌘0 | Mărimea standard a textului |
| ⌃⌘F | Ecran complet |
| ⌘? | Acest ghid |
| ⌘W | Închide fereastra Despre sau Zarescope |
| ⌘Q | Ieșire |
| ↑ și ↓ | Pe o cifră a frecvenței: o schimbă. În acest ghid: derulează. |
| Esc | Închide un panou sau fereastra Despre |

<!-- id: troubleshooting -->
## Probleme frecvente

| Problemă | Ce să încerci |
|---|---|
| Niciun receptor găsit | Scoate stickul și pune-l în alt port, fără hub, apoi Caută din nou. Închide celelalte programe SDR: un singur program poate folosi stickul odată. |
| Tunerul nu se potrivește | Stickul pretinde că e un model, dar are tunerul altuia: nu e ce spune că este. Poate merge totuși, dar cu limitele acelui tuner. |
| Nu se aude nimic | Verifică să fie ales un mod (nu Off), volumul și squelch-ul: trage-l spre stânga. Panoul cu difuzorul spune dacă macOS nu are ieșire de sunet. |
| Spectrul e plin de copii ale unui post | Câștigul e prea mare: scade-l sau pune-l pe Auto. |
| Nu apar avioane | Folosește presetarea ADS-B, ca stickul să meargă la 2 MS/s pe 1090 MHz. Pune antena lângă o fereastră, cât mai sus. |
| Un pasaj n-a dat nicio imagine | Semnalul a fost prea slab: așteaptă un pasaj mai înalt (peste 40°) și folosește dipolul în V orizontal, afară, sub cerul liber. Logul pasajului e în dosarul lui (Arată logul). |
| Folosește locația mea actuală nu merge | Pornește Serviciile de localizare pentru Zarescope în System Settings › Privacy & Security sau scrie coordonatele. |
| macOS nu deschide aplicația | Zarescope cere un Mac cu Apple Silicon și macOS 14 sau mai nou. Dacă macOS spune că nu poate verifica aplicația sau că e deteriorată, descarc-o din nou de pe zarescope.eu. |

<!-- id: glossary -->
## Cuvinte folosite aici

| Cuvânt | Înțeles |
|---|---|
| SDR | Radio definit prin software: stickul doar digitizează semnalul radio; restul îl face calculatorul. |
| Eșantioane IQ | Semnalul brut digitizat, două numere pentru fiecare moment (I și Q). Ce salvează Înregistrează. |
| dBFS | Decibeli sub scala maximă: 0 e cel mai puternic semnal pe care îl poate măsura stickul; −60 e de un milion de ori mai slab ca putere. |
| FFT | Calculul care transformă semnalul într-un spectru. |
| Squelch | O poartă care ține sunetul oprit cât timp nu transmite nimeni. |
| ADS-B | Semnalul prin care avioanele își transmit poziția, altitudinea și viteza. |
| AOS și LOS | Apariția și pierderea semnalului: când un satelit răsare deasupra orizontului tău și când apune. |
| Elevație | Cât de sus deasupra orizontului: 0° la orizont, 90° drept deasupra capului. |
| LRPT | Semnalul digital cu imagini al sateliților Meteor-M, pe 137,9 MHz. |
| TLE | Elemente pe două linii: descrierea orbitei din care se prezic pasajele. |
| ppm | Părți pe milion: cât de mult greșește ceasul stickului. |
