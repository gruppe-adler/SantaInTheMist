//------------------------------------------------------------------------------------------------
//! Everything the mode announces to players. Messages never name a player or a side (except who won
//! together with Santa, at the end).
//! One enum so every system sends the same way: GRAD_SITM_Messages.Send(GRAD_SITM_EMessage.X, arg).
//! Server only. Goes to EVERY connected player (dead, spectating, any side) as a popup line.
//!
//! How it travels: same pattern as GRAD_Endgame_InfoService / COALITION's own server messages. The
//! server loops over the players and calls an owner RPC on each player's COA_PlayerRplToOwnerManager
//! (added below as a modded class, no prefab change). The client shows the text with COALITION's
//! SCR_PopUpNotification (vanilla class, same call COALITION itself uses), or with a vanilla hint if
//! the popup is not available. Not remembered for late joiners (an announcement is a moment).
//!
//! NOT COMPILED YET (written without Workbench).
enum GRAD_SITM_EMessage
{
	HEAD_START_BEGIN,   //!< everyone
	HEAD_START_END,     //!< everyone
	HUNTER_MOVED_EARLY, //!< head start: a hunter moved > 100 m, announced to everyone (no name)
	SACK_SIGNAL,        //!< new sack signal on the map
	SACK_DROPPED,       //!< everyone, no player or side named
	SACK_PICKED_UP,     //!< everyone, no player or side named
	SACK_HANDED_OVER,   //!< everyone, no player or side named
	DELIVERY_DONE,      //!< arg = deliveries done so far
	FINAL_DELIVERY_OPEN,
	EXFIL_STARTED,      //!< everyone, without the location
	EXFIL_RESET,
	MINUTES_LEFT,       //!< arg = minutes left (10, 5)
	MATCH_END,          //!< arg = GRAD_SITM_EWinReason
	SANTA_WINS_ALONE,   //!< after MATCH_END
	SANTA_WINS_SHARED   //!< after MATCH_END, arg = the GRAD_SITM_ESide that shares the win
}

//------------------------------------------------------------------------------------------------
class GRAD_SITM_Messages
{
	//------------------------------------------------------------------------------------------------
	//! Server: tell every player. \param[in] arg meaning depends on the message, see the enum.
	static void Send(GRAD_SITM_EMessage message, int arg = 0)
	{
		if (!Replication.IsServer())
			return;

		string text = GetText(message, arg);
		Print(string.Format("GRAD_SITM message: %1 (%2): %3", typename.EnumToString(GRAD_SITM_EMessage, message), arg, text));
		if (text.IsEmpty())
			return;

		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int playerId : players)
		{
			COA_PlayerRplToOwnerManager owner = COA_PlayerRplToOwnerManager.GetForPlayer(playerId);
			if (owner)
				owner.GRAD_SITM_ShowMessage(text);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The plain English text of a message. Never names a player or a side.
	static string GetText(GRAD_SITM_EMessage message, int arg = 0)
	{
		switch (message)
		{
			case GRAD_SITM_EMessage.HEAD_START_BEGIN:
				return string.Format("Head start: the hunt begins in %1 seconds.", GRAD_SITM_Config.HEAD_START_SECONDS);

			case GRAD_SITM_EMessage.HEAD_START_END:
				return "The hunt is on!";

			case GRAD_SITM_EMessage.HUNTER_MOVED_EARLY:
				return "A hunter left the start area during the head start.";

			case GRAD_SITM_EMessage.SACK_SIGNAL:
				return "A sack signal appeared on the map.";

			case GRAD_SITM_EMessage.SACK_DROPPED:
				return "The sack was dropped.";

			case GRAD_SITM_EMessage.SACK_PICKED_UP:
				return "The sack was picked up.";

			case GRAD_SITM_EMessage.SACK_HANDED_OVER:
				return "The sack was handed over.";

			case GRAD_SITM_EMessage.DELIVERY_DONE:
				return string.Format("A delivery was made. Deliveries so far: %1.", arg);

			case GRAD_SITM_EMessage.FINAL_DELIVERY_OPEN:
				return "The final delivery point is open.";

			case GRAD_SITM_EMessage.EXFIL_STARTED:
				return "An exfil has started.";

			case GRAD_SITM_EMessage.EXFIL_RESET:
				return "The exfil was interrupted.";

			case GRAD_SITM_EMessage.MINUTES_LEFT:
				return string.Format("%1 minutes left.", arg);

			case GRAD_SITM_EMessage.MATCH_END:
			{
				switch (arg)
				{
					case GRAD_SITM_EWinReason.FINAL_DELIVERY:
						return "The match is over: the final present was delivered.";
					case GRAD_SITM_EWinReason.EXFIL:
						return "The match is over: the sack was taken out.";
					case GRAD_SITM_EWinReason.LAST_SIDE_ALIVE:
						return "The match is over: only one side is left.";
					case GRAD_SITM_EWinReason.TIMEOUT:
						return "The match is over: time is up.";
				}
				return "The match is over.";
			}

			case GRAD_SITM_EMessage.SANTA_WINS_ALONE:
				return "Santa wins alone. A glorious Christmas!";

			case GRAD_SITM_EMessage.SANTA_WINS_SHARED:
			{
				GRAD_SITM_ESide side = arg;
				return string.Format("Santa wins, and the %1 share the victory.", GRAD_SITM_Sides.DisplayName(side));
			}
		}

		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! Client: show a received announcement. COALITION's popup first (same call COALITION uses for its
	//! own messages), a vanilla hint if there is no popup instance.
	static void ShowLocal(string text)
	{
		SCR_PopUpNotification popup = SCR_PopUpNotification.GetInstance();
		if (popup)
		{
			popup.PopupMsg(text, GRAD_SITM_Config.MESSAGE_SECONDS);
			return;
		}

		SCR_HintManagerComponent.ShowCustomHint(text, "Santa in the Mist", GRAD_SITM_Config.MESSAGE_SECONDS);
	}
}

//------------------------------------------------------------------------------------------------
//! Owner RPC for the announcements, added to COALITION's server-to-owner component on every
//! player's own controller (same way as GRAD_Endgame_InfoClient). A player whose controller is the
//! local one (listen server, Workbench host) gets the call directly, like COALITION does.
modded class COA_PlayerRplToOwnerManager
{
	//------------------------------------------------------------------------------------------------
	//! Server: show this text on this player's screen.
	void GRAD_SITM_ShowMessage(string text)
	{
		PlayerController pc = PlayerController.Cast(GetOwner());
		if (pc && pc.GetPlayerId() == SCR_PlayerController.GetLocalPlayerId())
			RpcDo_GRAD_SITM_ShowMessage(text);
		else
			Rpc(RpcDo_GRAD_SITM_ShowMessage, text);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_GRAD_SITM_ShowMessage(string text)
	{
		GRAD_SITM_Messages.ShowLocal(text);
	}
}
