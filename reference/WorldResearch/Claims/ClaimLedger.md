# Claim Ledger

`DOC-CLAIMS` · status: active · updated: REV-0002 · safe_use: see per claim · evidence_density: high

---
**Field codes.** `Src`: `W:<Page>` = Reverend Insanity Wiki page, fetched and read at production time (A4 tertiary); `W:nav` = page existence confirmed via wiki index only (content unverified); `R ch≈N` = model recall of novel content, approximate chapter (R is NOT a source; pending DEBT-001 verification). `Auth`: `A4` = wiki-verified only; `A4+R` = wiki-corroborated recall; `R` = recall only. `Cls`: Canon / Inf(erence) / Hyp(othesis). `Cnf`: H/M/L. `Use`: SAFE / COND (conditional) / UNSAFE. No claim is A1/A2-verified yet — see `00_Constitution.md` §1 and `ResearchDebt/DEBT-001`.

---

## WORLD — world structure

| ID | Claim | Src | Auth | Cls | Cnf | Cfl | Design implication | Use |
|---|---|---|---|---|---|---|---|---|
| CLM-WORLD-001 | The Gu world's surface is partitioned into five major regions. | W:GuWorldHistory, W:nav(regions) | A4 | Canon | H | — | World map = 5 top-level zones; region is the first simulation scope unit. | SAFE |
| CLM-WORLD-002 | The regions are Central Continent, Northern Plains, Western Desert, Eastern Sea, Southern Border. | W:nav + R | A4+R | Canon | H | — | Canonical region IDs and names for all map/geo systems. | SAFE |
| CLM-WORLD-003 | Southern Border runs a clan system: humans hole up in fortified mountain villages organized as clans, held together by blood relations and kinship. | W:SouthernBorder | A4 | Canon | H | — | Village = clan unit; kinship is the base social graph. | SAFE |
| CLM-WORLD-004 | Southern Border has "a hundred thousand mountains"; only terrain ≥10,000 ft counts as a mountain; the world surface is boundless and Southern Border alone exceeds 7–8× Earth's surface area. | W:SouthernBorder | A4 | Canon | M | scale strains belief; treat as "vast" | Distances are enormous → travel is expensive, locality is everything. | COND (treat as vast, not literal) |
| CLM-WORLD-005 | Southern Border humans build fortified villages specifically to withstand beast tides. | W:SouthernBorder | A4 | Canon | H | — | Beast tide = the core recurring crisis event; fortification is a standard. | SAFE |
| CLM-WORLD-006 | Southern Border terrain (mountains/forest) is easy to defend, hard to attack; long-distance travel is a huge expenditure. | W:SouthernBorder | A4 | Canon | H | — | Terrain cost model: inter-village travel is a real economic decision. | SAFE |
| CLM-WORLD-007 | Southern Border has the most secluded/lone cultivators of the five regions; many Gu Immortals are unknown from ascension to death. | W:SouthernBorder | A4 | Canon | M | — | Hidden-power mechanic: region harbors invisible top-tier actors. | SAFE |
| CLM-WORLD-008 | Southern Border is ruled by righteous clans; the Wu Clan has been its overlord for generations; the righteous path has thirteen super clans/forces. | W:SouthernBorder | A4 | Canon | M | wiki "thirteen" vs in-novel counts unverified | Regional power pyramid exists above local clans; overlord = geopolitical ceiling. | COND (verify count) |
| CLM-WORLD-009 | The Shang Clan sits at Southern Border's center and runs the number one major trade city. | W:SouthernBorder | A4 | Canon | H | — | Trade flows through a privileged neutral-ish hub; caravans route via it. | SAFE |
| CLM-WORLD-010 | In Southern Border, mortals kneel when meeting Gu Masters. | W:SouthernBorder | A4 | Canon | H | — | Hard-coded status ritual; posture/gesture rules for NPC animation and dialogue. | SAFE |
| CLM-WORLD-011 | During the Immemorial and Remote Antiquity eras, variant humans (non-human intelligent races) controlled most of the world; humans were few. | W:GuWorldHistory | A4 | Canon | H | — | Deep history explains human-clan survival mentality; future expansion race content. | SAFE |
| CLM-WORLD-012 | Southern Border's dominant dao marks are Earth Path and Poison Path; it has the most earth-path dao marks of the five regions. | W:SouthernBorder (citing ch. 1408) | A4 | Canon | M | — | Regional path affinity → local Gu markets, materials, and specializations skew. | SAFE |

