//------------------------------------------------------------------------------------------------
//! Vanilla tasks (SCR_TaskSystem), adapted from GRAD_Endgame_TaskService. Server only.
//!
//!  - Delivery tasks for every side, for all picked points (everyone sees all points).
//!  - After the 4th delivery the other side tasks disappear and the final one opens.
//!  - Dropped sack: every side gets a task at the exact position. It follows the sack if it
//!    moves and disappears on pickup. Timed signals pause while it shows.
//!  - Exfil tasks: one per exfil point, only for the side that holds the sack.
//!
//! "Every side" means the four COALITION factions CIV, BLUFOR, OPFOR, INDFOR. Each gets its OWN task
//! (id "grad_sitm_<faction>_<id>"), owned by and visible to that faction only, exactly like Endgame.
//! Tasks replicate through the task system, so late joiners and reconnects get them without code
//! of ours (as in Endgame; the faction of the player's slot decides what he sees).
//!
//! Risk: the civilian side may not see its tasks. Fallback: a custom faction with civilian looks.
//!
//! API summary (all server only, all on GRAD_SITM_TaskService.GetInstance()):
//!   sack:      ShowSackTask(pos), MoveSackTask(pos), RemoveSackTask()
//!   delivery:  ShowDeliveryTask(index, isFinal, pos), CompleteDeliveryTask(index, isFinal),
//!              RemoveDeliveryTask(index, isFinal)
//!   exfil:     ShowExfilTask(side, index, pos), SetExfilProgress(side, index, fraction 0..1),
//!              CompleteExfilTask(side, index), RemoveExfilTask(side, index)
//!   round:     Reset() deletes every task this service made
//!
//! NOT COMPILED YET (written without Workbench). The task calls and enum names are copied from
//! Endgame/Scripts/Game/GRAD_Endgame/Info/GRAD_Endgame_TaskService.c, not guessed.
class GRAD_SITM_TaskService
{
	//! Vanilla task prefab with progress and child tasks (SCR_TaskSystem.EXTENDED_TASK_RESOURCE).
	static const ResourceName TASK_PREFAB = "{CF6A2A13DF7B1018}Prefabs/Tasks/ExtendedTask.et";
	static const string PREFIX = "grad_sitm_";

	protected static ref GRAD_SITM_TaskService s_Instance;

	//! task ids this service created, to delete them at the end of a round
	protected ref set<string> m_aOwnTaskIds = new set<string>();

	//! where the sack task is now (to skip moves of less than a metre)
	protected vector m_vSackPos;
	protected bool m_bSackShown;

