# Actions

Each action is a button in the game's UI. It runs the same checks the game runs before it sends, and with `send` set it
sends the same order the game would. All actions work on the star the client is in now, for the player logged in, and
take ids read from the [views](views.md).

The C names are the C++ names in lower case with underscores, prefixed `hslabs_`: `MoveShip` is `hslabs_move_ship`.

## Ships and routes

| Action | In the game | Arguments |
|---|---|---|
| `MoveShip` | tap a ship, then a planet, moon, station or other object | the ship; the object; `departLater`, a Red Star's "depart later" answer |
| `RemoveLastWaypoint` | the route's clear-waypoint button | the ship |
| `DepartNow` | Depart Now, for a ship waiting to depart | the ship |
| `CancelDeparture` | cancel, for a ship waiting to depart: the route goes too | the ship |
| `Jump` | the jump dialog, at a gate | the ship; `follow`, go with it; `all`, every ship of yours at the gate |
| `VisitStar` | pick a star on the star map | the star's id |

A jump with `follow` reports `VisitsTarget` and `TargetStar`; visit that star to go with the ship.

## Modules

| Action | In the game | Arguments |
|---|---|---|
| `ActivateModule` | a module's button, then its target when it takes one | the ship; the module's slot; the target object or ship, or -1 for none |

A module's view says whether its button can be pressed now (`Ready`), and why not (`NotReady`). Planning the action
gives the same answer for a particular target.

## Shipments

These match the trade dialog of a transport docked at a planet, moon or station.

| Action | In the game | Arguments |
|---|---|---|
| `LoadShipment` | tap one shipment offered | the transport; the shipment's id |
| `UnloadShipment` | tap one shipment aboard | the transport; the shipment's id |
| `LoadAllShipments` | Load All | the transport; the dialog's sort order |
| `LoadSimilarShipments` | Load Similar: those bound where shipments aboard are bound | the transport; the sort order |
| `UnloadAllShipments` | Unload All | the transport |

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

## What is not here

Only buttons that send something to the server are actions. What happens only on the screen, such as zooming,
selecting or confirmation dialogs, has no action: a confirmation is the program's own decision before it sends.
