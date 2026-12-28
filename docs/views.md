# Views

A view is a snapshot of what the client knows, copied out of the game at one tick. It is plain data: keep it, pass it
to another thread, compare it with a later one. Reading a view sends nothing.

| Read with | View | Holds |
|---|---|---|
| `ReadStar` / `hslabs_read_star` | `StarView` | the star's id, type, owner and tick, its ships, its other objects and its sectors |
| `ReadPlayer` / `hslabs_read_player` | `PlayerView` | the player's id, own star, credits and hydrogen |
| `ReadDesigns` / `hslabs_read_designs` | `DesignView`s | the player's saved designs, as the replace loadout list offers them |
| `ReadInfo` / `hslabs_read_info` | `InfoRowView`s | the rows of a planet's or building's info screen, as the game's info dialog lists them |

Each returns none (C: `HSLABS_NO_STAR`) when the client is not in a star.

## The star

`StarView` has `Ships` and `Objects`, each with the id the actions take, and `Sectors`. It also gives the star's
generation `Counter`, the value a scan reveals its sector from when it ends, and, in a Yellow Star that has one, the
Blue Star `Anomaly`, with its id, position and sector (C: `hslabs_star_info`). `PlayersWithAccess` are the players who
may enter it, `Players` those in it now, by id, name and Red Star level (C: `hslabs_star_player`), and `Log` the star's
log, oldest first (C: `hslabs_star_log_entry`). A Quantum Star has `Quantum`: its level, corporation, reveal and
supernova timers, what its last flare-up gave, and its gates, each with the member it is for (C:
`hslabs_star_quantum_gate`).

**A ship** (`ShipView`) says whose it is (`Owner`), what it is (`Type`, such as "Transport", and `Level`), where it is,
its hull (`HP` of `MaxHP`), where it is docked (`DockedAt`, -1 for none), and whether it is travelling or waiting to
depart. It also lists:

- `Route`: its waypoints, including orders already sent that the server has not run yet, as the game's move helper
  predicts them;
- `Cargo`: the shipments and artifacts aboard;
- `Modules`: each fitted module, by slot, with its level, cooldown, whether it speeds mining and, for your own ships,
  whether you have unlocked it and whether its button can be pressed now and why not;
- `Miner`, for a Miner: whether it is mining and in which sector, the asteroid field it last made for, the hydrogen
  aboard against its hold, its program: the sectors in order, and how many a program of it takes, and whether it waits
  for the server's word on the hydrogen storage after unloading (C: `hslabs_star_ship_miner`,
  `hslabs_star_ship_program`);
- `Wears`, for your own ships: the saved designs it wears module for module, as the game's own check finds them,
  by design index (C: `hslabs_star_ship_wears`).

It also gives the hold its cargo takes of the hold it has (`HoldUsed`, `HoldSize`) and, for a Shipment Drone, the
hydrogen it carries and the seconds it has left (`ShipmentDrone`), and whether the ship is for White Stars only
(`WhiteStarOnly`), as one docked at the White Star Scanner is too.

**An object** (`ObjectView`) is a planet, moon, station, gate or other building. It has its owner, its game class (such
as "LogicPlanet") and data type, its position, the `Shipments` offered there and, for a building that stores artifacts,
its `Storage`. A building says whether it is being built or upgraded (`UnderConstruction`). A warp lane hub has its
`Lane`: the hub it is linked to, the hub it was last linked to, and the ticks its link stays active, negative once it
has lapsed. A research station has its `Research` slots, each with the artifact in it, the ticks left and whether it is
being researched or ready to collect (C: `hslabs_star_object_research`). Every object gives the `Sector` it is in: the
grid's cell nearest it, as the game finds it.

A planet or building also has its upgrade `Level` and, while it is at work, its `Construction` time left and in all. A
scanner building has its `Scanner`: the sector it is revealing, the time left and the time a scan takes. A moon has its
orbit (`Moon`), and an asteroid field the hydrogen left in it for you (`HydrogenLeft`, and in thousandths
`HydrogenLeftFP3`). An object that makes shipments says how many it offers at once and whether it could make them now.
The Quantum Star's parts have theirs: the most a storage holds (`StorageMax`), a gate's artifact `Transfer`, the Ice
Planet's `ArtifactBoost`, and a `CerberusBase`'s hull, shield and the player it can be hurt by.

