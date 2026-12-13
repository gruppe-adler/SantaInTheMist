//------------------------------------------------------------------------------------------------
//! Hold action "Deliver the present" on a delivery point. Same pattern as GRAD_Endgame_CopyDocumentAction
//! and GRAD_SITM_PickupSackAction:
//!  - HasLocalEffectOnlyScript false: CanBeShownScript / CanBePerformedScript run on the client,
//!    PerformAction runs on the server.
//!  - The hold is the engine's own. Its length is the prefab's Duration (20 s side, 90 s final), so
//!    keep it in step with GRAD_SITM_Config.SIDE_HOLD_SECONDS / FINAL_HOLD_SECONDS.
//!    PerformAction runs once the hold is complete. Letting go early cancels it, so the next try
//!    starts from zero (HOLD_RESTARTS_ON_RELEASE).
//!  - Shown only to the current sack carrier while the point is open. Performable only for Santa's
//!    team (the others see why). The server checks everything again in
//!    GRAD_SITM_DeliveryComponent.ServerTryDeliver.
//!
//! NOT COMPILED YET (written without Workbench).
class GRAD_SITM_DeliveryAction : SCR_ScriptedUserAction
{
	protected GRAD_SITM_DeliveryComponent m_Point;

	//------------------------------------------------------------------------------------------------
	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		super.Init(pOwnerEntity, pManagerComponent);
		m_Point = GRAD_SITM_DeliveryComponent.Cast(pOwnerEntity.FindComponent(GRAD_SITM_DeliveryComponent));
		// The hold length is the prefab's "Duration" (20 s side point, 90 s final point). SetActionDuration
		// does not exist in this game version, so it is not set from the config in code.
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
		return m_Point && m_Point.IsOpenForDelivery() && m_Point.IsCarrier(user);
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		if (!m_Point)
			return false;

		string reason = m_Point.GetRefusalReason(user);
		if (reason.IsEmpty())
			return true;

		SetCannotPerformReason(reason);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Server (HasLocalEffectOnlyScript is false). With CanBroadcastScript true it may also run on
	//! clients, so the check is explicit.
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!m_Point || !Replication.IsServer())
			return;

		m_Point.ServerTryDeliver(pUserEntity);
	}
}
