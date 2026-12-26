# The World of Reverend Insanity — Research Report for the Project Owner

*Prepared by Sectoral Research AI #3 · Package version 1.0 (REV-0002) · Companion to the AI-ready research package in `WorldResearch/`*

---

**A note on images.** The project mandate asked for reference images (village layouts, pavilions, market streets, bamboo forests) if image access was available. During production, the image-generation service returned an invalid credential and web image fetching was unavailable, so this report is **text-only** as the mandate's fallback rule requires. The visual direction is described concretely enough below that an artist or image tool can produce the references later; suggested prompts are included in section 9.

**A note on trust.** Everything in this report stands on three kinds of ground, and the report keeps them visibly separate: **canon** (what the novel's world rules and verified reference material support), **inference** (conclusions we reason out from canon), and **hypothesis** (practical design assumptions we chose and labeled). Where the evidence is weak, the report says so rather than pretending.

---

## 1. What this research is for

You are building a playable, simulated slice of the world of *Reverend Insanity* — a village with living NPCs, a working economy, law, and consequences. The research was therefore done the way an engineer studies a machine, not the way a fan summarizes a story. The question throughout was never *"what happens in the novel?"* but *"what rules make this world run, and which of them must our simulation respect to feel authentic?"*

The complete, machine-readable version of everything below — 106 individually sourced claims, a knowledge graph of 81 entities and 104 relationships, registers of every unknown and every unfinished task — is in the `WorldResearch` folder. This report is the readable map of that machine.

## 2. The world in one paragraph

The world runs on **Gu** — living tools, each with exactly one ability, that people feed, refine, and combine into techniques. A person's value is decided twice: at birth by **aptitude** (talent for cultivation), and by what they can *pay* — because **primeval stones**, the world's currency, are literally crystallized cultivation fuel. Humanity survives in fortified clan villages scattered across vast, dangerous mountains, kneels to those who cultivate, and organizes everything — law, work, marriage, ambition — around the clan. Above the villages stand powers the villagers never see; above everyone stands history: ten near-godlike **Venerables** whose ancient paths still define how power works today. It is a world that preaches talent and practices lineage, where money buys cultivation speed, where law is whatever the local strong can enforce, and where a single public ceremony can fix a child's fate forever.

## 3. How the world works — the five engines

**The cultivation engine.** Everyone is tested in youth at a public Awakening Ceremony, where an "aperture" is opened and talent is graded. Cultivation then means filling the aperture with essence, refining its walls, and — at each rank — shattering them to advance. Ranks 1–5 are the mortal ladder; each rank has four stages; the world assigns social meaning to each rung: rank 2 is "the weakest true Gu Master" who cannot travel alone; rank 3 makes one elder material; rank 4 makes one patriarch material; rank 5 is a hidden overlord whom villages may never see but always obey. Above that lies a wall almost no one survives crossing.

**The money engine.** Primeval stones are both currency and fuel — spend them on food and tools and they are money; spend them on cultivation and they literally burn to dust. They form only in scarce natural sites called **spirit springs**. This single fact is the most important economic finding of the research: *whoever controls a spring controls the village's cultivation budget, and therefore its future.* The novel itself shows the logic at scale — three super-clans base themselves around a river confluence where tens of thousands of unstable springs appear and vanish.

**The power engine.** Gu are items, but they are *alive*: they must be fed, they burn essence when used, they strain the user's mind when combined. Real strength comes not from owning one good Gu but from **killer moves** — assemblies of many Gu working like gears, each combination a craft passed down in inheritances. This makes knowledge itself a form of wealth, and makes a poor but clever Gu Master a genuine threat to a rich but dull one — while money, over time, still wins, because stones can push even a mediocre talent through bottlenecks.

**The society engine.** The clan is everything: employer, government, school, court, bank, and army. It protects, and in exchange it owns your obedience, your labor, and your future. The village kneels — literally — to its Gu Masters. Rhetoric celebrates talent; practice favors bloodline. Orphans are raised as loyal servants; branch family members serve the main line; a public ceremony turns a child's aptitude into a lifelong label. Almost every drama the simulation will ever need — jealousy, sponsorship, corruption, betrayal, sacrifice — grows naturally out of these few verified structures.

**The history engine.** Ten Venerables, one per era, each so powerful they defined an age — and each of their "paths" became a mainstream school of power afterward. One of them shattered the Gu that controlled fate itself. Their scattered inheritances are the world's standing treasure hunt, and their legends — especially the *Legends of Ren Zu*, the mythic first book — are what village children memorize and elders quote. History in this world is not decoration; it is the reason the present is arranged the way it is.

## 4. The first village — what it should contain

The research recommends a village modeled on the novel's own opening clan (this is a design choice, labeled as such, built from verified patterns):

- **A fortified mountain village** — palisade wall and gates (defense and law enforcement), surrounded by terraced fields and wild forested slopes.
- **The clan's spaces:** the leader's hall (court, stipends, decisions), elders' courtyards (each running one domain — missions, law, academy, the vault), the **academy** where children learn before their aptitude ceremony, and the **mission board**, which converts the clan's needs into tasks and rewards — this is the beating heart of gameplay.
- **The economy's spaces:** a market street with stalls and visiting caravans, a storehouse, and — the political center of gravity — **a water source or small spring** whose stones fund everything. Who guards it, who gathers from it, who is *allowed* to cultivate with it: these questions *are* the village's politics.
- **A hidden secret** (optional, replaceable): a legacy cache from the mountain's past — the novel's own opening village has one, and it is a proven engine for long-term plot.
- **Its people:** several hundred mortal families; a dozen to thirty low-rank Gu Masters; a handful of elders; one leader. A population the player can actually know.

Three events stress-test the simulation best: the **Awakening Ceremony** (public, irreversible fate), a **beast tide** (the whole village mobilizes; losses reshape politics), and a **caravan arrival** (goods, prices, rumors, strangers). Each exercises a different system; each is deeply canon-authentic.

## 5. How the people should behave

Six roles carry the village, and each comes with a believable inner life derived from the world's rules rather than invented from stereotypes:

- **Villagers** fear tides, hope their children pass the ceremony, kneel automatically when a Gu Master passes, and talk — the village's memory is their gossip.
- **Students** are ambitious, money-starved, cliquish by talent-grade and lineage, and constantly courting elders' favor.
- **Guards** follow the book with the weak and fold instantly before the strong; their small corruptions are a feature, not a bug.
- **Hunters** are terse in the field and colorful at the market, secretive about their best spots, and the first to vanish when a tide gathers.
- **Merchants** change their manner depending on who approaches — obsequious upward, brisk downward — and trade in news as much as goods.
- **Elders** invest resources like portfolio managers, speak bluntly downward and carefully sideways, and are institutionally cautious — the research found that even the world's strongest mortals *choose not to risk* the next breakthrough, because failure means death.

Dialogue should run on three registers — **deferential** (mortal to Gu Master), **formal** (between Gu Masters), **blunt** (downward from power) — switched automatically by relative rank. The single most atmospheric rule the research verified: *mortals kneel to Gu Masters, always.* Implement that one rule and the world's entire social order becomes visible in every street scene.

## 6. What the law really is

There is no constitution, no rights, no abstract justice. There is clan law: obligations owed upward, sanctions graded by rank and wealth, and enforcement that scales with power — a strong offender before a weak enforcer is, functionally, immune. "Righteous" and "demonic" are not moral facts but *political labels*, assigned by reputation and opinion, and they function as legal status: one label gets you hospitality, the other gets you hunted. For the simulation this is good news: law becomes a system of detection, deterrence, and politics rather than a rulebook — and every verdict becomes a story with witnesses.

## 7. What the economy really is

Four resource classes run everything: **stones** (currency and fuel, which burn away when used), **materials** (bred by essence-rich nature), **Gu** (living capital goods that must be fed), and **food**. Money is *destroyed* by use, so wealth must be continuously re-mined from springs and sites — this gives the simulation a built-in engine of labor, trade, and conflict. Wealth snowballs structurally: stones buy cultivation speed, power controls the sites that produce stones. The village economy can be mostly self-contained (canon says clans are self-sufficient), with caravans as the exciting outside contact — arriving with goods, prices, and rumors, and making the wider world feel vast without ever needing to render it.

## 8. What we do not know (and refused to invent)

The research preserved its honesty in registers: **42 unknowns** (things canon does not yet tell us — exact aptitude percentages, the local spring question, stipend amounts, the full Ren Zu legends, the other four regions' societies, and more) and **13 research debts** (things we know matter and have not finished — above all, verifying claims against the novel's actual chapters). No claim in the package is chapter-verified yet: the core structures are corroborated by detailed reference material, and the rest is clearly marked as recall pending verification. This is stated plainly so that later workers trust the package *because of* its honesty, not despite it.

## 9. Suggested visual direction (for later image production)

When image tooling is available, four references would serve the project well — muted ink-wash/wuxia palette, no text: (1) **village layout** — aerial view of a palisaded mountain village, terraced fields, bamboo at the edges; (2) **the academy** — a courtyard pavilion, young students with bamboo scrolls; (3) **market morning** — herb baskets, beast hides, a cloth stall of pale green crystals; (4) **the bamboo mountain** — a narrow trail, drifting mist, one distant tiled roof.

## 10. What to do next

1. **Supply chapter text** (licensed source or excerpts) so the research can complete its verification pass — this single step upgrades the entire package from "draft canon" to "verified."
2. **Approve the first-village blueprint** (section 4) or redirect it — it is designed to be argued with.
3. **Hand the AI package** (`WorldResearch/`) to the worldbuilding, NPC, and engine workers — the package tells each of them what to read, what is safe to build on, and what must wait.
4. **Revisit after each research cycle** — the package is built to change without breaking: every future correction will be logged with its consequences, so the project stays correct *across* revisions, not just once.

---

*The world of Reverend Insanity is not a backdrop. It is a machine of scarcity, hierarchy, and consequence — and this research has mapped its gears. What the simulation must now do is keep them turning.*