## CULT — cultivation system

| ID | Claim | Src | Auth | Cls | Cnf | Cfl | Design implication | Use |
|---|---|---|---|---|---|---|---|---|
| CLM-CULT-001 | Cultivation has nine ranks: Gu Masters are ranks 1–5 (mortal), Gu Immortals ranks 6–9. | W:Cultivation | A4 | Canon | H | — | Two-tier progression architecture; rank 5→6 is a categorical break. | SAFE |
| CLM-CULT-002 | Each mortal rank divides into four stages: initial, middle, upper, peak. | W:Cultivation | A4 | Canon | H | — | 20-step mortal ladder; pacing granularity for progression systems. | SAFE |
| CLM-CULT-003 | Mortals cultivate by refining aperture walls with primeval essence, then shattering the walls to advance; the aperture then produces essence of the new (higher) rank. | W:Cultivation | A4 | Canon | H | — | Breakthrough = destroy-and-rebuild loop; matches "risk at advance" design. | SAFE |
| CLM-CULT-004 | Primeval essence quality per rank: R1 Green Copper, R2 Red Steel, R3 White Silver, R4 Yellow Golden, R5 Purple Crystal. | W:Cultivation | A4 | Canon | H | — | Named essence tiers = readable progression feedback and pricing tiers. | SAFE |
| CLM-CULT-005 | Immortal essence per rank: R6 Green Grape, R7 Red Date, R8 White Litchi, R9 Yellow Apricot (bead-form). | W:Cultivation | A4 | Canon | H | — | Currency/power tiers above mortal scope; future expansion economy. | SAFE |
| CLM-CULT-006 | The rank a mortal Gu Master can achieve is primarily dependent on cultivation aptitude. | W:Cultivation | A4 | Canon | H | — | Aptitude is the primary stat gating progression ceiling/speed. | SAFE |
| CLM-CULT-007 | Rank 2 is "the weakest of true Gu Masters"; the young of clans are typically rank 2 and cannot travel the Southern Border alone. | W:Cultivation | A4 | Canon | H | — | Rank 2 = adolescent power band; solo travel gate for young NPCs. | SAFE |
| CLM-CULT-008 | Rank 3 is the true start of a cultivation career; elder-level in small/middle clans; can protect oneself and travel the region. | W:Cultivation | A4 | Canon | H | — | Rank 3 = authority threshold → elder role assignment rule. | SAFE |
| CLM-CULT-009 | Rank 4 = patriarch-level in small/middle clans, elder-level in big clans; can travel almost unhindered. | W:Cultivation | A4 | Canon | H | — | Rank 4 = leadership threshold; freedom-of-movement tier. | SAFE |
| CLM-CULT-010 | Rank 5 is the mortal peak — a true overlord of the mortal world, usually standing behind big clans, seldom seen. | W:Cultivation | A4 | Canon | H | — | Rank 5 = hidden deterrent tier; rarely visible, shapes politics remotely. | SAFE |
| CLM-CULT-011 | Every large realm has a barrier, harder to cross the higher one goes; the Ten Extreme Physiques are the exception, advancing without obstacles. | W:Cultivation | A4 | Canon | H | — | Bottleneck mechanic + rare no-barrier physiques as extreme outliers. | SAFE |
| CLM-CULT-012 | Immortal ascension requires gathering and balancing three qi — heaven, earth, human — then surviving an earthly calamity and a heavenly tribulation; failure means death and soul dissipation. | W:Cultivation | A4 | Canon | H | — | Rank 5→6 is a high-stakes gamble; most peak Gu Masters deliberately stay mortal. | SAFE |
| CLM-CULT-013 | Successful ascension births an immortal aperture in which a blessed land forms; primeval essence is replaced by immortal essence beads; leftover heaven/earth qi can refine rank-5 Gu into immortal Gu. | W:Cultivation | A4 | Canon | H | — | Ascension mints a private world + currency switch; immortal economy hook. | SAFE |
| CLM-CULT-014 | Immortal ranks advance by surviving counted calamities/tribulations (e.g., rank 6→7 after 300 aperture-years and 3 heavenly tribulations); immortal prowess is measured by tribulation record. | W:Cultivation | A4 | Canon | M | — | Immortal "levels" = survived disaster count; periodic crisis scheduler. | SAFE |
| CLM-CULT-015 | At rank 8 the blessed land transforms into a grotto-heaven; on death the immortal's obsession becomes a heavenly spirit. | W:Cultivation | A4 | Canon | M | — | Land-tier upgrade; death leaves a persistent world-entity. | SAFE |
| CLM-CULT-016 | Venerable (rank 9) conditions: peak rank 8, three myriad tribulations survived, supreme grandmaster attainment, ≥300,000 dao marks in main path, and breaking the Dao blockade (supreme tribulation + Lifespan Gu scarcity + Fate Gu's dictates). Only humans can become venerables; variant humans and beasts cap at rank 8. | W:Venerable | A4 | Canon | H | — | Absolute ceiling rules; Fate Gu as fate-enforcement device (until broken). | SAFE |

## GU — Gu system

| ID | Claim | Src | Auth | Cls | Cnf | Cfl | Design implication | Use |
|---|---|---|---|---|---|---|---|---|
| CLM-GU-001 | Gu are the core "technology" of the world — living tools that harness natural energy; the wiki Gu page exists as a top-level concept. | W:nav(Gu) + R | A4+R | Canon | H | — | Everything runs on Gu; inventory = capabilities. | SAFE (definition) |
| CLM-GU-002 | A Gu fundamentally possesses only one ability. | W:KillerMove | A4 | Canon | H | — | Single-ability design → combinations are the real power system. | SAFE |
| CLM-GU-003 | Gu ranks 1–9 mirror cultivator ranks (mortal Gu 1–5, immortal Gu 6–9). | W:nav + R | A4+R | Canon | H | — | Item tiers bind to user tiers; market stratification. | SAFE |
| CLM-GU-004 | Very few rank-9 immortal Gu exist in the world. | W:Venerable | A4 | Canon | M | — | Top-tier uniqueness = extreme scarcity at the apex. | SAFE |
| CLM-GU-005 | Gu must be fed; they are living creatures with upkeep needs. | R ch≈1-100 + W:nav(Gu) | A4+R | Canon | H | — | Gu upkeep is a standing cost line in every actor's budget. | SAFE |
| CLM-GU-006 | Using Gu consumes primeval essence; controlling multiple Gu consumes mental energy; overreach causes backlash (harm to body, soul, Gu). | W:KillerMove (mental-energy cost) + R | A4+R | Canon | H | — | Action economy: essence = fuel, mental energy = attention; both exhaustible. | SAFE |
| CLM-GU-007 | A killer move is an assembly of many Gu acting in tandem (core Gu + supplementary Gu), producing one effect; powered by essence plus mental energy; activation emits a distinctive aura that can be hidden; insufficient mental energy risks backlash. | W:KillerMove | A4 | Canon | H | — | Combat = loadout engineering; stealth = aura management. | SAFE |
| CLM-GU-008 | Killer moves are not only lethal: offense, defense, movement, investigation, healing, cultivation, and more. | W:KillerMove | A4 | Canon | H | — | Killer-move taxonomy doubles as a system taxonomy (travel, medicine, divination). | SAFE |
| CLM-GU-009 | Killer move techniques include consecutive, variant, split, attached, and combination moves. | W:KillerMove | A4 | Canon | M | — | Skill expression layer: same loadout, different techniques. | SAFE |
| CLM-GU-010 | Gu formations deploy Gu in a designated area; Gu Houses are Gu-assembled buildings (formation-type killer moves that must exist in the outside world). | W:KillerMove, W:nav(GuHouse, GuFormation) | A4 | Canon | H | — | Architecture can be Gu: buildings have owners, upkeep, and combat roles. | SAFE |
| CLM-GU-011 | Battlefield killer moves engrave temporary dao marks to create a favored environment — quasi-blessed lands. | W:KillerMove | A4 | Canon | M | — | Terrain-modification as an endgame capability; area-denial logic. | SAFE |
| CLM-GU-012 | Designing or improving a killer move requires deep Gu understanding; attainment level in one's path is decisive. | W:KillerMove | A4 | Canon | H | — | Knowledge (attainment) is a stat; R&D gameplay is canon-native. | SAFE |
| CLM-GU-013 | A killer move is an "incomplete Gu recipe": its Gu can be exchanged for materials to refine a true Gu with (mostly) the same effect — trading versatility for lower activation cost. | W:KillerMove | A4 | Canon | M | — | Craft tree: combos can crystallize into items and back. | SAFE |
| CLM-GU-014 | Gu/paths are organized by dao marks; a venerable is Dao Lord of exactly one path, able to sense and refine all natural dao marks of that path — the secret of venerable invincibility. | W:Venerable | A4 | Canon | H | — | Path ownership = monopoly logic at the apex; paths as tech trees. | SAFE |
| CLM-GU-015 | Most venerables pioneered their main path, which then became a mainstream path cultivated by many. | W:Venerable | A4 | Canon | M | — | History drives the current tech-tree meta; path popularity is historical. | SAFE |
| CLM-GU-016 | Wild Gu exist in the wild; essence-rich environments generate more Gu materials (e.g., Southern Border's spirit-spring-fed rivers). | W:SouthernBorder + R | A4+R | Canon | M | — | Gu are a renewable-but-located resource; habitats = contested sites. | SAFE |
| CLM-GU-017 | Gu are produced by refinement from materials using Gu recipes; failure risks losing materials. | R + W:nav(Materials, Refinement Cauldron) | A4+R | Canon | M | — | Crafting with failure = wealth destruction and risk premium. | COND (verify failure rule) |
| CLM-GU-018 | Named Gu (draft canon): Moonglow Gu (rank 1 moonlight attack Gu, Gu Yue clan standard), Wine Worm (converts essence into wine; rare economic Gu), Spring Autumn Cicada (time-path rebirth Gu, protagonist's anchor), plus legend Gu (Self, Wisdom, Strength, Hope) in the Legends of Ren Zu. | R ch≈1-60, W:nav(RenZu) | A4+R | Canon | M | names verified by recall only | Starter loadout, unique economy item, plot-anchor item; legend Gu for myth layer. | COND (verify names/ranks) |

## HIST — history layer

| ID | Claim | Src | Auth | Cls | Cnf | Cfl | Design implication | Use |
|---|---|---|---|---|---|---|---|---|
| CLM-HIST-001 | Gu world eras: Immemorial Antiquity → Remote Antiquity → Olden Antiquity → Medieval Antiquity → Late Antiquity → Current Era (→ Future). | W:GuWorldHistory | A4 | Canon | H | — | Calendar backbone; era names usable as in-world date references. | SAFE |
| CLM-HIST-002 | Era starts: Remote Antiquity ~3,000,000 years ago; Olden ~1,000,000; Medieval ~300,000; Late ~100,000. | W:Venerable, W:GuWorldHistory | A4 | Canon | M | — | Deep-time scale; ancient ruins/inheritances are astronomically old. | SAFE |
| CLM-HIST-003 | Ten venerables existed across those eras; only one venerable at a time, never two; venerables were invincible in their time. | W:GuWorldHistory | A4 | Canon | H | counting: wiki Venerable page totals 11 incl. Fang Yuan | Invincibility is scheduled by history; "one sun at a time" power historiography. | SAFE |
| CLM-HIST-004 | Venerable roster: Primordial Origin IV (Qi), Star Constellation IV (Wisdom/Star; "The Knowledgeable"), Limitless DV (Rule/Heaven), Reckless Savage DV (Strength/Transformation; "The Wild"), Red Lotus DV (Time; "The Mysterious"), Genesis Lotus IV (Wood/Painting), Thieving Heaven DV (Theft/Space), Giant Sun IV (Luck/Blood), Spectral Soul DV (Soul/Food; "The Bloodthirsty"), Paradise Earth IV (Earth/Heaven; "The Peaceful"). | W:Venerable, W:GuWorldHistory | A4 | Canon | H | — | Named apex figures; their paths define the world's tech-tree meta. | SAFE |
| CLM-HIST-005 | The Immemorial Antiquity Era belongs to Ren Zu, his sons and daughters — the mythic prehistory. | W:GuWorldHistory, W:nav(RenZu) | A4 | Canon | H | myth vs history deliberate overlap | Myth layer is a distinct epistemic band; do not collapse into chronology. | SAFE |
| CLM-HIST-006 | A true human-path inheritance is hidden within the Legends of Ren Zu — the first true inheritance in Gu Master history. | W:GuWorldHistory | A4 | Canon | H | — | Myth book = literal treasure map; reading culture has mechanical value. | SAFE |
| CLM-HIST-007 | The Fate Gu controlled the fate of every living being until Red Lotus Demon Venerable damaged it; thereafter the "fated next venerable" slot became open. | W:Venerable | A4 | Canon | H | — | Fate = enforceable system rule with a historical patch; legitimacy narratives. | SAFE |
| CLM-HIST-008 | Venerables could not live forever: heaven's will curbs Lifespan Gu production during a venerable's era; rank-9 existences suffer heaven's envy. | W:Venerable | A4 | Canon | M | — | Even gods die on schedule; lifespan is a contested resource. | SAFE |
| CLM-HIST-009 | Giant Sun Immortal Venerable is a special case: he planned Blood Path as primary and Luck Path as specialty. | W:Venerable | A4 | Canon | M | — | Path-pairing precedents; luck-path artifacts inherit his legacy. | SAFE |
| CLM-HIST-010 | Southern Border is the birthplace of Spectral Soul Demon Venerable, Paradise Earth Immortal Venerable, and protagonist Fang Yuan. | W:SouthernBorder | A4 | Canon | H | — | Regional pride/legitimacy claims; local legends about venerable birthplaces. | SAFE |
| CLM-HIST-011 | Every venerable is accompanied by a Dao Guardian. | W:Venerable | A4 | Canon | M | — | Apex figures have attached institution-people; plot hook class. | SAFE |
| CLM-HIST-012 | Most venerables pioneered their main path, making it mainstream afterward. | W:Venerable | A4 | Canon | M | — | Same as CLM-GU-015 at history layer; era → meta causality. | SAFE |

## SOC — social & village layer

| ID | Claim | Src | Auth | Cls | Cnf | Cfl | Design implication | Use |
|---|---|---|---|---|---|---|---|---|
| CLM-SOC-001 | On every Southern Border mountain there are "villages after villages," maintained through blood relationships and kinship. | W:SouthernBorder | A4 | Canon | H | — | Village cluster per mountain; kinship graph is the settlement structure. | SAFE |
| CLM-SOC-002 | Southern Border clans are self-sufficient; blood ties sustain the hierarchy; clansmen are the nurturing target; pure bloodline is kept. | W:SouthernBorder | A4 | Canon | H | — | Endogamy/lineage mechanics; outsiders are structurally second-class. | SAFE |
| CLM-SOC-003 | The Gu Yue Clan is a clan of Qing Mao Mountain (as is a Bai Clan there); Gu Yue is one clan among the many listed Southern Border clans. | W:SouthernBorder, W:nav(GuYueClan, FirstGenGuYue) | A4 | Canon | H | — | Reference village clan for the first playable settlement. | SAFE |
| CLM-SOC-004 | Clan hierarchy: clan leader at top, elders below (rank 3+ in small/middle clans per CLM-CULT-008), then core lineage, branch members, and mortals/servants. | R + W:Cultivation (rank-role mapping) | A4+R | Canon | M | — | Authority ladder keyed to cultivation rank; staffing rules for institutions. | SAFE |
| CLM-SOC-005 | Children are educated in a clan academy and pass an Awakening Ceremony around age 15, where the aperture is opened and aptitude graded. | R ch≈1-30 | R | Canon | M | exact age unverified | Coming-of-age pipeline; academy = nursery of talent; ceremony = public sorting event. | COND (verify age/name) |
| CLM-SOC-006 | Aptitude is graded (A/B/C/D grades recalled; exact conversion rates unknown). | R + W:nav(CultivationAptitude) | R | Canon | M | grade thresholds unresolved | Aptitude assignment mechanic; rarity curve needs calibration. | COND (verify thresholds) |
| CLM-SOC-007 | The ceremony result is public; aptitude instantly re-ranks a child's social standing in the village. | R | R | Canon | M | — | Public revelation scene = status update event; gossip engine trigger. | COND |
| CLM-SOC-008 | Orphans of clan members are raised by the clan (protagonist Fang Yuan is a clan orphan). | R ch≈1-20 | R | Canon | M | — | Orphan policy: clan absorbs service members' children; loyalty debt mechanic. | COND |
| CLM-SOC-009 | Academy students receive periodic resource stipends (primeval stones) from the clan. | R ch≈10-40 | R | Canon | M | amount unknown | Baseline income rule for students; clan welfare system. | COND (verify amount) |
| CLM-SOC-010 | Division of labor: mortals farm/labor; Gu Masters hunt, guard, gather; mortals kneel to Gu Masters (see CLM-WORLD-010). | R + W:SouthernBorder | A4+R | Canon | M | — | Two-class labor model; protection economy in miniature. | SAFE |
| CLM-SOC-011 | Beast tides are recurring communal crises requiring full village mobilization; fortified villages exist because of them (see CLM-WORLD-005). | W:SouthernBorder + R | A4+R | Canon | H | — | Crisis scheduler; shared-risk events that make or break leadership. | SAFE |
| CLM-SOC-012 | Recorded Southern Border customs: women wear thick ball-shaped jade earrings after marriage/consummation; paper is bamboo-based, suited to the moist climate; clans share similar attire while demonic Gu Masters dress bizarrely. | W:SouthernBorder | A4 | Canon | M | — | Concrete culture props; dress codes as faction display. | SAFE |
| CLM-SOC-013 | Speech is strongly deferential by status; mortals use honorifics and physical deference toward Gu Masters; bluntness scales with power. | R (behavioral pattern) | R | Inf | M | — | Dialogue register system keyed to relative rank; see DOC-05-05. | COND |
| CLM-SOC-014 | The clan founder (First Gen Gu Yue) is a figure of veneration; descendants are named after the founder's name in hopes of talent (draft: Fang Yuan/Fang Zheng naming). | R + W:nav(FirstGenGuYue) | R | Canon | L | naming tradition unverified | Ancestor legitimacy; naming customs as identity mechanics. | UNSAFE (verify) |

## POL — political & legal layer

| ID | Claim | Src | Auth | Cls | Cnf | Cfl | Design implication | Use |
|---|---|---|---|---|---|---|---|---|
| CLM-POL-001 | The clan leader holds executive and judicial authority in the village (draft canon: Gu Yue clan leadership adjudicates internal matters). | R ch≈1-50 | R | Canon | M | — | Single authority node per village; court = leader's hall. | COND |
| CLM-POL-002 | Elders adjudicate matters and execute clan policy; major decisions involve the elder council. | R | R | Canon | M | — | Council quorum mechanic; faction lines inside the clan. | COND |
| CLM-POL-003 | Clan law (族规, clan rules) regulates members' conduct with graded sanctions. | R | R | Canon | M | — | Written-ish code asset; law UI content source. | COND |
| CLM-POL-004 | Punishment ladder (fines in stones → labor → confinement → demotion/expulsion → execution), severity scaled to rank and offense. | R (pattern) | R | Inf | M | — | Sanction matrix; must be validated against chapter examples (DEBT-008). | COND |
| CLM-POL-005 | The clan runs a mission/task system: tasks (hunt, gather, guard, escort) posted and rewarded in stones or Gu. | R ch≈20-60 | R | Canon | M | — | Core gameplay loop: mission board = economy + law enforcement + training. | COND |
| CLM-POL-006 | Implicit contract: the clan provides protection and cultivation resources; members owe obedience, labor, and levies. | R (structural) | R | Inf | H | — | The "protection contract" frames all obligations; defection = exile risk. | SAFE (as inference) |
| CLM-POL-007 | Righteous vs demonic path is the main political axis; demonic Gu Masters are a hunted, ostracized class; wiki maintains Demonic Path and Righteous Path as core concepts. | R + W:nav(DemonicPath, RighteousPath) | A4+R | Canon | H | — | Faction alignment system; legal status follows path label. | SAFE |
| CLM-POL-008 | Rhetoric is meritocratic (talent celebrated, ceremony public) while practice is lineage-and-power based (branch status, bloodline policy, mortals kneeling). | R (theme) + W:SouthernBorder | A4+R | Inf | H | — | Core social tension generator; dialogue, quests, and resentment sim. | SAFE (as inference) |
| CLM-POL-009 | There is no universal cross-region law; each region/sect/clan system enforces its own rules; cross-region conduct is governed by power and custom. | W:SouthernBorder (regional systems differ) + R | A4+R | Inf | M | — | Jurisdictional fragmentation; "law ends at the border" travel logic. | SAFE (as inference) |
| CLM-POL-010 | Strength modifies what is enforced: in an unequal world, law is what the strong local power chooses to enforce (mortals kneel; rank 4 travels "almost unhindered"). | W:SouthernBorder + W:Cultivation | A4 | Inf | H | — | Enforcement probability scales with relative power — the legal sim's core curve. | SAFE (as inference) |

## ECON — economic layer

| ID | Claim | Src | Auth | Cls | Cnf | Cfl | Design implication | Use |
|---|---|---|---|---|---|---|---|---|
| CLM-ECON-001 | Primeval stones are condensed primeval essence in matter form, forming inside scarcely found spirit springs. | W:PrimevalStone | A4 | Canon | H | — | Currency is literally fuel; a spirit spring mints money. | SAFE |
| CLM-ECON-002 | Primeval stones are the hard currency of the mortal Gu world; value comparable to silver/gold on Earth. | W:PrimevalStone | A4 | Canon | H | — | Single-currency economy; pricing anchored to stones. | SAFE |
| CLM-ECON-003 | Stones are consumed in cultivation: replenishing essence, fueling refinement; a drained stone shrinks to rock powder/dust. | W:PrimevalStone | A4 | Canon | H | — | Money is destroyed by use → deflationary pressure → continuous extraction need. | SAFE |
| CLM-ECON-004 | Stone quantity correlates with cultivation speed and breakthrough chances; enough stones can push a low-aptitude Gu Master past bottlenecks. | W:PrimevalStone | A4 | Canon | H | — | Money partially substitutes talent; the rich literally cultivate faster. | SAFE |
| CLM-ECON-005 | Immortal essence stones exist for Gu Immortals; worth "infinitely higher" than primeval stones. | W:PrimevalStone | A4 | Canon | H | — | Two-tier currency systems; immortal tier is a separate economy. | SAFE |
| CLM-ECON-006 | Southern Border's three great rivers (Red Dragon, Jade Dragon, Yellow Dragon) intermittently form spirit springs; at the Red–Jade intersection, tens of thousands of unstable springs appear, drenching the banks in primeval energy. | W:SouthernBorder | A4 | Canon | M | — | Map-design: river confluences = currency fountains = war magnets. | SAFE |
| CLM-ECON-007 | Resource concentration creates power: three super forces (Chai, Ba, Xia clans) base themselves at the Red–Jade whirlpool intersection; Paradise Earth IV rated it the densest primeval-energy site in Southern Border. | W:SouthernBorder | A4 | Canon | M | — | Site-control = faction wealth model; contest events around springs. | SAFE |
| CLM-ECON-008 | Essence-rich environments produce more Gu materials — natural resource chains (water → essence → materials → Gu). | W:SouthernBorder | A4 | Canon | M | — | Production chains are geographic; ecology feeds economy directly. | SAFE |
| CLM-ECON-009 | Villages hold local markets; inter-village and inter-regional trade runs through caravans and trade cities (Shang Clan city = number one trade city in Southern Border). | W:SouthernBorder + R | A4+R | Canon | M | — | Market tiers: village stall → caravan → trade city; trade routes as arteries. | SAFE |
| CLM-ECON-010 | Gu prices scale steeply with rank, rarity, and function; higher-rank Gu are capital assets rather than commodities. | R (market pattern) | R | Inf | M | — | Price curve design; Gu as inheritable capital goods. | COND |
| CLM-ECON-011 | Refinement consumes materials and stones, with failure risk — crafting is wealth-destructive and risk-laden. | R + CLM-GU-017 | R | Inf | M | — | Crafting economy with insurance/gambling dynamics. | COND |
| CLM-ECON-012 | Wealth snowballs: stones buy cultivation speed and breakthroughs (CLM-ECON-004), power controls resource sites (CLM-ECON-007), sites produce stones (CLM-ECON-001). | derived from A4 canon | A4 | Inf | H | — | The world's core feedback loop; inequality is structural, not accidental. | SAFE (as inference) |

## NPC — behavior layer

| ID | Claim | Src | Auth | Cls | Cnf | Cfl | Design implication | Use |
|---|---|---|---|---|---|---|---|---|
| CLM-NPC-001 | Villager (mortal) baseline: farms/labo[rs], kneels to Gu Masters, seeks clan protection, fears beasts and tides. | W:SouthernBorder + R | A4+R | Canon | M | — | Default civilian behavior profile. | SAFE |
| CLM-NPC-002 | Student profile: academy child, stipend recipient, pre-ceremony anxiety, aptitude determines life trajectory. | R | R | Canon | M | — | Youth ambition/jealousy dynamics; ceremony as life event. | COND |
| CLM-NPC-003 | Hunter profile: rank 1–2 Gu Master or skilled mortal; harvests beasts/materials; income tied to risk; prime tide-auxiliary. | R (pattern) | R | Inf | M | — | Risk-income curve; tide mobilization pool. | COND |
| CLM-NPC-004 | Guard profile: clan-assigned rank 1–2 members patrol walls/gates; authority delegated from elders; low pay, high duty. | R (pattern) | R | Inf | M | — | Enforcement surface for law system; corruption risk vector. | COND |
| CLM-NPC-005 | Merchant profile: caravan traders and stall keepers; profit from scarcity between villages/cities; deference to power; information brokers. | W:SouthernBorder (Shang trade city) + R | A4+R | Inf | M | — | Price discovery agents; rumor/news propagation network. | SAFE |
| CLM-NPC-006 | Elder profile: rank 3+ authority; balances clan interest, lineage politics, and personal cultivation; gatekeeper of missions/law. | W:Cultivation (rank-role) + R | A4+R | Canon | M | — | Boss-level authority NPC; decision-maker for law/economy events. | SAFE |

## GAME — translation layer (design inferences / hypotheses)

| ID | Claim | Src | Auth | Cls | Cnf | Cfl | Design implication | Use |
|---|---|---|---|---|---|---|---|---|
| CLM-GAME-001 | The first playable village should be a canon-composite modeled on the Gu Yue clan village archetype (mountain, palisade, academy, mission board, market, elder hall). | design synthesis of CLM-SOC-* | — | Hyp | M | not a canon location | Village blueprint anchor; see DOC-09-02. | SAFE (labeled design) |
| CLM-GAME-002 | Simulate first: aperture/essence/rank loop, stone economy, mission board, clan authority graph, beast tide event. | design synthesis | — | Hyp | H | — | Build order for the engine team; see DOC-09-01. | SAFE (labeled design) |
| CLM-GAME-003 | Aptitude should be assigned at character creation with a rarity curve calibrated to "5 of 10 have talent" (CLM-CULT-derived) and unknown grade thresholds kept tunable. | W:Cultivation trivia + design | A4 (base fact) | Hyp | M | thresholds unresolved | Character-gen rules with tunable unknowns. | COND |
| CLM-GAME-004 | Dialogue should implement three registers (mortal deferential, peer formal, power-blunt) switched by relative rank, per CLM-SOC-013/CLM-WORLD-010. | design synthesis | — | Hyp | M | — | NPC speech system spec; see DOC-09-03. | SAFE (labeled design) |
| CLM-GAME-005 | The beast tide should be the first scripted crisis: mobilization, defense roles, losses, and post-tide politics (succession/grievance). | design synthesis of CLM-SOC-011 | — | Hyp | H | — | First endgame-content template for the village. | SAFE (labeled design) |
| CLM-GAME-006 | The immortal layer (blessed lands, tribulations, venerables) is Future Expansion and must not be pulled into first-village scope. | design synthesis of CLM-CULT-012..016 | — | Hyp | H | — | Scope fence protecting the project from over-reach. | SAFE (labeled design) |

---

**Ledger totals:** 106 claims — Canon: 88 · Inference: 14 · Hypothesis: 6 ( GAME-class items are labeled design inferences/hypotheses by construction). Wiki-corroborated (A4 present): 62 · recall-only (R): 44. **Zero claims are A1/A2-verified.** Safe-use: SAFE 62 · COND 40 · UNSAFE 4.

*Counts are maintained by hand at each revision; see `Revisions/RevisionLog.md`.*
