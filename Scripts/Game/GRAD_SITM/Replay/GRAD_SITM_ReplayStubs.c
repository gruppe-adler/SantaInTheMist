//------------------------------------------------------------------------------------------------
//! The Replay folder is a copy of Endgame's copy of BreakingContact's replay (renamed GRAD_SITM_*).
//! These are the small pieces the copied code expects.

//! What a mark on the replay map stands for.
enum GRAD_SITM_EMarkState
{
	HUT,            //!< delivery point still open
	DELIVERED,      //!< delivery done
	SACK_LYING,
	SACK_CARRIED
}

//------------------------------------------------------------------------------------------------
class GRAD_SITM_ReplayDebug
{
	static bool IsDebugMode()
	{
		return GRAD_SITM_Config.REPLAY_DEBUG;
	}

	//! The copied map layer knows two icon colours: red for the mafia, blue for the special forces.
	static bool IsOpforFactionKey(string key)
	{
		return key == "OPFOR";
	}

	static bool IsBluforFactionKey(string key)
	{
		return key == "BLUFOR";
	}
}

//------------------------------------------------------------------------------------------------
//! BreakingContact's loading-text HUD display. Not ported: the copied manager null-checks it.
class GRAD_SITM_Gamestate
{
	void ShowPersistentText(string text) {}
	void UpdateText(string text) {}
	void UpdateProgress(float progress) {}
	void HideText() {}
	void SetHeadline(string text) {}
}

//------------------------------------------------------------------------------------------------
//! BreakingContact's live-marker map module. Not ported, and not in the map config.
class GRAD_SITM_MapMarkerManager : SCR_MapModuleBase
{
	void SetReplayMode(bool enabled) {}
}
