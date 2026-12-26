# Actions

Each action is a button in the game's UI. It runs the same checks the game runs before it sends, and with `send` set it
sends the same order the game would. All actions work on the star the client is in now, for the player logged in, and
take ids read from the [views](views.md).

The C names are the C++ names in lower case with underscores, prefixed `hslabs_`: `MoveShip` is `hslabs_move_ship`.
In Go each is an order type of the C++ name, such as `hslabs.MoveShip{Ship, To}`, given to `Client.Plan` or
`Client.Send`; an action with an optional argument is two types there, such as `ActivateModule` and
`ActivateModuleOn` for a module with a target. `DesignsForShip`, which sends nothing, is the method `Client.Designs`.

## Ships and routes

| Action | In the game | Arguments |
|---|---|---|
| `MoveShip` | tap a ship, then a planet, moon, station or other object | the ship; the object; `departLater`, a Red Star's "depart later" answer |
| `RemoveLastWaypoint` | the route's clear-waypoint button | the ship |
| `DepartNow` | Depart Now, for a ship waiting to depart | the ship |
| `CancelDeparture` | cancel, for a ship waiting to depart: the route goes too | the ship |
| `Jump` | the jump dialog, at a gate, the Quantum Star Gate or the White Star scanner | the ship; `follow`, go with it; `all`, every ship of yours at the gate |
| `VisitStar` | pick a star on the star map | the star's id |
| `BuildShip` | the shipyard's build list: a ship's item, with a saved design picked under it or none | the ship's data type; the design's index, or -1 |
| `RenameShip` | the ship's info dialog: rename, then the name typed | your ship; the name |
| `DisbandShip` | the ship's info dialog: abandon, then its confirmations: the ship is gone | your ship |

A jump with `follow` reports `VisitsTarget` and `TargetStar`; visit that star to go with the ship. A name takes 3 to 16
characters; a ship is renamed unless it is a drone or the corporation's flagship, and a ship is disbanded where the
abandon button is: not the flagship, not about to jump, not a White Star only ship, not in a Blue Star.

## Modules

| Action | In the game | Arguments |
|---|---|---|
| `ActivateModule` | a module's button, then its target when it takes one | the ship; the module's slot; the target object or ship, or -1 for none |
| `LinkWeapon` | a Chain Ray's button, then the ship whose weapon it supports | the ship; the Chain Ray's slot; the other ship |
| `UnlinkWeapon` | a linked Chain Ray's button | the ship; the Chain Ray's slot |
| `SetModuleAutoActivate` | the ship's info dialog: the Stealth or Vengeance auto-activate checkbox | the ship; the module's slot; on or off |
| `InstallModule` | the ship upgrade dialog: a slot, then a module of the add-module list (its dark or light button picked), or the list's uninstall item | the ship; the slot; the module's data type, or none to take the slot's module out; plain, dark or light |
| `SwapModules` | the ship upgrade dialog: one slot dragged onto another | the ship; the two slots |

A module's view says whether its button can be pressed now (`Ready`), and why not (`NotReady`). Planning the action
gives the same answer for a particular target.

A Chain Ray links rather than activates. The game takes a ship of your side within the Chain Ray's link range whose
weapon links, that is not supporting another and is not linked by as many as it takes. Pressing it while linked
unlinks.

## Shipments

These match the trade dialog of a transport docked at a planet, moon or station.

| Action | In the game | Arguments |
|---|---|---|
| `LoadShipment` | tap one shipment offered | the transport; the shipment's id |
| `UnloadShipment` | tap one shipment aboard | the transport; the shipment's id |
| `LoadAllShipments` | Load All | the transport; the dialog's sort order |
| `LoadSimilarShipments` | Load Similar: those bound where shipments aboard are bound | the transport; the sort order |
| `UnloadAllShipments` | Unload All | the transport |
| `ActivateShipmentRelay` | your Shipment Relay's activate button, a sector picked, then the relay dialog's bonus level and its hydrogen confirmation | the sector (q, r); the level, or -1 for the relay's own |
| `ActivateStarHarvester` | your Star Harvester's button | — |
| `SetProjectileWaypoint` | a Delta Rocket of yours selected, its add-waypoint button, then the place picked | the ship that fired it; the place |
| `SetArtifactPermission` | a switch in a contact's diplomacy panel: other players picking up artifacts in your star, or dropping them off | the contact's player id; the permission; on or off |

