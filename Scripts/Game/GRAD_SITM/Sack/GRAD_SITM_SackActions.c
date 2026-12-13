//------------------------------------------------------------------------------------------------
//! Ground pickup: "Pick up sack". Sits on the sack prefab (ActionsManagerComponent, context
//! "world"). Pattern from GRAD_Endgame_CopyDocumentAction / GRAD_BC_DestroyRadioTransmission:
//!  - HasLocalEffectOnlyScript false: CanBeShownScript / CanBePerformedScript run on the client,
//!    PerformAction runs on the server.
//!  - Shown and performable only while the replicated sack state is ON_GROUND and the user is an
//!    alive character. The server checks again (GRAD_SITM_SackComponent.ServerRequestPickup) and
//!    then calls ServerSetCarrier(playerId, false).
//!
//! NOT COMPILED YET (written without Workbench).
class GRAD_SITM_PickupSackAction : SCR_ScriptedUserAction
{
	protected GRAD_SITM_SackComponent m_Sack;

	//------------------------------------------------------------------------------------------------
	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		super.Init(pOwnerEntity, pManagerComponent);
		m_Sack = GRAD_SITM_SackComponent.Cast(pOwnerEntity.FindComponent(GRAD_SITM_SackComponent));
	}

	//------------------------------------------------------------------------------------------------
	override bool HasLocalEffectOnlyScript()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBroadcastScript()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		if (!m_Sack || m_Sack.GetState() != GRAD_SITM_ESackState.ON_GROUND)
			return false;

		return GRAD_SITM_SackComponent.IsCharacterAlive(user);
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		if (!m_Sack || m_Sack.GetState() != GRAD_SITM_ESackState.ON_GROUND)
			return false;

		return GRAD_SITM_SackComponent.IsCharacterAlive(user);
	}

	//------------------------------------------------------------------------------------------------
	//! Server (HasLocalEffectOnlyScript is false). With CanBroadcastScript true it may also run on
	//! clients, so the check is explicit; ServerRequestPickup repeats it.
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!m_Sack || !Replication.IsServer())
			return;

		int playerId = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(pUserEntity);
		m_Sack.ServerRequestPickup(playerId, pUserEntity);
	}
}

//------------------------------------------------------------------------------------------------
//! Hand over, as an interaction menu action: "Take sack", offered to a teammate looking at the sack
//! on the carrier's back. Same prefab entry style as GRAD_SITM_PickupSackAction. This is the second
//! way to take the sack (the first one is the key GRAD_SITM_TakeSack with its HUD hint); it only
//! shows up if the engine lets the player target the attached sack (its rigid body is switched
//! off while carried, UNVERIFIED). The server decides again in ServerRequestTake (range, faction).
//!
//! NOT COMPILED YET (written without Workbench).
class GRAD_SITM_TakeSackAction : SCR_ScriptedUserAction
{
	protected GRAD_SITM_SackComponent m_Sack;

	//------------------------------------------------------------------------------------------------
	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		super.Init(pOwnerEntity, pManagerComponent);
		m_Sack = GRAD_SITM_SackComponent.Cast(pOwnerEntity.FindComponent(GRAD_SITM_SackComponent));
	}

	//------------------------------------------------------------------------------------------------
	override bool HasLocalEffectOnlyScript()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBroadcastScript()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Client: shown to a living teammate of the carrier in range (the local player is the user).
	override bool CanBeShownScript(IEntity user)
	{
		if (!m_Sack)
			return false;

		return m_Sack.CanLocalPlayerTake(user);
	}

	//------------------------------------------------------------------------------------------------
	//! Client and server: only the cheap, machine independent part (the server repeats the real
	//! checks in ServerRequestTake).
	override bool CanBePerformedScript(IEntity user)
	{
		if (!m_Sack || m_Sack.GetState() != GRAD_SITM_ESackState.CARRIED)
			return false;

		return GRAD_SITM_SackComponent.IsCharacterAlive(user);
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!m_Sack || !Replication.IsServer())
			return;

		int playerId = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(pUserEntity);
		Print(string.Format("GRAD_SITM Sack: take action performed by player %1.", playerId));
		m_Sack.ServerRequestTake(playerId);
	}
}
