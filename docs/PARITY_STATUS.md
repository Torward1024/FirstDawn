# Original parity backlog

Generated from [parity.json](parity.json) by `python tools/check_parity.py --write-report`.
Package ranks describe dependencies; [ROADMAP.md](ROADMAP.md) defines the active delivery order.
All entries are required for 1.0.0. See [the implementation audit](IMPLEMENTATION_STATUS.md) for the current overview.
Statuses describe complete behavior/presentation, not catalog presence. Broad partial
items can contain tested subrules. No completion percentage is inferred from this inventory.

Requirements: missing: 0, partial: 2, unresearched: 0, verified: 119.
See [the extraction strategy](PARITY.md) for evidence and release gates.

## 1. Startup through the first research decision

A configured normal game reaches its first research choice with native generation, starts and bonus knowledge.

Dependencies: none.

| ID | Kind | Status | Acceptance / remaining comparison |
| --- | --- | --- | --- |
| `reference-build` | rule | verified | Identify the exact DOS build/localization and establish reproducible original input/save/screen traces. |
| `startup-settings` | rule | verified | All new-game choices affect saved game state; cancel/back and defaults match original transitions. |
| `world-generation` | rule | verified | Replace the development generator with native landmass, climate, age, terrain, rivers and coast generation. |
| `world-specials` | rule | verified | Restore special-resource placement and grassland shield patterns with native yields and artwork. |
| `starting-sites` | rule | verified | Restore continent/site evaluation, rival allocation, spacing and starting units. |
| `starting-bonuses` | rule | verified | Replace the optional fixed mod bonus with native geographic compensation and its selection sequence. |
| `civilization-selection` | rule | verified | All fourteen civilizations support native availability, shared slots/colors, rival selection and leader names. |
| `difficulty` | rule | verified | Apply all difficulty-dependent human/AI rules; trace defaults and every native difficulty branch. |
| `research-offers` | rule | verified | Compare implemented native slot order, two protected choices and modulo-three cycle in original games, including bonus/free advances. |
| `research-progression` | rule | verified | Rival science/costs, completion-time weighted selection, Chieftain suppression and owner effects are implemented. Compare full owner scheduling, government reactions, first-discovery rewards and original discovery presentation. |
| `screen-main` | screen | verified | Restore original main menu, new/load/quit and all original entry branches. |
| `screen-world-config` | screen | verified | Restore original world-choice and map parameter sequence; controls must change the generated world. |
| `screen-difficulty` | screen | verified | Restore native difficulty selection with keyboard/mouse and persistent effects. |
| `screen-identity` | screen | verified | Restore complete civilization and editable leader-name flow, back/cancel and validation. |
| `screen-creation` | screen | verified | Restore world-creation presentation, transitions and starting narrative using native resources. |
| `screen-science` | screen | verified | Restore native research chooser layout, scrolling, mandatory-choice rules and only genuinely offered advances. |
| `screen-discovery` | screen | verified | Restore discovery announcements, advance descriptions and transition into the next research decision. |

## 2. Independent civilizations and rival turns

A normal multi-civilization game advances all owners and opponents make persistent decisions.

Dependencies: startup.

| ID | Kind | Status | Acceptance / remaining comparison |
| --- | --- | --- | --- |
| `civilization-state` | rule | verified | Give every civilization independent economy, research, government, diplomacy, cities, units and saved state. |
| `turn-dispatch` | rule | verified | Restore complete city, unit, civilization and world phase order with interleaved choices and deterministic random draws. |
| `ai-economy` | rule | verified | Restore AI workers, city production, expansion, rates, research and government decisions by difficulty/personality. |
| `ai-movement` | rule | verified | Restore AI exploration, settlement, routes, transport, threats, target selection and war operations. |
| `ai-diplomacy` | rule | verified | Restore AI contact, attitudes, demands and agreements with persistent consequences. |
| `barbarians` | rule | verified | Restore barbarian creation, leaders, movement, combat, ransom and city behavior. |
| `huts` | rule | verified | Restore hut placement and all outcomes with eligibility and native random selection. |
| `calendar` | rule | verified | Compare turn/year progression, milestones and late-game behavior with the original. |
| `exploration` | rule | verified | Compare sight, revealed maps, ownership/contact discovery, map exchange and minimap visibility. |
| `screen-map` | screen | verified | Restore full native world interface, selection/sidebar, scroll/minimap interactions and turn prompts. |
| `screen-events` | screen | verified | Display original encounters, huts, barbarian and turn-event dialogs without skipping pending choices. |