Load All and Load Similar take the shipments in the dialog's order for the sort you give, and stop at the first that
does not fit, as the game does.

## Artifacts

These match the artifact dialog of a Quantum Star gate or an Artifact Storage Station.

| Action | In the game | Arguments |
|---|---|---|
| `LoadArtifact` | load a stored artifact onto a docked transport | the storage; the artifact's shipment id; the transport, or -1 for the first the dialog offers |
| `UnloadArtifact` | store an artifact a docked transport carries | the storage; the artifact; the transport, or -1 |
| `SwapStoredArtifacts` | drag one stored artifact onto another | the storage; the two artifacts |
| `LockStoredArtifact` | lock an artifact against pickup, or unlock it | the storage; the artifact; locked or not |

## Your station

| Action | In the game | Arguments |
|---|---|---|
| `DepositTransferHydrogen` | deposit hydrogen for Quantum Transfer: the amount the dialog offers | your station |
| `SetQuantumTransfer` | turn Quantum Transfer on or off | your station; on or off |

## The Quantum Star

| Action | In the game | Arguments |
|---|---|---|
| `RushQuantumStarReveal` | the status page's rush buttons between flare-ups, and their crystal confirmation | 1, 8 or 24 hours |
| `RefreshQuantumStarShip` | a ship's refresh button in a flare-up, docked at your gate, and its hydrogen confirmation | your ship |

## Scanning sectors

These match the explore buttons of a Yellow Star's sectors. A sector is named by the game's hex coordinates (q, r).
The outcome gives what the scan costs in credits, how many seconds it takes and the scanner, or the crystals to
finish it at once.

| Action | In the game | Arguments |
|---|---|---|
| `ScanSector` | a sector's explore button: the scanner the game finds beside it scans it | the sector |
| `ScanSectorWith` | a scanner's explore button, then the sector picked | your scanner; the sector |
| `FinishScanNow` | finish a scan at once, for crystals | your scanner |

The game refuses a scanner that is busy, a sector already explored and a sector the scanner is not the one to reveal.
When the credits or crystals are short, the game offers to sell some; the action refuses instead.

## Research and Miners

| Action | In the game | Arguments |
|---|---|---|
| `ClaimResearch` | the research screen's claim all, or a finished item's view results | your research station; -1 for all, or the item's slot |
| `SetMinerProgram` | a Miner's program: its sectors picked in order, then program | the Miner; its sectors (q, r) in order |
| `FinishResearchNow` | a researching item's finish now, for crystals | your research station; the item's slot |
| `FinishAllResearchNow` | the research screen's finish all, for crystals: every item finished and collected | your research station |
| `SalvageResearch` | an item's salvage: the artifact sold for credits instead of researched | your research station; the item's slot |
| `SalvageShipArtifacts` | the research screen's salvage all: the artifacts aboard the ships docked there, sold for credits | your research station |
| `SwapResearch` | dragging one item of the queue onto another | your research station; the two slots |

A Miner's program has exactly as many sectors as the Miner can be given: the game shows the program button only then.
It takes no sector twice, not the star's own, none with Cerberus and none unexplored.

Finish all and salvage all are refused when they would cost or pay nothing, as the game then does nothing. The
tutorial's artifact cannot be salvaged.

## Warp lanes and refits

| Action | In the game | Arguments |
|---|---|---|
| `LinkWarpLanes` | a hub's link button, then the other hub picked | your hub; the other hub |
| `DesignsForShip` | the designs the replace loadout list offers for the ship (sends nothing) | the ship |
| `RefitFromDesign` | the replace loadout list: a saved design picked | the ship; the design, as `DesignsForShip` gives it |
| `UnlinkWarpLane` | a linked hub's unlink button | your hub |
| `RelinkAllWarpLanes` | the star screen's relink: every lane that has lapsed linked again, for hydrogen | none |

A link needs two hubs of yours, neither one active, and the hydrogen it costs, which the outcome gives. An unlink
needs the lane active at both ends; a relink needs a lane that has lapsed. Where the
hydrogen is short the game offers to sell some; the action refuses instead. A refit is offered only where the game
allows one: your own ship in your own Yellow Star, not about to jump.

## Buildings and repairs

