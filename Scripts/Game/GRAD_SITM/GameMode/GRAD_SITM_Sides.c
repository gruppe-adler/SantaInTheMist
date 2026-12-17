//------------------------------------------------------------------------------------------------
//! Maps COALITION's four fixed factions to the plan's teams:
//!   CIV -> SANTA (Santa and the elf), BLUFOR -> SPECIAL_FORCES (US), OPFOR -> MAFIA (USSR), INDFOR -> REBELS (FIA).
//! NOT COMPILED YET (written without Workbench).
class GRAD_SITM_Sides
{
	//------------------------------------------------------------------------------------------------
	static GRAD_SITM_ESide FromFactionKey(FactionKey key)
	{
		if (key == "CIV")
			return GRAD_SITM_ESide.SANTA;
		if (key == "BLUFOR")
			return GRAD_SITM_ESide.SPECIAL_FORCES;
		if (key == "OPFOR")
			return GRAD_SITM_ESide.MAFIA;
		if (key == "INDFOR")
			return GRAD_SITM_ESide.REBELS;
		return GRAD_SITM_ESide.NONE;
	}

	//------------------------------------------------------------------------------------------------
	//! The team a player slotted into. NONE if the player has no slot (spectator, not slotted).
	static GRAD_SITM_ESide FromPlayer(int playerId)
	{
		COA_SlottingManager slottingManager = COA_SlottingManager.GetInstance();
		if (!slottingManager)
			return GRAD_SITM_ESide.NONE;

		Faction faction = slottingManager.GetPlayerSlotFaction(playerId, true);
		if (!faction)
			return GRAD_SITM_ESide.NONE;

		return FromFactionKey(faction.GetFactionKey());
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the player in the Santa slot (CIV side, UNARMED role) who has a character. 0 if none.
	//! With GRAD_SITM_Config.DEBUG_SACK_TO_ANY_PLAYER the first slotted player with a character stands in.
	static int FindSantaPlayerId()
	{
		COA_SlottingManager slottingManager = COA_SlottingManager.GetInstance();
		if (!slottingManager)
			return 0;

		int fallbackPlayerId;
		array<int> slotIds = slottingManager.GetAllSlotIds();
		foreach (int slotId : slotIds)
		{
			COA_SlotData slotData = slottingManager.GetSlotData(slotId);
			if (!slotData)
				continue;

			int slotPlayerId = slotData.GetSlotCurrentPlayerId();
			if (slotPlayerId <= 0 || !GetGame().GetPlayerManager().GetPlayerControlledEntity(slotPlayerId))
				continue;

			if (slotData.GetSlotFactionKey() == "CIV" && slotData.GetSlotRole() == COA_EGearRole.UNARMED)
				return slotPlayerId;

			if (fallbackPlayerId <= 0)
				fallbackPlayerId = slotPlayerId;
		}

		if (GRAD_SITM_Config.DEBUG_SACK_TO_ANY_PLAYER)
			return fallbackPlayerId;
		return 0;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: is the player in the Santa slot (CIV side, UNARMED role) still in the game? A knocked out
	//! Santa counts as alive.
	static bool IsSantaAlive()
	{
		COA_SlottingManager slottingManager = COA_SlottingManager.GetInstance();
		if (!slottingManager)
			return false;

		array<int> slotIds = slottingManager.GetAllSlotIds();
		foreach (int slotId : slotIds)
		{
			COA_SlotData slotData = slottingManager.GetSlotData(slotId);
			if (!slotData || slotData.GetSlotFactionKey() != "CIV" || slotData.GetSlotRole() != COA_EGearRole.UNARMED)
				continue;

			int playerId = slotData.GetSlotCurrentPlayerId();
			return playerId > 0 && GetGame().GetPlayerManager().IsPlayerConnected(playerId) && !slottingManager.IsPlayerConsideredDead(playerId);
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsHunter(GRAD_SITM_ESide side)
	{
		return side == GRAD_SITM_ESide.SPECIAL_FORCES || side == GRAD_SITM_ESide.MAFIA || side == GRAD_SITM_ESide.REBELS;
	}

	//------------------------------------------------------------------------------------------------
	//! The team's name for on-screen text.
	static string DisplayName(GRAD_SITM_ESide side)
	{
		switch (side)
		{
			case GRAD_SITM_ESide.SANTA: return "Santa team";
			case GRAD_SITM_ESide.SPECIAL_FORCES: return "Special forces";
			case GRAD_SITM_ESide.MAFIA: return "Mafia";
			case GRAD_SITM_ESide.REBELS: return "Rebels";
		}
		return "nobody";
	}

	//------------------------------------------------------------------------------------------------
	//! The COALITION faction key of a team, for gear and task lookups. Empty for NONE.
	static FactionKey ToFactionKey(GRAD_SITM_ESide side)
	{
		switch (side)
		{
			case GRAD_SITM_ESide.SANTA: return "CIV";
			case GRAD_SITM_ESide.SPECIAL_FORCES: return "BLUFOR";
			case GRAD_SITM_ESide.MAFIA: return "OPFOR";
			case GRAD_SITM_ESide.REBELS: return "INDFOR";
		}
		return "";
	}
}