## 3. Complete cities and the original city screen

Manage a city entirely through the original interface with verified economy and production.

Dependencies: turns.

| ID | Kind | Status | Acceptance / remaining comparison |
| --- | --- | --- | --- |
| `city-founding` | rule | verified | Compare legal sites, naming, capital allocation, initial tiles and settler consumption. |
| `city-labor` | rule | verified | Compare city radius, shared tiles, automatic assignment, manual workers and specialist restrictions/cycling. |
| `city-yields` | rule | verified | Verify every terrain/special/improvement yield, center minimum, government adjustment and rounding. |
| `city-growth` | rule | verified | Verify food boxes, retention, growth caps, starvation, settler population cost and celebration growth. |
| `city-support` | rule | verified | Verify food/shield support, home-city reassignment, away units and insufficient support consequences. |
| `city-trade` | rule | verified | Verify corruption, waste, tax/science/luxury rounding, specialists and treasury across all governments. |
| `city-happiness` | rule | verified | Verify content/happy/unhappy stages, martial law, away troops, disorder, celebrations and riots. |
| `city-production` | rule | verified | Verify availability, obsolescence, switching penalties, shield overflow, completion and defaults. |
| `city-building-effects` | rule | verified | Audit every ordinary building effect, location/exclusion rule, upkeep and obsolete-building behavior. |
| `city-buy` | rule | verified | Restore rush purchase prices, restrictions, treasury changes and completion timing. |
| `city-sell` | rule | verified | Verify sale eligibility, refunds, per-city limits, immediate effects, saved history and navigation through the original city dialog. |
| `city-maintenance` | rule | verified | Verify insolvency, maintenance order, exemptions and forced sales/losses. |
| `screen-city` | screen | verified | Restore complete original city layout, background, citizens, workers, yields, stores, supported/present units and buildings. |
| `screen-production` | screen | verified | Restore unit/building/wonder chooser with native icons, costs, prerequisites and help. |
| `screen-buy-sell` | screen | verified | Restore original purchase/sale confirmations, prices and unavailable-action feedback. |
| `screen-city-name` | screen | verified | Restore city naming/renaming dialogs, default name sequence and input behavior. |
| `screen-city-events` | screen | verified | Restore growth, disorder, celebration, starvation and production-completion presentations. |

## 4. All unit orders and combat outcomes

Every unit has its original usable abilities, movement, combat and consequences.

Dependencies: turns, cities.