| Action | In the game | Arguments |
|---|---|---|
| `BuyBuilding` | the build list's item, then the place picked (a warp lane hub: both places) | the type, such as "ShortRangeScanner"; the place; a hub's second place |
| `UpgradeBuilding` | a building's upgrade button, for credits | your building |
| `FinishConstructionNow` | a building's finish now while it is built or upgraded, for crystals | your building |
| `CancelConstruction` | a building's cancel while it is built: part of its cost refunded | your building |
| `MoveBuilding` | a building's move button, then the place picked, for hydrogen | your building; the place |
| `RenameObject` | a planet's or building's info dialog: rename, then the name typed | your planet or building; the name |
| `ColonizePlanet` | a free planet's colonise button in your own Yellow Star, a ship of yours docked at it, for credits | the planet |
| `UpgradePlanet` | your planet's upgrade button, for credits | your planet |
| `CustomizePlanet` | your planet's customise screen: a look picked, then apply and its crystal confirmation | your planet; the look's index |
| `CustomizeStar` | your star's customise screen: a look picked, then apply and its crystal confirmation | the look's index |
| `FinishPlanetUpgradeNow` | your planet's finish now while it is colonised or upgraded, for crystals | your planet |
| `RepairShipNow` | a hurt ship's repair now, docked where it heals, for crystals | your ship |

The outcome gives the credits or crystals each one costs. Where they are short the game offers to sell some; the action
refuses instead. A building is bought where the build list offers it (your own Yellow Star, or your corporation's
Quantum Star for the types allowed there) and not locked, at a place the game takes; a warp lane hub comes in pairs, its
second place far enough from the first. Only a scanner's construction can be cancelled, and not an upgrade. A move
costs hydrogen, one more sector than it crosses times the type's cost a sector; the button is not offered while the
building is built or upgraded, nor for a type that does not move, nor while a warp lane hub's lane is opening.

`CheckBuildingPlace` (C: `hslabs_check_building_place`) tells whether the game takes a place for a new building of a
type, as the placement checks each place picked: too near the star, a planet (1600), another building (1500) or an
asteroid field (600) by the game's tables, a sector unrevealed, full or that must have no planet, a dock beyond the
revealed sectors. It checks the place only, not the build list's limits that `BuyBuilding` checks first (how many of
the type, the planet or scanner level, credits), and sends nothing. On a forecast it checks the forecast's star.

## Costs

`QuantumStarJumpCost` (C: `hslabs_quantum_star_jump_cost`) gives what a jump to the corporation's Quantum Star costs
a ship, in whole hydrogen, for a player of a given Red Star level (1 + their highest Red Star), as the game reckons it.
It sends nothing; a jump you make gives its own cost in its outcome.

## What is not here

Only buttons that send something to the server are actions. What happens only on the screen, such as zooming,
selecting or confirmation dialogs, has no action: a confirmation is the program's own decision before it sends.

The game's UI sends these orders, which have no action yet:

- Your star's Platinum looks: a subscription's, set by a message rather than an order.
- A corporation's flagship's jump away (from a White Star; from the Quantum Star it is a message). Its moves and
  modules are the ships' and modules' actions, which give it its own orders, as the UI does, for its corporation's
  leader or a co-leader.
- Jumps from a Red or Blue Star scanner, a White Star base or a diplomacy centre.
- Removing an order held for a later tick: the time machine's, in a White Star, sent as a message.

## Not yet checked against the UI's code

These actions are written as the UI makes their orders, but no recorded star yet lets the test compare them with the
UI's own code:

- `ActivateModule` for Red Star Extender and Artifact Boost (a Red Star only), Destiny (an enemy in the sector), Leap
  and Bond (another ship of yours to leap to or pull), and Trade Burst's shipment clone (a Transport docked at an empty
  outpost at home).
- `Jump` from the White Star scanner into a White Star: the recorded star had no White Star to go to, so only the
  refusal is compared with the dialog's.
- `Jump` with `all` (a Red Star, or a Yellow Star with a stargate), and `VisitStar`, which calls what the star map
  calls but is not run through the map's own screen objects.
- `CancelConstruction` and `SalvageShipArtifacts` are checked, but no test has yet seen one sent; nor `ColonizePlanet`,
  which needs a ship docked at a free planet.
- `SetModuleAutoActivate`, `SwapModules` and the renames: the checkbox's handler reads a Unity checkbox, the swap is
  built inside Unity's drag, and the rename's name dialog is built inline down to Unity's objects, so the test
  compares the action with the order each builds, not with the handler run.
