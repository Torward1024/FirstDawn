# Changelog

## [1.0.0] - 2026-12-12

- Restore DOS military estimates, regional garrison strength and one-sided diplomatic contacts. The two peace agreements in 1886 now match the recorded Russian spaceflight.
- Check 300 council decisions, compare full replay records and verify the original calendar through a 650-turn game. The Russian flight from launch still differs at the Chinese government change and the Aztec capture.
- Add a resource-independent `--version` command and release archives for Windows x64, Linux x64 and macOS on Intel and Apple Silicon. Each archive includes SDL2, runtime licenses and a separate SHA-256 checksum.

- Preserve the barbarian roster bit in imported DOS campaigns and FirstDawn saves. Capturing the last rival capital now gives the original conquest or continuation result for both recorded versions of the Babylon position.
- Load FirstDawn saves made before the DOS route setting was introduced. Compare disk saves before all 27 orders in the two Russian flight checkpoints, the Aztec landing report, the Emperor calendar ending and both final assaults on Babylon.
- Check local city sites before a settler follows its existing field order. The Chinese now found Mecca at the recorded location in 1886 during the Russian flight.
- Clear a rival's classic land route when enemy zones of control block its next step. The unit can spend its remaining moves attacking a nearby defender. This restores the Aztec tank's attack on Tacubaya during the Russian spaceflight.
- Restore the last movement direction of rival units in DOS campaigns. Warships keep their orders when the destination is a port. DOS imports use classic rival routes by default.
- Restore Map Making as the prerequisite for overseas planning. Rivals collect taxes without building upkeep. A disordered rival city can buy unfinished improvements using up to one eighth of its treasury in shields at two gold each.
- Freeze the score before the first owner moves in the retirement year. Continuing in that year resumes the remaining owner turns once. Loading a DOS game that has already entered the Hall of Fame preserves that decision.

- Match every page of the city, attitude, trade and wonder reports in a 23-city comparison. Intelligence dossiers use the original colors, titles, troop census and contact review.
- Apply the eight productive specialist slots in the classic economy. The JSON setting `productive_specialist_slots` accepts zero to allow every specialist to contribute.

- Restore the rival settlement sites and continent plans in original DOS campaigns. Scouts report sites for a later assignment and a settler can follow the selected destination.
- Match the two original turns following the 3980 BC save, including the founding of Samarkand, its first harvest, the Greek garrison and the seven power ranks.
- Assign new city workers using food and production needs. A city report banks research until the next ordinary city checks for discovery. The 1883 and 1884 Russian budgets now match the recorded game.
- Restore rival worker assignments during civil disorder. Both recorded one-year harvests match the population and food stores of all 45 cities.
- Compare a playable nine-year flight to Alpha Centauri and the scored ending from the last checkpoint.
- Complete the control-flow and segment inventory of Civilization 475.01, including hardware services, callback targets and all 23 overlays.
- Keep the first discoverer of Future Technology when loading industrial campaigns. The original Chieftain research bonus can apply to subsequent discoveries.
- Add the original 30,000-gold end-of-economy limit for DOS imports. Setting `dos_turn_treasury` to `null` lifts it.
- Preserve each rival's last regional census until its own planning turn. City production uses the recorded posture when a campaign resumes.
- Match the original palette, line spacing and source credit on an advance received at court. Alphabet opens its reading and facts pages, then returns to negotiations.

## [0.81.1] - 2026-12-06

- Resume the DOS peace clock on the saved AD date. Opening the Russian campaign of 1882 and retiring awards the original 731 points and 14% rating.
- Restore the defenders stored in both city garrison slots and preserve the military advisor's signed field counts. A veteran called out of reserve joins the field tally.
- Match all six advisors, military losses and F9 in the 1170 AD Russian campaign, including its 366-point, 36% retirement.
- Match the crowded score report. The native spacing keeps twenty wonder thumbnails and the total visible when the bonus line has no room.
- Reflow stored food and production shields when the city window grows or shrinks. The Granary divider tracks the middle of the food box.
- Restore the DOS drive prompt, both save borders, file lists, write confirmations and disk errors. AD saves retain their leader and year in the list. Loading a DOS slot returns to the map even when a city has an old completed order.

## [0.81.0] - 2026-11-29

- Match new historical Earth games through voluntary retirement and defeat. Rival settlers found their turn-zero capitals on the historical squares. Command replays without setup overrides use the normal campaign turn order.
- Open original campaigns through Load Game or `--dos-slot`. Read the SVE/MAP pair, then save the continued campaign as local FirstDawn JSON.
- Show the original ruler titles and save confirmation. After an autosave is loaded, manual saving selects the fourth slot.
- Preserve native replay ordering, original advance counts, extinct tribes, city reserves, spacecraft, stored site scores and native region ranks. Replay further commands directly from a DOS slot.
- Restore original error notes and the text-only discovery article during a diplomatic exchange. Save the court greeting and selection.
- Verify mounted resource bindings, the DOS transfer dispatcher and the archived replay records. Compare the Roland driver at its timed MIDI output.

## [0.80.0] - 2026-11-29

- Restore VGA coastlines, river bends, map layers, owner colors, city walls, nine font sets and both original pointers.
- Restore DOS option marks, keyboard map inspection, map panning, saved scale and volume, and localizable campaign and Civilopedia text.
- Play the original PC speaker cues in game and import AdLib, Tandy and Roland sequences from a licensed installation.
- Restore the palace award, architectural previews, garden upgrades and graphical section selection. Match the native palace palette on the announcement and section picker.
- Preserve text above a diplomatic response highlight, use the DOS spacing of the final glyph, and advance from a signed treaty directly to further negotiations.
- Restore both court selectors, the technology payment notice, descending advance order and ten-interrupt greeting cadence. Save and resume during either side of the exchange.
- Restore title palette cycles, map and city animation clocks, conquest portraits and dissolves, ship stars and ending caption intervals. [Presentation comparisons](docs/PRESENTATION.md)

## [0.79.0] - 2026-11-29

- Restore the six advisor shortcuts, military losses, empire trade, attitude and city reports.
- Add the World map, current and destroyed wonders, the five leading cities and all thirteen demographics with their ranks.
- Restore the complete Civilopedia index, subject pages, return navigation and the two BC command help sheets.
- Add Find City, the original preferences, the manual save list and confirmation when quitting or retiring.

## [0.78.0] - 2026-11-28

- Build, fit, inspect and launch the human spacecraft, with connected equipment, flight statistics and capital-loss rules.
- Resolve human and rival landings in calendar order, including simultaneous arrivals, retirement and continued play.
- Show the DOS dock, colony, conquest, archaeology, historical ranking and final standings with the installed game artwork.
- Compare 148 original fittings, 121 arrival gates, the Roman dock header and statistics, and the complete 147-point VGA score frame.

## [0.77.0] - 2026-11-28

- Restore the forced-overthrow delay, government selection, cabinet portraits and separate DOS tax and luxury menus.
- Follow wonder ownership, expiry, ship movement bonuses, permanent project unlocks and competing city production through the campaign.
- Run pollution and meltdown during the city's economy phase and restore the event reports, artwork and adviser routes.
- Compare government phases, all 21 wonder lookups and illustrations, 1,144 rate decisions and 225 pollution calculations with the supported executable.

## [0.76.0] - 2026-11-28

- Restored diplomatic reception, animated courts, local leader speeches, IBM speaker motifs and anthems, intelligence reports and field mission dialogs.
- Corrected diplomatic visits, threats under an existing treaty, espionage vetoes, rebellion grievances, and caravan payouts and route replacement from stored city trade.
- Compared 195 mission and trade cases, 196 rendered court frames and 29 diplomatic sound streams against the supported DOS build. All 146 local Windows tests passed.

## [0.75.0] - 2026-11-28

- Completed the unit-order and combat package, including all 28 unit types, battle presentation and sound, nuclear fallout, occupation, capital division and elimination.
- Added DOS movement, combat drawing and IBM speaker comparisons. The Windows suite passed 146 tests.

## [0.74.0] - 2026-11-28

