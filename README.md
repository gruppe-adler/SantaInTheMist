# Santa in the Mist

Asymmetric night hunt on Everon for 10-20 players, built on COALITION Lobby (like Endgame). Santa's team (Santa, unarmed, plus one elf with a pistol) carries a sack to delivery points. Three hunter sides (special forces, mafia, rebels) try to take it and exfil. All roles are players: no NPCs.

Prefix: `GRAD_SITM_`. Status: **stub, never compiled.**

## Layout

```
SantaInTheMist.gproj          deps: core, COALITION Lobby, COALITION VON (same as Endgame)
Scripts/Game/GRAD_SITM/
  Config/    GRAD_SITM_Config            all tuning values as constants
  GameMode/  GRAD_SITM_EPhase            phases, win reasons, sides
             GRAD_SITM_GameModeComponent phases, timer, signals, exfil, win checks
  Sack/      GRAD_SITM_ESackState        carried / in vehicle / on ground, drop reasons
             GRAD_SITM_SackComponent     carrier or ground, drop rules, position
  Objectives GRAD_SITM_DeliveryComponent delivery point and hold action
             GRAD_SITM_ExfilComponent    exfil point, shared by all hunter sides
  Info/      GRAD_SITM_TaskService       vanilla tasks (from Endgame)
             GRAD_SITM_Markers           sack signals and circles
Prefabs/ PrefabsEditable/ Configs/ Language/ Missions/ UI/ Worlds/   empty, filled from day 1
```

## Lobby sides (COALITION Lobby supports four)

COALITION has four fixed sides: `BLUFOR`, `OPFOR`, `INDFOR`, `CIV`, each with its own slot list, tickets, gearscript and spawn point (see `COA_Gamemode` in the COALITION-Lobby repo). `m_sFactionOneKey` and friends are hidden and unused. Mapping:

| Team | COALITION side | Slot list | Gearscript (start) |
|---|---|---|---|
| Santa + elf | CIV | `m_CIVSlots` | COA_GS_CIV (to replace) |
| Special forces | BLUFOR (US) | `m_BLUFORSlots` | COA_GS_US80s |
| Mafia | OPFOR (USSR) | `m_OPFORSlots` | COA_GS_USSR80s |
| Rebels | INDFOR (FIA) | `m_INDFORSlots` | COA_GS_FIA |

Who is friendly to whom is set in the faction manager inside the lobby prefab (Workbench plugin "3 | Configure Factions", which finds the entity by the name `COA_Lobby`). All four need to be hostile to each other here.

## World setup checklist (place these in the world layer)

| Prefab | Count | Notes |
|---|---|---|
| `Prefabs/Objectives/GRAD_SITM_DeliveryPoint_Side.et` | at least 10 | each match picks 6; keep them 1-2 km apart (code minimum 800 m) |
| `Prefabs/Objectives/GRAD_SITM_DeliveryPoint_Final.et` | at least 2 | each match picks 1 |
| `Prefabs/Objectives/GRAD_SITM_Exfil_SpecialForces.et`, `_Mafia.et`, `_Rebels.et` | any number (the prefab name no longer assigns a side) | 1.5-2 km from the delivery area centre |
| `Prefabs/AI/SCR_AIWorld_Eden.et` (vanilla) | 1 (already in the layer) | needed for the road network; without it no village cars spawn |
| `Prefabs/Objectives/GRAD_SITM_AmbientCarSpot.et` | about 20 | inside garages only (floor level, rotated the way the car should face); one random civilian car spawns on each at head start |
| COALITION spawn points | 4 (already in the layer) | hunter starts at least 1.5 km apart, 1.5-2.5 km from the delivery area |
| Team cars (`T601`: white Santa, green special forces, grey mafia, orange rebels) | 4 (already in the layer) | next to each spawn point, move as needed |

## Match flow in code

