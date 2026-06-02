# Particle Life 3D

Jméno: Matěj Hejtman  
Login: HEJ0094  
Využití AI: Ano, pro "poradenství" (viz níže)

---

## Popis projektu

Projekt implementuje 3D real-time simulaci systému Particle Life, emergentního chování barevně odlišených částic, mezi nimiž působí přitažlivé a odpudivé síly definované maticí interakcí a tím vytvářejí vzorce a pohyby podobné živým tvorům. Já se o simulace zajímám delší dobu, ale nikdy jsem nic takového v 3D nerealizoval. Viděl jsem nespočetněkrát podobné projekty na youtube, každopádně nikdy ne ve 3D.

Důraz projektu leží na výkonu. Cílem je dosáhnout simulace řádově desítek tisíc až milionu (na dobré GPU) částic při interaktivní snímkové frekvenci pomocí GPU compute shaderů (OpenGL 4.3+, GLSL).

Inspirací pro tento projekt jsou YouTubové kanály:  
Digital Genius — Simulating Particle Life  
Tom Mohr — How Particle Life emerges from simplicity  
CodeNoodles — I Created Realistic Life With Particles  

To, co odlišuje tento projekt od jejich, je 3D provedení.

## Technický přehled

### Architektura projektu

Projekt je rozčleněn do několika spolupracujících tříd:

App (App.hpp, App.cpp): hlavní smyčka aplikace. Inicializuje GLFW okno, ImGui, spravuje vstupy, řídí fixed-timestep simulační loop a vykresluje UI pomocí Dear ImGui.

Simulation (Simulation.hpp, Simulation.cpp): veškerá GPU logika. Spravuje všechny OpenGL buffery a shadery, řídí compute passy, postprocessing pipeline (trail, bloom, chromatic aberration, vignette) a poskytuje rozhraní pro reset, save/restore a randomizaci.

Camera (Camera.hpp, Camera.cpp): FPS kamera ovládaná myší (drag k otáčení) a klávesnicí (WASD + Q/E). Scroll mění rychlost pohybu exponenciálně. Výstupem je view-projection matice.

Config (Config.hpp, Config.cpp): datová struktura celé konfigurace simulace včetně serializace do/z JSON a binárního formátu session. Obsahuje i logiku pro animované křivky interakcí.

ShaderProgram (ShaderProgram.hpp, ShaderProgram.cpp): RAII wrapper nad OpenGL shader programem s cachováním uniform lokací.

GlBuffer (GlBuffer.hpp, GlBuffer.cpp): RAII wrapper nad OpenGL SSBO bufferem.

Math (Math.hpp, Math.cpp): ruční implementace potřebné 3D matematiky: Mat4, Vec3, multiply, perspective, lookAt.

---

### Fyzika simulace

Každá částice náleží jednomu z až 16 druhů. Pro každou dvojici druhů (a, b) je definována síla F(a->b), která může být asymetrická. Právě tato asymetrie je hlavním zdrojem emergentního chování. Jedna particle utíká od druhé a druhá se jí snaží dostihnout.

Silová funkce závisí na vzdálenosti r:

- Pro r < minRadius: vždy odpudivá, nahrazuje "kolize" a udržuje fyzikální věrohodnost.
- Pro minRadius <= r <= maxRadius: lineárně interpolovaná přitažlivost 1 nebo odpudivost -1 dle matice interakcí. Konkrétně se používá funkce ve tvaru trojúhelníku: síla roste od minRadius k půlce intervalu a pak klesá zpět k nule na maxRadius.
- Pro r > maxRadius: nulová síla 0 znamená, že soused se zcela ignoruje.

Integrace pohybu probíhá buď standardním explicitním Eulerem nebo Leapfrog (Stormer–Verlet) integrátorem pro lepší energetickou stabilitu. Tlumení (damping) se aplikuje na rychlost každý krok, bez něj by systém divergoval, tedy by neměl jakousi "udržitelnou" podobu.

Volitelně je k dispozici pressure term, který potlačuje přílišné shlukování částic tím, že zmenšuje celkovou sílu úměrně lokální hustotě v repulzní zóně.

---

### Prostorová akcelerace — Uniform Grid

Přístup O(n²) by byl pro > 10 000 částic nepoužitelný. Projekt proto využívá uniform grid postavenou každý snímek na GPU pomocí compute shaderu.

Datová struktura: Pro každou buňku mřížky je udržován linked list částic pomocí atomic operací. Konkrétně:
- cellHeads[]: pro každou buňku index první částice (nebo 0xFFFFFFFF = prázdno).
- particleNext[]: pro každou částici index další ve stejné buňce.

Build pass : Každá částice spočítá svoji buňku a pomocí atomicExchange vloží sebe do čela linked listu. Zároveň si poznamená, které buňky byly "dotčeny" (pro efektivní mazání).