	//------------------------------------------------------------------------------------------------
	static GRAD_SITM_TaskService GetInstance()
	{
		if (!s_Instance)
			s_Instance = new GRAD_SITM_TaskService();
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	// Agreed interface. The sack code (SackComponent) calls the three sack methods; the delivery and
	// exfil code calls the rest.
	//------------------------------------------------------------------------------------------------

	//! Server: the sack lies on the ground. Every side gets a task at this exact position.
	void ShowSackTask(vector pos)
	{
		m_vSackPos = pos;
		m_bSackShown = true;
		UpsertForAll("sack", "Santa's sack", "The sack lies on the ground here. Whoever picks it up carries it.", pos);
	}

	//! Server: the sack on the ground moved (pushed, floating). The task follows.
	void MoveSackTask(vector pos)
	{
		if (!m_bSackShown)
		{
			ShowSackTask(pos);
			return;
		}

		// Tasks replicate as one package: do not send it for tiny moves.
		if (vector.DistanceSq(pos, m_vSackPos) < 1)
			return;

		m_vSackPos = pos;
		UpsertForAll("sack", "Santa's sack", "The sack lies on the ground here. Whoever picks it up carries it.", pos);
	}

	//! Server: the sack was picked up. The task disappears.
	void RemoveSackTask()
	{
		m_bSackShown = false;
		RemoveForAll("sack");
	}

	//------------------------------------------------------------------------------------------------
	// Deliveries
	//------------------------------------------------------------------------------------------------

	//! Server: show a picked delivery point to everybody. index = number of the picked side point
	//! (0..5), ignored for the final point.
	void ShowDeliveryTask(int index, bool isFinal, vector pos)
	{
		if (isFinal)
		{
			UpsertForAll(DeliveryId(index, true), "Final delivery", string.Format("Santa's team: bring the sack here and hold for %1 s to deliver the last present.", GRAD_SITM_Config.HoldSeconds(true)), pos);
			return;
		}

		UpsertForAll(DeliveryId(index, false), string.Format("Delivery point %1", index + 1), string.Format("Santa's team: bring the sack here and hold for %1 s to deliver a present.", GRAD_SITM_Config.HoldSeconds(false)), pos);
	}

	//! Server: the point was delivered. The task stays, as completed.
	void CompleteDeliveryTask(int index, bool isFinal)
	{
		SetStateForAll(DeliveryId(index, isFinal), SCR_ETaskState.COMPLETED);
	}

	//! Server: the point is no longer needed (the final one opened). The task disappears.
	void RemoveDeliveryTask(int index, bool isFinal)
	{
		RemoveForAll(DeliveryId(index, isFinal));
	}

	//------------------------------------------------------------------------------------------------
	// Exfil: one task per point, for ONE side only. index = number of the point (0..).
	//------------------------------------------------------------------------------------------------

	//! Server: the side holds the sack, the task of one exfil point appears (for that side's faction only).
	void ShowExfilTask(GRAD_SITM_ESide side, int index, vector pos)
	{
		string description = string.Format("Bring the sack to any one of the exfils. Stay within %1 m with more living players than any other side for %2 s. Progress is lost after %3 s without control.", GRAD_SITM_Config.EXFIL_RADIUS_M, GRAD_SITM_Config.EXFIL_HOLD_SECONDS, GRAD_SITM_Config.EXFIL_RESET_AFTER_LOST_S);
		Upsert(GRAD_SITM_Sides.ToFactionKey(side), ExfilId(index), string.Format("Exfil %1", index + 1), description, pos);
	}

	//! Server: progress bar of one exfil task, 0..1.
	void SetExfilProgress(GRAD_SITM_ESide side, int index, float fraction)
	{
		SetProgress(GRAD_SITM_Sides.ToFactionKey(side), ExfilId(index), fraction);
	}

	//! Server: the exfil is done.
	void CompleteExfilTask(GRAD_SITM_ESide side, int index)
	{
		SetState(GRAD_SITM_Sides.ToFactionKey(side), ExfilId(index), SCR_ETaskState.COMPLETED);
	}

	//! Server: the side lost the sack (or used another point). This exfil task disappears.
	void RemoveExfilTask(GRAD_SITM_ESide side, int index)
	{
		Remove(GRAD_SITM_Sides.ToFactionKey(side), ExfilId(index));
	}

	//------------------------------------------------------------------------------------------------
	//! New round: delete every task this service made.
	void Reset()
	{
		m_bSackShown = false;

		SCR_TaskSystem taskSystem = SCR_TaskSystem.GetInstance();
		if (!Replication.IsServer() || !taskSystem)
		{
			m_aOwnTaskIds.Clear();
			return;
		}

		foreach (string taskId : m_aOwnTaskIds)
		{
			SCR_Task task = SCR_TaskSystem.GetTaskFromTaskID(taskId, false);
			if (task)
				taskSystem.DeleteTask(task);
		}
		m_aOwnTaskIds.Clear();
	}

	//------------------------------------------------------------------------------------------------
	// Internals (same calls as GRAD_Endgame_TaskService, one task per faction)
	//------------------------------------------------------------------------------------------------

	//! "final" or "side_<index>"
	protected string DeliveryId(int index, bool isFinal)
	{
		if (isFinal)
			return "final";
		return "side_" + index.ToString();
	}

	//------------------------------------------------------------------------------------------------
	//! "exfil<index>"
	protected string ExfilId(int index)
	{
		return "exfil" + index.ToString();
	}

	//------------------------------------------------------------------------------------------------
	//! The four COALITION factions of the mode.
	protected void GetAllFactionKeys(notnull out array<string> keys)
	{
		keys.Clear();
		keys.Insert(GRAD_SITM_Sides.ToFactionKey(GRAD_SITM_ESide.SANTA));
		keys.Insert(GRAD_SITM_Sides.ToFactionKey(GRAD_SITM_ESide.SPECIAL_FORCES));
		keys.Insert(GRAD_SITM_Sides.ToFactionKey(GRAD_SITM_ESide.MAFIA));
		keys.Insert(GRAD_SITM_Sides.ToFactionKey(GRAD_SITM_ESide.REBELS));
	}

	//------------------------------------------------------------------------------------------------
	protected void UpsertForAll(string id, string name, string description, vector position)
	{
		array<string> keys = {};
		GetAllFactionKeys(keys);
		foreach (string key : keys)
			Upsert(key, id, name, description, position);
	}

	//------------------------------------------------------------------------------------------------
	protected void RemoveForAll(string id)
	{
		array<string> keys = {};
		GetAllFactionKeys(keys);
		foreach (string key : keys)
			Remove(key, id);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetStateForAll(string id, SCR_ETaskState state)
	{
		array<string> keys = {};
		GetAllFactionKeys(keys);
		foreach (string key : keys)
			SetState(key, id, state);
	}

	//------------------------------------------------------------------------------------------------
	protected string MakeTaskId(string factionKey, string id)
	{
		return PREFIX + factionKey + "_" + id;
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_Task Find(string factionKey, string id)
	{
		return SCR_TaskSystem.GetTaskFromTaskID(MakeTaskId(factionKey, id), false);
	}

	//------------------------------------------------------------------------------------------------
	//! Create the task for ONE faction, or move it if it exists. Returns the task or null.
	protected SCR_Task Upsert(string factionKey, string id, string name, string description, vector position)
	{
		if (!Replication.IsServer() || factionKey.IsEmpty())
			return null;

		SCR_TaskSystem taskSystem = SCR_TaskSystem.GetInstance();
		if (!taskSystem)
		{
			Print("GRAD_SITM TaskService: SCR_TaskSystem is missing; objectives cannot be shown.", LogLevel.ERROR);
			return null;
		}

		SCR_Task task = Find(factionKey, id);
		if (task)
		{
			taskSystem.MoveTask(task, position);
			return task;
		}

		string taskId = MakeTaskId(factionKey, id);
		task = taskSystem.CreateTask(TASK_PREFAB, taskId, name, description, position);
		if (!task)
		{
			Print("GRAD_SITM TaskService: task could not be created: " + taskId, LogLevel.ERROR);
			return null;
		}

		// Only this faction owns and sees it.
		taskSystem.SetTaskOwnership(task, SCR_ETaskOwnership.FACTION);
		taskSystem.SetTaskVisibility(task, SCR_ETaskVisibility.FACTION);
		taskSystem.SetTaskUIVisibility(task, SCR_ETaskUIVisibility.ALL);
		taskSystem.AddTaskFaction(task, factionKey);

		m_aOwnTaskIds.Insert(taskId);
		return task;
	}

	//------------------------------------------------------------------------------------------------
	//! Show a progress bar on the task and set it, 0..1. Values are rounded to whole percent and
	//! only sent when they change, because the whole task replicates as one package.
	protected void SetProgress(string factionKey, string id, float fraction)
	{
		SCR_Task task = Find(factionKey, id);
		SCR_TaskSystem taskSystem = SCR_TaskSystem.GetInstance();
		if (!task || !taskSystem)
			return;

		float percent = Math.Round(Math.Clamp(fraction, 0, 1) * 100);
		if (taskSystem.GetTaskProgress(task) == percent)
			return;

		taskSystem.ShowProgressForTask(task, true);
		taskSystem.SetTaskProgress(task, percent);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetState(string factionKey, string id, SCR_ETaskState state)
	{
		SCR_Task task = Find(factionKey, id);
		SCR_TaskSystem taskSystem = SCR_TaskSystem.GetInstance();
		if (task && taskSystem)
			taskSystem.SetTaskState(task, state);
	}

	//------------------------------------------------------------------------------------------------
	//! Remove the task without a result.
	protected void Remove(string factionKey, string id)
	{
		SCR_Task task = Find(factionKey, id);
		SCR_TaskSystem taskSystem = SCR_TaskSystem.GetInstance();
		if (!task || !taskSystem)
			return;

		m_aOwnTaskIds.RemoveItem(MakeTaskId(factionKey, id));
		taskSystem.DeleteTask(task);
	}
}
