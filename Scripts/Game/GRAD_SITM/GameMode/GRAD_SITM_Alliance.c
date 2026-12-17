//------------------------------------------------------------------------------------------------
//! Santa's partner. After every side delivery Santa may name one hunter side, or nobody.
//!  - Only the named side is told. A side that was named before and is replaced is told nothing.
//!  - The latest choice counts. Naming nobody ends the partnership.
//!  - The choice stays open until Santa makes it or the next delivery opens a new one (they do not add
//!    up), so he can bargain with it. Not choosing keeps the partner he has.
//!  - If Santa's team wins, the partner shares the win; without a partner Santa wins alone.
//!  - Every present carries a name tag with the current partner (the win is one for the whole match,
//!    not one per present). Anyone can read it at any delivered hut (GRAD_SITM_ReadNameTagAction).
//!
//! How it travels (same pattern as GRAD_SITM_SantaShout):
//!   server -> Santa: GRAD_SITM_PartnerState (is a choice open, who is the partner),
//!   Santa -> server: GRAD_SITM_RequestPartner.
//!
//! NOT COMPILED YET (written without Workbench).
class GRAD_SITM_Alliance
{
	protected static ref GRAD_SITM_Alliance s_Instance;

	// Server
	protected GRAD_SITM_ESide m_ePartner = GRAD_SITM_ESide.NONE;
	protected bool m_bPickOpen;
	protected int m_iSantaId;                       //!< who was offered the choice

	// Client (Santa's own machine)
	protected bool m_bClientOpen;
	protected bool m_bListenersAdded;
	protected Widget m_wRoot;
	protected GRAD_SITM_ESide m_eClientPartner;
	protected SCR_ConfigurableDialogUi m_Dialog;

	protected const ResourceName DIALOG_PRESETS = "{5C2A91E04B7D7000}Configs/UI/GRAD_SITM_PartnerDialog.conf";
	protected const int HUD_WIDTH = 620;
	protected const int HUD_HEIGHT = 80;

