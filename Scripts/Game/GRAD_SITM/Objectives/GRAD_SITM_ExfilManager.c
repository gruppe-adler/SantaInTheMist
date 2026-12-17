//------------------------------------------------------------------------------------------------
//! Match-wide exfil logic. Server only. Small API for the game mode (all static):
//!
//!   GRAD_SITM_ExfilManager.Reset()               new round (also called by DeliveryManager.Reset/ServerSelectPoints)
//!   GRAD_SITM_ExfilManager.ServerStart()         starts the 1 s tick and hooks the sack. Called by
//!                                                GRAD_SITM_DeliveryManager.ServerSelectPoints, so the game mode
//!                                                does not have to call it.
//!   GRAD_SITM_ExfilManager.IsAnyExfilRunning()   an exfil timer is running and unfinished (an exfil
//!                                                running at minute 60 may still finish)
//!   GRAD_SITM_ExfilManager.GetOnCompleted()      ScriptInvoker (GRAD_SITM_ESide winningSide), fires once
//!
//! Rules:
//!  - "Holder" = the hunter side that carried the sack last. A pickup by a hunter side makes that
//!    side the holder. All exfil points are shared by the hunter sides: the holder gets one task per
//!    point (for its faction only) and may take the sack to any of them. A pickup by another side or by
//!    Santa's team ends the old holder's progress (tasks gone, EXFIL_RESET if its timer was running).
//!    A dropped sack keeps its holder: the side still has the exfil tasks, and its timer can keep
//!    running while the sack lies in the radius and the side outnumbers the others.
//!  - Each second, for the exfil the sack is nearest to: control = the sack is within EXFIL_RADIUS_M of the exfil
//!    AND the holder has more living players within that radius than every other side (Santa's team
//!    counts as a side). With control the timer runs (EXFIL_HOLD_SECONDS); without it, it pauses and
//!    is lost after EXFIL_RESET_AFTER_LOST_S.
//!  - EXFIL_STARTED is sent when a timer starts (also after a reset), EXFIL_RESET when progress is lost.
//!
//! NOT COMPILED YET (written without Workbench).
class GRAD_SITM_ExfilManager
{
	protected static ref GRAD_SITM_ExfilManager s_Instance;

	protected static const int TICK_MS = 1000;

	protected ref ScriptInvoker m_OnCompleted = new ScriptInvoker();   //!< (GRAD_SITM_ESide winningSide)

	protected GRAD_SITM_SackComponent m_Sack;          //!< the sack whose invokers we are hooked to
	protected GRAD_SITM_ESide m_eHolder = GRAD_SITM_ESide.NONE;
	protected bool m_bActive;                          //!< ticking
	protected bool m_bFinished;                        //!< an exfil completed this round

