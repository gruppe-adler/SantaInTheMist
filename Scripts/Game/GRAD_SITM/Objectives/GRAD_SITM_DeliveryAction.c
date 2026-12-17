//------------------------------------------------------------------------------------------------
//! Hold action "Deliver the present" on a delivery point. Same pattern as GRAD_Endgame_CopyDocumentAction
//! and GRAD_SITM_PickupSackAction:
//!  - HasLocalEffectOnlyScript false: CanBeShownScript / CanBePerformedScript run on the client,
//!    PerformAction runs on the server.
//!  - The hold is the engine's own. Its length is the prefab's Duration, and script cannot set it in
//!    this game version. So each point has two actions: GRAD_SITM_DeliveryAction (5 s, alone in the
//!    Workbench) and GRAD_SITM_ServerDeliveryAction (server sessions). Keep their Durations in step
//!    with GRAD_SITM_Config.WORKBENCH_HOLD_SECONDS and SIDE_HOLD_SECONDS / FINAL_HOLD_SECONDS.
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
		return IsForThisSession() && m_Point && m_Point.IsOpenForDelivery() && m_Point.IsCarrier(user);
	}

	//------------------------------------------------------------------------------------------------
	//! The quick action is for testing alone in the Workbench.
	protected bool IsForThisSession()
	{
		return !GRAD_SITM_Config.IsServerSession();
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

//------------------------------------------------------------------------------------------------
//! The same action with the server's hold time.
class GRAD_SITM_ServerDeliveryAction : GRAD_SITM_DeliveryAction
{
	override protected bool IsForThisSession()
	{
		return GRAD_SITM_Config.IsServerSession();
	}
}