**A shipment** (`ShipmentView`) gives its shipment id, where it is bound (`Destination`), what it pays (`Reward`) and in
what, the hold it takes (`Slots`) and who may pick it up. An artifact also gives its level, the module slot type its
research gives, the credits it pays and the time it takes, its yield, and whether it is a quantum one; any shipment says
whether a boost was ever applied to it, the Quantum Credits it pays and the player it came from.

**A sector** (`SectorView`) is one hex of the star's grid, by the game's axial coordinates (`Q`, `R`), the ones the scan
and Miner actions take. It gives its middle (`Center`), whether you have explored it, whether Cerberus holds it, and,
while one of your scanners reveals it, that scanner (`ScannedBy`) and the seconds left (C: `hslabs_star_sector`). Once
revealed, its `Data` is its row of the game's sector table: the row's index and name (such as "SL4_1"), the planet types
it holds, its Cerberus bases and whether it holds the Blue Star anomaly. It also lists the ids of its planets and moons,
asteroid fields and buildings, in the game's own order (C: `hslabs_star_sector_planet_type`, `hslabs_star_sector_body`,
`hslabs_star_sector_field`, `hslabs_star_sector_building`). It says whether it is `Scannable`: hidden, but next to one
of your idle scanners; and the ticks until an asteroid field next grows back in it (`NextFieldTicks`).

**The player** (`ReadPlayer`) gives their name, level and experience, credits and hydrogen against their storage, the
hourly incomes and the seconds to the next payment, crystals, and the fleet slots in use and in all.

**An object's info** (`ReadInfo`) gives the rows the game's info screen lists for a planet or building of the star, in
its order: each row's text ids (`Label`, `Description`, and `Unit`, a text that wraps the value), the value now and at the
next level (`Now`, `Next`, none where the value does not change by level), the most it goes to (`Of`, for a level),
how it shows (`Count`, `Seconds`, `Percent`, or `Countdown`, seconds left), its resource icon, whether a starter pack
boosts it, and whether only the upgrade screen shows it (`UpgradeOnly`). It gives none (C: `HSLABS_NOT_FOUND`) for no
such object, and no rows for an object with none yet: so far planets and buildings.

## The game's tables

`ReadTables` (C: `hslabs_read_tables`) gives the tables a plan reads, and needs no star:

- `YellowStarSectors`: the rows a Yellow Star scan can reveal, each with its weight, the lowest scanner level that
  reveals it, the planets, moons, asteroid fields, hydrogen and Cerberus bases it holds, and whether it holds the Blue
  Star anomaly. A scan reveals a fixed row (weight of 100 or more) first, in table order, else one of the unused rows at
  the lowest scanner level with any unused, the star's random counter choosing;
- `PlanetTypes`: each planet type's colonising cost, models and the credit storage it gives at each upgrade level;
- `BuildingTypes`: each building type's levels, costs, build times and Red Star levels by level, whether each one
  built is a level higher, and for a scanner what a scan costs and takes;
- `PlanetUpgrades`: each planet upgrade level's cost, time and the Red Star level it needs;
- `RedStarScanner`: the Red Star scanner's building type.

`QuoteBuilding` (C: `hslabs_quote_building`) gives what buying a building of a type costs in the star now, as the
game's buy command works it out: the player's buildings of the type there, the cost and the build time. The star view
gives the level of the owner's Red Star scanner (`RedStarScannerLevel`), and a planet says whether it is being
colonised or upgraded (`Upgrading`).
The star view also gives the star's own name (`Name`), the name the HUD's star panel shows, empty for a star with none.

## Saved designs

`ReadDesigns` gives the player's saved designs in the library's order. Each has its `Index`, the one refits take, the
`Name` the player gave it, the `ShipType` it is for, and its `Modules`: each module's slot, data name and quantum type.
In C, `hslabs_read_designs` returns a snapshot to free with `hslabs_free_designs`, read with `hslabs_designs_count`,
`hslabs_designs_design` and `hslabs_designs_module`.

## Units

- Positions are in the game's own units, the same for ships and objects.
- Hydrogen is in thousandths: `HydrogenFP3` 2500 is 2.5 hydrogen.
- Times are in ticks of the star's clock; `Subtick` on the star view says when it was read.

## Readiness is the game's answer

A module's `Ready` is the check the game makes when you press its button, with the cooldown, the star's rules and the
rest. When it is false, `NotReady` holds the game's reason and `NotReadyId` its text id. Planning `ActivateModule`
gives the same answer for a particular target.

The reference lists every field (`make docs`).