	//------------------------------------------------------------------------------------------------
	static GRAD_SITM_Alliance GetInstance()
	{
		if (!s_Instance)
			s_Instance = new GRAD_SITM_Alliance();
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	//------------------------------------------------------------------------------------------------
	// SERVER
	//------------------------------------------------------------------------------------------------

	//! Server: a side delivery was made, Santa may choose.
	static void ServerOpenPick()
	{
		if (!Replication.IsServer())
			return;
		GetInstance().OpenPick();
	}

	//! Server: the partner as of now, NONE = nobody.
	static GRAD_SITM_ESide GetPartner()
	{
		return GetInstance().m_ePartner;
	}

	//! Server: the match is over. Closes an open choice and, if Santa's team won, says with whom.
	static void ServerMatchEnded(GRAD_SITM_ESide winner)
	{
		if (!Replication.IsServer())
			return;

		GRAD_SITM_Alliance instance = GetInstance();
		instance.ClosePick();

		if (winner != GRAD_SITM_ESide.SANTA)
			return;

		if (instance.m_ePartner == GRAD_SITM_ESide.NONE)
			GRAD_SITM_Messages.Send(GRAD_SITM_EMessage.SANTA_WINS_ALONE);
		else
			GRAD_SITM_Messages.Send(GRAD_SITM_EMessage.SANTA_WINS_SHARED, instance.m_ePartner);

		Print(string.Format("GRAD_SITM Alliance: Santa won, partner %1.", typename.EnumToString(GRAD_SITM_ESide, instance.m_ePartner)));
	}

	//! Server: new round.
	static void ServerReset()
	{
		if (!Replication.IsServer())
			return;

		GRAD_SITM_Alliance instance = GetInstance();
		instance.ClosePick();
		instance.m_ePartner = GRAD_SITM_ESide.NONE;
		instance.m_iSantaId = 0;
	}

	//! Server: Santa's choice arrived.
	static void ServerRequestPartner(int callerId, int sideValue)
	{
		if (!Replication.IsServer())
			return;
		GetInstance().HandlePick(callerId, sideValue);
	}

	//------------------------------------------------------------------------------------------------
	protected void OpenPick()
	{
		// The elf can deliver after Santa died: then there is nobody to choose.
		int santaId = GRAD_SITM_Sides.FindSantaPlayerId();
		if (santaId <= 0 || !GRAD_SITM_Sides.IsSantaAlive())
		{
			ClosePick();
			return;
		}

		m_iSantaId = santaId;
		m_bPickOpen = true;
		SendState();
		Print(string.Format("GRAD_SITM Alliance: player %1 (Santa) may name a partner.", santaId));
	}

	//------------------------------------------------------------------------------------------------
	protected void ClosePick()
	{
		if (!m_bPickOpen)
			return;

		m_bPickOpen = false;
		SendState();
	}

	//------------------------------------------------------------------------------------------------
	protected void HandlePick(int callerId, int sideValue)
	{
		GRAD_SITM_ESide side = sideValue;
		if (!m_bPickOpen || callerId != m_iSantaId)
			return;
		if (side != GRAD_SITM_ESide.NONE && !GRAD_SITM_Sides.IsHunter(side))
			return;
		if (!IsAlive(GetGame().GetPlayerManager().GetPlayerControlledEntity(callerId)))
			return;

		m_ePartner = side;
		// Every present left so far now reads the new name.
		foreach (GRAD_SITM_DeliveryComponent point : GRAD_SITM_DeliveryComponent.GetAll())
		{
			if (point.HasNameTag())
				point.ServerSetNameTag(side);
		}
		ClosePick();

		Print(string.Format("GRAD_SITM Alliance: Santa named %1.", typename.EnumToString(GRAD_SITM_ESide, side)));

		if (side == GRAD_SITM_ESide.NONE)
		{
			Tell(callerId, "You named nobody. If you win now, you win alone.");
			return;
		}

		Tell(callerId, string.Format("You named the %1. If you win, they share the victory.", GRAD_SITM_Sides.DisplayName(side)));

		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int playerId : players)
		{
			if (GRAD_SITM_Sides.FromPlayer(playerId) == side)
				Tell(playerId, "Santa has named your team. If Santa wins, you share the victory.");
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Tell(int playerId, string text)
	{
		COA_PlayerRplToOwnerManager owner = COA_PlayerRplToOwnerManager.GetForPlayer(playerId);
		if (owner)
			owner.GRAD_SITM_ShowMessage(text);
	}

	//------------------------------------------------------------------------------------------------
	protected void SendState()
	{
		if (m_iSantaId <= 0)
			return;

		COA_PlayerRplToOwnerManager owner = COA_PlayerRplToOwnerManager.GetForPlayer(m_iSantaId);
		if (owner)
			owner.GRAD_SITM_PartnerState(m_bPickOpen, m_ePartner);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAlive(IEntity character)
	{
		return character && GRAD_SITM_SackComponent.IsCharacterAlive(character);
	}

	//------------------------------------------------------------------------------------------------
	//------------------------------------------------------------------------------------------------
	// CLIENT
	//------------------------------------------------------------------------------------------------

	//! Client: the server says whether a choice is open.
	void ClientState(bool open, int partnerValue)
	{
		if (System.IsConsoleApp())
			return;

		m_bClientOpen = open;
		RemoveListeners();
		ClearHud();
		CloseDialog();
		GetGame().GetCallqueue().Remove(ClientTick);

		if (!open)
			return;

		m_eClientPartner = partnerValue;
		AddListeners();
		OpenDialog();
		GetGame().GetCallqueue().CallLater(ClientTick, 1000, true);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: is a choice waiting for this player (only ever true on Santa's machine)?
	bool IsLocalPickOpen()
	{
		return m_bClientOpen;
	}

	//------------------------------------------------------------------------------------------------
	//! Client: the clickable choice.
	void OpenDialog()
	{
		if (!m_bClientOpen)
			return;

		CloseDialog();
		ClearHud();
		m_Dialog = SCR_ConfigurableDialogUi.CreateFromPreset(DIALOG_PRESETS, "partner", new GRAD_SITM_PartnerDialog());
		if (!m_Dialog)
		{
			Print("GRAD_SITM Alliance: the partner dialog did not open, only the keys work.", LogLevel.WARNING);
			ShowHud();
			return;
		}

		m_Dialog.SetMessage(string.Format("Name one team, or nobody. Now: %1.", PartnerName()));
	}

	//------------------------------------------------------------------------------------------------
	protected void CloseDialog()
	{
		// Forget it first, so its closing is not taken for Santa closing the window.
		SCR_ConfigurableDialogUi dialog = m_Dialog;
		m_Dialog = null;
		if (dialog)
			dialog.Close();
	}

	//------------------------------------------------------------------------------------------------
	//! Client: Santa closed the window (Later, Esc). The reminder takes its place.
	void OnDialogClosed(SCR_ConfigurableDialogUi dialog)
	{
		if (dialog != m_Dialog)
			return;

		m_Dialog = null;
		if (m_bClientOpen)
			ShowHud();
	}

	//------------------------------------------------------------------------------------------------
	protected string PartnerName()
	{
		if (m_eClientPartner == GRAD_SITM_ESide.NONE)
			return "nobody";
		return "the " + GRAD_SITM_Sides.DisplayName(m_eClientPartner);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: the choice goes away when Santa dies (not when he is only knocked out).
	protected void ClientTick()
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());
		if (!character || character.GetCharacterController().GetLifeState() == ECharacterLifeState.DEAD)
			ClientState(false, GRAD_SITM_ESide.NONE);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddListeners()
	{
		InputManager input = GetGame().GetInputManager();
		if (!input || m_bListenersAdded)
			return;

		input.AddActionListener("GRAD_SITM_PartnerNobody", EActionTrigger.DOWN, OnNobodyKey);
		input.AddActionListener("GRAD_SITM_PartnerSpecialForces", EActionTrigger.DOWN, OnSpecialForcesKey);
		input.AddActionListener("GRAD_SITM_PartnerMafia", EActionTrigger.DOWN, OnMafiaKey);
		input.AddActionListener("GRAD_SITM_PartnerRebels", EActionTrigger.DOWN, OnRebelsKey);
		m_bListenersAdded = true;
	}

	//------------------------------------------------------------------------------------------------
	protected void RemoveListeners()
	{
		InputManager input = GetGame().GetInputManager();
		if (!input || !m_bListenersAdded)
			return;

		input.RemoveActionListener("GRAD_SITM_PartnerNobody", EActionTrigger.DOWN, OnNobodyKey);
		input.RemoveActionListener("GRAD_SITM_PartnerSpecialForces", EActionTrigger.DOWN, OnSpecialForcesKey);
		input.RemoveActionListener("GRAD_SITM_PartnerMafia", EActionTrigger.DOWN, OnMafiaKey);
		input.RemoveActionListener("GRAD_SITM_PartnerRebels", EActionTrigger.DOWN, OnRebelsKey);
		m_bListenersAdded = false;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnNobodyKey(float value = 0.0, EActionTrigger reason = 0)
	{
		Request(GRAD_SITM_ESide.NONE);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnSpecialForcesKey(float value = 0.0, EActionTrigger reason = 0)
	{
		Request(GRAD_SITM_ESide.SPECIAL_FORCES);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnMafiaKey(float value = 0.0, EActionTrigger reason = 0)
	{
		Request(GRAD_SITM_ESide.MAFIA);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnRebelsKey(float value = 0.0, EActionTrigger reason = 0)
	{
		Request(GRAD_SITM_ESide.REBELS);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: send the choice (key or dialog button).
	void Request(GRAD_SITM_ESide side)
	{
		if (!m_bClientOpen)
			return;

		COA_PlayerRplToAuthorityManager requests = COA_PlayerRplToAuthorityManager.GetInstance();
		if (requests)
			requests.GRAD_SITM_RequestPartner(side);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: the choice panel, bottom centre, above Santa's shout bar.
	protected void ShowHud()
	{
		WorkspaceWidget workspace = GetGame().GetWorkspace();
		if (!workspace)
			return;

		int flags = WidgetFlags.VISIBLE | WidgetFlags.NOFOCUS | WidgetFlags.IGNORE_CURSOR;

		m_wRoot = workspace.CreateWidget(WidgetType.FrameWidgetTypeID, flags, Color.White, 100);
		if (!m_wRoot)
			return;

		FrameSlot.SetAnchorMin(m_wRoot, 0.5, 1);
		FrameSlot.SetAnchorMax(m_wRoot, 0.5, 1);
		FrameSlot.SetSizeToContent(m_wRoot, false);
		FrameSlot.SetSize(m_wRoot, HUD_WIDTH, HUD_HEIGHT);
		FrameSlot.SetPos(m_wRoot, -HUD_WIDTH * 0.5, -244);

		ImageWidget panel = ImageWidget.Cast(workspace.CreateWidget(WidgetType.ImageWidgetTypeID, flags, Color.White, 0, m_wRoot));
		if (panel)
		{
			panel.SetColor(Color.FromRGBA(8, 8, 10, 200));
			Place(panel, 0, 0, HUD_WIDTH, HUD_HEIGHT);
		}

		AddLine(workspace, string.Format("WHO SHARES YOUR VICTORY? (now: %1)", PartnerName()), 6);
		AddLine(workspace, "Num 1 Special forces    Num 2 Mafia    Num 3 Rebels    Num 0 Nobody", 30);
		AddLine(workspace, "or click: \"Choose your partner\" at a present", 54);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddLine(WorkspaceWidget workspace, string text, float y)
	{
		int flags = WidgetFlags.VISIBLE | WidgetFlags.NOFOCUS | WidgetFlags.IGNORE_CURSOR;
		TextWidget label = TextWidget.Cast(workspace.CreateWidget(WidgetType.TextWidgetTypeID, flags, Color.White, 1, m_wRoot));
		if (!label)
			return;

		Place(label, 10, y, HUD_WIDTH - 20, 22);
		label.SetExactFontSize(16);
		label.SetText(text);
	}

	//------------------------------------------------------------------------------------------------
	protected void Place(Widget widget, float x, float y, float w, float h)
	{
		FrameSlot.SetAnchorMin(widget, 0, 0);
		FrameSlot.SetAnchorMax(widget, 0, 0);
		FrameSlot.SetSizeToContent(widget, false);
		FrameSlot.SetSize(widget, w, h);
		FrameSlot.SetPos(widget, x, y);
	}

	//------------------------------------------------------------------------------------------------
	protected void ClearHud()
	{
		if (m_wRoot)
			m_wRoot.RemoveFromHierarchy();
		m_wRoot = null;
	}
}

//------------------------------------------------------------------------------------------------
//! Client -> server. The caller is the controller's player, never a parameter.
modded class COA_PlayerRplToAuthorityManager
{
	//------------------------------------------------------------------------------------------------
	void GRAD_SITM_RequestPartner(int side)
	{
		Rpc(RpcAsk_GRAD_SITM_Partner, side);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_GRAD_SITM_Partner(int side)
	{
		GRAD_SITM_Alliance.ServerRequestPartner(GetCallerPlayerId(), side);
	}
}

//------------------------------------------------------------------------------------------------
//! Server -> Santa.
modded class COA_PlayerRplToOwnerManager
{
	//------------------------------------------------------------------------------------------------
	void GRAD_SITM_PartnerState(bool open, int partner)
	{
		PlayerController pc = PlayerController.Cast(GetOwner());
		if (pc && pc.GetPlayerId() == SCR_PlayerController.GetLocalPlayerId())
			RpcDo_GRAD_SITM_PartnerState(open, partner);
		else
			Rpc(RpcDo_GRAD_SITM_PartnerState, open, partner);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_GRAD_SITM_PartnerState(bool open, int partner)
	{
		GRAD_SITM_Alliance.GetInstance().ClientState(open, partner);
	}
}
