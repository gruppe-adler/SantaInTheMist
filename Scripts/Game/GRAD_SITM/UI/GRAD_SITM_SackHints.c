//------------------------------------------------------------------------------------------------
//! Conditions for the "available actions" HUD hints of the sack (bottom right list, same as reload,
//! gestures and so on, with the bound key drawn by the engine). The hints themselves are entries in
//! Configs/ControlHints/AvailableActions.conf (m_sAction = the input action, m_aConditions = the
//! classes below). Pattern from ACE_IsCharacterCarrierCondition (ACE core) and
//! GRAD_BC_ConfirmSpawnCondition (Breaking Contact).
//!
//! Evaluated on the local client only (the display exists only there), every frame, so they only
//! read replicated state. They log (once per change) when they start / stop showing, so the log
//! tells whether the hint was ever offered.
//!
//! NOT COMPILED YET (written without Workbench).

//------------------------------------------------------------------------------------------------
//! Shown to the carrier: "[key] Drop Santa's sack".
[BaseContainerProps()]
class GRAD_SITM_CanDropSackCondition : SCR_AvailableActionCondition
{
	protected bool m_bLastShown;

	//------------------------------------------------------------------------------------------------
	override bool IsAvailable(notnull SCR_AvailableActionsConditionData data)
	{
		if (!data)
			return false;

		bool shown;
		GRAD_SITM_SackComponent sack = GRAD_SITM_SackComponent.GetInstance();
		if (sack)
			shown = sack.IsLocalPlayerCarrier();

		if (shown != m_bLastShown)
		{
			m_bLastShown = shown;
			Print(string.Format("GRAD_SITM Sack: drop hint %1.", shown));
		}

		return GetReturnResult(shown);
	}
}

//------------------------------------------------------------------------------------------------
//! Shown to a teammate next to the carrier: "[key] Take Santa's sack".
[BaseContainerProps()]
class GRAD_SITM_CanTakeSackCondition : SCR_AvailableActionCondition
{
	protected bool m_bLastShown;

	//------------------------------------------------------------------------------------------------
	override bool IsAvailable(notnull SCR_AvailableActionsConditionData data)
	{
		if (!data)
			return false;

		bool shown;
		GRAD_SITM_SackComponent sack = GRAD_SITM_SackComponent.GetInstance();
		if (sack)
			shown = sack.CanLocalPlayerTake(data.GetCharacter());

		if (shown != m_bLastShown)
		{
			m_bLastShown = shown;
			Print(string.Format("GRAD_SITM Sack: take hint %1.", shown));
		}

		return GetReturnResult(shown);
	}
}

//------------------------------------------------------------------------------------------------
//! Shown to Santa while his shout runs: "[key] Shout HO HO HO now".
[BaseContainerProps()]
class GRAD_SITM_CanShoutCondition : SCR_AvailableActionCondition
{
	//------------------------------------------------------------------------------------------------
	override bool IsAvailable(notnull SCR_AvailableActionsConditionData data)
	{
		return GetReturnResult(GRAD_SITM_SantaShout.GetInstance().IsLocalSantaActive());
	}
}

//------------------------------------------------------------------------------------------------
//! Shown to Santa while his shout runs: "[key] Hold the shout back" (the same key ends it).
[BaseContainerProps()]
class GRAD_SITM_CanSuppressShoutCondition : SCR_AvailableActionCondition
{
	//------------------------------------------------------------------------------------------------
	override bool IsAvailable(notnull SCR_AvailableActionsConditionData data)
	{
		return GetReturnResult(GRAD_SITM_SantaShout.GetInstance().IsLocalSantaActive());
	}
}