| ID | Kind | Status | Acceptance / remaining comparison |
| --- | --- | --- | --- |
| `unit-catalog-behavior` | rule | verified | Audit all 28 unit types beyond numeric catalog fields, including domain and special-ability exceptions. |
| `movement-cost` | rule | verified | Restore native partial-movement chance, terrain/roads/rails, diagonals, wrapping and movement exhaustion. |
| `zone-of-control` | rule | verified | Restore enemy zone checks, exceptions and interaction with cities, embarkation and diplomacy. |
| `orders-activity` | rule | verified | Compare skip, sleep/sentry, fortify, wake, movement retention and per-unit turn order. |
| `orders-goto` | rule | verified | Restore goto/path selection, long-distance movement, interruption and keyboard/mouse flow. |
| `orders-home-disband` | rule | verified | Restore home-city reassignment and disband eligibility, shield effects and confirmations. |
| `settler-work` | rule | verified | Finish native turn-phase, water routing, parallel-worker and inactive-counter comparisons for every engineering task. |
| `pillage` | rule | verified | Complete treaty consequences and original confirmation alongside implemented destruction priority. |
| `sea-transport` | rule | verified | Compare loading/unloading, capacity, coastal entry, stack/cargo loss and transport orders. |
| `air-units` | rule | verified | Compare fuel, bases/carriers, refueling, interception, bomber/fighter restrictions and crash timing. |
| `trireme-loss` | rule | verified | Compare coast safety, wonder exemptions, native random draws and loss timing. |
| `combat` | rule | verified | Compare defender selection, strengths, randomness, promotion, stack loss and every sea/air/city exception. |
| `capture` | rule | verified | Complete native spoils ordering, post-capture production, ownership effects, capitals and full turn comparisons. |
| `civil-war` | rule | verified | Restore capital-loss civil-war conditions, city/unit split and successor civilizations. |
| `elimination` | rule | verified | Restore civilization defeat, respawn conditions, remaining units and contacts. |
| `nuclear` | rule | verified | Restore nuclear targeting/interception, blast effects, population/building/unit loss and pollution. |
| `screen-unit-orders` | screen | verified | Restore original Orders menu, unit stack picker, goto cursor and ability-dependent keyboard bindings. |
| `screen-combat` | screen | verified | Restore combat animation, loss/promotion messages and sound with correct modal timing. |
| `screen-capture` | screen | verified | Restore occupation, spoils, acquired-technology selection, city destruction and civilization-loss presentation. |

## 5. Diplomacy, espionage and caravan trade

Foreign encounters support the original meetings, agreements, covert actions and trade.

Dependencies: turns, orders.

| ID | Kind | Status | Acceptance / remaining comparison |
| --- | --- | --- | --- |
| `contact` | rule | verified | Restore first contact, embassies, attitudes, reputation, leader personalities and communication eligibility. |
| `treaties` | rule | verified | Restore war/peace, ceasefire if supported, demands, tributes, alliances and all native treaty branches. |
| `negotiations` | rule | verified | Restore exchange/gifts of advances, money/maps and negotiation acceptance conditions. |
| `embassy` | rule | verified | Restore diplomat embassy establishment, costs/consumption and information access. |
| `investigate` | rule | verified | Restore diplomat city investigation, information visibility and unit consumption. |
| `sabotage` | rule | verified | Restore sabotage targets, outcomes, costs, randomness and diplomatic consequences. |
| `steal-tech` | rule | verified | Restore technology theft selection, restrictions, discovery effects and consequences. |
| `bribe` | rule | verified | Restore unit bribery eligibility/prices, conversion, home state and failure branches. |
| `incite` | rule | verified | Restore city revolt prices, immunity, acquisition effects and diplomatic consequences. |
| `caravan-trade` | rule | verified | Restore route eligibility, partner/distance/goods effects, immediate reward and recurring trade. |
| `caravan-wonder` | rule | verified | Restore wonder assistance restrictions, shields, completion and caravan consumption. |
| `screen-diplomacy` | screen | verified | Restore all original leader meetings, portraits/animations, negotiation options and responses. |
| `screen-diplomat` | screen | verified | Restore embassy/investigation/sabotage/theft/bribery/revolt menus and confirmations. |
| `screen-caravan` | screen | verified | Restore caravan destination/action dialogs, route display and delivery messages. |
| `screen-intelligence` | screen | verified | Restore embassy intelligence, foreign government/treasury/research and relationship information. |

## 6. Governments, wonders and global events

Government transitions, every wonder effect and global events function across civilizations.

Dependencies: cities, diplomacy.