- Restored the city MAP, full-window VIEW panorama, worked-square and garrison displays, founding procession and construction reports.
- Restored national and shared city names, retained worker assignments, celebration growth, support losses, trade-route accounting, industrial power and regional Hoover effects.
- Added the original city keyboard selectors, automatic production, advisor recommendations and purchase and sale defaults. Cities can build and fit all three spacecraft products after Apollo.
- Compared four complete Moscow screens and three transaction dialogs with DOSBox. Added worker, population, industry, support and panorama fixtures and a two-city save and reload campaign. [City controls and comparison results](docs/CITY_SCREEN.md)

## [0.73.0] - 2026-11-28

- Added rival councils, regional war decisions, technology exchange, diplomatic concessions and third-party intervention.
- Connected caravan deliveries, envoy missions and missile targets to rival production and movement. Added city disasters, barbarian sacks and leader ransoms.
- Restored strategic bomber and missile target selection, rival spacecraft fitting, shield refunds and projected arrival years. Post-treaty demands and covert attack orders persist between turns.
- Compared nine year transitions and continuous versus saved seven-owner rounds. Palace awards update the map skyline and retain the selected section when saving during the style choice.
- Restored naval sight over water, remembered foreign city sizes and improvements, map menu positions and minimap tracking. Saves preserve the current report and its unread successors. [Campaign comparisons](docs/INDEPENDENT_TURNS.md)

## [0.72.0] - 2026-11-27

- Restored historical Earth, native new-game defaults, the creation narrative, competition, tribe and leader entry. The title menu accepts four manual save slots and six autosaves.
- Added the first science decision within the city turn, the Chieftain recommendation, advance help, the F6 science report, illustrated discoveries and per-recipient acquisition sources. Saving during the choice preserves the remaining city work.
- Added difficulty-dependent wonder attempts, rival government reviews, frontier and peace rules, historian visibility and palace award thresholds. [Opening campaign comparisons](docs/STARTUP_CAMPAIGN.md)

## [0.71.0] - 2026-11-27

- Stock-size maps use the DOS island ranking when placing civilizations and awarding opening bonuses. Ordered research offers match ten saved DOS positions, including free advances and Future Tech.
- Triremes check for loss on the order that exhausts their movement. Guard sightings follow the original control probes. Pollution warnings and terrain changes follow the DOS turn order.
- Diplomats can inspect a foreign city's own exploration and garrison. Embassies use the original leader traits and intelligence limits. Sabotage reproduces the DOS industrial building mask, and caravans can help a wonder in their home city.
- Sixteen roadmap rules now have comparisons spanning new-game setup through retirement. The city tests follow purchased production through completion, insolvency and the next city's accounts. [Comparison index](docs/CLASSIC_RULES.md)

## [0.70.0] - 2026-11-27

- The turn can now produce land uprisings and pirate fleets. City wealth, difficulty, global discoveries and geography determine which forces appear.
- Pirates sail toward a city with their fighters and leader aboard. Explored landings and uprisings open a report and center the map. Saving at sea preserves the destination and cargo.
- Two playable scenarios cover the uprising near Rome and the crossing to Ostia. The fixture records 20 DOS formation cases and seven first orders. [Barbarian raids](docs/BARBARIAN_RAIDS.md)

## [0.69.0] - 2026-11-27

- An advanced tribe offers a city name and accepts Escape. GoTo waits for the decision, which can also be saved and resumed. The explorer survives either choice.
- City founding and destruction affect nearby village fertility. Mercenaries start with zero movement and receive a home only when the nearest city belongs to them. Scrolls announce the find before granting an eligible advance.
- Five Roman patrols can encounter every outcome in one playable turn. The suite compares 53 encounters with the DOS executable, including a coastal village from the Tenochtitlan save, and checks placement across seven original-size maps. [Tribal villages](docs/TRIBAL_VILLAGES.md)

## [0.68.0] - 2026-11-26

- Diplomats can establish embassies, investigate, steal technology, sabotage, bribe and incite revolts. Caravans can deliver trade and research, maintain city routes and contribute shields to wonders.
- Land units observe zones of control. Home-city and disband orders, hut encounters and barbarian land combat now work on the map.
- Nuclear strikes and global warming affect units, cities and terrain. Campaign saves preserve the results.
- Civilopedia reads articles and illustrations from the installed DOS game. Game Options saves player preferences and offers rotating autosaves. The DOS reference check identifies the supported release and compares a Tenochtitlan save with its DOSBox capture. [Controls and comparisons](docs/CAMPAIGN_MISSIONS.md)

## [0.67.0] - 2026-11-26

