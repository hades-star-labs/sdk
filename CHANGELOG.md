# Changelog

The SDK's releases, in the style of [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), versioned by its API
([semver](https://semver.org/)): the stable tier (`hslabs::`, `hslabs.h`) is covered, the unstable tier is not.

## [Unreleased]

### Added
- The star system's and the corporation's chat, as the chat window keeps each page's lines (`Client::ReadChat`,
  `hslabs_read_chat`), and sending a line to either page as its send button does (`Client::SendChat`, `hslabs_send_chat`).
- Signing in to the account bound to a Steam account with a Steam login ticket, as the game's Steam build logs in, and
  saving its login in the state folder (`Client::SignInWithSteamTicket`, `hslabs_sign_in_with_steam_ticket`).
- The star view gives the star's own name, as the HUD's star panel shows it (`StarView::Name`, `hslabs_star.name`).
- A recorded replay names its star and its icon (`starName`, `starIcon`), as the HUD's star panel shows them.
- The rows of a planet's or building's info screen, as the game's info dialog lists them, with each value now and at
  the next level (`Client::ReadInfo`, `hslabs_read_info`).
- A planet's or building's upgrade gives how long it takes, as the info screen's upgrade button shows it
  (`Outcome::Seconds`, `hslabs_outcome.seconds`).
- A ship's module says whether its button asks for a target first (`ModuleView::NeedsTarget`,
  `hslabs_module.needs_target`).
- A ship gives the type of each of its module slots, empty ones included, as its modules screen shows them
  (`ShipView::SlotTypes`, `hslabs_star_ship_slot`).

### Fixed
- An order the game's own checks refuse, such as an upgrade that costs more than the credit storage holds, gives what
  it costs in its outcome, as a refusal for too few credits does.

## [0.2.0] - 2026-12-27

Checked against game build 66253 (6.625).

### Added
- `make format` and a layout check in `make check`, with the code style in `.clang-format`.
- Jumping a ship to the corporation's White Star from the White Star scanner, as the jump dialog does there (`Jump`).
- Local simulation (`hslabs/sim.hpp`, `hslabs_sim.h`, `docs/sim.md`): forecasts with their own copy of the player, and
  changes to a forecast only the server makes of a real star: credits, hydrogen, shipments (also set aside and landed
  again, as another player's transport would), artifacts, saved designs, finished buildings, the research queue and
  time away.
- Running inside the game's own process, as a library the game's library loads: `game::Attach`,
  `game::AttachToLoaded` and `game::FindLoadedLibrary`, the name index read from the library inside its APK, the
  `hslabs::in_process` target, and `hslabs-selfcheck --attach` (`make selfcheck-attach`).
- Checking data for the client's startup key, and its fingerprint, without the key being given out
  (`Client::HoldsStartupKey`, `Client::StartupKeyFingerprint`, `hslabs_holds_startup_key`,
  `hslabs_startup_key_fingerprint`).
- Exporting the account in a state folder as `<account id>:<password>` (`Client::ExportAccount`,
  `hslabs_export_account`, `examples/export_account`), offline.
- An order's outcome names its command as the send gate does (`Outcome::Command`, `hslabs_outcome.command`).
- Steering a Delta Rocket to a place, as its add-waypoint button does (`SetProjectileWaypoint`,
  `hslabs_set_projectile_waypoint`).
- Starting the Star Harvester and switching your star's artifact permissions for diplomacy contacts, as their button
  and switches do (`ActivateStarHarvester`, `SetArtifactPermission`, `hslabs_activate_star_harvester`,
  `hslabs_set_artifact_permission`).
- The corporation's flagship moves, departs, cancels and activates modules by its own orders through the ships' and
  modules' actions, as the UI does, for its corporation's leader or a co-leader.
- Teleporting a sector's shipments with the Shipment Relay, at a bonus level, as its button and dialog do
  (`ActivateShipmentRelay`, `hslabs_activate_shipment_relay`).
- The Quantum Star's orders: rushing its dark reveal and refreshing a ship docked at your gate in a flare-up
  (`RushQuantumStarReveal`, `RefreshQuantumStarShip`, `hslabs_rush_quantum_star_reveal`,
  `hslabs_refresh_quantum_star_ship`).
- Changing a planet's or the star's look, as the customise screen's apply button does (`CustomizePlanet`,
  `CustomizeStar`, `hslabs_customize_planet`, `hslabs_customize_star`).
- Building a ship at the shipyard, plain or to a saved design, as the build list does (`BuildShip`,
  `hslabs_build_ship`).
- Fitting a ship's modules, as the ship upgrade dialog does: install a module, plain or in its dark or light form, take
  one out, and swap two slots (`InstallModule`, `SwapModules`, `hslabs_install_module`, `hslabs_swap_modules`).
- Renaming a ship, a planet or a building, disbanding a ship, and switching a module's auto-activation, as the info
  dialog does (`RenameShip`, `RenameObject`, `DisbandShip`, `SetModuleAutoActivate`, and their `hslabs_` calls).
