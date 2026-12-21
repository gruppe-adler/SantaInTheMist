//------------------------------------------------------------------------------------------------
class GRAD_SITM_GameModeComponentClass : ScriptComponentClass
{
}

//------------------------------------------------------------------------------------------------
//! Phases, match timer, sack signals, exfil checks and win conditions. Sits on the COALITION Lobby
//! game-mode entity (COA_Lobby). The server decides everything; clients only read replicated state.
//!
//! Flow so far (day 1):
//!  WAITING     COALITION briefing, slotting and its own freeze time (safestart). Nothing of ours runs.
//!  HEAD_START  freeze over: the sack is spawned and put on Santa's back. 60 s.
//!  HUNT        the 60 minute clock runs. (Deliveries, signals, exfil and win checks follow on days 2-3.)
//!  ENDED       COALITION went to its after action report.
//!
//! NOT COMPILED YET (written without Workbench). Follows GRAD_Endgame_GameModeComponent.
class GRAD_SITM_GameModeComponent : ScriptComponent
{
	[RplProp(onRplName: "OnPhaseReplicated")]
	protected GRAD_SITM_EPhase m_ePhase = GRAD_SITM_EPhase.WAITING;

	//! End of the current timed phase (head start, then the 60 minute hunt).
	[RplProp()]
	protected WorldTimestamp m_PhaseEndTs;

	[RplProp()]
	protected GRAD_SITM_EWinReason m_eWinReason = GRAD_SITM_EWinReason.NONE;

	[RplProp()]
	protected GRAD_SITM_ESide m_eWinnerSide = GRAD_SITM_ESide.NONE;

	//! Number of side deliveries done. Final delivery opens at GRAD_SITM_Config.SIDE_DELIVERIES_NEEDED.
	[RplProp()]
	protected int m_iDeliveries;

	//! Server: last hunter side that carried the sack. Decides the win on timeout, even if the sack
	//! lies on the ground or Santa took it back. NONE = no hunter side ever carried it (shared win).
	protected GRAD_SITM_ESide m_eLastHunterCarrier = GRAD_SITM_ESide.NONE;

	//! Server: the spawned sack entity of this match.
	protected IEntity m_Sack;
	protected vector m_vLastSackPos;   //!< where the sack was last seen, zero before it was spawned

	protected ref GRAD_SITM_WakeUp m_WakeUp = new GRAD_SITM_WakeUp();                     //!< server
	protected ref GRAD_SITM_SpectatorTasks m_SpectatorTasks = new GRAD_SITM_SpectatorTasks();   //!< every machine with a screen

	protected bool m_bFreezeWasActive;   //!< COALITION's safestart has actually switched on
	protected int m_iFreezeWaitTicks;    //!< seconds spent waiting for it to switch on

	// Match state (server only)
	protected int m_iHuntTicks;                 //!< seconds since the hunt began
	protected bool m_bFinalDelivered;           //!< the Santa team finished the final delivery (win condition 1)
	protected int m_iFinalDeliveredTicks;       //!< seconds since then, the victory is declared after a moment
	protected GRAD_SITM_ESide m_eExfilWinner = GRAD_SITM_ESide.NONE;   //!< a hunter side held its exfil (win condition 2)
	protected bool m_bSidesArmed;               //!< at least two sides had living players when the hunt began
	protected GRAD_SITM_ESide m_eSingleSide = GRAD_SITM_ESide.NONE;    //!< the only side alive right now
	protected int m_iSingleSideTicks;           //!< seconds it has been the only side alive
	protected ref map<int, vector> m_mHeadStartPos = new map<int, vector>();   //!< hunter start positions at head start
	protected ref set<int> m_aEarlyMoveAnnounced = new set<int>();            //!< hunters already announced for moving early

	protected const int TICK_MS = 1000;
	protected const int AFTER_ACTION_DELAY_MS = 10000;   //!< match end -> COALITION's after action screen

	protected static GRAD_SITM_GameModeComponent s_Instance;