| ID | Kind | Status | Acceptance / remaining comparison |
| --- | --- | --- | --- |
| `government-transition` | rule | verified | Restore revolution entry, anarchy length, available government choice and immediate/turn effects. |
| `government-effects` | rule | verified | Audit all six government effect sets, transitions and interaction with support, economy, happiness and diplomacy. |
| `wonder-effects` | rule | verified | Audit all 21 wonder effects by owner/scope, expiry, capture/destruction and global interactions. |
| `wonder-competition` | rule | verified | Restore uniqueness, competing production, cancellation and completion/expiry notifications. |
| `pollution` | rule | verified | Compare industrial/population pollution, cleanup, meltdown and event random draws/order. |
| `global-warming` | rule | verified | Restore global pollution threshold, warming probability, map conversion and feedback. |
| `world-events` | rule | verified | Enumerate all remaining reachable global/city event branches and implement their actual conditions and effects. |
| `technology-effects` | rule | verified | Audit all advance effects beyond prerequisites, including bridges, railroad, governments and global obsolescence. |
| `screen-government` | screen | verified | Restore revolution confirmation and government selection with original timing and feedback. |
| `screen-rates` | screen | verified | Restore original tax/luxury/science controls, constraints, figures and keyboard behavior. |
| `screen-wonder` | screen | verified | Restore wonder construction/completion, native presentation and expiry notices. |
| `screen-global-events` | screen | verified | Restore pollution, meltdown, warming and other verified global-event presentations. |

## 7. Spaceships and every ending

A game can be won, lost or retired with original scoring and ending sequences.

Dependencies: orders, global.

| ID | Kind | Status | Acceptance / remaining comparison |
| --- | --- | --- | --- |
| `spaceship-assembly` | rule | verified | Enable native structural/components/modules production, placement, limits and statistics. |
| `spaceship-launch` | rule | verified | Restore launch eligibility, flight time, arrival probability and capital-loss effects. |
| `victory` | rule | verified | Restore conquest/space victory triggers and ordering relative to other civilization phases. |
| `defeat-retirement` | rule | verified | Restore elimination defeat, retirement/year-limit flow and continuation choices. |
| `score` | rule | verified | Restore scoring components, difficulty modifiers, ranking, history and persistent hall of fame. |
| `screen-spaceship` | screen | verified | Restore ship view, assembly controls, stats, launch/arrival presentation and all unavailable states. |
| `screen-ending` | screen | verified | Restore victory, defeat, retirement, ending artwork, animations and continuation. |
| `screen-score` | screen | verified | Restore score, historical ranking, hall of fame, replay and endgame statistics. |

## 8. Advisors, reports and Civilopedia

Every original menu/report provides correct game state and navigation.

Dependencies: cities, diplomacy, endgame.

| ID | Kind | Status | Acceptance / remaining comparison |
| --- | --- | --- | --- |
| `screen-game-menu` | screen | verified | Restore complete original Game menu, options, save/load, retirement and quit confirmations. |
| `screen-advisors` | screen | verified | Restore original domestic/city, military, intelligence, trade and science advisors with correct shortcut bindings. |
| `screen-world-menu` | screen | verified | Restore original world reports, demographics, graphs, wonders, top cities and spaceship navigation. |
| `screen-civilopedia` | screen | verified | Restore every original Civilopedia category, item page, prerequisites, stats, artwork and cross-navigation. |
| `screen-help` | screen | verified | Restore original help/context information and command explanations where present. |

## 9. Close graphics, input and audio comparisons

Finish outstanding original screen, palette, animation, input and audio comparisons across all packages.

Dependencies: reports.