COALITION briefing, slotting and freeze (its own) -> `HEAD_START` (60 s: ambient cars spawn, sack goes to Santa, hunters who move more than 100 m are announced) -> `HUNT` (60 min) -> `ENDED` (10 s later COALITION's after action screen).
When a side has won, the replay of the hunt plays on the map at once, then COALITION's after action screen (`GRAD_SITM_Config.REPLAY_ENABLED`). Rebels have a green ring, Santa and the elf a gold one, the sack is the brown dot.
Win conditions are checked once a second in this order: final delivery, exfil, only one side alive for 10 s, timeout (last hunter side to carry the sack; shared by all hunters if none ever did; a running exfil may still finish).

## Rules in short

- One life, then spectator. 60 minutes from the start of the hunt. Head start 60 s.
- 4 of 6 side deliveries (hold 20 s), then the final one (hold 90 s). Everyone sees all points.
- Sack signals every 2-3 min, 300 m circle. Hunters carrying: 120-180 s while Santa lives, 60-90 s once he is dead, 240 m. In a vehicle the interval is halved (60-90 s, or 30-45 s with Santa dead) and the circle x0.8.
- Dropped sack: task for all sides at its exact position; timed signals pause while it shows.
- Hunter win: hold any exfil for 300 s. An exfil running at minute 60 may finish.
- Timeout: last hunter side to carry the sack wins; if none ever did, all three share.
- Drop and pickup messages go to everyone and name no player or side.
- Every drop lands where it can be reached: beside a vehicle on the first free side (not through a wall), on the floor, bridge or ground below the carrier.
- In deep water the sack floats, and after 30 s it washes to the nearest shore (within 600 m). Dropped on a pier or bridge above water, it stays there.
- A carrier tied up with ACE Captives can be robbed by anyone, also in a vehicle. ACE surrender, tying and escorting leave the sack on the carrier's back.
- If the sack entity is deleted or falls under the terrain, it comes back at its last position.

Full plan: see the project owner's plan document. Values marked (proposed) there are marked the same in `GRAD_SITM_Config.c`.

## Five days

| Day | Done when |
|---|---|
| 1 | Santa spawns with the sack on his back on a dedicated server |
| 2 | Every row of the drop table works with 2 clients |
| 3 | Each of the 4 win conditions ends a match |
| 4 | One full match setup (points, exfils, gear, vehicles, snow, messages) |
| 5 | Playtest with 10+, fix, balance, Workshop upload |

Cut order if short: present prop, parked cars, map circles, snow on the ground.

## Santa's shout (HO HO HO)

Replaces the timed sack signals of Santa's team (a hunter who carries the sack still gives the timed signals).

- Every 60 s Santa shouts (one of three HO HO HO recordings, picked at random). Audible within 10 km (louder close by: near / mid / far versions of each recording), a map marker on every client that is only accurate to 500 m, and a **red flare** fired straight up from Santa (`GRAD_SITM_Assets.SHOUT_FLARE`: the vanilla red 40 mm flare `FlareEffect_40mm_M126A1_Red`, with `FlareStarParachute_M126A1_red` as fallback).
- Santa can shout on purpose (key **U**, 10 s cooldown) to time the reveal. The automatic timer then starts again from 60 s.
- Santa can hold the shout back (key **Y**, toggle). That freezes the countdown for at most 60 s, drains his stamina and plays a suppress sound (audible within 100 m). When the 60 s are up or his stamina is gone, the shout is **released** automatically (its own release sound, marker, flare) and the countdown starts again. Pressing Y again also releases the shout (holding back only postpones it, it never cancels it). After it ends a cooldown as long as the time used follows.

### Dropped-sack flares
While the sack lies on the ground and the hunt is running, it shoots a flare straight up every 20 s (`GRAD_SITM_Config.SACK_FLARE_INTERVAL_S`), starting 20 s after the drop and stopping when someone picks it up. The prefab is `GRAD_SITM_Assets.SACK_FLARE`; if that is empty, `SHOUT_FLARE` is used. `SACK_FLARE` is empty, so the shout flare is used; set it for a different one. Shared code: `Scripts/Game/GRAD_SITM/Info/GRAD_SITM_Flare.c`.
- A bar at the bottom centre of Santa's screen (with the seconds next to it) shows the time until the next automatic shout (orange while holding back). It runs from the start of the head start ("HEAD START, FIRST HO HO HO IN ..."); nothing is shouted or held back during the head start, the first shout comes 60 s after the hunt begins.
- Sack keys: drop **.** (period), take **,** (comma). Moved off K and O because vanilla uses them for the compass and the watch.
- Sounds: `Sounds/Santa_*.wav|acp` are made from `santa_hoho_1..3`, `santa_hoho_release` and `santa_suppress_1..2` (mono, with quieter and duller Mid and Far copies). To change a recording, replace the Near wav and regenerate the Mid and Far copies (quieter, low-passed).
- Tuning: `GRAD_SITM_Config.SHOUT_*`.


## Santa's partner
- After every side delivery Santa may name one hunter side or nobody. Only the named side is told; a replaced side is not.
- A dialog with buttons opens by itself (`Configs/UI/GRAD_SITM_PartnerDialog.conf`). After "Later", the action "Choose your partner" at a present opens it again. There are no hotkeys.
- The latest choice counts. The choice stays open until the next delivery and does not add up; not choosing keeps the current partner.
- If Santa's team wins, the partner shares the win, otherwise Santa wins alone.
- Every present has a name tag anyone can read (action "Read the name tag"). All of them show the current partner, or "no team named".
- Code: `GameMode/GRAD_SITM_Alliance.c`, `Objectives/GRAD_SITM_NameTagAction.c`.

## Music, ambient cars, gear (latest changes)
- **Music at the huts:** every hut that is in use plays one of three Christmas songs (random per hut and match, `GRAD_SITM_DeliveryComponent.m_iSong`, replicated). The songs are `Sounds/Music/Santa_Song1-3` (Peace of Christmas, Room by the Fire, More Than Santa Knows; mono 32 kHz wav converted from the mp3s). Each `.acp` loops forever, is 3D and fades out towards 300 m (`innerRange 30`, `outerRange 300`, `volume_dB -4`). Every client starts a song when the local player is within 320 m and stops it beyond 380 m. Hidden huts are silent. Delete `resourceDatabase.rdb` / reload Workbench once so the new wav / acp files register.
- **Ambient cars:** `GRAD_SITM_AmbientVillageCars` drops `AMBIENT_VILLAGE_CARS` (60) civilian cars at random at the side of roads in villages (a point counts as a village with at least 6 buildings within 80 m of a road point). Every village found gets at least 2 cars. Types are mixed: 6 model families (Skoda 105, S1203, UAZ-452, UAZ-469, V2101 in 9 colours, T601), drawn from a shuffled bag. `AmbientCarSpot` garage spots still work on top. Log: "GRAD_SITM Village cars: ...".
- **Hunter gear:** US, Mafia and Rebels all carry the same weapons (M16A2 / M16A2 carbine, M9 pistol, 5.56 mags); only the uniforms differ.
- **Exfils:** every hunter side can use every exfil point; the side holding the sack gets one task per point ("Exfil 1" to "Exfil 5") and may go to any of them. The timer counts for the point nearest the sack; one that already runs stays counted until it resets.
- **Debug:** delivery hold is 30 s on a server (`SIDE_HOLD_SECONDS`, `FINAL_HOLD_SECONDS`, and the `Duration` of `GRAD_SITM_ServerDeliveryAction` in both delivery prefabs; set those back to 20 / 90 for real matches) and 5 s alone in the Workbench. After the final delivery the victory is declared 5 s later.
- **Uniforms (same weapons, different look):** BLUFOR (special forces) = US BDU, PASGT helmet, ALICE vest, fingerless leather gloves. OPFOR (mafia slot) = tracksuits (8 jackets x 8 pants from ClassicTracksuits) with flat cap / black beanie / ushanka and wool gloves. INDFOR (rebels slot) = civilian clothes (denim jackets, raincoats, turtlenecks, cotton shirts, work trousers), knitted / trucker / flat caps, wool gloves, no vests. Edit `Configs/Gearscripts/SITM_GS_US|MAFIA|FIA.conf` (`m_DefaultClothing`).

## After the first test session
- **Music:** the huts started a new copy of the song every second (`IsSoundPlayed` means "finished"). Fixed.
- **Wake-up:** unconscious players wake up after 10-30 s (`GRAD_SITM_Config.WAKE_UP_*`, `GameMode/GRAD_SITM_WakeUp.c`). Bleeding stops, blood, resilience and ACE vital signs are restored, wounds stay. A downed player can still be killed.
- **Spectators:** the tasks show as map markers on the spectator map (`Info/GRAD_SITM_SpectatorTasks.c`).
- **Circles:** the newest shout and the newest sack signal are red, older ones gray.
- **Unused huts:** hiding now also switches the lamp off and removes the collision (`GRAD_SITM_DeliveryComponent.ApplyHidden`). The delivery prefabs got `Hierarchy` components so the stall and its decoration are attached. The log line "GRAD_SITM Delivery: hut at ... hidden=1, N parts" should show 5 parts and 1 light.
- **Santa's beard:** put on right after COALITION dresses Santa (`GameMode/GRAD_SITM_SantaBeard.c`).

## Explainer video, shot in the game

`Scripts/Game/GRAD_SITM/Info/GRAD_SITM_Explainer.c` is a scripted camera that flies the shot list of
`docs/gemini_video_prompt.md` (title drone, teams, head start, HO HO HO + flare, distant telephoto,
holding the shout back, delivery, sack + exfil, outro) with captions and fades between shots.
It tracks the live match (Santa, a hut, an exfil), so stage a match and record with OBS.

- **HOME**: start / stop the camera. **END**: skip to the next shot (both rebindable in the key binding menu).
- Local to the machine that presses it; the Santa countdown bar is hidden while it runs.
- The shots that make Santa shout / hold back only work on the server or listen-server host, and only after the
  head start (shouts do not run before it). Start the camera when the head start is over, with Santa present.
- Shot offsets live in `BuildShots()`; expect to tune them after the first take. Captions use the config values
  (head start, shout interval, hold times).
- Not compiled yet; the camera calls follow the tunnel tour camera of the EoH mod.
