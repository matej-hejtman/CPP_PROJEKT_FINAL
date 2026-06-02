# Particle Life 3D

3D real-time simulace emergentního chování částic s GPU akcelerací (OpenGL 4.3, GLSL compute shadery).

---

## Požadavky

- GPU s OpenGL 4.3+ (nutné pro compute shadery)
- CMake 3.24 nebo novější
- Kompilátor s podporou C++20  GCC 11+, Clang 13+, MSVC 2022+
- Git (CMake stahuje závislosti automaticky přes FetchContent)
- !!! Internetové připojení při prvním sestavení (stahují se GLFW, GLAD, ImGui, nlohmann/json) !!!

---

## Kompilace

### Linux / macOS
```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```
#### Spuštění
```
Spustitelný soubor bude v ./build/particle_life_3d
```
### Windows (Visual Studio)
```
cmake -B build
cmake --build build --config Release --parallel
```
#### Spuštění
```
Spustitelný soubor bude v .\build\Release\particle_life_3d.exe
```
---

## Ovládání

### Kamera

| Vstup | Akce |
|---|---|
| Levé tlačítko myši + tah | Otočení pohledu |
| Scroll | Změna rychlosti pohybu kamery |
| W / S | Pohyb dopředu / dozadu |
| A / D | Pohyb doleva / doprava |
| E / Q | Pohyb nahoru / dolů |
| Shift | 3× vyšší rychlost pohybu |
| Ctrl | 4× nižší rychlost pohybu |
| Home | Reset kamery na výchozí pozici |

### Simulace

| Vstup | Akce |
|---|---|
| Mezerník | Pauza / pokračování simulace |
| R | Reset simulace (nové náhodné rozložení částic) |
| Escape | Ukončení aplikace |

---

## Uživatelské rozhraní

Po spuštění se zobrazí panel Particle Life 3D v levém horním rohu. Všechny parametry lze měnit za běhu simulace se přizpůsobí okamžitě (nebo po resetu, kde je to potřeba).

### Presety

Presety jsou JSON soubory ve složce config/. Ukládají parametry simulace, ale ne polohy částic  po načtení se simulace vždy resetuje s novým náhodným rozložením.

```
Presety -> vybrat ze seznamu -> Load        # načíst preset
           zadat název       -> Save        # uložit aktuální nastavení jako nový preset
```

Přiložené presety: default, cells, slime, galaxy, orbit_web, spiral_rings, helix_vortex, lattice_bloom, braid_flow, storm.

### Sessions

Sessions ukládají celý stav simulace  pozice a rychlosti všech částic i konfiguraci. Po načtení session se simulace obnoví přesně tam, kde skončila.

```
Sessions -> vybrat ze seznamu -> Load        # načíst uloženou session
            zadat název       -> Save        # uložit aktuální stav do session
```

Session soubory mají příponu .plsession a ukládají se do složky sessions/ (vytvoří se automaticky).

---

## Parametry simulace

### Základní

| Parametr | Popis |
|---|---|
| Particles | Celkový počet částic (1 024 – 1 000 000) |
| Species | Počet druhů (1–16) |
| Grid resolution | Rozlišení prostorové mřížky  tlačítko Use recommended spočítá optimální hodnotu dle worldRadius a maxRadius |

### Simulační timing

| Parametr | Popis |
|---|---|
| Time multiplier | Zrychlení / zpomalení simulace |
| Fixed dt | Délka jednoho simulačního kroku (1/240 – 1/15 s) |
| Max frame time | Maximální reálný čas zahrnutý do jednoho snímku |
| Max steps/frame | Kolik simulačních kroků proběhne nejvýše za jeden snímek |

### Fyzika

| Parametr | Popis |
|---|---|
| World radius | Poloměr světa |
| Min radius | Vzdálenost pod níž je síla vždy odpudivá (nahrazuje kolize) |
| Max radius | Maximální dosah interakce |
| Repulsion | Síla odpuzování pod minRadius |
| Force scale | Globální měřítko všech sil |
| Damping | Tlumení rychlosti (0.8–1.0; nižší = více třecí, vyšší = více setrvačné) |
| Initial speed | Počáteční rychlost částic při resetu |
| Spawn radius | Poloměr spawnu jako násobek worldRadius |
| Velocity clamp | Omezení maximální rychlosti částice |
| Max velocity | Maximální povolená rychlost |
| Boundary bounce | Koeficient odrazu od hranic (0 = žádný odraz, 1 = dokonalý) |
| Wrap world | Periodické okrajové podmínky  částice procházejí skrz hranici světa |
| Leapfrog | Leapfrog integrátor místo Eulera  stabilnější při větším dt |
| Per species radius | Vlastní maxRadius pro každou dvojici druhů (nastavuje se v interakční matici) |
| Pressure | Potlačuje přílišné shlukování  snižuje sílu v hustých oblastech |

### Výkon

| Parametr | Popis |
|---|---|
| Render stride | Renderuje každou N-tou částici  zrychlí rendering bez vlivu na simulaci |
| Reach cap | Omezení počtu prohledávaných buněk mřížky (0 = bez omezení) |
| GPU timing | Zobrazuje čas GPU compute passu v ms |

### Vizuální efekty

| Parametr | Popis |
|---|---|
| Particle size | Velikost bodu v pixelech (přizpůsobuje se vzdálenosti od kamery) |
| Particle alpha | Průhlednost částic |
| Trail decay | Intenzita dosvitu  0 = žádný trail, ~0.9 = dlouhý trail |
| Bloom strength | Síla záře světlých částic |
| Bloom threshold | Práh jasu pro bloom efekt |
| Chromatic aberration | Barevné okraje  rozštěpení RGB kanálů od středu obrazu |
| Vignette strength | Intenzita ztmavení rohů |
| Vignette radius | Poloměr vignette efektu |

---

## Interakční matice

Sekce Interaction matrix zobrazuje tabulku druhů x druhy. Každé políčko je aktuální síla interakce v rozsahu −1 (maximální odpuzování) až +1 (maximální přitahování).

Kliknutím na políčko ho vyberéš a zobrazí se editor křivky pro tuto interakci.

### Editor křivky

Každá interakce může mít animovanou křivku. Hodnota se v čase mění a po skončení periody se opakuje.

- Duration ms: délka periody v milisekundách
- Interpolation: typ interpolace mezi body: Sharp (skok), Linear, Ease In/Out, Ease In Out
- Radius: dosah interakce pro tuto dvojici druhů (viditelné jen při zapnutém Per species radius)
- Graf: zobrazuje průběh křivky přes celou periodu
- Tlačítka Add point / Remove point: přidávají nebo odebírají kontrolní body

### Další tlačítka

| Tlačítko | Akce |
|---|---|
| Random matrix | Náhodná nová matice interakcí (seed se zvýší o 1) |
| Randomize interactions | Totéž, se stejným seedem |
| Reset colors | Obnoví barvy druhů na výchozí barevné kolo |
| Distribute counts | Rovnoměrně rozdělí částice mezi aktivní druhy |

---

## Struktura složek

```
ParticleLife3D/
├── build/                  # Sestavené soubory (generuje CMake)
│   ├── particle_life_3d    # Spustitelný soubor
│   ├── shaders/            # Zkopírované shadery
│   ├── config/             # Zkopírované presety
│   └── sessions/           # Session soubory (vytvoří se po prvním uložení)
├── src/                    # Zdrojové soubory C++
├── include/                # Hlavičkové soubory
├── shaders/                # GLSL shadery (zdrojové)
├── config/                 # JSON presety (zdrojové)
└── CMakeLists.txt
```