| ID | Kind | Status | Acceptance / remaining comparison |
| --- | --- | --- | --- |
| `graphics-terrain` | asset | verified | Compare all base/overlay terrain combinations, specials, coasts, rivers, improvements and pollution. |
| `graphics-units-cities` | asset | verified | Compare all unit sprites, ownership colors, activity letters, veterans, city sizes, garrisons and walls. |
| `graphics-screens` | asset | verified | Bind and compare native artwork/palettes for every screen state and transition; eliminate development placeholders. |
| `graphics-fonts` | asset | verified | Compare font roles, glyph widths, clipping, line wrapping and all required original text resources. |
| `graphics-animation` | asset | verified | Compare blink, movement, combat, leader/wonder/ending animation and timing. |
| `audio-formats` | asset | verified | Identify and decode original music/effect formats and drivers required by the selected DOS reference. |
| `audio-playback` | asset | verified | Bind original music/effects to every trigger, transitions, volume/sound options and playback lifetime. |
| `input-parity` | rule | verified | Audit every original key, shortcut, mouse/double-click, cursor, modal focus, cancellation and repeat behavior. |
| `viewport-scaling` | rule | verified | Preserve original layout at native scale and verify expanded canvases, resize and selectable integer scaling. |
| `localization` | rule | verified | Externalize normal UI text and validate catalog fallback, layout and glyphs without altering the hardcoded dedication. |
| `screen-options` | screen | verified | Restore sound, animation and game options plus the requested scale setting; persist effective choices. |

## 10. Persistence and full-game release validation

Verify original import, all save boundaries and complete reference games before 1.0.0.

Dependencies: endgame, presentation.

| ID | Kind | Status | Acceptance / remaining comparison |
| --- | --- | --- | --- |
| `save-state` | compatibility | verified | Persist all civilizations and every pending choice/phase; verify deterministic continuation and migration/validation failures. |
| `original-saves` | compatibility | partial | Decode original SVE/MAP world/state formats and import complete supported original games. |
| `resource-coverage` | compatibility | verified | Verify every required PIC/PAL/CVL/font/text resource association; resolve inherited palettes and unsupported formats. |
| `native-semantic-map` | compatibility | verified | Classify all root/overlay regions and map every reachable gameplay/UI branch to a requirement or justified non-game code. |
| `full-games` | compatibility | partial | Compare complete games across difficulties, civilizations, government paths and all endings with recorded DOS evidence. |
| `screen-save-load` | screen | verified | Restore original save/load file selection, metadata, errors, cancellation and pending-dialog restoration. |

## Open comparisons

**original-saves**. All 81 original transfers consume 37,856 bytes. Ten saves match the original planning reset for 330 rival settlement targets and all 5,120 saved regional posture, attack, defense and city-count values. Two turns from 3980 BC match Samarkand, Athens, the entire city and field roster, treasuries, research balances, census, seven ranks and power history. The city reserves, scores and ratings in two Russian retirements also match. Two further DOS turns match the budgets, food, population and trade of all 17 Russian cities and the industrial research choice. All seven treasury balances and all 45 local trade amounts match in 1883. With classic routes the Aztec armor stops at (54, 16) as recorded. Both individual harvests match all 45 shield stocks. In the flight from 1884 the Aztec tank now attacks Tacubaya after its classic route is blocked. The Chinese settlers found Mecca at (71, 13) on the recorded turn 436. Old FirstDawn saves created before the separate DOS routing setting load with the installed policy. Rival movement, research and some city orders still diverge.

**full-games**. 1,234 replay entries and dates match. Ten checkpoints retire on the same turn. A fresh Prince game matches the owners and coordinates of all seven capitals, Roman treasury, surviving units and final score. The Russian run loses its last settlers and reaches the archaeology ending with the two original rival capitals. Two further Russian retirements match the complete score screens and Hall of Fame on Chieftain and Emperor. The recorded 1884 launch reaches Alpha Centauri in 1893 with zero energy. Resuming from the original 1892 checkpoint gives the same 733 points and 14% rating. With the default import seed the nine-turn continuation scores 751 at 15%. The Chinese found Mecca on turn 436 at (71, 13), matching the original replay. The Aztec armor attacks Tacubaya and loses. Three paired combat rolls match CIV.EXE at 60 attack and 180 defense. Controlled DOS checkpoints also confirm the Aztec space loss at 146 points and 2% and the Emperor dynasty ending at four points before a second peace turn. Capturing the last Babylonian capital in 1900 matches the two DOS outcomes: play continues with six Russian cities when the barbarian slot bit is clear, or ends at 1,198 points and 119% in 1901 with it set. Saving to disk before each of the 27 orders in these six imported scenarios preserves the complete state and all six final results. Complete campaigns covering conquest, calendar retirement and both space outcomes still need comparison.