- A planet's orders, as its buttons give them: colonise it, upgrade it, and finish its colonising or upgrade at once
  (`ColonizePlanet`, `UpgradePlanet`, `FinishPlanetUpgradeNow`, `hslabs_colonize_planet`, `hslabs_upgrade_planet`,
  `hslabs_finish_planet_upgrade_now`).
- Moving a building, as its move button and the place picked do (`MoveBuilding`, `hslabs_move_building`), and
  checking whether the game takes a place for a new building, apart from the build list's limits
  (`CheckBuildingPlace`, `hslabs_check_building_place`).
- Asking the server for the corporation's star status, its held White Star orders and its members' Red Star levels, as
  the game's screens do, and giving up a visit that does not arrive (`StopVisit`); the connection state gives the White
  Stars and a refused visit.
- Recording a fight: Cerberus ships destroyed with the player credited, players' ships lost, jumped in and refreshed,
  and each player's damage dealt and taken and hydrogen gathered (`RecordFights`, `hslabs_record_fights`).
- Recording a replay of the client's star at each tick, in the replay format of the game's C# capture tool
  (`RecordReplay`, `ReadReplay`, `hslabs_record_replay`, `hslabs_read_replay`), and the replay recorder itself in the
  unstable tier.
- Recording a rebuilt star's fast-forward as its load makes it (`LoadRecordingFastForward`, `FastForwardOnLoad`), and
  keeping a rebuilt star's replay as a rebuild plays it (`RecordReplay`, `SampleReplay`, `NoteReplayOrder`,
  `NoteReplayLoss`, `EndReplay`).
- Exporting a recorded star's or player's message as the game's C# capture tool does (`ExportRecordedMessage`,
  `hslabs_export_recorded_message`), and the export itself in the unstable tier.
- A replay of one frame of the client's star as it is now, a forecast's copy included (`ReadReplayNow`,
  `hslabs_read_replay_now`).
- A rebuilt star's players' corporations and the ships that leave it (`RebuiltStar::PlayerCorporation`,
  `RecordDepartures`, `TakeDepartures`), and reading a recorded answer of held orders (`RebuiltStar::ReadHeldOrders`,
  `hslabs_read_recorded_held_orders`).
- Recording the fast-forward the client makes of its player's own star on arriving, step by step
  (`RecordFastForwards`, `TakeFastForward`, `hslabs_record_fast_forwards`, `hslabs_take_fast_forward`).
- The ships that left the star and how (`TakeDepartures`), each ship's state as a rebuild follows it
  (`ReadShipStates`), a player's corporation as the star lists it (`PlayerCorporation`) and the player's own
  (`PlayerView::Corporation`).
- The data tables' checksum the client sends the server when it connects (`Client::TablesChecksum`, `hslabs_read_tables_checksum`).
- A ship's Shipment Drone bay (its module, the drone's hold, a launch's hydrogen and the drone's payout bonus) and a launched drone's root, the sector at a point, the sectors a drone reaches, a ship's hold in a saved design, and the shipments a trade dialog order takes.
- An object's shipment timer: the ticks to its next firing, its period and whether it makes shipments now.
- What speeding up a number of seconds costs in crystals (`Client::CrystalsForSeconds`, `hslabs_crystals_for_seconds`),
  also from the tables with no client once one has loaded them (`CrystalsForSeconds`,
  `hslabs_crystals_for_seconds_in_tables`).
- A leg between two objects as the client flies it (`Client::Leg`, `hslabs_read_leg`), an object's dock, whether it
  holds shipments and its free room, a ship's hydrogen per distance and Rush discount, and
  the hydrogen unit in the tables.
- The warp lane hubs a move would fly through (`Client::MovePath`, `hslabs_read_move_path`), as the client's lane
  search gives them to the move.
- The star's generation counter read alone (`Client::Counter`, `hslabs_read_counter`), for a loop that follows each
  roll.
- A ship's view says whether a saved design can be put on it now, as the ship screen offers its refit
  (`Refittable`, `hslabs_ship.refittable`).
- Replaying a recording (`Client::Replay`, `hslabs_replay_message`): a recorded login and star data put a client
  that never connected in that star, offline.
- Forecasts (`Client::Forecast`, `hslabs_open_forecast`): a client on a copy of the star, played on by the star's own
  logic, that every action and view works on, with its counter rolled and a sector revealed at will; its orders never
  reach the server.
- The star view gives what the Yellow Star's screens show: levels, construction and scan timers, moons' orbits,
  asteroid fields' hydrogen, shipment details, ships' holds, scannable sectors and the player's HUD.
- The star view gives a Quantum Star's data, gates, players and log, its storage, transfers, Ice Planet and Cerberus
  bases.
- Views of what mining reads: a sector's ticks to its next asteroid field, an asteroid field's hydrogen in
  thousandths, a Miner waiting for the hydrogen storage, a module that speeds mining and whether the player has
  unlocked it, and a ship for White Stars only.
- Rebuilt stars (`RebuiltStar`, `hslabs_load_rebuilt_star`): a star set up from its snapshot message and played on
  offline with the orders the server confirmed, and `ReadRecordedMessage` to say what a kept message is.