Simulate pass : Každá částice prohledá buňky v okolí dané parametrem reach = ceil(maxRadius / cellSize). Buňky mimo dosah jsou přeskočeny díky AABB testu ještě před procházením linked listu, to je klíčová optimalizace.

Volitelně lze parametrem neighborReachLimit omezit maximální reach pro úsporu výkonu za cenu přesnosti. Což je prostě smutné, ale reálné.

Svět může běžet ve dvou módech:
- Bounded: hranice světa jsou tuhé a tak se při dopadu rychlost invertuje s koeficientem boundaryBounce.
- Wrap: periodické okrajové podmínky, kde částice procházejí skrz zeď a delta vektory jsou korigovány o worldSize  round(delta / worldSize).

---

### Interakční matice a animované křivky

Matice interakcí má rozměr 16×16. Každý prvek interactions[a][b] je číslo v rozsahu [-1, 1], kde −1 = maximální odpuzování, +1 = maximální přitahování.

Nad každým prvkem matice lze definovat animovanou křivku, tedy časovou řadu kontrolních bodů s volitelnou interpolací (Sharp, Linear, Ease In, Ease Out, Ease In Out). Křivka se po dosažení konce periody opakuje. To umožňuje dynamické chování systému v čase. Na toto jsem obzvlášť hrdý, jelikož to dává smysl, ale zároveň to není nikde zmíněno, že by to někdy někdo v projektech tohoto typu použil. 

GPU dostane vždy aktuální vyhodnocenou hodnotu křivky v daném čase simulace, nikoliv samotné křivkové body. Přenos probíhá přes SSBO buffer interactions, který obsahuje jak silové hodnoty, tak ( i volitelně) per-pair radiusy.

Volba usePerSpeciesRadius umožňuje mít pro každou dvojici druhů vlastní maxRadius místo globální hodnoty.

---

### Renderovací pipeline

Rendering probíhá ve dvou větvích:

Přímý render (bez postprocessingu):  
Částice se renderují jako GL_POINTS přímo do defaultního framebufferu. Vertex shader načítá pozice z SSBO (bez VAO atributů, jen pomocí gl_VertexID), fragment shader ořezává do kruhu pomocí gl_PointCoord.

Postprocessing pipeline (trail + bloom):

1. Trail FBO: Scéna se renderuje do off-screen textury (RGBA16F). Každý snímek se nejprve starý obsah ztmaví blendingem (GL_ZERO, GL_ONE_MINUS_SRC_ALPHA) s hodnotou decay, to vytváří dosvit (trail) bez ukládání historie snímků. To má ale z následek že pohyb kamery také dává ten trail, ale za mě je to v pořádku.

2. Bloom: Pokud je zapnut, probíhají 3 průchody: extrakce světlých pixelů (bloom_extract.frag), separabilní Gaussovo rozmazání (bloom_blur.frag, 2x ping-pong), a kompozit (bloom_composite.frag).

3. Kompozit: Přidá chromatic aberration (posunutí RGB kanálů radiálně od středu) a vignette (ztmavení rohů).

Postprocessing používá fullscreen triangle trick (3 vrcholy bez VBO, pozice generovány přímo ve vertex shaderu z gl_VertexID), tedy žádný zbytečný VAO/VBO. (Jestli je to ale nejsprávnější řešení je mi do dnes záhadou)

---

### Konfigurace, presety a sessions

Konfigurace se ukládá jako JSON (config/.json). Při načtení se aplikuje validate(), která ořízne všechny hodnoty do povolených rozsahů a doplní chybějící klíče rozumnými výchozími hodnotami, starší soubory bez nových polí tedy fungují i nadále.

Session je binární formát pro uložení celého stavu simulace včetně pozic a rychlostí všech částic. Formát: magic string PL3DSESSION1 + délky bloků + JSON metadata + raw float data. Umožňuje přesné obnovení stavu. (Na to jsem taky pyšný :))

Presety jsou jednoduché JSON soubory bez dat částic a definují jen parametry, nikoliv konkrétní stav. Po načtení presetu se simulace resetuje.

---

### Ovládání

| Vstup | Akce |
|---|---|
| Levé tlačítko myši + tah | Otočení kamery |
| Scroll | Změna rychlosti pohybu kamery |
| W / S / A / D | Pohyb kamery dopředu/dozadu/doleva/doprava |
| Q / E | Pohyb kamery dolů/nahoru |
| Shift | 3× vyšší rychlost pohybu |
| Ctrl | 4× nižší rychlost pohybu (asi zbytečné ale při velkých světech je to dobré) |
| Mezerník | Pauza / Resume |
| R | Reset simulace |
| Home | Reset kamery na výchozí pozici |
| Esc | Ukončení |

---

### Přiložené presety