## Declared commands

| Command | Status | Requirement |
| --- | --- | --- |
| HomeCity | verified | `orders-home-disband` |
| Disband | verified | `orders-home-disband` |
| Move | verified | `movement-cost` |
| GoTo | verified | `orders-goto` |
| AirStrike | verified | `air-units` |
| ReturnToBase | verified | `air-units` |
| FoundCity | verified | `city-founding` |
| Wait | verified | `orders-activity` |
| Skip | verified | `orders-activity` |
| EndTurn | verified | `turn-dispatch` |
| Retire | verified | `defeat-retirement` |
| YearLimitChoice | verified | `defeat-retirement` |
| Production | verified | `city-production` |
| RenameCity | verified | `screen-city-name` |
| Sentry | verified | `orders-activity` |
| Fortify | verified | `orders-activity` |
| Activate | verified | `orders-activity` |
| Road | verified | `settler-work` |
| Irrigate | verified | `settler-work` |
| Mine | verified | `settler-work` |
| WorkTile | verified | `city-labor` |
| AutoWorkers | verified | `city-labor` |
| CycleSpecialist | verified | `city-labor` |
| CleanPollution | verified | `settler-work` |
| Research | verified | `research-offers` |
| TradeRates | verified | `city-trade` |
| Government | verified | `government-transition` |
| BuyProduction | verified | `city-buy` |
| SellBuilding | verified | `city-sell` |
| Railroad | verified | `settler-work` |
| Fortress | verified | `settler-work` |
| Pillage | verified | `pillage` |
| Trade | verified | `caravan-trade` |
| HelpWonder | verified | `caravan-wonder` |
| Embark | verified | `sea-transport` |
| Unload | verified | `sea-transport` |
| Embassy | verified | `embassy` |
| Investigate | verified | `investigate` |
| Sabotage | verified | `sabotage` |
| StealTechnology | verified | `steal-tech` |
| Bribe | verified | `bribe` |
| Incite | verified | `incite` |
| Audience | verified | `contact` |
| Peace | verified | `treaties` |
| ShipPart | verified | `spaceship-assembly` |
| Launch | verified | `spaceship-launch` |
| AutoProduction | verified | `city-production` |

## Catalog coverage

Every current ID is listed in parity.json. These statuses concern behavior;
the native table reader separately checks the documented data fields.

| Catalog | Entries | Behavior status |
| --- | --- | --- |
| technologies | 68 | verified: 68 |
| units | 28 | verified: 28 |
| buildings | 45 | verified: 45 |
| civilizations | 14 | verified: 14 |
| terrains | 12 | verified: 12 |
| governments | 6 | verified: 6 |

All 52 distinct catalog effect keys are also inventoried.
An effect key is not proof that a handler consumes it.

| Effect with a confirmed missing consumer | Requirement |
| --- | --- |

## Native coverage gaps

