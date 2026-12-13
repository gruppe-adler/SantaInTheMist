//------------------------------------------------------------------------------------------------
//! Client -> server requests for the sack (drop on purpose, take / hand over).
//!
//! The sack entity is not owned by any client, so a client cannot RPC through it. The requests go
//! through COALITION's COA_PlayerRplToAuthorityManager instead: it sits on every player's own
//! controller (COA_PlayerController : SCR_PlayerController), and the caller's identity comes from
//! that controller (GetCallerPlayerId), never from a parameter. Same pattern as
//! GRAD_Endgame_AdminRequests. The rules live on the server in GRAD_SITM_SackComponent
//! (ServerRequestDrop / ServerRequestTake).
//!
//! Log trail of one request (grep "GRAD_SITM Sack:"): client "key pressed" (component) -> client
//! "sending ... request" (here) -> server "got ... request" (here) -> server "state after" (here).
//! The first line that is missing shows where it breaks.
//!
//! NOT COMPILED YET (written without Workbench). To confirm there: that a modded class may add
//! RplRpc methods to this component (Endgame does the same).
modded class COA_PlayerRplToAuthorityManager
{
	//------------------------------------------------------------------------------------------------
	//! Client: drop the sack on purpose (input action GRAD_SITM_DropSack).
	void GRAD_SITM_RequestDropSack()
	{
		Print("GRAD_SITM Sack: sending drop request to the server.");
		Rpc(RpcAsk_GRAD_SITM_DropSack);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_GRAD_SITM_DropSack()
	{
		int callerId = GetCallerPlayerId();
		GRAD_SITM_SackComponent sack = GRAD_SITM_SackComponent.GetInstance();
		if (!sack)
		{
			Print(string.Format("GRAD_SITM Sack: server got drop request from player %1, but there is no sack component.", callerId), LogLevel.WARNING);
			return;
		}

		Print(string.Format("GRAD_SITM Sack: server got drop request from player %1 (state %2, carrier %3).", callerId, typename.EnumToString(GRAD_SITM_ESackState, sack.GetState()), sack.GetCarrierPlayerId()));
		sack.ServerRequestDrop(callerId);
		Print(string.Format("GRAD_SITM Sack: state after the drop request: %1, carrier %2.", typename.EnumToString(GRAD_SITM_ESackState, sack.GetState()), sack.GetCarrierPlayerId()));
	}

	//------------------------------------------------------------------------------------------------
	//! Client: take the sack from a teammate who carries it (input action GRAD_SITM_TakeSack, or the
	//! "Take sack" user action).
	void GRAD_SITM_RequestTakeSack()
	{
		Print("GRAD_SITM Sack: sending take request to the server.");
		Rpc(RpcAsk_GRAD_SITM_TakeSack);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_GRAD_SITM_TakeSack()
	{
		int callerId = GetCallerPlayerId();
		GRAD_SITM_SackComponent sack = GRAD_SITM_SackComponent.GetInstance();
		if (!sack)
		{
			Print(string.Format("GRAD_SITM Sack: server got take request from player %1, but there is no sack component.", callerId), LogLevel.WARNING);
			return;
		}

		Print(string.Format("GRAD_SITM Sack: server got take request from player %1 (state %2, carrier %3).", callerId, typename.EnumToString(GRAD_SITM_ESackState, sack.GetState()), sack.GetCarrierPlayerId()));
		sack.ServerRequestTake(callerId);
		Print(string.Format("GRAD_SITM Sack: state after the take request: %1, carrier %2.", typename.EnumToString(GRAD_SITM_ESackState, sack.GetState()), sack.GetCarrierPlayerId()));
	}
}