- A nearby foreign unit wakes sentries, including at peace. An extended lookout can wake two squares away. Embarked land units at sea keep their sentry orders.
- Mixed stacks keep their circular order across moves and saves. The lowest occupied roster slot controls detection. The map and tile inspection show the same representative from a visible stack.
- Sail alongside a Babylonian convoy and bring the alerted Roman transport into Ostia. [Controls and DOS comparisons](docs/COASTAL_SIGHT.md#the-watch-off-ostia)

## [0.66.0] - 2026-11-25

- All ten DOS terrain resource sprites now appear on the world map and city radius. The grassland shield mark uses its own coordinate pattern.
- Worked tiles use the original food, shield and trade rows, including improvements, government, celebration, Colossus and pollution adjustments. Clearing terrain changes the resource at the same site.
- In Ostia, assign a citizen to Fish or Gold and see the difference in the city accounts. [Playable scenario and DOS comparisons](docs/TERRAIN_RESOURCES.md)

## [0.65.0] - 2026-11-25

- Ships keep sightings per civilization. Lookout range, submerged targets, port cover and embarked units affect which ships appear on the map and which contacts rivals can pursue.
- Fleets respond to the last reported square across turns and saves. Earlier saves reconstruct local sightings. A land unit can request an audience from a ship in port.
- Command a settler transport off Thebes and either escape the lookout or encounter the submarine. [Scenario and DOS comparisons](docs/COASTAL_SIGHT.md)

## [0.64.0] - 2026-11-21

- Rival ships sample islands for exploration and expeditions. A cruiser can persist on its chosen course, fight an encountered transport and resume the patrol after a save.
- The **U** key and **Orders → Unload** select a passenger for landing. The passenger spends its own movement to go ashore.
- Two playable scenarios cover a three-civilization encounter near Antium and a rival expedition choosing between two islands. [Frontier patrol](docs/NAVAL_PATROL.md)

## [0.63.0] - 2026-11-18

- Fighters and bombers fly player and rival combat missions from cities and carriers. Fighters can intercept a bomber and return in one turn. A bomber spends its remaining movement on the attack and can return the next turn.
- The Orders menu supports a targeted strike and a return to base. The flight planner reserves fuel and checks the current position of each friendly deck. Fuel loss, landings and combat appear in the world replay.
- Five playable encounters cover a carrier strike, interception by either side and diversion to Antium after a carrier sinks or an airfield falls. A saved flight resumes with its remaining fuel and orders. [Air campaign](docs/AIR_CAMPAIGN.md)

## [0.62.0] - 2026-11-18

- Rival warships respond to transports at sea, intercept hostile ships in sight
  and bombard coastal defenders. Ground troops can take the port after the guns
  fall silent. Queued escort requests and assigned stations survive saving.
- Carriers take aircraft with them at sea and collect sentried aircraft in port.
  Movement replay includes the aircraft. An exhausted human trireme checks for
  loss offshore. Rivals can cross open water without this roll.
- Added playable battles at Ur and Ostia. Use `--scenario-start FILE` to take
  control before the first scripted move. [Naval campaign](docs/NAVAL_CAMPAIGN.md)

## [0.61.0] - 2026-11-18

- Rival transports choose a port, request passengers by role and sail to a
  reachable coast. A settler can found a city there and its escort can defend it.
- Ships carry their passengers in movement replay. Each passenger disembarks
  in its own roster slot. Saved games retain port signals, active voyages and
  landings interrupted by diplomacy.
- Added JSON settings for port selection, crew assembly and landing sites.
  The twelve-turn Ur expedition runs with synthetic terrain and units.
  [Transport rules and comparisons](docs/RIVAL_TRANSPORT.md)

## [0.60.0] - 2026-11-15

- Rival settlers request protection for the tile where they are working or
  preparing to move. A nearby unit of the same civilization suppresses the request.
- A lone land attacker in a city waits for relief. Available field defenders
  can take either kind of order on the following planning pass. Queued requests
  and destinations survive saving and loading.
- Expose the settler's distance threshold and both request priorities in JSON.

## [0.59.0] - 2026-11-15

- Rival settlers irrigate, mine, build and connect roads, upgrade railroads and
  clean pollution during their own unit turns. Local orders account for water,
  technology, city size, special deposits, nearby workers and existing roads.
- Preserve work progress when saving during a project or a diplomatic meeting.
- Correct grassland and river shield placement and apply special shield yields
  on plains, hills and swamps. City production and rival rail planning share
  the same tile yields.

## [0.58.0] - 2026-11-15

- Give the player control in the civilization's physical slot, including on the
  first turn. Later rivals act in the outgoing year and earlier rivals act in
  the incoming year before the player's cities settle and units receive orders.
- Resume a saved meeting on either side of the year change. Campaigns saved
  during an older movement queue finish that queue once.
- Select ready units by their original roster slots, including a unit that has
  just finished production. Compare Space, end-turn confirmation and saved
  movement with six DOS input traces.

## [0.57.0] - 2026-11-15

- Restore land-sector links, intermediate waypoints and the shared local
  movement field for rival city missions with `improved_rival_routes` disabled.
  Save the field across turns and diplomatic encounters.
- Compare 24 DOS chariot steps against the game, then flood its next tile
  and compare the detour. The default weighted route captures the city in
  11 turns. The DOS-compatible route takes 12.
- Add a playable assault scenario with bounded terrain rectangles and a
  final city ownership check.

## [0.56.0] - 2026-11-15

- Dispatch rival settlers and land military units by their owner's unit slots.
  Refresh movement before the first sighting, including for sentries and fortified guards.
- Reuse the lowest free slot when creating a unit. Saves and scenarios accept
  exact 64-bit slots. Existing campaigns acquire slots in entity ID order.
- Resume mixed rosters and earlier settler or military queues at a saved
  emissary. Compare seven DOS dispatch traces and four slot allocations.

## [0.55.0] - 2026-11-15

- Process cities, production, rates and mission assignments for each civilization
  before its settlers and armies move. A captured city uses its current owner
  when the next civilization takes its turn.
- Save the active rival at diplomatic meetings. Games saved during a meeting
  in earlier versions finish their outstanding movement queue exactly once.
- Compare the original owner and city loops on four synthetic rosters. Test
  two consecutive meetings, out-of-order city records, capture before production
  and playing the human in the middle of the turn order.

## [0.54.0] - 2026-11-15

- Assign rival defenders to vacant cities and carry requests from understaffed
  garrisons into the next military phase. Eligible field sentries can wake for
  city orders. Defenders keep their destinations across diplomatic meetings.
- Use the palace building flag when calculating how many troops a city should
  retain. Older saves and the previous JSON field name remain readable.
- Include the existing PowerGraph settings in the rules schema so the complete
  stock configuration validates.
- Compare guard requests, empty-city priorities and defensive assignments on
  66 positions from the DOS executable.

## [0.53.0] - 2026-11-15

- Give units a saved GoTo order from the Orders menu or with G. Use the map,
  keyboard and minimap to select a destination. Movement replays one tile at a time.
- Route rival land assaults around distant obstacles using the weighted path
  search in SCRP. The previous local and fallback policy remains selectable in JSON.
- Compare both DOS direction dispatches on a mountain and road position.
  Check the route through movement, contact, save, reload and city capture.

## [0.52.0] - 2026-11-15

- Save civilization strength by physical slot and display the DOS PowerGraph,
  including completed intervals, civilization colours and historical dates.
- Open the score from World to see citizens, individual wonders, bonuses,
  deductions and the total. The score uses the same calculation as retirement.
- Connect the graph, replay choices, score and standings at the appropriate
  endings. Compare 12 sample writes, 11 graphs, 22 VGA line rasters and five score
  layouts with DOS. A 120-turn graph matches the native VGA reference frame.

## [0.51.0] - 2026-11-14

- Record dated campaign events, territorial changes and the 50-turn census.
  Save/load preserves the journal. Older campaigns start at their known position.
- Add quick and complete map playback to the Game menu and the conquest and
  final-year sequences. Export the world map, chronology and standings to `replay.txt`.
- Compare the replay calendar and territorial rendering against 124 numeric
  results from DOS. Exercise both speeds, export and ending controls through SDL.

## [0.50.0] - 2026-11-14

- Show historical comparisons and the six-place Hall of Fame on the first
  scored ending. Open earlier results from the main menu.
- Read existing DOS standings and keep new campaigns in the save directory.
  Reloads, continued play and concurrent games preserve recorded results.
- Restore the original tie order, sixth-place fallback, visible rows and
  postgame clear action. Add 71 numeric comparisons with the DOS game.

## [0.49.0] - 2026-11-14

- Show the ordinary civilization score, its components and the difficulty rating
  on retirement and at the calendar deadline. Display the rating for conquest.
- Preserve the original final-year result through extended play and save/load.
- Track peaceful AD turns and world combat, and count wonders, citizens, future
  advances, pollution and a recorded spaceship landing under configurable rules.
- Add a playable score scenario and 90 numeric comparisons with the DOS game.

## [0.48.0] - 2026-11-13

- Enable Game → Retire during play. Voluntary retirement closes the current turn.
- Show a retirement warning 20 years before the difficulty-specific final year.
  Players can finish the campaign or continue playing past the deadline.
- Save and restore the decision and extended play. A later conquest can still
  end a continued game, with further scoring closed.
- Add a playable 2099 scenario and compare the deadline and retirement paths
  against 62 executions of the DOS routines.

## [0.47.0] - 2026-11-13

- End the campaign when the last active rival permanently falls. Resolve the
  captured advance before closing the round and displaying the DOS conquest total.
- Allow saving and loading at the captured-advance prompt and on the ending screen.
  Recognize completed pre-0.47 campaigns using their original elimination history.
- Add a playable final assault, SDL input replays and numeric comparisons against
  eight DOS active-slot cases and 27 closing-round and score cases.

## [0.46.0] - 2026-11-13

- Apply capital civil war during human and rival occupation. A successor inherits
  cities, units, government and research, and receives its share of the treasury
  before the captor collects spoils. If the split fails, a surviving city starts a palace.
- Preserve successive civilizations in the same player slot across saves. Each
  new government starts with fresh economic rates, contacts and military orders.
- Present the split to the player and replay rival city and unit transfers together.
  Add a playable capture scenario and numeric comparisons against the DOS routines.

## [0.45.0] - 2026-11-13

- Save physical-slot power ranks at the end of each completed turn. Older saves
  acquire ranks on the next turn. On Prince and above from year zero, rival
  cities receive the original food and shield cost reduction when the human leads.
- Add a read-only capital civil war preview that selects the rebel slot, cities
  and palace sites. Applying the split, initializing the successor and moving
  units during capture remain open.
- Add numeric reference cases for 40 standings, 96 capture gates, 40 city
  partitions with palace choices and 90 difficulty/year/rank cost factors.

## [0.44.0] - 2026-11-13

- Connect starvation and settler-abandonment callers to rival last-city cleanup,
  borrowing and replacement. Save unattributed losses with a null captor; they
  grant no human conquest gold or technology.
- Restore the human cities/settlers defeat gate. Sleeping and carried founders
  preserve survival; military units alone do not. Commit a frozen saved result
  after a pending rival/contact phase finishes and reject further game orders.
- Present a localized defeat summary after replay, with configured new/load/exit
  keys and mouse actions. Preserve save/load and new-game cancellation; discard
  obsolete turn hints and block repeated confirmations/movement after defeat.
- Add90 native census/defeat cases,18 starvation callbacks and5 SDL paths. Update
  roadmap/parity scope: defeat and ending-screen contracts are partial; original
  ending artwork, score, other outcomes, civil war and phase exceptions remain open.


## [0.43.0] - 2026-11-12

- Restore ordinary military rival replacement: native candidate search and RNG,
  AD continent occupancy, paired civilization use, new settlers and explicit
  no-site/reused-variant outcomes. Search also runs before late refusal.
- Persist pre-polar site caches and replacement identities; retain borrowed
  starting knowledge with the successful research-count reset. Resume captured
  technology choices and rival contacts without repeating initialization.
- Include newly created units at the correct replay boundary and count battle
  losses independently of replacement additions. Add 41 native search/gate
  fixtures, model regressions and three SDL replay/save/load paths.
- Update the roadmap to prioritize human/non-military loss and civil war, then
  finishable campaigns/scoring. Shared SCRP is unchanged. Remaining initializer
  exceptions, barbarian cleanup and original endings are still open; see
  [military rival replacement](docs/RIVAL_REPLACEMENT.md).

## [0.42.0] - 2026-11-06

- Audit all 121 parity contracts and update the complete roadmap, source ledger and
  generated report. Recognize existing production-event attention and partial
  native indexing without declaring any whole contract verified.

- Persist the first post-turn-zero recipient of each advance across research,
  capture, shared discovery, elimination and save/load. Older unknown provenance
  remains unknown rather than inventing a discoverer.
- Restore native knowledge borrowing and its RNG draws for late permanent rival
  loss, retain borrowed knowledge in the eliminated slot and reset its research
  count base. JSON controls the grant policy and wide initial counter.
- Add 64 native grant-metadata cases, 64 borrowing loops and model/compatibility
  regressions. Early replacement, candidate-search RNG and the remaining native
  initializer are still open. See [replacement knowledge](docs/REPLACEMENT_KNOWLEDGE.md).

- Build shared game/codec/runtime/UI libraries once for all CMake executables.
  Windows CI now uses Ninja and the full CTest suite, with separate configure,
  build, test, PowerShell release and game-smoke steps. The standalone PowerShell
  test command now delegates to the same incremental graph, preserves offline
  and development-engine options, and limits parallel compilation to two jobs
  by default (`-Jobs` overrides it).
- Discard queued end-turn confirmations at manual as well as automatic turn
  boundaries, so a fast or disabled replay cannot accidentally advance twice.
  Occupation UI tests now synchronize initialization/load through events and
  verify committed save content instead of relying on timestamps.

## [0.41.0] - 2026-11-06

- Permanently remove an active rival after military loss of its final city when
  the native difficulty/turn replacement window is closed. Clear remaining units,
  diplomacy, exploration and economic/research state, retaining historical identity.
- Save elimination history and defer cleanup until a human's captured advance
  is chosen. Preserve military/contact continuation and show a localized status
  summary after replay.
- Add 120 native gate and 16 cleanup cases, model/save regressions, three SDL paths
  and a late-clock CLI fixture. Earlier replacement, human defeat, initializer RNG
  and original ending/popup presentation remain open. See
  [late rival elimination](docs/RIVAL_ELIMINATION.md).
- Synchronize peace UI input with event processing instead of timed keystrokes
  and save timestamps, fixing a Windows CI race between modal confirmation and
  loading. Keep actual/expected snapshots on a state mismatch.

## [0.40.0] - 2026-11-06

- Dispatch ordinary rival land attackers to city tasks using native city
  priorities, schedule/visibility gates, task insertion and quota scoring.
- Connect local land searches and fallback route scores to movement, favorable
  battles and owner-aware occupation. Persist destinations across meeting pauses.
- Persist stable city planning slots through capture, reuse freed slots on
  founding, and migrate older rules/saves without restoring native global limits.
- Correct local distance and stack-count interpretation before gameplay use;
  retain migration from the earlier `defense_weight` configuration name.
- Compare 384 native mission/fallback cases and 104 local searches, with campaign,
  save, wrap/obstacle regressions and three additional SDL route replays.
  Coarse/cached navigation and full mission/owner dispatch remain open. See
  [rival missions](docs/RIVAL_MISSIONS.md).

## [0.39.0] - 2026-11-05

- Make ordinary occupation use the captor and former owner's city, treasury and
  knowledge state. Clear a lost human capital and retain home-unit/cargo cleanup,
  building masks, food preservation, population loss and razing.
- Add deterministic rival conquest advances with native valuation and descending
  ID ties, then select production for the new owner. Keep the human chooser.
- Enable adjacent empty-city priority through JSON; honor recorded peace and
  keep battle and subsequent entry as distinct actions.
- Replay occupation movement, city ownership and collateral losses; report human
  city loss and acquired knowledge, with saved continuation and queued input.
- Add 96 native advance-selection and 20 priority cases, owner/counter/save
  regressions, three SDL paths and a CLI replay. Distant targets/routing, capital
  lifecycle effects, elimination and full original presentation remain open.

## [0.38.0] - 2026-11-04

- Detect ordinary adjacent land contacts after human movement and during rival
  settler/military processing, including multiple emissaries in succession.
- Suspend and save the current rival phase, unit queue/cursor, movement allowance,
  visited cells, threat/posture inputs and accumulated turn events. Resume after
  diplomacy without processing city finances or random decisions again.
- Replay committed opponent actions before showing a meeting; continue replay
  after its answer. Defer research/production attention until the turn completes
  and discard duplicate answers across successive dialogs.
- Add 36 owned-code domain/terrain cases, saved mid-movement comparison against an
  uninterrupted turn, malformed-state/ownership checks, four SDL continuations
  and a command-line two-owner meeting replay. The original owner/city dispatcher,
  observer masks, all domain exceptions and AI-to-AI diplomacy remain open.

## [0.37.0] - 2026-11-04

- Add ordinary bilateral peace proposals and regional military-pressure assessment,
  including nuclear forces, first-contact pricing, mercy and council conditions.
- Support tribute transfer followed by a separate peace decision, human Senate
  intervention, signed confirmations and the native extra contact deferral.
- Save pending quotes, payment/signature stages and contact delays; validate
  malformed states and balance overflow atomically without repeating decisions.
- Bind static original leader portraits and government/era backgrounds through
  JSON, retaining independent portrait/background palettes.
- Add 192 owned-code assessment cases, six SDL input replays, a synthetic palette
  regression and a command-line signing/attack-denial scenario. Rival sight-contact
  scheduling, hidden reserve/ranking inputs, late political branches, technology
  exchanges, animation and complete native diplomacy remain open.

## [0.36.0] - 2026-11-04

- Restore voluntary human revolutions, four-turn government eligibility, Pyramids
  bypass, prerequisite-filtered adoption and saved waiting/mandatory choice.
- Add GAME-menu access by mouse/F10 with existing tax/luxury/save/quit actions;
  leave Find City, Options and Retire unavailable until their own delivery blocks.
- Keep confirmation canceled by default, block world orders during mandatory
  selection and preserve save/load and duplicate-confirmation protection.
- Add 64 owned-code government-phase cases and seven independent SDL replays.
  Rival government decisions, coups, full phase timing and original revolution
  presentation remain open; full government parity is not claimed.
- Refresh the complete transfer roadmap and correct grassland shield coverage.

## [0.35.0] - 2026-11-04

- Interrupt eligible human land encounters before combat for an emissary's Yes/No
  reception; allow explicit reception by double-clicking a visible foreign land unit.
- Persist contact decisions, the native 16-turn interval and both reception stages.
  Keep modal input separate from world commands, including save/load and return.
- Compare 36 contact eligibility cases with the owned executable and add independent
  model/save checks and six SDL input replays. Rules and text remain in JSON.
- Keep full diplomacy explicitly partial: the received-audience page is a development
  summary; native leader scenes, rival-turn contacts and peace/war offers remain open.

## [0.34.0] - 2026-11-01

- Add favorable adjacent rival land attacks with native strength estimates and
  stack-cost, city, posture and supporting-force scores; retain garrison priority.
- Replay visible rival movement, founding and battles in order, with saved-game
  commands deferred until playback ends and duplicate end-turn input ignored.
  Preserve hidden-event visibility and reuse existing sprites/interpolation.
- Save optional peace pairs, reject attacks/occupation across recorded peace,
  and migrate compatible rules without changing schema version 3.
- Add 192 native estimate cases, 160 tactical scores, battle/raze/overflow/save
  regressions, three SDL input replays and a 100-turn generated campaign.
- Align JSON schemas with shipped expansion/land policies, happiness conditions
  and animation settings. Distant targets, rival occupation, full contact/war
  flows and original combat effects/sound/phase timing remain open.

## [0.33.0] - 2026-11-01

- Retain native-style rival city garrisons and fortify selected defenders; surplus
  guards and offensive land troops use local roaming scores and owner exploration.
- Restore observed/unobserved role-specific terrain scores, heading inertia,
  friendly-stack inputs and deterministic random draws through JSON policy.
  Save land headings and migrate compatible rules while preserving atomic restore.
- Compare 158 native garrison decisions and 256 movement scores. Cover multi-owner
  patrols, saved continuation, human fog, hostile adjacency, free rails and a
  100-turn generated campaign. Target assignment, attacks, per-unit visibility,
  complete phase order and movement/combat presentation remain open.

## [0.32.0] - 2026-11-01

- Continue rival settlement after the first city, including produced founders.
  Reuse native local founding/influence and restore peaceful land-founder roaming
  scores, heading inertia and exploration inputs through JSON policy.
- Save rival exploration and founder headings independently of the human map;
  migrate compatible older data. Bound free-rail cycles by visited positions and
  preserve city limits, public order ownership and atomic turn/restore behavior.
- Add 136 native numeric score cases, 100-turn production/expansion and generated
  world regressions, saved continuation, fog-independence and malformed-state checks.
  Full AI strategy, engineering priorities, ZOC and owner scheduling remain partial.

- Audit implementation coverage at 0.31.1 and separate delivered/tested slices
  from full original-game requirements. Prioritize continued rival expansion,
  land operations and first contact; keep bounded screen work in the active queue.
- Move historical milestone notes out of the active roadmap and clarify package
  ranks as dependency structure. All original scope and parity gates remain required.

## [0.31.1] - 2026-11-01

- Apply Temple and Cathedral content effects using their owner's knowledge.
  A Cathedral without Religion gives no content or Chapel bonus and omits its
  HAPPY cause icon. Temple effects preserve the native Ceremonial Burial,
  Mysticism and Oracle branches, including incomplete prerequisite knowledge.
- Add optional JSON building flag `content_requires_knowledge`, enabled for
  Temple and Cathedral. Preserve older native saves and ungated custom rules.
- Compare 192 building/knowledge/wonder combinations and cause-icon masks with
  the owned executable; add owner-change, later-discovery and mod/save checks.
  City UI coverage now includes 51 input replays across three window sizes.

## [0.31.0] - 2026-11-01

- Replace the city HAPPY summary with citizen rows, separators and cause icons:
  base, luxury, buildings, military and wonders. Conditional stages use the
  same intermediate calculations as the city's final moods and disorder.
- Restore native pair cancellation when happy/unhappy counts exceed available
  non-specialists, using bounded arithmetic for unrestricted populations. Add
  the original rival content baseline as JSON policy `rival_initial_content`.
  Preserve compatible older saves when this policy is absent.
- Check normalization against 80 numeric cases from the owned executable;
  exercise stages, specialists, wonders, saves and 48 city UI replays. Full
  happiness-rule parity and the remaining city pages are still in progress.

## [0.30.0] - 2026-11-01

- Add city Rename/R with the original dialog bounds, palette and title. Typing
  replaces the selected name, UTF-8 Backspace removes a character, Enter commits
  and Escape cancels. Keep names in saves without advancing turns or changing
  city resources; retain the configurable JSON byte limit.
- Reject invalid/empty names and foreign-city edits; support `rename_city` in
  scenarios. Add model/save checks and 15 SDL replays across three window sizes.
  Full native cursor editing and founding-dialog parity remain open.

## [0.29.2] - 2026-11-01

- Adapt city panel bounds to the current window, keeping fonts, icons and tiles
  at the configured game scale. Resizing or maximizing expands panels and list
  capacity; the 320x200 layout retains its original coordinates.
- Center the worked-tile preview in its panel, anchor controls to their panels,
  and share layout coordinates between rendering, clicks and wheel handling.
  Cover wide/tall windows, resized SDL input and 27 city interaction replays.

## [0.29.1] - 2026-10-28

- Keep completed improvements and wonders selected instead of silently switching
  to Militia. Present cities awaiting a new order with the original blue/yellow
  CHANGE flash; several cities are shown in sequence after research choices.
- Preserve pending orders and accumulated shields across turns and saves. Cancel
  leaves the order untouched; selecting another available project ends the flash.
  Ordinary unit queues continue repeating. Rival selection is unchanged.
- Add completion/save/wonder-competition regression checks and four SDL replays.
  Completion animations and the full original city phase order remain pending.

## [0.29.0] - 2026-10-28

- Restore the native 320x200 city canvas, centered in larger windows, using JSON
  bindings for the original blue pattern, palette, building thumbnails and yields.
- Show population moods, city terrain/improvements/yields, staggered owned
  buildings, unit home labels, pollution and food/production storage. Granary's
  divider is drawn beneath food; icon spacing follows population and project cost.
- Preserve production, purchases, sales, worker/specialist changes and unit
  activation with canvas-relative input. Add `--city` and 18 SDL input replays.
- Compare static screen regions with a native DOSBox capture. Full city-screen
  parity remains open, including HAPPY/MAP details, VIEW, renaming, advisor
  popups and a complete comparison using identical game states. See CITY_SCREEN.md.

## [0.28.0] - 2026-10-28

- Restore the production chooser's original gray texture, cyan selection and
  estimated turns with unit attack/defense/movement. Keep wide estimates without
  the DOS display caps; future changes in city output can change completion time.
- Add localized catalog information for units, buildings and wonders through
  H/F1 or Help Available, including costs, prerequisites and unit attributes.
  Closing information preserves the draft selection; Enter or a row click commits.
- Show original civilization-colored unit previews in the city and information
  panel. Configure the dialog texture region in JSON using existing resource atlases.
- Check catalog facts, estimate boundaries and nine SDL input replays, including
  paging at 320x200 and blocking underlying city actions while information is open.
- The complete original city layout, building thumbnails, View panorama and
  Civilopedia pages remain pending. SCRP is unchanged.

## [0.27.0] - 2026-10-28

- Add manual building sales with native refund and per-city turn restrictions,
  immediate effects, saved sale history and checked wide treasury values.
- Add a paged city building list and keyboard/mouse sale confirmation with Cancel
  selected initially. Show effective building upkeep, including palace exemption.
- Add a paged production chooser with available products and shield costs. Browsing
  keeps the current order unchanged until Choose/Enter; Cancel preserves stock.
- Configure sale refunds, categories and per-turn restrictions in JSON; migrate
  matching older saves without changing existing balances or production.
- Verify 672 synthetic native sale cases, game/save boundaries and seven actual
  SDL input replays, including paging on a 320x200 logical canvas.
- Verify five production input replays covering cancellation, keyboard/mouse
  selection, opening from the city and paging with a larger technology catalog.

## [0.26.0] - 2026-10-25

- Correct the previous budget policy's shifted civilization personality mapping;
  preserve existing balances/rates when migrating the identified old rule table.
- Add independent rival science, per-city discovery attempts, native difficulty/era
  costs, weighted selection and Chieftain suppression, controlled through JSON.
- Save rival progress and optional repeatable advance counts; migrate matching
  older saves without resetting knowledge, treasury or human research.
- Apply discoveries to the correct owner's production access and obsolete
  barracks; propagate shared discoveries through the Great Library.
- Match 1200 owned-code science cases and 700 weighted selection cases. Cover
  save continuation, caps/overflow, multiple discoveries, anarchy, SETI and the
  AD transition with independent game fixtures. Full Civ1 parity remains pending.

## [0.25.0] - 2026-10-25

- Restore starting treasuries: 50 gold on Chieftain, zero otherwise, and independent
  rival balances. Human starting rates are 50% tax / 50% science; rival starting
  rates use civilization science biases from the owned executable.
- Adjust rival luxury/tax/science rates after city finances: unrest increases
  luxuries, periodic calm can reduce them, rich treasuries increase science, and
  Robotics stops rival science allocation. The human's selected rates stay intact.
- Expose optional starting/budget policies, personality biases, thresholds and
  stop technology in JSON. Preserve saved balances/rates during migration, validate
  starting money caps before replacing a session, and avoid DOS counter wrapping.
- Compare 70 native startup cases and 1,514 isolated budget decisions; test native
  starts, income-before-rate timing, independent owners, saved continuation, wide
  balances, limits and disabled/modded policies. Rival research progress/selection,
  exact owner-phase interleaving and original city screens remain pending.

## [0.24.0] - 2026-10-25

- Add city production purchases, price/treasury confirmation, keyboard and mouse
  controls, and localized unavailable-action feedback. Payment fills shields;
  normal production creates the result on a subsequent city phase.
- Verify prices, empty-stock premiums, funds/disorder restrictions and payment
  against 657 synthetic cases executed in the owned executable. Funded orders
  now complete during disorder, which still prevents new shield accumulation.
- Add optional JSON purchase coefficients, checked wide arithmetic, save migration
  and `buy_production` scenarios. No DOS money or remaining-shield cap is imposed.
- Test save/reload, rejected payments, owner isolation, deferred completion at
  population/unit caps and exact balances above 2^53. Add `--purchase` preview.
- Original confirmation graphics, complete special-product effects, manual building
  sales, initial treasury policy and automatic rival budgets/research remain open.

## [0.23.0] - 2026-10-25

- Credit taxes and charge building upkeep to each city's owner. Resolve insolvency
  in catalog order, preserve independent treasuries and skip income/upkeep during
  anarchy. Tax income now sees newly completed buildings; repair workers before
  recalculating income after settler production reduces population.
- Verify luxury/tax/science rounding against 462 owned-code inputs and income/upkeep
  against 648 cases. Rates remain independent, saved and constrained to 100%.
- Expand F2 with a draft budget, treasury, city yields, upkeep and balance, plus a
  mouse Apply button. Add `--budget` and an independent budget scenario/render.
- Add optional JSON `rival_finances.enabled` and matching-save migration. Apply
  configured money caps to every owner with atomic rollback. Default money, city
  and unit caps remain disabled; test wide treasuries and 257-city/1,100-unit saves.
- Rush purchases, automatic rival rate/research decisions and original budget-screen
  presentation remain pending; the new screen is a development interface.

## [0.22.0] - 2026-10-25

- Restore rival fighter/bomber scoring, including continent defense, global queues,
  air weights and the human bomber threshold. Rivals can select and complete aircraft.
- Compare diplomat/caravan alternatives with military and building choices using
  native score branches and diplomat RNG order. A civilian winner keeps the current
  queue while native civilian completion/missions remain pending; nuclear and
  spacecraft candidate sets are still deferred.
- Expose extended selection weights, unit bindings and knowledge groups in JSON.
  Matching older saves adopt the optional block; disabled rules retain earlier behavior.
- Verify 280 isolated native decisions and their random-call arguments. Cover
  aircraft completion, save/replay, transactional rollback, invalid configuration
  and disabled-policy behavior; add an independent three-turn aircraft scenario.

## [0.21.0] - 2026-10-24

- Evaluate continent strategy during rival production selection using native force,
  city, settlement-capacity and technology branches. Keep diplomacy relationships
  unknown until their state and phases are restored; full strategy timing is pending.
- Score naval candidates from continent defense, global units/queues and posture.
  Restore transport gating, warship weights and the native carrier exclusion.
  Coastal cities can select and complete ships; strategic naval movement is pending.
- Add optional JSON `rival_strategy` weights/exclusions, checked wide counters and
  matching-save migration. Air and special candidate sets remain explicitly deferred.
- Verify 288 native strategy and 216 naval decision fixtures, ship completion/replay,
  owner/geography isolation, modded thresholds and disabled-policy compatibility.
  Add an independent two-turn naval production scenario.

## [0.20.0] - 2026-10-24

- Add bounded rival land/economic production choices after founding and completion:
  garrison urgency, same-continent units/queues, output and civilization personality.
  Expose roles, preferences, weights and the provisional economic posture in JSON.
- Complete rival ordinary buildings and settlers, including native size-one and
  last-city rules by difficulty. Buildings discard surplus; units retain it.
  Keep human capital, balances, notifications and exploration independent.
- Preserve unresolved special/naval/air candidate sets until their scoring branches
  are restored. Automatic strategy, further expansion and rival finances/research
  remain pending; this is not a complete computer opponent.
- Compare 258 synthetic selector decisions with the owned executable branch. Check
  20 founder and 315 ordinary-building completion cases locally; add independent CI
  fixtures, consecutive-city removal, worker repair and save/replay regressions.

## [0.19.0] - 2026-10-24

- Complete rival queues for ordinary land, naval and air units with owner-specific
  technology/location checks, home cities, barracks veterans and initial movement/fuel.
- Restore base difficulty production costs and rival shield carry-over from owned
  executable branches. Human unit completion continues to discard surplus shields.
  Stored shields can finish a rival unit during disorder; only new income is blocked.
- Expose `rival_production.enabled` and five `cost_percent` values in JSON. Preserve
  older saves and pending stores at configured unit caps; publish turns atomically.
- Cover all 24 ordinary unit types, difficulty boundaries, owners, replay, caps and
  isolation without original assets in CI. Native queue selection remains pending;
  current queues repeat. Special-unit and building completion remain human-only.

## [0.18.0] - 2026-10-23

- Advance rival city food and shield stores, growth and starvation independently of
  human balances and exploration. Rival production completion and choices remain pending.
- Restore the native food phase for all owners: resolve the preceding turn's stores
  before calculating new yields. Granaries retain half the next human-sized box;
  excess food is discarded and aqueduct-blocked growth still resets storage.
- Resolve starvation by removing a supported settler first, otherwise one citizen;
  abandon a size-one city. Persist food deficits and show them in the city panel.
- Add JSON rival food-box factors by difficulty, with native base values verified in
  isolated executable branches. The later ranking discount and celebrations remain open.
- Preserve old saves, manual worker assignments and atomic turn rollback. Add native
  branch fixtures and generated-world growth/replay tests without original assets in CI.

## [0.17.1] - 2026-10-23

- Isolate city yields, trade allocation, support and technology effects by owner.
  Human policy changes and exploration no longer alter foreign city calculations.
- Add optional saved/scenario `foreign_economies` with independent governments and
  trade rates. Earlier saves use JSON starting defaults for missing foreign policies.
  Reject malformed policies transactionally and preserve manual workers under human fog.
- Query production availability using the city's knowledge while retaining human
  command ownership checks. Rival spacecraft availability remains unsupported.
- Fix Pyramids and Great Library lookups when a foreign city precedes the human's
  first city. Preserve worldwide wonder obsolescence.
- Cover isolation, support, pollution, availability, wonders, malformed state and
  save/replay compatibility with synthetic tests. Rival city advancement and native
  production decisions remain pending; the SCRP pin is unchanged.

## [0.17.0] - 2026-10-23

- Add opening settlement actions for generated rivals without a city. Settlers
  compare local site qualities, move toward a strictly better neighbor and found
  their first city with their civilization's name and a palace.
- Put settlement thresholds, direction order and city-influence offsets in JSON.
  Native branch comparisons cover quality/distance boundaries, ties, blocked sites
  and local paths on five native maps. Full AI turns are not yet reproduced.
- Share founding validation between human and rival actions, preserve human command
  ownership and visibility, and keep turn publication atomic across rival actions.
- Preserve opening progress through saves and migrate earlier matching rules without
  regenerating terrain or adding participants. Keep the pinned SCRP runtime unchanged.
- Rival economy, production selection, research, later expansion, exploration,
  combat decisions, exact interleaving of owners and their animations remain pending.

## [0.16.0] - 2026-10-23

- Restore geographic starting compensation: score isolation, nearby rivers/grassland
  and continent area, then award an extra settler and weighted bonus advances.
- Extract native civilization personalities and advance weights into JSON alongside
  scoring thresholds. Five isolated native traces match scores, units, grants and RNG.
- Initialize player and rival knowledge. Turn-zero grants unlock prerequisites without
  increasing the discovery counter used by research costs and offer filtering.
- Save grant provenance in schema 3, preserve earlier games without retroactive awards,
  validate malformed provenance and include bonus settlers in atomic unit-limit checks.
- Fix terrain variants changing when adjacent cells are explored. Map and city views
  now use physical neighbors for connections while undiscovered cells remain hidden.
- Independent rival turns, complete startup presentation and complete Civ1 parity remain open.

## [0.15.0] - 2026-10-20

- Add competition selection (3-7 civilizations), native paired slots and civilization
  menu order. JSON defines counts, pairs and placement thresholds.
- Match rival identity draws, spacing, starting coordinates and final RNG against
  five isolated executions of the original routines, including later human slots.
- Save participant identities and initial locations; preserve existing solo saves.
  Draw each participant's units and cities with its own JSON-bound palette variants.
- Support extended maps and a solo CLI mode. Rival settlers remain stationary:
  independent turns, geographic bonus units/advances and full startup parity are pending.

## [0.14.0] - 2026-10-20

- Add native polar terrain, city-site scoring and first-civilization start sampling.
  The player now starts on generated land without an artificial grassland clearing.
- Compare final terrain, all site scores, starting coordinates and final RNG state
  against five executions of the original routines, isolated from rival setup.
- Store scoring, polar density and placement thresholds in JSON. Retain all land
  components on extended worlds; bound start searches with a deterministic fallback.
- Preserve maps/RNG when migrating matching pre-finalization saves. Make old gameplay
  fixtures explicit about their fixed development world and add native start tests.
- Rival allocation/spacing, navigation graphs, geographic bonus advances and actual
  special-resource/hut gameplay remain pending; complete new-game parity is not claimed.

## [0.13.0] - 2026-10-20

- Reconstruct original terrain deposition, temperature, rainfall, erosion and rivers
  from CIV.EXE; compare all cells and final RNG states for five original-code traces.
- Add JSON world customization and native CUSTOM.PIC presentation, plus map size
  presets 80x50, 120x75 and 160x100. Larger dimensions are a configurable extension.
- Save dimensions/settings and update camera/minimap state across new/load sessions;
  migrate matching older saves without regenerating their maps.
- Test all 81 parameter combinations, large/small maps, invalid settings, size limits,
  save replay and configuration screens with independent fixtures.
- Full native region finalization, specials/huts, civilization placement and starting
  bonuses remain open. The initial safe clearing is still a development policy.

## [0.12.0] - 2026-10-20

- Added main/new/load/resume flow, difficulty selection, civilization selection and
  editable leader names. Back/cancel keeps the current game; starting/loading clears
  stale modal input and selections.
- Difficulty and leader identity are saved per game. Existing difficulty consumers
  (research, happiness, combat and pollution) use the chosen level. Older saves use
  their prior rules default and civilization leader; malformed settings reject atomically.
  Save schema 2 prevents old executables from silently discarding the new settings.
- Added native LOGO/DIFFS artwork with its own palettes and JSON resource/layout
  bindings. Startup text is localized, name editing uses UTF-8, and an optional
  `leader_name_bytes` limit lives in limits.json.
- Added independent setup/state/navigation tests and four diagnostic screen renders.
  Original world generation, competition setup, geographic bonuses, EARTH and hall
  of fame remain open; this release still starts the development world.

## [0.11.3] - 2026-10-20

- The research chooser lists only eligible advances, excluding locked and already
  known nonrepeatable technologies. Capture choices retain their separate eligibility
  and ordering. Pending choices reopen after loading; empty lists are safe.
- Ordinary research follows the inspected native slot order and modulo-three offer
  cycle above Chieftain, with the first two eligible choices protected. JSON retains
  unused native slots explicitly; command validation uses the same list as the UI.
- Irrigation/mining re-evaluate terrain changed by another worker and retain their
  accrued progress. The JSON `terrain_change_work` list controls this behavior.
  Pending changes survive saves; matching 0.11.2 saves migrate.
- Automatic irrigation cancellation after loss of water preserves unspent movement.
- Added ordering, save, research-choice and mod-policy regressions, plus an independent
  research-screen replay.
- Added a ranked parity registry covering gameplay, original screens and presentation,
  every current command/catalog item/effect key, and unknown native modules. CI checks
  coverage and the generated report. Private exports include all configured values;
  complete extraction of native semantics remains ongoing.

## [0.11.2] - 2026-10-20

- Pending R work can continue into railroad construction after another worker
  completes the road, retaining its own accrued progress and consuming one work
  tick per turn. The worker completing the road stops normally.
- Added the JSON `road_auto_railroad` option, enabled by default. Continuation
  checks the worker owner's research and the current tile.
- Preserve pending continuation across saves and migrate matching 0.11.1 saves.
  Regressions cover worker ordering, research, modified durations, invalid saves
  and transactional overflow; an independent replay exercises both worker orders.
- Full turn-phase comparisons and irrigation/mining reinterpretation remain pending.

## [0.11.1] - 2026-10-16

- Removed the incorrect Explosives worker-speed bonus from the default rules.
  Native work counters advance independently, once per worker action.
- Preserve movement when another worker has already completed a project before
  this worker's turn slot. Workers that already contributed remain exhausted.
- Preserve accrued work when migrating matching older saves. Added independent
  worker, completion-order and research-speed regressions.
- Original automatic road-to-rail continuation and full turn-phase comparisons
  remain pending.

## [0.11.0] - 2026-10-16

- Added Shift+P pillage: remove irrigation/mining first, then railroad, then road,
  spending the unit's remaining movement. Cities, fortresses and pollution survive.
- Added JSON unit eligibility and improvement priority using the local executable's
  exclusions, including Fighter, Diplomat and Caravan. Ordinary P remains cleanup.
- Cancel railroad work when its road is destroyed; preserve other valid projects,
  current tile yields and resumable saves. Matching 0.10.0 saves migrate.
- Added independent interactive/replay fixtures. Treaty-breaking consequences and
  the original diplomatic confirmation remain pending with diplomacy.

## [0.10.0] - 2026-10-16

- Added river roads after Bridge Building, railroads after RailRoad and settler
  fortresses after Construction. Terrain-dependent work requirements follow the
  local executable; progress, cancellation and completed improvements survive saves.
- R upgrades existing roads to railroads; F builds a fortress when a worker is
  selected. Other units retain the fortify order. Work markers include R and F.
- Added original directional railroad and fortress graphics through JSON bindings.
  Manual road-to-rail entry is free; returning to a road costs one third of a move.
- Added engineering scenarios, configurable bridge terrains and migration of
  matching 0.9.0 saves. Worker scheduling and cooperation still need DOS comparison.

## [0.9.0] - 2026-10-16

- Added land occupation of empty foreign cities using the local executable's
  population loss, building masks, shield reset, food retention and home-unit losses.
- Added treasury plunder and a required choice of one unknown enemy advance,
  including advances whose prerequisites are not known. Pending choices survive saves.
- Preserved captured wonders and production at the capture boundary; destruction
  retains wonder history and shares cargo/unit cleanup with combat.
- Added JSON capture settings, foreign scenario treasuries/knowledge, independent
  capture/replay fixtures and migration of matching 0.8.0 saves.
- Capital-capture civil wars, civilization elimination, diplomacy, nuclear attacks
  and AI remain pending. Later inherited-production legality still needs verification.

## [0.8.0] - 2026-10-16

- Added ordinary combat using the local executable's defender selection, terrain,
  fortification, fortress, city walls, veteran and difficulty calculations.
- Preserved native defense/attack/promotion draw order, stack losses and movement
  consumption. Victorious attackers stay on their original tile. Unwalled cities
  can lose population and be destroyed, including their home units and improvements.
- Added JSON combat settings, transactional scenario setup and an interactive,
  asset-independent battlefield. Matching 0.7.0 saves migrate automatically.
- Restricted selection and city controls to the player; foreign units respect
  current visibility and cargo remains hidden. Veterans appear in the unit panel.
- City occupation, nuclear attacks, diplomacy and AI remain unimplemented.

## [0.7.0] - 2026-10-10

- Restored CIV.EXE catalogs: 67 ordinary technologies plus repeatable Future Tech,
  28 units, 45 production types and fourteen civilization name/leader sets.
- Added an in-memory EXEPACK/table reader and local rules audit; CI reader fixtures
  remain independent of original game files.
- Added F6 research, F2 trade rates, civilization selection and paged production.
  Production enforces prerequisites, obsolete units, locations and unique wonders.
  New development games move to F3 to avoid the F2 conflict.
- Added city buildings, corruption, trade allocation, specialist/building bonuses,
  industry, happiness/disorder, wonder expiry, free advances and maintenance.
- Added the BC/AD calendar, native grassland/river shield pattern, pollution and
  nuclear meltdowns with saved deterministic random state.
- Added initial sea/air movement, transport and fuel state; complete combat,
  diplomatic/caravan actions, government transitions and spaceship assembly remain
  pending. Spacecraft production is disabled while assembly is incomplete.
- Matching older slice saves migrate; new catalog/economy regression fixtures cover
  dependencies, repeatable advances, wonder expiry and exact bonus rounding.


## [0.6.0] - 2026-10-10

- Added city population rosters using original worker and specialist figures.
  Tile clicks release/employ citizens; specialist clicks cycle entertainer,
  taxman and scientist, with minimum sizes and yields configured in JSON.
- Manual worker locations survive turns and saves, prevent shared tile harvesting
  and adapt to growth, starvation and settler production. Automatic allocation,
  roster paging and scrollable modded radii remain available.
- Added civilization inhabitants, population points, workers and specialist totals.
  F1 opens their summary. Specialist taxes and science feed saved treasury/research
  counters; population conversion and optional research caps are JSON.
- Added P cleanup of existing pollution, rounded yield reduction, persisted progress
  and R/I/M/P working-unit letters. City names are centered below their map tile.
- Enlarged the default window to 1280x720 at 2x scale. Resizing now changes the
  visible map area and updates dialogs/input regions while preserving pixel scale.
- Matching 0.4.x/0.5.0 saves migrate; unrelated rules changes remain rejected.
  Added independent population, specialist, allocation, cleanup and counter regressions.

Happiness, trade allocation and technologies are pending. Pollution generation,
global warming and the original smudge artwork are not implemented; temporary
pollution markers are JSON palette rectangles. The city UI remains a development
layout, with turn policies awaiting controlled DOS comparisons.

## [0.5.0] - 2026-10-09

- Added R/I/M settler projects: roads, irrigation/mines and terrain clearing/forest
  planting. Irrigation/mining durations and effects were checked against the local
  executable's table.
- Terrain work rules, worker rates, road movement, water routing and automatic city
  improvements are JSON. Projects persist across turns/saves and activation cancels them.
- Connected original road, irrigation and mine atlas layers in the map and city
  preview. Roads accelerate eight-direction movement between paved cells; improved
  tile yields feed existing city growth and production.
- Added working-unit markers/status, localized notices, explicit scenario orders
  and matching 0.4.x save migration. Turn updates remain transactional.
- Added independent engineering regressions for timing, water, roads, conversions,
  cancellation, saves, caps, parallel workers and data validation.

Scheduling and parallel-worker behaviour remain development policies pending DOS
comparisons. Bridge research, railroads, fortresses and pollution are not implemented.

## [0.4.1] - 2026-10-09

- Added automatic completion after the last active unit finishes, with the original
  End of Turn confirmation policy configured in `game.json`.
- Space skips the selected active unit or confirms an idle turn. Enter remains
  available for explicit completion. Idle turns display a blinking End of Turn.
- Automatic completion waits for movement and dialogs. A confirmation queued during
  the last move cannot also skip the following turn; loading/new games clear old input.
- Turns without active units wait for confirmation, and failed turn updates do not
  retry every frame. Added regression coverage for exhaustion, confirmation, unit
  activities, founding, loading, production and turn caps.

## [0.4.0] - 2026-10-09

- Added worked tiles, food stores, growth/starvation, shields and unit support.
  Terrain yields, city radius, food boxes and unit costs are JSON parameters.
- Cities produce settlers or militia, with production selection, population cost,
  optional caps and exact saved counters. Produced settlers can found another city.
- Added a city panel with resources, worked tiles, production and garrison activation.
- Added sleep and fortify orders, persistent activity and waking units.
- Added faded sentry icons, thick fortification borders and the original two-step
  map unit picker; city garrison icons activate with one click.
- Units slide between tiles using SCRP interpolation, with JSON timing, world seam
  handling, map clipping and deferred input. Animation does not change saved rules.
- Fixed mouse coordinates at scaled and letterboxed window sizes, minimap camera
  navigation and clicks crossing the sidebar/map boundary. Selected units blink
  while waiting for an order, including when no input arrives.
- Added model and SDL input regressions, MIT licensing and README dependency badges.

Trade is displayed but taxes/science, buildings, happiness, improvements, combat
and opponents are not implemented. See the behaviour notes for prototype policies.

## [0.3.0] - 2026-10-09

- Added shared SCRP localization: UTF-8 catalogues, regional/base/fallback language
  lookup, placeholders and exact integer plural conditions supplied by JSON.
- Moved game interface and gameplay notices into `data/locales/en.json`; added
  `--language`, mod merging and editor schemas. Technical diagnostics remain English.
- Connected original FONTS.CV body, menu and small fonts through JSON roles and
  shared Unicode bitmap rendering; added optional Unicode-to-slot font mappings.
- City names accept, erase and save complete UTF-8 characters. Invalid UTF-8 is
  rejected transactionally. Font spacing now uses original header metrics.
- The hidden dedication and trigger remain built into FirstDawn, outside catalogues.

## [0.2.0] - 2026-10-09

- First game loop: settler, eight-direction movement, exploration, turns, founding
  and naming a city, save/load.
- World, terrain and unit parameters in JSON. Map, entity, population, money, turn
  and city-name caps are separate `limits.json` fields; `null` means no gameplay cap.
- Layered original map graphics: ground and ocean, connected terrain variants,
  coast quadrants, river connections and mouths.
- Corrected settler binding and scene palette. Civilization colors remap palette
  indices simultaneously; transparency preserves the separate black color.
- City background, icon, original FONTS.CV population digits, and independent
  garrison/wall frames. Sleep, fortify and construction commands remain future work.
- Synthetic codec, state, limit, mod and visual-binding checks, console scenarios,
  a tile catalogue, JSON schemas and VS Code profiles.
- English documentation, comments and service text throughout FirstDawn.
- A hidden memorial easter egg for my father, George Rudnitskij.

The generator and interface are development scaffolds. Economy, production, AI
and combat are not implemented; full parity with DOS Civilization is not claimed.

## Shared engine extraction - 2026-10-09

- Moved the complete SCRP runtime into its own public repository.
- Games use an exact commit in `scrp.lock.json`, synchronized automatically.
- Removed embedded engine implementations and legacy fallback paths.
- The game executable and runtime DLLs are built into the project root.
- Updated builds, CI, VS Code settings and documentation.

## [0.1.0] - 2026-10-09

Initial resource laboratory, before playable game state.

- Extracted shared SCRP JSON/VFS facilities from Scrapheart.
- Added indexed images, BMP export and an SDL2 window module.
- Implemented Civ1 PIC v3/PAL adapters: LZW, RLE, X0/X1 and M0.
- Added gallery, resource verification and JSON setting overlays.
- Added PowerShell/CMake builds, synthetic tests and CI configuration.
- Added local resource fingerprints and Git repository boundary checks.
- Connected Scrapheart adapters to shared JSON/VFS APIs.
- Documented architecture, original resource research and reproduction milestones.

Validated locally on Windows: 106 PIC, 10 MAP and 38 PAL files. At this milestone,
gameplay, original MAP/SVE import, audio, fonts and game screens were not available.
