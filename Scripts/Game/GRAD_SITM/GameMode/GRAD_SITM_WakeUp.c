//------------------------------------------------------------------------------------------------
//! One unconscious player and the seconds left until they wake up.
class GRAD_SITM_DownedPlayer
{
	IEntity m_Character;
	int m_iSecondsLeft;
}

//------------------------------------------------------------------------------------------------
//! Server: every unconscious player wakes up by themselves after a random
//! GRAD_SITM_Config.WAKE_UP_MIN_SECONDS to WAKE_UP_MAX_SECONDS. Wounds stay, but bleeding stops and
//! blood, resilience and (with ACE Medical) the vital signs are restored. Without that ACE keeps a
//! player down for good: a second chance means cardiac arrest, which only CPR ends.
//!
//! A downed player can still be killed before the time is up.
//!
//! NOT COMPILED YET (written without Workbench). The ACE parts only compile with ACE Medical loaded.
class GRAD_SITM_WakeUp
{
	protected ref map<int, ref GRAD_SITM_DownedPlayer> m_mDowned = new map<int, ref GRAD_SITM_DownedPlayer>();

	//------------------------------------------------------------------------------------------------
	void Reset()
	{
		m_mDowned.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! Server, once a second.
	void Tick()
	{
		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int playerId : players)
		{
			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId));
			CharacterControllerComponent controller = null;   // Enforce keeps loop locals between passes
			if (character)
				controller = character.GetCharacterController();

			if (!controller || controller.GetLifeState() != ECharacterLifeState.INCAPACITATED)
			{
				if (m_mDowned.Contains(playerId))
					m_mDowned.Remove(playerId);
				continue;
			}

			GRAD_SITM_DownedPlayer downed = m_mDowned.Get(playerId);
			if (!downed || downed.m_Character != character)
			{
				downed = new GRAD_SITM_DownedPlayer();
				downed.m_Character = character;
				downed.m_iSecondsLeft = Math.RandomIntInclusive(GRAD_SITM_Config.WAKE_UP_MIN_SECONDS, GRAD_SITM_Config.WAKE_UP_MAX_SECONDS);
				m_mDowned.Set(playerId, downed);
				Print(string.Format("GRAD_SITM WakeUp: player %1 is unconscious, wakes up in %2 s.", playerId, downed.m_iSecondsLeft));
				continue;
			}

			downed.m_iSecondsLeft--;
			if (downed.m_iSecondsLeft > 0)
				continue;

			// If the player is still down on the next tick, a new countdown starts.
			m_mDowned.Remove(playerId);
			Wake(character);
			Print(string.Format("GRAD_SITM WakeUp: player %1 woken up.", playerId));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server: take away everything that would keep the character down.
	protected void Wake(notnull SCR_ChimeraCharacter character)
	{
		SCR_CharacterDamageManagerComponent damageManager = SCR_CharacterDamageManagerComponent.Cast(character.GetDamageManager());
		if (!damageManager)
			return;

		damageManager.RemoveAllBleedings();

		HitZone blood = damageManager.GetBloodHitZone();
		if (blood)
			blood.SetHealthScaled(1);

#ifdef ACE_MEDICAL_CIRCULATION
		// Back to a stable heart beat (and breathing), out of cardiac arrest.
		ACE_Medical_VitalsComponent vitals = ACE_Medical_VitalsComponent.Cast(character.FindComponent(ACE_Medical_VitalsComponent));
		if (vitals)
			vitals.Reset();

		HitZone brain = damageManager.ACE_Medical_GetBrainHitZone();
		if (brain)
			brain.SetHealthScaled(1);
#endif

		HitZone resilience = damageManager.GetResilienceHitZone();
		if (resilience)
			resilience.SetHealthScaled(1);

		damageManager.UpdateConsciousness();
	}
}