	protected ref ScriptInvoker m_OnPhaseChanged = new ScriptInvoker();   //!< (GRAD_SITM_EPhase oldPhase, GRAD_SITM_EPhase newPhase)

	//------------------------------------------------------------------------------------------------
	static GRAD_SITM_GameModeComponent GetInstance()
	{
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	GRAD_SITM_EPhase GetPhase()
	{
		return m_ePhase;
	}

	//------------------------------------------------------------------------------------------------
	ScriptInvoker GetOnPhaseChanged()
	{
		return m_OnPhaseChanged;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a hunter side picked the sack up. Remember it for the timeout rule.
	void NotifyHunterCarried(GRAD_SITM_ESide side)
	{
		if (!Replication.IsServer())
			return;
		m_eLastHunterCarrier = side;
	}

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		s_Instance = this;

		if (!System.IsConsoleApp() && GetGame().InPlayMode())
			m_SpectatorTasks.Start();

		if (!Replication.IsServer())
			return;

		COA_Gamemode gamemode = COA_Gamemode.Cast(owner);
		if (!gamemode)
		{
			Print("GRAD_SITM: GRAD_SITM_GameModeComponent must sit on the COA_Gamemode entity (COA_Lobby).", LogLevel.ERROR);
			return;
		}

		gamemode.GetOnStateChanged().Insert(OnCoalitionStateChanged);
		Print("GRAD_SITM: game mode component ready, waiting for COALITION state GAME.");
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		GetGame().GetCallqueue().Remove(WaitForFreezeEnd);
		GetGame().GetCallqueue().Remove(EndHeadStart);
		GetGame().GetCallqueue().Remove(ServerTick);
		GetGame().GetCallqueue().Remove(AdvanceToAfterAction);
		m_SpectatorTasks.Stop();
		if (s_Instance == this)
			s_Instance = null;
		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnPhaseReplicated()
	{
		// TODO client side reaction (HUD, sounds, head start notice)
	}

	//------------------------------------------------------------------------------------------------
	//! COALITION changed its state (briefing, slotting, game, AAR).
	protected void OnCoalitionStateChanged()
	{
		COA_Gamemode gamemode = COA_Gamemode.Cast(GetOwner());
		if (!gamemode)
			return;

		switch (gamemode.m_GamemodeState)
		{
			case COA_EGamemodeState.GAME:
			{
				if (m_ePhase != GRAD_SITM_EPhase.WAITING)
					break;

				// Our head start begins when COALITION's freeze time is over, not at once.
				m_bFreezeWasActive = false;
				m_iFreezeWaitTicks = 0;
				GetGame().GetCallqueue().Remove(WaitForFreezeEnd);
				GetGame().GetCallqueue().CallLater(WaitForFreezeEnd, 1000, true);
				Print("GRAD_SITM: COALITION state GAME, waiting for the freeze time to end.");
				break;
			}

			case COA_EGamemodeState.AAR:
			{
				if (m_ePhase != GRAD_SITM_EPhase.ENDED)
					SetPhase(GRAD_SITM_EPhase.ENDED);
				break;
			}

			case COA_EGamemodeState.SLOTTING:
			{
				ResetForNewRound();
				break;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server, once a second after the game started: when COALITION's freeze time is over, start the
	//! head start. COALITION switches safestart on a moment after the state flips, so "not active
	//! yet" must not be mistaken for "already over" (same latch as Endgame).
	protected void WaitForFreezeEnd()
	{
		if (m_ePhase != GRAD_SITM_EPhase.WAITING)
		{
			GetGame().GetCallqueue().Remove(WaitForFreezeEnd);
			return;
		}

		COA_SafestartManager safestartManager = COA_SafestartManager.GetInstance();
		bool freezeOver = true;
		if (safestartManager)
		{
			if (!m_bFreezeWasActive)
			{
				if (safestartManager.GetSafestartStatus())
				{
					m_bFreezeWasActive = true;
					freezeOver = false;
				}
				else
				{
					m_iFreezeWaitTicks++;
					freezeOver = m_iFreezeWaitTicks >= GRAD_SITM_Config.FREEZE_WAIT_MAX_SECONDS;   // never switched on: no freeze time
				}
			}
			else
			{
				freezeOver = !safestartManager.GetSafestartStatus();
			}
		}

		if (!freezeOver)
			return;

		GetGame().GetCallqueue().Remove(WaitForFreezeEnd);
		StartHeadStart();
	}

	//------------------------------------------------------------------------------------------------
	protected void StartHeadStart()
	{
		SetPhase(GRAD_SITM_EPhase.HEAD_START, GRAD_SITM_Config.HEAD_START_SECONDS);
		Print(string.Format("GRAD_SITM: head start begins (%1 s).", GRAD_SITM_Config.HEAD_START_SECONDS));

		// Santa's countdown bar runs from the first second. No shout comes before the hunt starts.
		GRAD_SITM_SantaShout.ServerStart();

		// Deliveries first: ServerSelectPoints resets the task service (all tasks of the mode), so the
		// sack must not have created its task yet. It also starts the exfil manager.
		ConnectObjectiveManagers();
		GRAD_SITM_DeliveryManager.ServerSelectPoints();
		GRAD_SITM_AmbientCarSpotComponent.ServerSpawnAll();
		GRAD_SITM_StartAmmo.ServerFill();
		GiveSackToSanta();
		RememberHunterStarts();
		GRAD_SITM_Messages.Send(GRAD_SITM_EMessage.HEAD_START_BEGIN);

		GetGame().GetCallqueue().Remove(EndHeadStart);
		GetGame().GetCallqueue().CallLater(EndHeadStart, GRAD_SITM_Config.HEAD_START_SECONDS * 1000, false);

		GetGame().GetCallqueue().Remove(ServerTick);
		GetGame().GetCallqueue().CallLater(ServerTick, TICK_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void EndHeadStart()
	{
		if (m_ePhase != GRAD_SITM_EPhase.HEAD_START)
			return;

		m_iHuntTicks = 0;
		m_iSingleSideTicks = 0;
		m_eSingleSide = GRAD_SITM_ESide.NONE;

		// "Only one side alive" can only end the match if at least two sides started with players,
		// so a solo test does not end at once.
		array<int> alive = {0, 0, 0, 0, 0};
		CountAliveBySide(alive);
		int sidesAlive;
		for (int i = 1; i < alive.Count(); i++)
		{
			if (alive[i] > 0)
				sidesAlive++;
		}
		m_bSidesArmed = sidesAlive >= 2;

		SetPhase(GRAD_SITM_EPhase.HUNT, GRAD_SITM_Config.MATCH_SECONDS);
		GRAD_SITM_Markers.ServerStart();
		GRAD_SITM_Messages.Send(GRAD_SITM_EMessage.HEAD_START_END);
		Print(string.Format("GRAD_SITM: head start over, the hunt begins (%1 s, %2 sides with living players).", GRAD_SITM_Config.MATCH_SECONDS, sidesAlive));
	}

	//------------------------------------------------------------------------------------------------
	//! Server: set the phase. \param[in] durationSeconds time limit of the phase, 0 = none.
	void SetPhase(GRAD_SITM_EPhase phase, int durationSeconds = 0)
	{
		if (!Replication.IsServer() || phase == m_ePhase)
			return;

		GRAD_SITM_EPhase oldPhase = m_ePhase;
		m_ePhase = phase;

		ChimeraWorld world = GetGame().GetWorld();
		if (world && durationSeconds > 0)
			m_PhaseEndTs = world.GetServerTimestamp().PlusSeconds(durationSeconds);

		Replication.BumpMe();
		m_OnPhaseChanged.Invoke(oldPhase, phase);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: back to the start for a new round in the same load.
	protected void ResetForNewRound()
	{
		GetGame().GetCallqueue().Remove(WaitForFreezeEnd);
		GetGame().GetCallqueue().Remove(EndHeadStart);
		GetGame().GetCallqueue().Remove(ServerTick);
		GetGame().GetCallqueue().Remove(AdvanceToAfterAction);

		m_iHuntTicks = 0;
		m_bFinalDelivered = false;
		m_iFinalDeliveredTicks = 0;
		m_eExfilWinner = GRAD_SITM_ESide.NONE;
		m_bSidesArmed = false;
		m_eSingleSide = GRAD_SITM_ESide.NONE;
		m_iSingleSideTicks = 0;
		m_mHeadStartPos.Clear();
		m_aEarlyMoveAnnounced.Clear();
		m_WakeUp.Reset();

		if (m_Sack)
			SCR_EntityHelper.DeleteEntityAndChildren(m_Sack);
		m_Sack = null;
		m_vLastSackPos = vector.Zero;

		GRAD_SITM_AmbientCarSpotComponent.ServerClear();

		DisconnectObjectiveManagers();
		GRAD_SITM_Markers.ServerReset();
		GRAD_SITM_SantaShout.ServerReset();
		GRAD_SITM_Alliance.ServerReset();
		GRAD_SITM_DeliveryManager.Reset();

		m_iDeliveries = 0;
		m_eLastHunterCarrier = GRAD_SITM_ESide.NONE;
		m_eWinReason = GRAD_SITM_EWinReason.NONE;
		m_eWinnerSide = GRAD_SITM_ESide.NONE;
		SetPhase(GRAD_SITM_EPhase.WAITING);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: spawn the sack at Santa's feet and put it on his back.
	protected void GiveSackToSanta()
	{
		int playerId;
		IEntity santa = FindSantaCharacter(playerId);
		if (!santa)
		{
			Print("GRAD_SITM: nobody is in the Santa slot (CIV, UNARMED), no sack spawned.", LogLevel.WARNING);
			return;
		}

		GRAD_SITM_SackComponent sack = SpawnSack(santa.GetOrigin());
		if (!sack)
			return;

		if (sack.ServerGiveToCharacter(santa))
			Print(string.Format("GRAD_SITM: sack given to player %1 (Santa).", playerId));
		else
			Print(string.Format("GRAD_SITM: could not attach the sack to player %1.", playerId), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: spawn the sack entity. Null (and logged) if that fails.
	protected GRAD_SITM_SackComponent SpawnSack(vector pos)
	{
		Resource resource = Resource.Load(GRAD_SITM_Assets.SACK_PREFAB);
		if (!resource || !resource.IsValid())
		{
			Print("GRAD_SITM: sack prefab does not load: " + GRAD_SITM_Assets.SACK_PREFAB, LogLevel.ERROR);
			return null;
		}

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform[3] = pos;

		m_Sack = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
		if (!m_Sack)
		{
			Print("GRAD_SITM: the sack prefab did not spawn.", LogLevel.ERROR);
			return null;
		}

		m_vLastSackPos = pos;

		GRAD_SITM_SackComponent sack = GRAD_SITM_SackComponent.Cast(m_Sack.FindComponent(GRAD_SITM_SackComponent));
		if (!sack)
			Print("GRAD_SITM: the spawned sack has no GRAD_SITM_SackComponent.", LogLevel.ERROR);

		return sack;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the sack is deleted together with what it hangs on (a removed character or vehicle).
	//! A new one then lies where the old one was last seen, so the match cannot lose it.
	protected void KeepSackAlive()
	{
		if (m_Sack)
		{
			m_vLastSackPos = m_Sack.GetOrigin();
			return;
		}

		if (m_vLastSackPos == vector.Zero)
			return;

		Print(string.Format("GRAD_SITM: the sack entity is gone, spawning a new one at %1.", m_vLastSackPos.ToString()), LogLevel.WARNING);
		GRAD_SITM_SackComponent sack = SpawnSack(m_vLastSackPos);
		if (sack)
			sack.ServerRestore(m_vLastSackPos);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the character in the Santa slot (CIV side, UNARMED role). Null if the slot is empty.
	//! With GRAD_SITM_Config.DEBUG_SACK_TO_ANY_PLAYER the first slotted player stands in (testing).
	protected IEntity FindSantaCharacter(out int playerId)
	{
		COA_SlottingManager slottingManager = COA_SlottingManager.GetInstance();
		if (!slottingManager)
			return null;

		IEntity fallback;
		int fallbackPlayerId;

		array<int> slotIds = slottingManager.GetAllSlotIds();
		foreach (int slotId : slotIds)
		{
			COA_SlotData slotData = slottingManager.GetSlotData(slotId);
			if (!slotData)
				continue;

			int slotPlayerId = slotData.GetSlotCurrentPlayerId();
			if (slotPlayerId <= 0)
				continue;

			IEntity character = GetGame().GetPlayerManager().GetPlayerControlledEntity(slotPlayerId);
			if (!character)
				continue;

			if (slotData.GetSlotFactionKey() == "CIV" && slotData.GetSlotRole() == COA_EGearRole.UNARMED)
			{
				playerId = slotPlayerId;
				return character;
			}

			if (!fallback)
			{
				fallback = character;
				fallbackPlayerId = slotPlayerId;
			}
		}

		if (GRAD_SITM_Config.DEBUG_SACK_TO_ANY_PLAYER && fallback)
		{
			Print("GRAD_SITM: DEBUG, no Santa slot taken, the sack goes to the first slotted player.", LogLevel.WARNING);
			playerId = fallbackPlayerId;
			return fallback;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	// MATCH TICK AND WIN CONDITIONS
	//------------------------------------------------------------------------------------------------

	//------------------------------------------------------------------------------------------------
	//! Server: once a second from the head start until the match ends.
	//! Win conditions are checked in the plan's priority order, so two of them in the same second
	//! resolve the same way every time: 1 final delivery, 2 exfil, 3 last side alive, 4 timeout.
	protected void ServerTick()
	{
		if (m_ePhase == GRAD_SITM_EPhase.HEAD_START || m_ePhase == GRAD_SITM_EPhase.HUNT)
		{
			m_WakeUp.Tick();
			KeepSackAlive();
		}

		if (m_ePhase == GRAD_SITM_EPhase.HEAD_START)
		{
			CheckEarlyMovers();
			return;
		}

		if (m_ePhase != GRAD_SITM_EPhase.HUNT)
			return;

		m_iHuntTicks++;

		int remaining = GRAD_SITM_Config.MATCH_SECONDS - m_iHuntTicks;
		if (remaining == GRAD_SITM_Config.WARN_MINUTES_A * 60)
			GRAD_SITM_Messages.Send(GRAD_SITM_EMessage.MINUTES_LEFT, GRAD_SITM_Config.WARN_MINUTES_A);
		else if (remaining == GRAD_SITM_Config.WARN_MINUTES_B * 60)
			GRAD_SITM_Messages.Send(GRAD_SITM_EMessage.MINUTES_LEFT, GRAD_SITM_Config.WARN_MINUTES_B);

		if (m_bFinalDelivered)
		{
			// The win is certain (nothing else is checked any more), declared a moment later.
			m_iFinalDeliveredTicks++;
			if (m_iFinalDeliveredTicks > GRAD_SITM_Config.FINAL_VICTORY_DELAY_SECONDS)
				EndMatch(GRAD_SITM_EWinReason.FINAL_DELIVERY, GRAD_SITM_ESide.SANTA);
			return;
		}

		if (m_eExfilWinner != GRAD_SITM_ESide.NONE)
		{
			EndMatch(GRAD_SITM_EWinReason.EXFIL, m_eExfilWinner);
			return;
		}

		if (CheckLastSideAlive())
			return;

		if (m_iHuntTicks >= GRAD_SITM_Config.MATCH_SECONDS)
		{
			// An exfil that is running at minute 60 may still finish (decided).
			if (GRAD_SITM_Config.EXFIL_MAY_FINISH_AFTER_TIMEOUT && IsExfilRunning())
				return;

			// The last hunter side that carried the sack wins, even if the sack lies on the ground
			// or Santa took it back. NONE = no hunter side ever carried it: all three hunters share.
			EndMatch(GRAD_SITM_EWinReason.TIMEOUT, m_eLastHunterCarrier);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server: called by the delivery code when the final present is delivered.
	void ReportFinalDelivered()
	{
		if (!Replication.IsServer())
			return;
		m_bFinalDelivered = true;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: called by the exfil code when a hunter side held its exfil long enough.
	void ReportExfilCompleted(GRAD_SITM_ESide side)
	{
		if (!Replication.IsServer() || !GRAD_SITM_Sides.IsHunter(side))
			return;

		if (m_eExfilWinner == GRAD_SITM_ESide.NONE)
			m_eExfilWinner = side;
	}

	//------------------------------------------------------------------------------------------------
	//! True while any side's exfil timer is running (including its 40 s grace time).
	protected bool IsExfilRunning()
	{
		return GRAD_SITM_ExfilManager.IsAnyExfilRunning();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: listen to the delivery and exfil managers. Remove first so it never doubles up.
	protected void ConnectObjectiveManagers()
	{
		DisconnectObjectiveManagers();
		GRAD_SITM_DeliveryManager.GetOnFinalDelivered().Insert(OnFinalDeliveredEvent);
		GRAD_SITM_DeliveryManager.GetOnDelivery().Insert(OnDeliveryEvent);
		GRAD_SITM_ExfilManager.GetOnCompleted().Insert(OnExfilCompletedEvent);
	}

	//------------------------------------------------------------------------------------------------
	protected void DisconnectObjectiveManagers()
	{
		GRAD_SITM_DeliveryManager.GetOnFinalDelivered().Remove(OnFinalDeliveredEvent);
		GRAD_SITM_DeliveryManager.GetOnDelivery().Remove(OnDeliveryEvent);
		GRAD_SITM_ExfilManager.GetOnCompleted().Remove(OnExfilCompletedEvent);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnFinalDeliveredEvent()
	{
		ReportFinalDelivered();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnDeliveryEvent(int deliveriesDone, bool isFinal)
	{
		m_iDeliveries = deliveriesDone;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnExfilCompletedEvent(int sideValue)
	{
		GRAD_SITM_ESide side = sideValue;
		ReportExfilCompleted(side);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: "only one side alive for 10 s". An unconscious player is alive (COALITION marks a
	//! slot dead only when its character is killed). Returns true if the match ended.
	protected bool CheckLastSideAlive()
	{
		if (!m_bSidesArmed)
			return false;

		array<int> alive = {0, 0, 0, 0, 0};
		CountAliveBySide(alive);

		int sidesAlive;
		int onlyIndex;
		for (int i = 1; i < alive.Count(); i++)
		{
			if (alive[i] > 0)
			{
				sidesAlive++;
				onlyIndex = i;
			}
		}

		if (sidesAlive == 0)
		{
			// Everybody is dead at once: nobody wins.
			EndMatch(GRAD_SITM_EWinReason.LAST_SIDE_ALIVE, GRAD_SITM_ESide.NONE);
			return true;
		}

		if (sidesAlive > 1)
		{
			m_eSingleSide = GRAD_SITM_ESide.NONE;
			m_iSingleSideTicks = 0;
			return false;
		}

		GRAD_SITM_ESide only = onlyIndex;
		if (only != m_eSingleSide)
		{
			m_eSingleSide = only;
			m_iSingleSideTicks = 0;
		}

		m_iSingleSideTicks++;
		if (m_iSingleSideTicks < GRAD_SITM_Config.LAST_SIDE_ALIVE_SECONDS)
			return false;

		EndMatch(GRAD_SITM_EWinReason.LAST_SIDE_ALIVE, only);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: living, slotted players per side. Index = GRAD_SITM_ESide value (0 = NONE is unused).
	protected void CountAliveBySide(notnull array<int> alive)
	{
		COA_SlottingManager slottingManager = COA_SlottingManager.GetInstance();
		if (!slottingManager)
			return;

		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int playerId : players)
		{
			if (!slottingManager.IsPlayerInASlot(playerId) || slottingManager.IsPlayerConsideredDead(playerId))
				continue;

			int side = GRAD_SITM_Sides.FromPlayer(playerId);
			if (side > 0 && side < alive.Count())
				alive[side] = alive[side] + 1;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server: remember where every hunter stands when the head start begins.
	protected void RememberHunterStarts()
	{
		m_mHeadStartPos.Clear();
		m_aEarlyMoveAnnounced.Clear();

		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int playerId : players)
		{
			if (!GRAD_SITM_Sides.IsHunter(GRAD_SITM_Sides.FromPlayer(playerId)))
				continue;

			IEntity character = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId);
			if (character)
				m_mHeadStartPos.Set(playerId, character.GetOrigin());
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server, during the head start: a hunter who leaves their start by more than 100 m is announced
	//! to everyone, without a name (once per hunter).
	protected void CheckEarlyMovers()
	{
		foreach (int playerId, vector start : m_mHeadStartPos)
		{
			if (m_aEarlyMoveAnnounced.Contains(playerId))
				continue;

			IEntity character = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId);
			if (!character)
				continue;

			if (vector.Distance(character.GetOrigin(), start) > GRAD_SITM_Config.HEAD_START_MOVE_ALERT_M)
			{
				m_aEarlyMoveAnnounced.Insert(playerId);
				GRAD_SITM_Messages.Send(GRAD_SITM_EMessage.HUNTER_MOVED_EARLY);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server: end the match. \param[in] winner the winning side. NONE with TIMEOUT = all hunters share
	//! the win; NONE with LAST_SIDE_ALIVE = nobody left.
	void EndMatch(GRAD_SITM_EWinReason reason, GRAD_SITM_ESide winner)
	{
		if (!Replication.IsServer() || m_ePhase == GRAD_SITM_EPhase.ENDED)
			return;

		GetGame().GetCallqueue().Remove(ServerTick);
		GetGame().GetCallqueue().Remove(EndHeadStart);
		GRAD_SITM_Markers.ServerStop();
		GRAD_SITM_SantaShout.ServerStop();

		m_eWinReason = reason;
		m_eWinnerSide = winner;
		SetPhase(GRAD_SITM_EPhase.ENDED);

		GRAD_SITM_Messages.Send(GRAD_SITM_EMessage.MATCH_END, reason);
		GRAD_SITM_Alliance.ServerMatchEnded(winner);
		Print(string.Format("GRAD_SITM: match over, reason %1, winner %2.", typename.EnumToString(GRAD_SITM_EWinReason, reason), typename.EnumToString(GRAD_SITM_ESide, winner)));

		// With the replay on, its manager plays it at once and calls AdvanceToAfterAction() when it
		// is over. Without it, winner and reason stay visible for a moment before that screen.
		int delayMs = AFTER_ACTION_DELAY_MS;
		GRAD_SITM_ReplayManager replayManager = GRAD_SITM_ReplayManager.GetInstance();
		if (replayManager && replayManager.HandlesAfterAction())
			delayMs = GRAD_SITM_Config.REPLAY_FALLBACK_SECONDS * 1000;

		GetGame().GetCallqueue().Remove(AdvanceToAfterAction);
		GetGame().GetCallqueue().CallLater(AdvanceToAfterAction, delayMs, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: move COALITION on to its after-action screen (after the replay, or 10 s after the end).
	void AdvanceToAfterAction()
	{
		COA_Gamemode gamemode = COA_Gamemode.Cast(GetOwner());
		if (gamemode && gamemode.m_GamemodeState == COA_EGamemodeState.GAME)
			gamemode.AdvanceGamemodeState(true);
	}
}