	//------------------------------------------------------------------------------------------------
	protected static GRAD_SITM_ExfilManager GetInstance()
	{
		if (!s_Instance)
			s_Instance = new GRAD_SITM_ExfilManager();
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	// Public API (static)
	//------------------------------------------------------------------------------------------------

	static void Reset()
	{
		GetInstance().DoReset();
	}

	//------------------------------------------------------------------------------------------------
	static void ServerStart()
	{
		GetInstance().DoStart();
	}

	//------------------------------------------------------------------------------------------------
	static bool IsAnyExfilRunning()
	{
		return GetInstance().DoIsAnyRunning();
	}

	//------------------------------------------------------------------------------------------------
	static ScriptInvoker GetOnCompleted()
	{
		return GetInstance().m_OnCompleted;
	}

	//------------------------------------------------------------------------------------------------
	// Implementation
	//------------------------------------------------------------------------------------------------

	protected void DoReset()
	{
		GetGame().GetCallqueue().Remove(Tick);
		Unhook();
		m_eHolder = GRAD_SITM_ESide.NONE;
		m_bActive = false;
		m_bFinished = false;

		if (!Replication.IsServer())
			return;

		// The tasks themselves are deleted by GRAD_SITM_TaskService.Reset (DeliveryManager.Reset).
		foreach (GRAD_SITM_ExfilComponent exfil : GRAD_SITM_ExfilComponent.GetAll())
			exfil.ServerResetRound();
	}

	//------------------------------------------------------------------------------------------------
	protected void DoStart()
	{
		if (!Replication.IsServer())
			return;

		DoReset();
		m_bActive = true;
		SyncSack();
		GetGame().GetCallqueue().CallLater(Tick, TICK_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected bool DoIsAnyRunning()
	{
		foreach (GRAD_SITM_ExfilComponent exfil : GRAD_SITM_ExfilComponent.GetAll())
		{
			if (exfil.IsTimerRunning())
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The exfil the timer counts for now, the same choice for every side: the one whose timer is
	//! running stays the one; otherwise the one nearest to the sack (or to the world origin if there is
	//! no sack yet).
	protected GRAD_SITM_ExfilComponent FindExfil()
	{
		vector from;
		if (m_Sack)
			from = m_Sack.GetOwner().GetOrigin();

		GRAD_SITM_ExfilComponent best;
		float bestDistance = float.MAX;
		foreach (GRAD_SITM_ExfilComponent exfil : GRAD_SITM_ExfilComponent.GetAll())
		{
			if (exfil.IsTimerRunning())
				return exfil;

			float distance = GRAD_SITM_DeliveryComponent.DistanceOnGround(from, exfil.GetOwner().GetOrigin());
			if (distance < bestDistance)
			{
				bestDistance = distance;
				best = exfil;
			}
		}
		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: every exfil loses its progress (the holder changed). True if one was running.
	protected bool ClearProgress()
	{
		bool wasRunning;
		foreach (GRAD_SITM_ExfilComponent exfil : GRAD_SITM_ExfilComponent.GetAll())
		{
			if (exfil.ServerClearProgress())
				wasRunning = true;
		}
		return wasRunning;
	}

	//------------------------------------------------------------------------------------------------
	//! Hook the sack's pickup event. The sack may be spawned after ServerStart (or replaced in a new
	//! round), so this runs again every tick and follows the current sack instance.
	protected void SyncSack()
	{
		GRAD_SITM_SackComponent current = GRAD_SITM_SackComponent.GetInstance();
		if (current == m_Sack)
			return;

		Unhook();
		m_Sack = current;
		if (!m_Sack)
			return;

		m_Sack.GetOnPickedUp().Insert(OnSackPickedUp);

		// Started late: somebody may carry it already.
		if (m_Sack.IsCarried() && m_Sack.GetCarrierPlayerId() > 0)
			OnSackPickedUp(m_Sack.GetCarrierPlayerId(), false);
	}

	//------------------------------------------------------------------------------------------------
	protected void Unhook()
	{
		if (m_Sack)
			m_Sack.GetOnPickedUp().Remove(OnSackPickedUp);
		m_Sack = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the sack was picked up or handed over (from GRAD_SITM_SackComponent.GetOnPickedUp).
	protected void OnSackPickedUp(int playerId, bool handOver)
	{
		if (!m_bActive || m_bFinished)
			return;

		GRAD_SITM_ESide side = GRAD_SITM_Sides.FromPlayer(playerId);
		GRAD_SITM_ESide newHolder = GRAD_SITM_ESide.NONE;
		if (GRAD_SITM_Sides.IsHunter(side))
			newHolder = side;

		if (newHolder == m_eHolder)
			return;

		// The old holder loses its exfil tasks and its progress.
		if (m_eHolder != GRAD_SITM_ESide.NONE)
		{
			if (ClearProgress())
				GRAD_SITM_Messages.Send(GRAD_SITM_EMessage.EXFIL_RESET);

			RemoveTasks(m_eHolder, -1);
		}

		m_eHolder = newHolder;

		// The new holder gets its own tasks.
		if (m_eHolder != GRAD_SITM_ESide.NONE)
			ShowTasks(m_eHolder);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: one task per exfil point for the side, so the carrier can choose where to go.
	protected void ShowTasks(GRAD_SITM_ESide side)
	{
		array<GRAD_SITM_ExfilComponent> exfils = GRAD_SITM_ExfilComponent.GetAll();
		if (exfils.IsEmpty())
		{
			Print("GRAD_SITM Exfil: no exfil point placed.", LogLevel.ERROR);
			return;
		}

		foreach (int index, GRAD_SITM_ExfilComponent exfil : exfils)
			GRAD_SITM_TaskService.GetInstance().ShowExfilTask(side, index, exfil.GetOwner().GetOrigin());
	}

	//------------------------------------------------------------------------------------------------
	//! Server: remove the side's exfil tasks. keep = number of a task that stays, -1 for none.
	protected void RemoveTasks(GRAD_SITM_ESide side, int keep)
	{
		int count = GRAD_SITM_ExfilComponent.GetAll().Count();
		for (int index = 0; index < count; index++)
		{
			if (index != keep)
				GRAD_SITM_TaskService.GetInstance().RemoveExfilTask(side, index);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server, once per second.
	protected void Tick()
	{
		if (!m_bActive)
		{
			GetGame().GetCallqueue().Remove(Tick);
			return;
		}

		SyncSack();

		if (m_bFinished || m_eHolder == GRAD_SITM_ESide.NONE || !m_Sack)
			return;

		GRAD_SITM_ExfilComponent exfil = FindExfil();
		if (!exfil)
			return;

		vector exfilPos = exfil.GetOwner().GetOrigin();
		bool inControl = false;
		if (GRAD_SITM_DeliveryComponent.DistanceOnGround(m_Sack.GetOwner().GetOrigin(), exfilPos) <= GRAD_SITM_Config.EXFIL_RADIUS_M)
			inControl = HasMostPlayers(m_eHolder, exfilPos);

		GRAD_SITM_EExfilEvent result = exfil.ServerStep(TICK_MS * 0.001, inControl);

		GRAD_SITM_TaskService tasks = GRAD_SITM_TaskService.GetInstance();
		int index = GRAD_SITM_ExfilComponent.GetAll().Find(exfil);
		tasks.SetExfilProgress(m_eHolder, index, exfil.GetProgressFraction());

		if (result == GRAD_SITM_EExfilEvent.STARTED)
		{
			Print(string.Format("GRAD_SITM Exfil: side %1 started its exfil timer.", typename.EnumToString(GRAD_SITM_ESide, m_eHolder)), LogLevel.NORMAL);
			GRAD_SITM_Messages.Send(GRAD_SITM_EMessage.EXFIL_STARTED);
		}
		else if (result == GRAD_SITM_EExfilEvent.RESET)
		{
			Print(string.Format("GRAD_SITM Exfil: side %1 lost its progress.", typename.EnumToString(GRAD_SITM_ESide, m_eHolder)), LogLevel.NORMAL);
			GRAD_SITM_Messages.Send(GRAD_SITM_EMessage.EXFIL_RESET);
		}
		else if (result == GRAD_SITM_EExfilEvent.COMPLETED)
		{
			Print(string.Format("GRAD_SITM Exfil: side %1 completed its exfil.", typename.EnumToString(GRAD_SITM_ESide, m_eHolder)), LogLevel.NORMAL);
			m_bFinished = true;
			tasks.CompleteExfilTask(m_eHolder, index);
			RemoveTasks(m_eHolder, index);
			GetGame().GetCallqueue().Remove(Tick);
			m_OnCompleted.Invoke(m_eHolder);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The side has more living players within the exfil radius than every other side (Santa's team
	//! counts as a side). Players without a slot side or without a living character do not count.
	protected bool HasMostPlayers(GRAD_SITM_ESide side, vector center)
	{
		// counts by side number: 0 NONE, 1 SANTA, 2 SPECIAL_FORCES, 3 MAFIA, 4 REBELS
		array<int> counts = {0, 0, 0, 0, 0};

		PlayerManager playerManager = GetGame().GetPlayerManager();
		array<int> playerIds = {};
		playerManager.GetPlayers(playerIds);
		foreach (int playerId : playerIds)
		{
			IEntity entity = playerManager.GetPlayerControlledEntity(playerId);
			if (!entity)
				continue;

			if (!GRAD_SITM_SackComponent.IsCharacterAlive(entity))
				continue;

			if (GRAD_SITM_DeliveryComponent.DistanceOnGround(entity.GetOrigin(), center) > GRAD_SITM_Config.EXFIL_RADIUS_M)
				continue;

			int playerSide = GRAD_SITM_Sides.FromPlayer(playerId);
			if (playerSide > 0 && playerSide < counts.Count())
				counts[playerSide] = counts[playerSide] + 1;
		}

		int own = counts[side];
		if (own <= 0)
			return false;

		for (int other = 1; other < counts.Count(); other++)
		{
			if (other != side && counts[other] >= own)
				return false;
		}
		return true;
	}
}
