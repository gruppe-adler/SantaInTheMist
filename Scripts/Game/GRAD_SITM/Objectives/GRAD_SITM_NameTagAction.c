//------------------------------------------------------------------------------------------------
//! "Read the name tag" on the present left at a delivered side point. Says whom Santa named there
//! (GRAD_SITM_Alliance). Anyone can use it. Local only: the tag is replicated on the delivery point
//! (GRAD_SITM_DeliveryComponent), so the reader's own machine shows it.
//!
//! NOT COMPILED YET (written without Workbench).
class GRAD_SITM_ReadNameTagAction : SCR_ScriptedUserAction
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
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		return m_Point && m_Point.HasNameTag();
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (m_Point)
			GRAD_SITM_Messages.ShowLocal(m_Point.GetNameTagText());
	}
}

//------------------------------------------------------------------------------------------------
//! "Choose your partner" at a present: opens Santa's dialog again. Shown only on Santa's machine
//! while a choice is open.
class GRAD_SITM_ChoosePartnerAction : GRAD_SITM_ReadNameTagAction
{
	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		return super.CanBeShownScript(user) && GRAD_SITM_Alliance.GetInstance().IsLocalPickOpen();
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		GRAD_SITM_Alliance.GetInstance().OpenDialog();
	}
}