- A stable message listener (`SetMessageListener`, `hslabs_set_message_listener`): every message sent and received,
  named, with its bytes, for a program that records its sessions.
- The game's tables a plan reads (Yellow Star sectors, planet and building types, planet upgrades) and what buying a
  building costs in the star now.
- Actions for scanning a Yellow Star's sectors and finishing a scan at once, collecting research, and programming a
  Miner.
- Actions for linking warp lane hubs and refitting a ship from a saved design, and the designs offered for a ship.
- The star view gives the star's sectors, explored, held by Cerberus or being scanned, and each Miner's work, hold and
  program.
- What a jump to the corporation's Quantum Star costs a ship, for a player of a given Red Star level.
- An action's outcome gives what it costs in credits and crystals, and a scan's time and scanner.
- Actions for unlinking a warp lane and relinking all that have lapsed, upgrading a building, finishing a building's
  work at once and cancelling its construction, and repairing a ship at once.
- An example that plans repairs and building upgrades and prints their costs, sending nothing; the README and
  guides list the actions, views and forecasts as they now are.
- A forecast in the unstable tier: a copy of a star, given orders as the server would take them and played on by
  its own logic, without reaching the server.
- Actions for buying a building, a warp lane hub's pair included, and linking a Chain Ray to another ship's weapon
  and unlinking it.
- Actions for finishing research at once (one item or all), salvaging an artifact or those aboard docked ships, and
  reordering the research queue.
- Readers in the unstable tier for one ship, static object, shipment, warp lane or sector row, each as the star view
  gives it.
- `libhslabs.so`, the SDK as one shared library, for C programs and bindings in other languages to link as any other.
- The self-check shows what the name index holds and how long it took to make.
- The star view gives each warp lane hub's link and activation, whether a building is under construction, a research
  station's slots, and the saved designs each of the player's ships wears; the player's saved designs are read with
  `ReadDesigns` (`hslabs_read_designs`).
- The star view gives the star's generation counter and Blue Star anomaly, each revealed sector's row of the sector
  table, each sector's planets, moons, asteroid fields and buildings, and the sector each object is in.
- Examples that forecast a scan, keep a session's messages, rebuild a kept session offline against the client's
  checksums and export a kept star or player message.

### Changed
- Forecasts moved to the `sim` module: `Client::Forecast`, `IsForecast`, `Tick`, `RollCounter` and `RevealSector` are
  `sim::Forecast`, `IsForecast`, `Tick`, `RollCounter` and `RevealSector`, and `hslabs_open_forecast`,
  `hslabs_is_forecast`, `hslabs_tick_forecast`, `hslabs_roll_counter` and `hslabs_reveal_sector` are
  `hslabs_sim_open_forecast`, `hslabs_sim_is_forecast`, `hslabs_sim_tick`, `hslabs_sim_roll_counter` and
  `hslabs_sim_reveal_sector`, in `hslabs_sim.h`.
- A warp lane link refused by the star's check or for want of hydrogen gives its cost.
- Starting the runtime is optional: opening a client starts it from the game folder `HSLABS_GAME` names.
- The SDK makes the game's name index from the library at start: `Start` (`hslabs_start`) takes the library alone, and
  the examples and the self-check need no index file.

### Removed
- The name index file (`names.tsv`) and the Python tool that wrote it (`make index`).

### Fixed
- Text the C API cuts to fit its buffers, such as a long name, is cut between characters, not inside one.
- The game's text with half of a character pair left alone, such as a name cut short, reads as valid UTF-8.
- An order the game refuses without a message of its own gives the game's generic reason, not an empty one.
- The examples end without tearing the game's runtime down, as the guides now say every program should, and no longer
  crash as they exit.
- The guides cover every function of the C API, the routes, map and price reads, the UI's orders that have no action
  yet and the actions not yet checked against the UI's code.
- The C API says whether a mining Miner's sector is known (`hslabs_miner.has_mining_sector`), so a Miner mining where
  the game names no sector no longer reads as mining the centre sector.

## [0.1.0] - 2026-12-21

The first release, checked against game build 66253 (6.625).

### Added
- The stable C++ API (`hslabs::Client`) and the C API (`hslabs.h`): starting the runtime, linking an account or
  making a new one, a login given in the environment, connecting, the frame loop, visiting a star.
- Actions that make the orders the game's UI makes, each planned and checked by the game's own code before it is
  sent: moving ships, activating modules, shipments and artifacts, jumps, the Artifact Storage Station.
- Views of a star, its ships, players and objects, by the game's ids.
- The send gate, which sees each message before it is sent, and the log sink.
- The unstable tier (`HSLABS_UNSTABLE`): the runtime, the game's bindings, the message taps and the events (a ship
  arriving in or leaving a star, an order run or skipped).
- `hslabs-selfcheck` and the name index, for checking a game build.
- Guides and the API reference.

[0.2.0]: https://github.com/hades-star-labs/sdk/releases/tag/v0.2.0
[0.1.0]: https://github.com/hades-star-labs/sdk/releases/tag/v0.1.0
