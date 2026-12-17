//------------------------------------------------------------------------------------------------
//! Match-wide delivery logic. Server only. Small API for the game mode (all static):
//!
//!   GRAD_SITM_DeliveryManager.Reset()                new round: forget picks and deliveries, delete
//!                                                    all tasks of the mode (GRAD_SITM_TaskService.Reset),
//!                                                    also resets GRAD_SITM_ExfilManager.
//!   GRAD_SITM_DeliveryManager.ServerSelectPoints()   call ONCE at head start. Picks 6 side points and
//!                                                    1 final point (>= POINT_MIN_SPACING_M apart, best
//!                                                    effort), creates the tasks for all four factions
//!                                                    (the final one stays hidden until the 4th delivery),
//!                                                    and starts GRAD_SITM_ExfilManager (its ticks).
//!   GRAD_SITM_DeliveryManager.GetDeliveriesDone()    side deliveries made so far
//!   GRAD_SITM_DeliveryManager.IsFinalOpen()          the 4th delivery happened, final is open
//!   GRAD_SITM_DeliveryManager.IsFinalDelivered()
//!   GRAD_SITM_DeliveryManager.GetOnFinalDelivered()  ScriptInvoker, no arguments, fires once when the
//!                                                    final point is delivered (Santa's team wins)
//!   GRAD_SITM_DeliveryManager.GetOnDelivery()        ScriptInvoker (int deliveriesDone, bool isFinal)
//!
//! Called by the delivery action (through the point component), not by the game mode:
//!   ServerReportDelivered(point, playerId)
//!
//! Messages: DELIVERY_DONE (arg = deliveries done) after every side delivery, FINAL_DELIVERY_OPEN
//! when the final opens (sent after the 4th DELIVERY_DONE).
//!
//! NOT COMPILED YET (written without Workbench).
class GRAD_SITM_DeliveryManager
{
	protected static ref GRAD_SITM_DeliveryManager s_Instance;

	//! how many random draws the selection tries before it relaxes the spacing rule
	protected static const int SELECTION_ATTEMPTS = 300;

	protected ref ScriptInvoker m_OnFinalDelivered = new ScriptInvoker();   //!< ()
	protected ref ScriptInvoker m_OnDelivery = new ScriptInvoker();         //!< (int deliveriesDone, bool isFinal)

	//! picked side points, in pick order (index = task index); the final point separately
	protected ref array<GRAD_SITM_DeliveryComponent> m_aSidePoints = {};
	protected GRAD_SITM_DeliveryComponent m_FinalPoint;

	protected int m_iDeliveriesDone;
	protected bool m_bFinalOpen;
	protected bool m_bFinalDelivered;