| Soubor | Popis |
|---|---|
| default.json | Výchozí vyvážený preset, 6 druhů, 16 000 částic |
| cells.json | 8 druhů s vysokou repulzí, tvoří buněčné struktury |
| slime.json | 2 druhy s výraznou repulzí, slizovitý pohyb |
| galaxy.json | 3 druhy, velký svět, galaxy-like rotace s bloom |
| orbit_web.json | 3 druhy, velký svět, orbitální vzorce s trail |
| spiral_rings.json | 4 druhy, spirálové a prstencové struktury |
| helix_vortex.json | 8 druhů, vírové a helixové útvary |
| lattice_bloom.json | 10 druhů, wrap svět, mřížkové struktury s bloom |
| braid_flow.json | 6 druhů, wrap svět, splétané proudy |
| storm.json | 5 druhů, wrap svět, chaotický bouřlivý pohyb |

---

## Závislosti

| Knihovna | Verze | Použití |
|---|---|---|
| GLFW | 3.4 | Okno, OpenGL kontext, vstup |
| GLAD | 0.1.36 (GL 4.3 core) | OpenGL loader |
| Dear ImGui | 1.90.9 | UI (ImGui backend pro GLFW + OpenGL3) |
| nlohmann/json | 3.11.3 | Serializace konfigurace |

Všechny závislosti jsou stahovány automaticky přes CMake FetchContent, tak není třeba nic instalovat ručně.

Požadavky: OpenGL 4.3+ (nutné pro compute shadery), C++20, CMake 3.24+.

---

## Struktura souborů

```
projekt/
├── src/
│   ├── App.cpp                         # Hlavní smyčka, UI, vstup
│   ├── Camera.cpp                      # FPS kamera
│   ├── Config.cpp                      # Konfigurace, JSON, session
│   ├── GlBuffer.cpp                    # RAII OpenGL buffer
│   ├── Main.cpp                        # Vstupní bod
│   ├── Math.cpp                        # Mat4, Vec3, lookAt, perspective
│   ├── ShaderProgram.cpp               # RAII shader program
│   └── Simulation.cpp                  # GPU simulace, rendering
├── include/ParticleLife/
│   ├── App.hpp
│   ├── Camera.hpp
│   ├── Config.hpp
│   ├── GlBuffer.hpp
│   ├── Math.hpp
│   ├── ShaderProgram.hpp
│   └── Simulation.hpp
├── shaders/
│   ├── build_grid.comp                 # Compute: stavba uniform gridu
│   ├── simulate_bounded.comp           # Compute: fyzika, tuhé hranice
│   ├── simulate_wrap.comp              # Compute: fyzika, wrap hranice
│   ├── clear_touched_cells.comp        # Compute: mazání dotčených buněk
│   ├── particles.vert / .frag          # Render částic (GL_POINTS)
│   ├── trail_blit.vert                 # Fullscreen triangle vertex shader
│   ├── trail_blit.frag                 # Blit trail textury
│   ├── trail_fade.frag                 # Ztmavení pro trail efekt
│   ├── bloom_extract.frag              # Extrakce světlých pixelů
│   ├── bloom_blur.frag                 # Gaussovo rozmazání (ping-pong)
│   └── bloom_composite.frag            # Kompozit + chromatic ab. + vignette
└── config/
    ├── default.json
    └── .json                           # Další presety
```

---

## Využití AI

Veškerý kód, který vygenerovala AI, je v kódu okomentován poznámkou "AI pomohla" nebo "AI pomohla s...", aby bylo jednoznačně vidět, co je moje práce a co ne.

Pro tento projekt byla AI (Claude) využívána výhradně pro:

Pomoc při strukturování projektu: Particle Life 3D je zatím můj největší C++ projekt. AI mi pomohla rozmyslet, co udělat jako první, jaké třídy vytvořit a čemu se vyvarovat.

Pomoc při volbě algoritmu: Jelikož v OpenGL a počítačové grafice ještě nejsem zcela zběhlý, s výběrem optimalizačních přístupů (uniform grid vs. naivní O(n²), linked list na GPU, ping-pong buffery) mi pomohla AI návrhy, implementace však byla na mě.

Vysvětlení nových konceptů: S novým projektem přišly nové věci (column-major matice, leapfrog integrace, separabilní Gaussovo rozmazání, fullscreen triangle trick...). AI byla prvním místem, kde jsem se ptal, ale ne jediným zdrojem. Třeba jsem si v knihovně vypůjčil už docela starou knihu "OPENGL průvodce programátora" ISN: 80-251-1275-6. Také stránka https://learnopengl.com/ je zdroj co musím zmínit, jelikož jsem se tam koukal furt.

Oprava kódu v krajních případech: Konkrétní místa, kde jsem po dlouhém debuggování neviděl cestu, jsou označena v kódu (např. problém s vkládáním #define za direktivu #version v shaderu, problém s ukládáním interakcí animované křivky do JSON, nebo cross product ve lookAt).

Můj postoj k AI je takový, že je to mocný nástroj, který práci programátorům brutálně urychlí: ale neudělá ji za mě tak, jak chci. Obzvlášť ve škole mi jde o to, co dokážu já a co se dokážu naučit.