# Governments, wonders and global events

FirstDawn 0.77.0 covers all twelve contracts in this roadmap section. The comparisons use the supported DOS executable, its VGA resources and synthetic campaign states that can run in CI. [Requirement inventory](PARITY_STATUS.md)

## Revolution and government

Open GAME, choose Revolution and confirm. The default answer keeps the current government. The newspaper announces a successful revolution. Anarchy starts immediately. On the next eligible turn the player must choose a government. The list contains Despotism and any forms unlocked through research. The Pyramids unlock all five forms and bypass ordinary waiting until Communism expires their effect. The Chieftain Monarchy discovery offers advice during the original tutorial period.

Two consecutive turns of disorder in the same democratic city can overthrow the government. A forced overthrow consumes the next four-turn boundary before elections can resume. An active Pyramids check on a different turn can still release the choice. The save records the outstanding delay, the waiting state and a pending election. Adopting a government clears the government's outgoing diplomatic grudges. The newspaper shows the new cabinet with four portraits from the appropriate government and Invention era.

Rivals review military support, trade, technologies and empire size on the eight-turn schedule for their original civilization slot. Embassy reports distinguish an overthrow from the subsequent government announcement. Government effects feed the normal tile yields, support costs, settler food, corruption, martial law, military unhappiness, upkeep, research and Senate decisions. [City economy](CITY_SCREEN.md) and [diplomacy](DIPLOMACY.md)

## Tax and luxury rates

GAME opens separate lists for taxes and luxuries. The default keyboard bindings are the equals and minus keys, including their shifted forms on a US keyboard. Each available row shows the new rate and the science remainder. The other spending rate stays fixed. Click a row or use the arrow keys and Enter. Escape keeps the old allocation. F2 also provides the FirstDawn budget with projected income and expenses.

## Wonder effects and competition

| Wonder | Effect in the supported DOS edition |
| --- | --- |
| Pyramids | Government access and accelerated revolution until Communism. |
| Hanging Gardens | One additional happy citizen in each city until Invention. |
| Colossus | Additional trade on worked tiles already producing trade in its city until Electricity. |
| Lighthouse | One extra sea movement point until Magnetism. |
| Great Library | An advance once two civilizations know it, subject to University expiry. |
| Oracle | Doubles temple contentment until Religion. |
| Great Wall | Influences peace talks until Gunpowder. |
| Magellan's Expedition | One extra sea movement point. The combined bonus with the Lighthouse is one. |
| Michelangelo's Chapel | Two extra citizens made content by each cathedral until Communism. |
| Copernicus' Observatory | Doubles science in its city. |
| Shakespeare's Theatre | Converts unhappy citizens in its city until Electronics. |
| Isaac Newton's College | Adds a third of base science for each library and university until Nuclear Fission. |
| J.S. Bach's Cathedral | Two citizens made content after military unhappiness on its continent. |
| Darwin's Voyage | Grants two advances to the builder. |
| Hoover Dam | Supplies factory power and halves industrial pollution on its continent. |
| Women's Suffrage | Reduces military unhappiness. |
| Manhattan Project | Opens nuclear unit production to civilizations that meet the technology requirements. |
| United Nations | Affects treaty offers. |
| Apollo Program | Reveals rival cities to its owner and opens spacecraft production to eligible civilizations. |
| SETI Program | Adds half of city science to the owner's research. |
| Cure for Cancer | One additional happy citizen in each city. |

Capture transfers a surviving wonder with its city. Destruction leaves the project in world history and prevents reconstruction. The original production checks for Manhattan and Apollo continue to recognize a completed project after its city is razed. Expiry uses the advances of the seven civilized slots. The production list marks an unbuilt wonder with an asterisk once its cancelling advance has been discovered. The player receives the expiry newspaper when the first discovery affects a wonder they own.

A rival's special wonder attempt checks difficulty, the sampled city, its treasury, size and prerequisites, and the Manhattan exceptions. A successful rival announcement leads to the Civilopedia entry and a review of competing player cities in original slot order. Shields already accumulated in those cities can be reassigned. Player construction uses the original panorama and either wonder atlas. Turning animations off shows the completion newspaper. Manhattan also produces the test announcement.

## Pollution, disasters and climate

Each human city rolls industrial and population pollution after research and before upkeep. Hydro, nuclear and Hoover power reduce industrial waste. Recycling takes precedence. Four advances contribute population pollution until Mass Transit. A successful roll samples one of the twenty outer city cells in DOS order. Ocean, existing pollution and cities consume the draw. Settlers clear pollution through their work order. Disorder can trigger a nuclear plant meltdown before Fusion Power. Nearby cities lose half their population rounded down. Other affected land can receive fallout.

The world turn checks rising temperatures, warming, rival wonder attempts and city disasters. Earthquakes, fire, plague, floods, volcanoes, famine and piracy have distinct terrain, improvement and technology checks. The three unrest outcomes can lead to defection to a prosperous neighbor. Reports follow the player's ownership and map knowledge. The nuclear animation, adviser notices and newspapers use the same event queue as the playable turn. The player can save pending reports.

## DOS comparison record

| Original operation | Comparison |
| --- | --- |
| Root 14F74 to 14FF0 | 64 ordinary revolution samples and 32 forced or ordinary owner phases. The latter record both chooser entry and the surviving overthrow flag. |
| Root 75AA to 7784 | Both menus for all 66 budget splits. The executable generated the option text, selection, anchor and resulting treasury rates for 1,144 choices and cancellations. |
| Root 13B3B to 13B96 | 168 calls across all 21 wonders covering the builder, another owner, missing and destroyed sites, barbarian knowledge and research by different civilized owners. |
| Root 133AF to 13445 | 225 pollution calculations covering production, divisors, population, polluting advances, difficulty and bounded random ranges. The data segment supplies all twenty placement offsets. |
| Root data and overlay 5 | The 21 wonder atlas rectangles and the four cabinet portrait blits and caption positions are checked against the drawing data and execution of the cabinet loop. Ten rendered government and era combinations matched all 96,000 portrait pixels from the licensed files. |
| IBM speaker | Seven native timer streams cover celebration, its end, four disaster variations and the construction reveal. |
| World and city turns | Existing executable comparisons cover 25 rival wonder attempts, all ten city disaster outcomes, climate conversion, budgets, citizen happiness, tile yields, capture and advances from the Great Library. |

The compact numeric observations are in [global_events.json](../tests/fixtures/global_events.json). The [government tests](../tests/government.cpp), [research tests](../tests/research.cpp) and [SDL input replays](../tests/government_ui.cpp) exercise the game. [Independent turns](../tests/independent_turns.cpp) and [startup campaigns](../tests/startup_campaign.cpp) cover the surrounding owner and world phases.
