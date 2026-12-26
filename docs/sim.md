# Local simulation

The `sim` module plays a star on and changes it **on your machine alone**. It works on forecasts: copies of the star a
client is in and of its player. Nothing in it talks to the game's server, and nothing in it touches the client a
forecast was made from. Everything else in the SDK does what the game's UI does; `sim` does what only the server does,
to a copy, so you can see what would happen.

Use it to:

- see what orders would do before giving them: give them to a forecast, play it on, read the result;
- plan from a counter or a finish: roll the counter on, finish a scan now and read the sector it reveals;
- set up the state a test needs: credits, hydrogen, shipments and artifacts where the test wants them, and time away.

| Language | Where |
|---|---|
| C++ | `#include <hslabs/sim.hpp>`, namespace `hslabs::sim` |
| C | `#include <hslabs_sim.h>`, functions `hslabs_sim_*` |
| Go | package `github.com/hades-star-labs/sdk-go/hslabs/sim` |

## Forecasts

`sim::Forecast(client)` gives a client on copies of the star the client is in now and of its player. It is a client
like any other to the actions and views, with three differences:

- **An order goes into the copy, never to the server.** It passes the client's checks, then the server's preparation,
  then runs on the copy's next tick. One the server would refuse comes back `Refused` with the game's reason. A sent
  order's outcome is `Sent`: scheduled into the copy.
- **It does not connect or visit.** Connect, visits and replays refuse it.
- **Its player is its own.** The forecast copies the player as the client loads one from the server, so changing it
  changes nothing of the player's. What the server adds as the star plays on (credits for deliveries, hydrogen from
  mining) does not reach the copy, which stays as it was made unless you change it here.

The orders the client has sent and the server has not yet run are not in the copy: make a forecast after the server
has run them. A forecast lasts while its client does; make, play and read it on the client's thread, and let it go
before the client. `sim::IsForecast(client)` says whether a client is one. Every other `sim` call refuses a client that
is not a forecast (`Refused`), so none of them can reach a real star.

## Playing on

| C++ | C | Does |
|---|---|---|
| `Tick(f, ticks, step)` | `hslabs_sim_tick` | plays the star on by `ticks` of its own logic; `step`, after each tick, stops it by returning false |
| `PlayTimeAway(f, seconds)` | `hslabs_sim_play_time_away` | plays it on through time away, as the game catches a star up at login (`FastForwardSystem`) |
| `RollCounter(f, rolls)` | `hslabs_sim_roll_counter` | rolls its counter on: what is revealed or generated next is drawn from its value then |
| `RevealSector(f, scanner, q, r)` | `hslabs_sim_reveal_sector` | finishes a scan now, revealing the sector from the counter's value now |

## Changing the copy

| C++ | C | Does |
|---|---|---|
| `PlaceBuilding(f, type, at, &id)` | `hslabs_sim_place_building` | a new building of the player's, finished, with none of a purchase's checks or costs: such as a warp lane hub to link |
| `SetCredits(f, credits)` | `hslabs_sim_set_credits` | the player's stored credits, past its storage if more |
| `AddCredits(f, credits)` | `hslabs_sim_add_credits` | credits added as income is, up to the storage: for what the server pays, such as collected research |
| `SetHydrogen(f, hydrogen)` | `hslabs_sim_set_hydrogen` | the player's stored hydrogen |
| `RemoveDesign(f, design)` | `hslabs_sim_remove_design` | a saved design deleted, as the server deletes it for the design library's delete; the ones after it move up |
| `AddShipment(f, holder, {id, destination, reward})` | `hslabs_sim_add_shipment` | a new shipment at the end of a holder's |
| `RemoveShipment(f, holder, shipment)` | `hslabs_sim_remove_shipment` | a shipment taken out |
| `MoveShipment(f, from, to, shipment)` | `hslabs_sim_move_shipment` | a shipment moved from one holder to another, as it is |
| `SetShipmentAside(f, holder, shipment)` | `hslabs_sim_set_shipment_aside` | a shipment taken out and kept by the forecast, as another player's transport takes one away |
| `LandShipment(f, shipment, holder)` | `hslabs_sim_land_shipment` | a shipment set aside put back at the end of a holder's, as another player's transport drops one |
| `SetShipmentDestination(f, holder, shipment, destination)` | `hslabs_sim_set_shipment_destination` | the object a shipment is bound for |
| `SetArtifact(f, holder, shipment, level, slots)` | `hslabs_sim_set_artifact` | an artifact's level (from 0; 0 is a strategic artifact's) and the hold it takes |
| `RemoveWaitingArtifact(f, station)` | `hslabs_sim_remove_waiting_artifact` | the last artifact waiting at a research station, not under research, taken out of its queue |

A holder is a planet or station, whose shipments wait there, or a ship, whose cargo they are, by object id. A
shipment is named by its id, as the views give it (`ShipmentView::Id`). A holder or shipment that is not there is
`NotFound`.

## Examples

What a scan would reveal after some rolls, sending nothing (`examples/forecast_scan.cpp`):

```cpp
#include <hslabs/sim.hpp>

auto ahead = hslabs::sim::Forecast(*client);            // the star now, as a copy
hslabs::sim::RollCounter(*ahead, rolls);
hslabs::sim::RevealSector(*ahead, scanner, q, r);         // the scan finished now
auto star = ahead->ReadStar();                            // the sector it revealed
```

Orders played on until the counter reaches a value:

```cpp
auto ahead = hslabs::sim::Forecast(*client);
ahead->MoveShip(ship, planet, false, /*send=*/true);      // Sent: scheduled into the copy
hslabs::sim::Tick(*ahead, 20 * 60, [&](int) {             // up to a minute of the star's clock
    return ahead->ReadStar()->Counter < wanted;           // false stops it there
});
```

A test's state: a full store of credits, no hydrogen, and a shipment waiting at a planet:

```c
#include <hslabs_sim.h>

hslabs_client *f = NULL;
hslabs_sim_open_forecast(client, &f);
hslabs_sim_set_credits(f, cap, NULL);
hslabs_sim_set_hydrogen(f, 0, NULL);
hslabs_sim_add_shipment(f, planet, 9001, station, 500, NULL);
/* ... act on f as on any client, play it on, read it ... */
hslabs_close_client(f);
```

In Go:

```go
import "github.com/hades-star-labs/sdk-go/hslabs/sim"

ahead, err := sim.Forecast(client)
if err != nil {
	return err
}
defer ahead.Close()
if err := sim.PlayTimeAway(ahead, 8*3600); err != nil { // a night away
	return err
}
```

## What a forecast cannot know

- What the server alone decides when it runs an order: an order the copy takes, the server may still refuse for
  something only it holds (another player's move, a corporation's rule).
- Other players: their stars, and their orders in a shared star, come only from the server.
- What the server adds to the player as the star plays on, unless you add it with `AddCredits` or `SetHydrogen`.
