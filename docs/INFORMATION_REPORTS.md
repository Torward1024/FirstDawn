# Advisors, world reports and Civilopedia

## From the campaign map

| Key | Screen | What it shows |
| --- | --- | --- |
| F1 | City Status | Each domestic city in original city-slot order, its population, resource production and current project. |
| F2 | Military Status | Active units and units in production by type. Dismiss the last page to see losses by civilization. |
| F3 | Intelligence | Civilizations and contacts. Select a civilization with an embassy to read its dossier and return to the overview. |
| F4 | Attitude | Citizens, specialists, mood improvements and the empire-wide happiness totals. |
| F5 | Trade | Science, taxes and luxuries by city, disorder, trade totals and improvement maintenance. |
| F6 | Science | The current advance, research progress and known advances. |
| F7 | Wonders of the World | Completed wonders, their cities and destroyed wonders. |
| F8 | Top 5 Cities | Cities ranked by size, happiness and wonders. A wonder contributes ten points. Ties preserve city-slot order. |
| F9 | Civilization Score | The current or final score and its components. |
| F10 | World Map | The explored world, city sites and visible units around the capital meridian. |

Alt+A opens Advisors. Alt+W opens World, including Demographics, Spaceships when available, and PowerGraph. The demographic comparison has thirteen measures. Disease and pollution favor lower values. Ranking uses the original civilization slots. Land area counts the last civilization to occupy eligible tiles, including territory outside city radii.

Alt+G opens Game. Find City accepts a case-insensitive prefix and centers a known city. The slash key opens the same search. Shift+S offers the four manual save slots after the first turn. Retire and Quit both ask for confirmation and default to Keep Playing. Game Options includes Instant Advice, AutoSave, end-of-turn waiting, animations, sound, enemy moves, Civilopedia text and palace displays.

FirstDawn also offers F11 for World, F12 for Game, the left and right bracket keys for quick save and load, the backslash key for the combined budget, the semicolon key for population, and N for the startup menu. In a city production or research choice, the contextual Help key opens the selected entry.

## Looking up a subject

Alt+C opens the Complete index and the five subject indexes. The complete list has 169 distinct names across pages of 78, 78 and 13. The individual indexes contain 67 advances, 45 improvements including wonders, 28 units, 12 terrain types and 21 concepts. Four names occur in more than one category. More advances to the next page and wraps at the end. Reading an entry and returning keeps its position.

The installed game supplies the article text, illustrations, palettes and command notes. The technical page retains the second text section when Civilopedia Text is switched off. Research links include prerequisites, the other advance required by a successor and newly available units or improvements. Unit pages give costs and combat values. Terrain pages include the special resource and improvement yields. A linked article returns to the referring technical page.

On Chieftain, Instant Advice starts enabled. Alt+H in the BC years displays the two original command sheets. The same advice system covers founding, early production and research, settler work, disorder and civil war. The four world-creation choices have their own help topics.

## Comparison with DOS

The supported CIV.EXE generated the ordered names and page boundaries in all six indexes. The fixture contains a case-insensitive hash for each page, three Top 5 city rankings and all thirteen demographic results and ranks for a two-civilization position. The demographics fixture distinguishes population points from inhabitants and exercises pollution, military service, education, health buildings and land claims.

The DOS VGA font driver and the original palette reproduce all 64,000 pixels on each of the three complete index pages. Text samples from three advisors and all 6,528 pixels of the Chemistry illustration also match. The optional licensed replay checks these numeric references at native resolution.

A second comparison uses an unmodified Russian monarchy in 1170 AD. Every pixel matches across F1 through F6, the military losses sheet and F9. City Status shows gross shields, Military Status reads the field tally independently of the garrison, and Attitude preserves the gaps between groups of citizens. Trade uses the government backdrop palette for its advisor and clips long city names with the DOS lettering. The retired score and Hall of Fame both show 366 points and a 36% rating. [Campaign reference frames](../tests/fixtures/dos_reference.json)

The SDL replay opens the ten function-key screens, the second military sheet and Demographics. It also searches for known and unknown cities, follows the advisor menu, opens and pages the complete index, follows an article, and dismisses Quit. With the licensed resources installed, the model opens all 173 category entries, checks the 161 narrative pages, all 127 illustration bindings and all eighteen help topics. The SDL replay renders an illustrated article and both command sheets. The campaign and government tests cover the dossier, save slots, options, trade rates, spacecraft inspection and retirement.

Campaign saves now include combat losses by owner and unit type and sparse land ownership. Older FirstDawn saves begin their loss tally at load. Their surviving cities and units establish the initial claims because those saves did not record earlier occupations.

[Comparison data](../tests/fixtures/information_reports.json) · [Campaign report model](../src/game/InformationReports.cpp) · [SDL replay](../tests/information_ui.cpp)