| Module | Status | Inspected anchors |
| --- | --- | --- |
| root | verified | 0x558A..0x5B40 (exclusive); 0xC8BA..0xC987 (exclusive); 0xC2B9..0xC3DA (exclusive); 0xD045..0xD077 (exclusive); 0xCA63..0xCADD (exclusive); 0xE55E..0xEBB2 (exclusive); 0x131A4..0x13384 (exclusive); 0xCE0E..0xCFDD (exclusive); 0x125DF..0x12772 (exclusive); 0x1F0B3..0x1F5B2 (exclusive); 0x15FEC..0x16240 (exclusive); 0x167A5..0x16A10 (exclusive); 0x19268..0x1943E (exclusive); 0x1E932..0x1EA07 (exclusive); 0x9821..0x9901 (exclusive); 0xCA63..0xCADD (exclusive); 0xCEA2..0xCEC3 (exclusive); 0x13B3B..0x13B97 (exclusive); 0x310D..0x32C8 (exclusive); 0xD453..0xD494 (exclusive); 0x143D2..0x14459 (exclusive); 0x25BA..0x25D9 (exclusive); 0x26DF..0x275B (exclusive); 0x2A8A..0x2AE0 (exclusive); 0x2BC9..0x2C0C (exclusive); 0x1CAE2..0x1CAF5 (exclusive); 0x1CB81..0x1CB8F (exclusive); 0x25BA..0x25D9 (exclusive); 0x2A1A..0x2A8A (exclusive); 0x2A8A..0x2AAD (exclusive); 0x2B39..0x2C0C (exclusive); 0x2C12..0x2C7C (exclusive); 0x258C..0x2597 (exclusive); 0x1A8D1..0x1A8E3 (exclusive); 0xAACF..0xAB77 (exclusive); 0x1CAAE..0x1CAC6 (exclusive); 0x1D159..0x1D16B (exclusive); 0x24B9..0x2612 (exclusive); 0x40A0..0x4144 (exclusive); 0x415D..0x4252 (exclusive); 0x7C15..0x7C49 (exclusive); 0x92C7..0x92F9 (exclusive); 0xAD58..0xAE04 (exclusive); 0x1735F..0x17547 (exclusive); 0x1E58F..0x1E69E (exclusive); 0x1EA7C..0x1F0B3 (exclusive); 0x1F5B2..0x1F631 (exclusive); 0x4665..0x469A (exclusive); 0x7E23..0x7E76 (exclusive); 0x26DF..0x26E3 (exclusive); 0x17FB2..0x184D5 (exclusive); 0x7F38..0x8031 (exclusive); 0x13960..0x13B3B (exclusive); 0x1758A..0x178D2 (exclusive); 0x178DE..0x17B2A (exclusive); 0x6DF3..0x6FC3 (exclusive); 0x7C73..0x7CB7 (exclusive); 0x7D46..0x7E01 (exclusive); 0x17ADE..0x17B2A (exclusive); 0x17B55..0x17BD1 (exclusive); 0x18C88..0x18E3F (exclusive); 0x720D..0x72A7 (exclusive); 0x7CB7..0x7D46 (exclusive); 0xA836..0xA9E4 (exclusive); 0x16A54..0x16CEC (exclusive); 0x9CF5..0x9E91 (exclusive); 0x17E52..0x17F32 (exclusive); 0x18720..0x18835 (exclusive); 0x189A6..0x18BE3 (exclusive); 0x18FA9..0x191F1 (exclusive); 0x6CF8..0x6D0B (exclusive); 0x88A6..0x901E (exclusive); 0x1C878..0x1C8D6 (exclusive); 0x13889..0x1391B (exclusive); 0x13960..0x13B3B (exclusive); 0x1B96D..0x1B9E5 (exclusive); 0x1BB4E..0x1BB77 (exclusive); 0x12F24..0x131A4 (exclusive); 0x75AA..0x7692 (exclusive); 0x7695..0x7784 (exclusive); 0x13B3B..0x13BD7 (exclusive); 0x133AF..0x135F9 (exclusive); 0x14F74..0x14FF0 (exclusive); 0x29E4..0x2A1A (exclusive) |
| overlay-01 | verified | 0x0033..0x0037 (exclusive) |
| overlay-02 | verified | 0x021B..0x021F (exclusive) |
| overlay-03 | verified | 0x0000..0x00D7 (exclusive); 0x00D7..0x0513 (exclusive); 0x0513..0x065D (exclusive); 0x065D..0x09AC (exclusive); 0x09AC..0x0A8E (exclusive) |
| overlay-04 | verified | 0x03C5..0x03C9 (exclusive); 0x03AA..0x047A (exclusive) |
| overlay-05 | verified | 0x0000..0x012C (exclusive); 0x0A54..0x0C16 (exclusive); 0x012E..0x01C0 (exclusive); 0x0323..0x0397 (exclusive); 0x09E7..0x0A48 (exclusive); 0x0CB5..0x0D0C (exclusive); 0x0FCF..0x143E (exclusive); 0x0E67..0x0FCF (exclusive); 0x0CB5..0x0D0D (exclusive); 0x094F..0x09BE (exclusive); 0x0190..0x01C0 (exclusive); 0x0CCE..0x0D0D (exclusive); 0x18F9..0x192E (exclusive); 0x1963..0x197F (exclusive); 0x1C2D..0x1CEF (exclusive) |
| overlay-06 | verified | 0x0783..0x0787 (exclusive) |
| overlay-07 | verified | 0x0A33..0x0DCE (exclusive); 0x0DF0..0x0EC4 (exclusive); 0x0EC4..0x1142 (exclusive); 0x1142..0x13DF (exclusive) |
| overlay-08 | verified | 0x0066..0x03F1 (exclusive); 0x0774..0x07B5 (exclusive); 0x16F7..0x1790 (exclusive) |
| overlay-09 | verified | 0x0000..0x097C (exclusive); 0x097C..0x0C30 (exclusive); 0x0C30..0x0D5D (exclusive) |
| overlay-10 | verified | 0x0006..0x000A (exclusive) |
| overlay-11 | verified | 0x0052..0x0056 (exclusive); 0x0029..0x008C (exclusive); 0x0103..0x02FD (exclusive); 0x0389..0x03F8 (exclusive); 0x09E4..0x0ED2 (exclusive) |
| overlay-12 | verified | 0x0567..0x07F7 (exclusive); 0x0D61..0x1947 (exclusive) |
| overlay-13 | verified | 0x00F1..0x00F5 (exclusive) |
| overlay-14 | verified | 0x0000..0x0137 (exclusive) |
| overlay-15 | verified | 0x003F..0x0105 (exclusive); 0x0105..0x01A9 (exclusive); 0x0289..0x0316 (exclusive); 0x0316..0x0498 (exclusive); 0x0498..0x0879 (exclusive); 0x08BA..0x0979 (exclusive) |
| overlay-16 | verified | 0x0117..0x011B (exclusive) |
| overlay-17 | verified | 0x0013..0x0017 (exclusive) |
| overlay-18 | verified | 0x0249..0x0BFC (exclusive); 0x100D..0x11A1 (exclusive) |
| overlay-19 | verified | 0x0919..0x091D (exclusive) |
| overlay-20 | verified | 0x1215..0x1243 (exclusive); 0x12B0..0x12B6 (exclusive); 0x1358..0x1360 (exclusive); 0x0D20..0x0D37 (exclusive); 0x0DDB..0x0E45 (exclusive); 0x0ECA..0x0F89 (exclusive); 0x0FFC..0x11E6 (exclusive); 0x1236..0x1243 (exclusive); 0x0C98..0x0D20 (exclusive); 0x0D3F..0x0DDB (exclusive); 0x1243..0x13A4 (exclusive) |
| overlay-21 | verified | 0x02E0..0x02E4 (exclusive) |
| overlay-22 | verified | 0x0985..0x0989 (exclusive) |
| overlay-23 | verified | 0x0051..0x0055 (exclusive) |

The [native map](native_map.json) assigns the resident game functions and every overlay routine to requirements.
The licensed checker follows branches, validates switch tables and padding and resolves the unit visitor callbacks.
