//------------------------------------------------------------------------------------------------
//! One objective shown to a spectator: the map marker and what it was made from.
class GRAD_SITM_SpectatorMark
{
	ref SCR_MapMarkerBase m_Marker;
	vector m_vPos;
	string m_sText;
}

//------------------------------------------------------------------------------------------------
//! Client: shows the mode's tasks as map markers while the local player is a spectator.
//!
//! The spectator map of the COALITION Lobby uses the Game Master map config, which has no task icons
//! (and a spectator's faction would not see the tasks anyway). It does show map markers. The tasks
//! themselves replicate to every client, so they are read from the task system and mirrored as local
//! markers, one per objective (GRAD_SITM_TaskService makes one task per faction; exfils stay per side).
//!
//! NOT COMPILED YET (written without Workbench).
class GRAD_SITM_SpectatorTasks
{
	protected static const int REFRESH_MS = 2000;

	protected ref map<string, ref GRAD_SITM_SpectatorMark> m_mMarks = new map<string, ref GRAD_SITM_SpectatorMark>();

	//------------------------------------------------------------------------------------------------
	void Start()
	{
		GetGame().GetCallqueue().Remove(Refresh);
		GetGame().GetCallqueue().CallLater(Refresh, REFRESH_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	void Stop()
	{
		GetGame().GetCallqueue().Remove(Refresh);
		m_mMarks.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! Bring the markers in line with the tasks. Not a spectator = no markers.
	protected void Refresh()
	{
		SCR_MapMarkerManagerComponent manager = SCR_MapMarkerManagerComponent.GetInstance();
		if (!manager)
			return;

		set<string> wanted = new set<string>();
		SCR_TaskSystem taskSystem = SCR_TaskSystem.GetInstance();
		if (taskSystem && COA_EntityHelper.IsSpectator())
		{
			array<SCR_Task> tasks = {};
			taskSystem.GetTasks(tasks);
			foreach (SCR_Task task : tasks)
			{
				if (!task)
					continue;

				string key, text;
				if (!Describe(task, key, text) || wanted.Contains(key))
					continue;

				wanted.Insert(key);
				Show(manager, key, task.GetTaskPosition(), text);
			}
		}

		// Markers whose task is gone (or all of them once the player is no spectator any more).
		array<string> gone = {};
		foreach (string shownKey, GRAD_SITM_SpectatorMark mark : m_mMarks)
		{
			if (!wanted.Contains(shownKey))
				gone.Insert(shownKey);
		}

		foreach (string goneKey : gone)
		{
			manager.RemoveStaticMarker(m_mMarks.Get(goneKey).m_Marker);
			m_mMarks.Remove(goneKey);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Task id "grad_sitm_<faction>_<id>" -> the objective's key and marker text. False for tasks
	//! that are not ours.
	protected bool Describe(notnull SCR_Task task, out string key, out string text)
	{
		string taskId = task.GetTaskID();
		if (!taskId.StartsWith(GRAD_SITM_TaskService.PREFIX))
			return false;

		string rest = taskId.Substring(GRAD_SITM_TaskService.PREFIX.Length(), taskId.Length() - GRAD_SITM_TaskService.PREFIX.Length());
		int split = rest.IndexOf("_");
		if (split < 0)
			return false;

		string factionKey = rest.Substring(0, split);
		key = rest.Substring(split + 1, rest.Length() - split - 1);

		SCR_TaskUIInfo info = task.GetTaskUIInfo();
		if (info)
			text = info.GetTranslatedName();

		// Only the side holding the sack has exfil tasks: say which side that is.
		if (key.StartsWith("exfil"))
		{
			key = key + "_" + factionKey;
			string sideName = "Special forces";
			if (factionKey == "OPFOR")
				sideName = "Mafia";
			else if (factionKey == "INDFOR")
				sideName = "Rebels";
			text = string.Format("%1 (%2)", text, sideName);
		}

		if (task.GetTaskState() == SCR_ETaskState.COMPLETED)
			text = text + " - done";

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Add the marker, or replace it if the objective moved or changed.
	protected void Show(notnull SCR_MapMarkerManagerComponent manager, string key, vector position, string text)
	{
		GRAD_SITM_SpectatorMark mark = m_mMarks.Get(key);
		if (mark)
		{
			if (mark.m_sText == text && vector.DistanceSq(mark.m_vPos, position) < 1)
				return;

			manager.RemoveStaticMarker(mark.m_Marker);
		}

		mark = new GRAD_SITM_SpectatorMark();
		mark.m_vPos = position;
		mark.m_sText = text;
		mark.m_Marker = new SCR_MapMarkerBase();
		mark.m_Marker.SetType(SCR_EMapMarkerType.PLACED_CUSTOM);
		mark.m_Marker.SetWorldPos(position[0], position[2]);
		mark.m_Marker.SetCustomText(text);
		manager.InsertStaticMarker(mark.m_Marker, true);
		m_mMarks.Set(key, mark);
	}
}
