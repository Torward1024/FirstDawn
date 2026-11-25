# Terrain resources

Ostia starts with one citizen fishing two squares west of town. Open the city, click the worked Fish to release the citizen, then click the Gold one square southeast of the center. Under Monarchy, the city goes from **5 food, 1 shield and 3 trade** to **2 food, 2 shields and 7 trade**. These totals include the irrigated plains under Ostia. Food consumption, unit support and trade allocation follow separately.

```powershell
.\firstdawn.exe --seed 1 --civilization romans --scenario-start tests/scenarios/resource_coast.json --city --save-dir save/resource-coast
```

Replace `--scenario-start` with `--simulate` and omit `--city` to replay both assignments and check the totals. Exit the city to see all ten resource sprites in the surrounding territory. [Ostia scenario](../tests/scenarios/resource_coast.json)

## Base yields

Each triple gives **food / shields / trade** before improvements and government effects. The special column is the entire output of a worked cell. The forest and tundra both supply Game and each uses its own sprite.

| Terrain | Ordinary | Resource | On a resource site |
| --- | --- | --- | --- |
| Desert | 0 / 1 / 0 | Oasis | 3 / 1 / 0 |
| Plains | 1 / 1 / 0 | Horses | 1 / 3 / 0 |
| Grassland | 2 / 0–1 / 0 | — | 2 / 0–1 / 0 |
| Forest | 1 / 2 / 0 | Game | 3 / 2 / 0 |
| Hills | 1 / 0 / 0 | Coal | 1 / 2 / 0 |
| Mountains | 0 / 1 / 0 | Gold | 0 / 1 / 6 |
| Tundra | 1 / 0 / 0 | Game | 3 / 0 / 0 |
| Arctic | 0 / 0 / 0 | Seals | 2 / 0 / 0 |
| Swamp | 1 / 0 / 0 | Oil | 1 / 4 / 0 |
| Jungle | 1 / 0 / 0 | Gems | 1 / 0 / 4 |
| Ocean | 1 / 0 / 2 | Fish | 3 / 0 / 2 |
| River | 2 / 0–1 / 1 | — | 2 / 0–1 / 1 |

## Placement and artwork

The map seed and the tile's zero-based coordinates determine the site. Wrap longitude before evaluating the pattern. In each complete four-by-four block, the site satisfies

```text
4 * (x % 4) + (y % 4) == (13 * floor(x / 4) + 11 * floor(y / 4) + (seed & 32767)) % 16
```

The DOS startup routine at `0x1DE20` retains the low 15 bits of its seed and passes the same value to the generator. The two rows at each pole are excluded. Each phase of the stock 80×50 world has 230 qualifying coordinates. Terrain determines how many show a named resource. Larger worlds repeat the pattern inside their own polar rows. Clearing a forest on a site changes Game into Horses when the terrain becomes plains. Exploration, neighboring terrain and save/load do not reroll a site.

Grassland and river use an independent shield pattern. Both yield a shield where `((7*x + 11*y) & 2) == 0`. Only grassland shows a small shield emblem. The DOS atlas slots for grassland and river specials are transparent.

The map and city radius use the same composition. Each named resource uses a 15×15 region of `SP257.PIC` at the top left of its 16×16 tile, with the `SP257.PAL` palette and transparent index zero. The grassland shield occupies 7×7 pixels at offset (4, 4). Pollution and transport improvements cover the grassland mark. The named resource is visible over a road or mine. A fortress or city and the city screen's yield symbols can cover it.

## Worked income

Start with the terrain's ordinary or special row. Irrigation adds food, mining adds shields and a road adds trade on eligible terrain. A working Colossus adds one to a trading tile in its city. Railroad then adds half of each yield, rounded down. Anarchy and Despotism remove one from each result above two. Republic and Democracy add one trade where trade is already positive. Pollution halves the final output, rounding up.

A city can celebrate with at least three citizens, no unhappy citizens and at least half the population happy. Anarchy is ineligible. A celebration suppresses the Despotism reduction and grants the positive-trade bonus under Monarchy or Communism. The city center uses the same tile calculation. Its actual road and irrigation flags supply their usual benefits.

The terrain rows, coordinate pattern, government policies and art bindings live in the game's JSON. Original artwork is loaded from the player's installation. [Rules](../assets/data/rules.json) · [Visuals](../assets/data/visuals.json)

## DOS comparisons

For the supported DOS executable, the ordinary and special tables begin at offsets `0x2A432` and `0x2A516` in the unpacked image. Each has twelve 19-byte records. The worker accumulator at `0x13889` calls the tile calculation at `0x13960` for each of the three outputs. City-radius slot 20, the center, uses the same path. The placement predicate starts at `0x1C878`. Overlay 05 loads the resource images at `0x18F9` and the grassland mark at `0x1963`. The world renderer draws the mark at `0x1B96D` and the resource at `0x1BB4E`.

The fixture records 17 complete placement masks (68,000 tile decisions), the atlas calls for all twelve terrains, 56 celebration decisions and **4,664 worked-tile triples**. The yield comparisons run 212 ordinary and special tile cases under 22 government, celebration and Colossus combinations. The original calculations ran with controlled map and city inputs. The repository contains numerical results and sprite coordinates. A separate local SDL check composites the licensed indexed sprites over the rendered terrain and compares all ten sprites on both the world and city screens. [Fixture](../tests/fixtures/terrain_resources.json) · [Regression tests](../tests/terrain_resources.cpp)

A mouse-input check opened Ostia with the licensed graphics, clicked Fish and then Gold, and loaded the resulting save. The city had one worker on Gold and produced 2 food, 2 shields and 7 trade.