	//------------------------------------------------------------------------------------------------
	protected static GRAD_SITM_DeliveryManager GetInstance()
	{
		if (!s_Instance)
			s_Instance = new GRAD_SITM_DeliveryManager();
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
	static void ServerSelectPoints()
	{
		GetInstance().DoSelectPoints();
	}

	//------------------------------------------------------------------------------------------------
	static int GetDeliveriesDone()
	{
		return GetInstance().m_iDeliveriesDone;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsFinalOpen()
	{
		return GetInstance().m_bFinalOpen;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsFinalDelivered()
	{
		return GetInstance().m_bFinalDelivered;
	}

	//------------------------------------------------------------------------------------------------
	static ScriptInvoker GetOnFinalDelivered()
	{
		return GetInstance().m_OnFinalDelivered;
	}

	//------------------------------------------------------------------------------------------------
	static ScriptInvoker GetOnDelivery()
	{
		return GetInstance().m_OnDelivery;
	}

	//------------------------------------------------------------------------------------------------
	static void ServerReportDelivered(notnull GRAD_SITM_DeliveryComponent point, int playerId)
	{
		GetInstance().DoReportDelivered(point, playerId);
	}

	//------------------------------------------------------------------------------------------------
	// Implementation
	//------------------------------------------------------------------------------------------------

	protected void DoReset()
	{
		m_aSidePoints.Clear();
		m_FinalPoint = null;
		m_iDeliveriesDone = 0;
		m_bFinalOpen = false;
		m_bFinalDelivered = false;

		if (Replication.IsServer())
		{
			foreach (GRAD_SITM_DeliveryComponent point : GRAD_SITM_DeliveryComponent.GetAll())
				point.ServerResetState();

			GRAD_SITM_ExfilManager.Reset();
			GRAD_SITM_TaskService.GetInstance().Reset();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void DoSelectPoints()
	{
		if (!Replication.IsServer())
			return;

		// A new selection always starts clean (also if the game mode forgot to call Reset).
		DoReset();

		array<GRAD_SITM_DeliveryComponent> sidePool = {};
		array<GRAD_SITM_DeliveryComponent> finalPool = {};
		foreach (GRAD_SITM_DeliveryComponent point : GRAD_SITM_DeliveryComponent.GetAll())
		{
			if (point.IsFinal())
				finalPool.Insert(point);
			else
				sidePool.Insert(point);
		}

		if (sidePool.Count() < GRAD_SITM_Config.SIDE_POINTS_PICKED)
			Print(string.Format("GRAD_SITM Delivery: only %1 side points are placed, %2 are needed (at least %3 should be placed). Using all of them.", sidePool.Count(), GRAD_SITM_Config.SIDE_POINTS_PICKED, GRAD_SITM_Config.SIDE_POINTS_PLACED_MIN), LogLevel.WARNING);
		if (finalPool.Count() < GRAD_SITM_Config.FINAL_POINTS_PICKED)
			Print(string.Format("GRAD_SITM Delivery: only %1 final points are placed, %2 are needed (at least %3 should be placed). The game cannot be won by delivery without one.", finalPool.Count(), GRAD_SITM_Config.FINAL_POINTS_PICKED, GRAD_SITM_Config.FINAL_POINTS_PLACED_MIN), LogLevel.ERROR);

		ChoosePoints(sidePool, finalPool);

		GRAD_SITM_TaskService tasks = GRAD_SITM_TaskService.GetInstance();

		// Side points: selected, open, task for everybody.
		for (int i = 0; i < m_aSidePoints.Count(); i++)
		{
			GRAD_SITM_DeliveryComponent side = m_aSidePoints[i];
			side.ServerSetSelected(true, i);
			side.ServerSetOpen(true);
			tasks.ShowDeliveryTask(i, false, side.GetOwner().GetOrigin());
			Print(string.Format("GRAD_SITM Delivery: OPEN side point %1 at %2", i + 1, side.GetOwner().GetOrigin()), LogLevel.NORMAL);
		}

		// Final point: selected but closed, and no task, until the 4th delivery.
		if (m_FinalPoint)
		{
			m_FinalPoint.ServerSetSelected(true, -1);
			Print(string.Format("GRAD_SITM Delivery: final point (closed until the 4th delivery) at %1", m_FinalPoint.GetOwner().GetOrigin()), LogLevel.NORMAL);
		}

		// Huts that are not in use in this match are hidden (also tells nobody which ones are picked,
		// because the picked ones are shown in the task list anyway).
		int hiddenCount;
		foreach (GRAD_SITM_DeliveryComponent hut : GRAD_SITM_DeliveryComponent.GetAll())
		{
			hut.ServerSetHidden(!hut.IsSelected());
			if (!hut.IsSelected())
				hiddenCount++;
		}

		Print(string.Format("GRAD_SITM Delivery: picked %1 side points and %2 final point, %3 unused huts hidden.", m_aSidePoints.Count(), m_FinalPoint != null, hiddenCount), LogLevel.NORMAL);

		GRAD_SITM_ExfilManager.ServerStart();
	}

	//------------------------------------------------------------------------------------------------
	//! Pick the final point and the side points. Random, with at least POINT_MIN_SPACING_M between
	//! any two picked points. Tries SELECTION_ATTEMPTS random orders; keeps the best one. If none
	//! reaches the wanted count, the spacing rule is relaxed (the missing points are the ones
	//! farthest from the picked ones) and a warning is logged.
	protected void ChoosePoints(notnull array<GRAD_SITM_DeliveryComponent> sidePool, notnull array<GRAD_SITM_DeliveryComponent> finalPool)
	{
		int wanted = GRAD_SITM_Config.SIDE_POINTS_PICKED;
		float spacing = GRAD_SITM_Config.POINT_MIN_SPACING_M;

		array<GRAD_SITM_DeliveryComponent> bestSides = {};
		GRAD_SITM_DeliveryComponent bestFinal;
		bool haveBest;

		for (int attempt = 0; attempt < SELECTION_ATTEMPTS; attempt++)
		{
			GRAD_SITM_DeliveryComponent finalPick;
			if (!finalPool.IsEmpty())
				finalPick = finalPool[Math.RandomInt(0, finalPool.Count())];

			array<GRAD_SITM_DeliveryComponent> sides = {};
			array<GRAD_SITM_DeliveryComponent> shuffled = {};
			ShuffleInto(sidePool, shuffled);

			foreach (GRAD_SITM_DeliveryComponent candidate : shuffled)
			{
				if (sides.Count() >= wanted)
					break;

				if (IsFarEnough(candidate, finalPick, sides, spacing))
					sides.Insert(candidate);
			}

			if (!haveBest || sides.Count() > bestSides.Count())
			{
				bestSides.Copy(sides);
				bestFinal = finalPick;
				haveBest = true;
			}

			if (sides.Count() >= wanted || sides.Count() >= sidePool.Count())
				break;
		}

		if (bestSides.Count() < wanted && bestSides.Count() < sidePool.Count())
		{
			Print(string.Format("GRAD_SITM Delivery: could not pick %1 side points %2 m apart from the %3 placed. Relaxing the spacing rule, move or add points.", wanted, spacing, sidePool.Count()), LogLevel.WARNING);
			RelaxFill(sidePool, bestFinal, bestSides, wanted);
		}

		foreach (GRAD_SITM_DeliveryComponent picked : bestSides)
			m_aSidePoints.Insert(picked);
		m_FinalPoint = bestFinal;
	}

	//------------------------------------------------------------------------------------------------
	//! The candidate is at least spacing metres (on the ground) from the final pick and every side pick.
	protected bool IsFarEnough(notnull GRAD_SITM_DeliveryComponent candidate, GRAD_SITM_DeliveryComponent finalPick, notnull array<GRAD_SITM_DeliveryComponent> sides, float spacing)
	{
		vector pos = candidate.GetOwner().GetOrigin();

		if (finalPick && GRAD_SITM_DeliveryComponent.DistanceOnGround(pos, finalPick.GetOwner().GetOrigin()) < spacing)
			return false;

		foreach (GRAD_SITM_DeliveryComponent other : sides)
		{
			if (GRAD_SITM_DeliveryComponent.DistanceOnGround(pos, other.GetOwner().GetOrigin()) < spacing)
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Fill up to wanted with the unpicked points that are farthest from the picked ones, ignoring
	//! the spacing rule. Always ends (at most pool size steps).
	protected void RelaxFill(notnull array<GRAD_SITM_DeliveryComponent> pool, GRAD_SITM_DeliveryComponent finalPick, notnull array<GRAD_SITM_DeliveryComponent> sides, int wanted)
	{
		while (sides.Count() < wanted)
		{
			GRAD_SITM_DeliveryComponent best;
			float bestDistance = -1;

			foreach (GRAD_SITM_DeliveryComponent candidate : pool)
			{
				if (sides.Contains(candidate))
					continue;

				// distance to the nearest picked point (final included)
				float nearest = float.MAX;
				vector pos = candidate.GetOwner().GetOrigin();
				if (finalPick)
					nearest = GRAD_SITM_DeliveryComponent.DistanceOnGround(pos, finalPick.GetOwner().GetOrigin());
				foreach (GRAD_SITM_DeliveryComponent other : sides)
				{
					float distance = GRAD_SITM_DeliveryComponent.DistanceOnGround(pos, other.GetOwner().GetOrigin());
					if (distance < nearest)
						nearest = distance;
				}

				if (nearest > bestDistance)
				{
					bestDistance = nearest;
					best = candidate;
				}
			}

			if (!best)
				return;

			sides.Insert(best);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The source in random order, into target.
	protected void ShuffleInto(notnull array<GRAD_SITM_DeliveryComponent> source, notnull array<GRAD_SITM_DeliveryComponent> target)
	{
		target.Clear();
		array<GRAD_SITM_DeliveryComponent> pool = {};
		pool.Copy(source);

		while (!pool.IsEmpty())
		{
			int at = Math.RandomInt(0, pool.Count());
			target.Insert(pool[at]);
			pool.Remove(at);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a point's hold is complete and the point component checked the carrier.
	protected void DoReportDelivered(notnull GRAD_SITM_DeliveryComponent point, int playerId)
	{
		if (!Replication.IsServer())
			return;

		if (m_bFinalDelivered || !point.IsSelected() || point.IsDelivered() || !point.IsOpenForDelivery())
			return;

		GRAD_SITM_TaskService tasks = GRAD_SITM_TaskService.GetInstance();

		if (point.IsFinal())
		{
			if (!m_bFinalOpen)
				return;

			point.ServerMarkDelivered();
			m_bFinalDelivered = true;
			tasks.CompleteDeliveryTask(0, true);
			Print(string.Format("GRAD_SITM Delivery: FINAL point delivered by player %1.", playerId), LogLevel.NORMAL);
			m_OnDelivery.Invoke(m_iDeliveriesDone, true);
			m_OnFinalDelivered.Invoke();
			return;
		}

		// A side delivery after the final opened cannot happen (those points are closed); be safe.
		if (m_bFinalOpen)
			return;

		point.ServerMarkDelivered();
		m_iDeliveriesDone++;
		tasks.CompleteDeliveryTask(point.GetPickIndex(), false);
		Print(string.Format("GRAD_SITM Delivery: side point %1 delivered by player %2 (%3 done).", point.GetPickIndex(), playerId, m_iDeliveriesDone), LogLevel.NORMAL);

		GRAD_SITM_Messages.Send(GRAD_SITM_EMessage.DELIVERY_DONE, m_iDeliveriesDone);
		m_OnDelivery.Invoke(m_iDeliveriesDone, false);
		GRAD_SITM_Alliance.ServerOpenPick();

		if (m_iDeliveriesDone >= GRAD_SITM_Config.SIDE_DELIVERIES_NEEDED)
			OpenFinal();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the 4th delivery is done. The remaining side points close and their tasks disappear,
	//! the final point opens and its task appears.
	protected void OpenFinal()
	{
		if (m_bFinalOpen)
			return;

		m_bFinalOpen = true;

		GRAD_SITM_TaskService tasks = GRAD_SITM_TaskService.GetInstance();
		foreach (GRAD_SITM_DeliveryComponent side : m_aSidePoints)
		{
			if (side.IsDelivered())
				continue;

			side.ServerSetOpen(false);
			tasks.RemoveDeliveryTask(side.GetPickIndex(), false);
		}

		if (m_FinalPoint)
		{
			m_FinalPoint.ServerSetOpen(true);
			tasks.ShowDeliveryTask(0, true, m_FinalPoint.GetOwner().GetOrigin());
		}

		GRAD_SITM_Messages.Send(GRAD_SITM_EMessage.FINAL_DELIVERY_OPEN);
	}
}
