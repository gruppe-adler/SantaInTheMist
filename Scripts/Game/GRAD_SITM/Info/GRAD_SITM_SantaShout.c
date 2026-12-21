//------------------------------------------------------------------------------------------------
//! Santa's shout. Replaces the timed sack signals of Santa's team (hunters carrying the sack still
//! give the timed signals of GRAD_SITM_Markers).
//!
//!  - Every SHOUT_INTERVAL_S (60 s) Santa shouts HO HO HO. It is audible on the whole map
//!    (SHOUT_HEARING_M, 10 km, quieter with distance) and puts a map marker on every client that is
//!    only accurate to SHOUT_MARKER_RADIUS_M (500 m): Santa is somewhere inside the circle.
//!  - Santa can shout on purpose (key GRAD_SITM_ShoutNow) to time the reveal; the automatic timer
//!    starts again from the full interval. A shout on purpose has a short cooldown.
//!  - Santa can hold the shout back (key GRAD_SITM_SuppressShout, a toggle). That FREEZES the
//!    countdown and drains his stamina, and plays a suppress sound audible within
//!    SHOUT_MUFFLED_HEARING_M (100 m). It lasts at most SHOUT_SUPPRESS_MAX_S (60 s). When the time is
//!    up (or his stamina is gone) the shout is RELEASED automatically: a loud shout with its own
//!    sound, the marker and the flare, and the countdown starts again. Ending it by key releases
//!    the shout the same way: holding it back only postpones the shout, it never cancels it. After it ends, a cooldown as long as the time used follows, so it cannot
//!    be held for ever.
//!  - A timeout bar on Santa's screen shows the time until the next automatic shout.
//!
//! Who is Santa: GRAD_SITM_Sides.FindSantaPlayerId (CIV side, UNARMED role).
//!
//! How it travels (same pattern as GRAD_SITM_Markers / GRAD_SITM_SackRequests):
//!   client -> server: modded COA_PlayerRplToAuthorityManager (GRAD_SITM_RequestSuppress / ...ShoutNow),
//!   server -> client: modded COA_PlayerRplToOwnerManager (GRAD_SITM_PlayShout to everybody,
//!   GRAD_SITM_ShoutState to Santa only, once a second).
//!
//! Sound: the sound is played on each client by AudioSystem.PlayEvent at a point 20 m from the
//! listener in the direction of Santa (so it has a direction), with one audio project per loudness
//! tier (near / mid / far) instead of real distance attenuation, because a 10 km 3D sound is not
//! practical. The samples in Sounds/ are placeholders (see README).
//!
//! Log trail (grep "GRAD_SITM Shout:"): server "shout" lines, client "play" lines, request lines.
//!
//! Stamina is drained on Santa's own machine (stamina is owned by the client).
//!
//! NOT COMPILED YET (written without Workbench).
enum GRAD_SITM_EShoutKind
{
	REGULAR,    //!< the automatic shout
	MANUAL,     //!< Santa shouted on purpose
	RELEASE,    //!< the held-back shout was released
	SUPPRESS    //!< Santa started holding it back (the quiet sound, audible close by)
}

//------------------------------------------------------------------------------------------------
class GRAD_SITM_SantaShout
{
	protected static ref GRAD_SITM_SantaShout s_Instance;

	// Server
	protected bool m_bRunning;
	protected bool m_bHudHidden;      //!< the bar is hidden on purpose (explainer camera)
	protected int m_iSecondsToShout;
	protected bool m_bSuppressing;
	protected int m_iSuppressLeft;
	protected int m_iSuppressCooldown;
	protected int m_iManualCooldown;
	protected int m_iLastSantaId;

	// Client (Santa's own machine)
	protected const int CLIENT_STATE_TIMEOUT_MS = 3000;
	protected bool m_bClientActive;
	protected bool m_bListenersAdded;
	protected int m_iClientTimerLeft;
	protected int m_iClientInterval = 60;
	protected bool m_bClientSuppressing;
	protected int m_iClientSuppressLeft;
	protected int m_iClientSuppressCooldown;
	protected int m_iClientManualCooldown;
	protected float m_fClientStateStampMs;
	protected Widget m_wRoot;
	protected Widget m_wFill;          //!< the bar: its width is the share of time left
	protected TextWidget m_wText;      //!< small caption above the bar
	protected TextWidget m_wCounter;   //!< seconds left, next to the bar

	protected const int HUD_WIDTH = 420;
	protected const int HUD_HEIGHT = 52;
	protected const int HUD_BAR_X = 8;
	protected const int HUD_BAR_Y = 30;
	protected const int HUD_BAR_WIDTH = 330;
	protected const int HUD_BAR_HEIGHT = 12;

	//------------------------------------------------------------------------------------------------
	static GRAD_SITM_SantaShout GetInstance()
	{
		if (!s_Instance)
			s_Instance = new GRAD_SITM_SantaShout();
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	//------------------------------------------------------------------------------------------------
	// API FOR THE GAME MODE (server)
	//------------------------------------------------------------------------------------------------

	//! Client: hide / show Santa's countdown bar (the explainer camera hides it while it films).
	static void SetHudVisible(bool visible)
	{
		GRAD_SITM_SantaShout instance = GetInstance();
		instance.m_bHudHidden = !visible;
		if (instance.m_wRoot)
			instance.m_wRoot.SetVisible(visible);
	}

	//! Server: are shouts running (the match is on)? Other systems (the
	//! dropped-sack flares) follow it.
	static bool IsRunning()
	{
		return s_Instance && s_Instance.m_bRunning;
	}

	//! Server: the match begins. The first automatic shout comes one interval later (the head start
	//! does not block shouting, it is a gentlemen's agreement).
	static void ServerStart()
	{
		if (!Replication.IsServer())
			return;
		GetInstance().StartServer();
	}

	//! Server: end of the match. No more shouts, Santa's bar disappears.
	static void ServerStop()
	{
		if (!Replication.IsServer())
			return;
		GetInstance().StopServer();
	}

	//! Server: new round.
	static void ServerReset()
	{
		if (!Replication.IsServer())
			return;
		GetInstance().StopServer();
	}

	//! Server: a client asked to switch suppressing on or off.
	static void ServerRequestSuppress(int callerId, bool on, bool exhausted = false)
	{
		if (!Replication.IsServer())
			return;
		GetInstance().HandleSuppressRequest(callerId, on, exhausted);
	}

	//! Server: a client asked to shout now.
	static void ServerRequestShoutNow(int callerId)
	{
		if (!Replication.IsServer())
			return;
		GetInstance().HandleShoutNowRequest(callerId);
	}

	//------------------------------------------------------------------------------------------------
	//------------------------------------------------------------------------------------------------
	// SERVER
	//------------------------------------------------------------------------------------------------

	//------------------------------------------------------------------------------------------------
	protected void StartServer()
	{
		m_bRunning = true;
		// The head start is a gentlemen's agreement: shouting is never blocked by it, the first
		// automatic shout comes one interval after the start.
		m_iSecondsToShout = GRAD_SITM_Config.SHOUT_INTERVAL_S;
		m_bSuppressing = false;
		m_iSuppressLeft = 0;
		m_iSuppressCooldown = 0;
		m_iManualCooldown = 0;

		GetGame().GetCallqueue().Remove(ServerTick);
		GetGame().GetCallqueue().CallLater(ServerTick, 1000, true);
		Print(string.Format("GRAD_SITM Shout: started, a shout every %1 s.", GRAD_SITM_Config.SHOUT_INTERVAL_S));
	}

	//------------------------------------------------------------------------------------------------
	protected void StopServer()
	{
		GetGame().GetCallqueue().Remove(ServerTick);
		m_bRunning = false;
		m_bSuppressing = false;

		if (m_iLastSantaId > 0)
			SendState(m_iLastSantaId, false);
		m_iLastSantaId = 0;
		Print("GRAD_SITM Shout: stopped.");
	}

	//------------------------------------------------------------------------------------------------
	//! Server, once a second while running.
	protected void ServerTick()
	{
		if (!m_bRunning)
			return;

		int santaId = GRAD_SITM_Sides.FindSantaPlayerId();
		if (m_iLastSantaId > 0 && m_iLastSantaId != santaId)
			SendState(m_iLastSantaId, false);
		m_iLastSantaId = santaId;

		if (santaId <= 0 || !IsSantaAlive(santaId))
		{
			// No Santa (or dead): nothing is shouted, nothing is suppressed.
			if (m_bSuppressing)
				EndSuppress();
			return;
		}

		if (m_iSuppressCooldown > 0)
			m_iSuppressCooldown--;
		if (m_iManualCooldown > 0)
			m_iManualCooldown--;

		if (m_bSuppressing)
		{
			// The countdown is frozen while he holds the shout back.
			m_iSuppressLeft--;
			if (m_iSuppressLeft <= 0)
			{
				Print("GRAD_SITM Shout: suppressing ran out (maximum time), the shout is released.");
				ReleaseShout();
			}
		}
		else
		{
			m_iSecondsToShout--;
			if (m_iSecondsToShout <= 0)
			{
				Fire(GRAD_SITM_EShoutKind.REGULAR);
				m_iSecondsToShout = GRAD_SITM_Config.SHOUT_INTERVAL_S;
			}
		}

		SendState(santaId, true);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsSantaAlive(int santaId)
	{
		IEntity santa = GetGame().GetPlayerManager().GetPlayerControlledEntity(santaId);
		return santa && GRAD_SITM_SackComponent.IsCharacterAlive(santa);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: Santa shouts. REGULAR, MANUAL and RELEASE are loud: heard on the whole map, a marker
	//! and a red flare. SUPPRESS is the quiet sound of holding it back, heard close by only.
	protected void Fire(GRAD_SITM_EShoutKind kind)
	{
		int santaId = GRAD_SITM_Sides.FindSantaPlayerId();
		if (santaId <= 0)
			return;

		IEntity santa = GetGame().GetPlayerManager().GetPlayerControlledEntity(santaId);
		if (!santa || !GRAD_SITM_SackComponent.IsCharacterAlive(santa))
			return;

		vector pos = santa.GetOrigin();
		bool loud = kind != GRAD_SITM_EShoutKind.SUPPRESS;

		// Which of the recordings: three HO HO HOs, two suppress sounds, one release.
		int variant;
		if (kind == GRAD_SITM_EShoutKind.SUPPRESS)
			variant = Math.RandomInt(0, 2);
		else if (kind != GRAD_SITM_EShoutKind.RELEASE)
			variant = Math.RandomInt(0, 3);

		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int playerId : players)
		{
			COA_PlayerRplToOwnerManager owner = COA_PlayerRplToOwnerManager.GetForPlayer(playerId);
			if (owner)
				owner.GRAD_SITM_PlayShout(pos, kind, variant);
		}

		if (loud)
		{
			GRAD_SITM_Markers.ServerAddShoutMarker(pos);
			SpawnFlare(santa);
			m_iManualCooldown = GRAD_SITM_Config.SHOUT_MANUAL_COOLDOWN_S;
		}

		Print(string.Format("GRAD_SITM Shout: Santa (player %1), %2, variant %3.", santaId, typename.EnumToString(GRAD_SITM_EShoutKind, kind), variant));
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a red flare goes up from Santa on every loud shout (prefab GRAD_SITM_Assets.SHOUT_FLARE,
	//! a projectile; it is spawned above Santa and launched straight up).
	protected void SpawnFlare(IEntity santa)
	{
		GRAD_SITM_Flare.Launch(GRAD_SITM_Assets.SHOUT_FLARE, santa.GetOrigin(), santa, "shout");
	}

	//------------------------------------------------------------------------------------------------
	protected void HandleSuppressRequest(int callerId, bool on, bool exhausted)
	{
		int santaId = GRAD_SITM_Sides.FindSantaPlayerId();
		Print(string.Format("GRAD_SITM Shout: server got suppress request from player %1 (on %2, exhausted %3, Santa is %4, suppressing %5, cooldown %6).", callerId, on, exhausted, santaId, m_bSuppressing, m_iSuppressCooldown));

		if (!m_bRunning || callerId != santaId || !IsSantaAlive(santaId))
			return;

		if (on)
		{
			if (m_bSuppressing || m_iSuppressCooldown > 0)
				return;

			m_bSuppressing = true;
			m_iSuppressLeft = GRAD_SITM_Config.SHOUT_SUPPRESS_MAX_S;
			Fire(GRAD_SITM_EShoutKind.SUPPRESS);
		}
		else if (m_bSuppressing)
		{
			// Letting go (key) or running out of stamina: the held-back shout comes out. Ending it
			// without a shout would let Santa dodge the shout by toggling the key.
			ReleaseShout();
		}

		SendState(santaId, true);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the held-back shout is released (time up, or no stamina left): suppressing ends, a loud
	//! shout follows, and the countdown starts again from the full interval.
	protected void ReleaseShout()
	{
		EndSuppress();
		Fire(GRAD_SITM_EShoutKind.RELEASE);
		m_iSecondsToShout = GRAD_SITM_Config.SHOUT_INTERVAL_S;
	}

	//------------------------------------------------------------------------------------------------
	protected void HandleShoutNowRequest(int callerId)
	{
		int santaId = GRAD_SITM_Sides.FindSantaPlayerId();
		Print(string.Format("GRAD_SITM Shout: server got shout-now request from player %1 (Santa is %2, cooldown %3).", callerId, santaId, m_iManualCooldown));

		if (!m_bRunning || callerId != santaId || !IsSantaAlive(santaId) || m_iManualCooldown > 0)
		{
			Print(string.Format("GRAD_SITM Shout: shout-now rejected (running %1, caller is Santa %2, cooldown %3 s).", m_bRunning, callerId == santaId, m_iManualCooldown));
			return;
		}

		// Shouting on purpose ends holding back: it would make no sense to hold it back and shout.
		if (m_bSuppressing)
			EndSuppress();

		Fire(GRAD_SITM_EShoutKind.MANUAL);
		m_iSecondsToShout = GRAD_SITM_Config.SHOUT_INTERVAL_S;
		SendState(santaId, true);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: suppressing is over. The cooldown is as long as the time it was used.
	protected void EndSuppress()
	{
		if (!m_bSuppressing)
			return;

		m_bSuppressing = false;
		m_iSuppressCooldown = Math.Max(GRAD_SITM_Config.SHOUT_SUPPRESS_MAX_S - m_iSuppressLeft, 0);
		m_iSuppressLeft = 0;
		Print(string.Format("GRAD_SITM Shout: suppressing ended, cooldown %1 s.", m_iSuppressCooldown));
	}

	//------------------------------------------------------------------------------------------------
	protected void SendState(int santaId, bool active)
	{
		COA_PlayerRplToOwnerManager owner = COA_PlayerRplToOwnerManager.GetForPlayer(santaId);
		if (owner)
			owner.GRAD_SITM_ShoutState(active, m_iSecondsToShout, GRAD_SITM_Config.SHOUT_INTERVAL_S, m_bSuppressing, m_iSuppressLeft, m_iSuppressCooldown, m_iManualCooldown);
	}

	//------------------------------------------------------------------------------------------------
	//------------------------------------------------------------------------------------------------
	// CLIENT
	//------------------------------------------------------------------------------------------------

	//------------------------------------------------------------------------------------------------
	//! Client: does this machine belong to Santa while a match runs (the server told it so)?
	bool IsLocalSantaActive()
	{
		DropStaleClientState();
		return m_bClientActive;
	}

	//------------------------------------------------------------------------------------------------
	//! Client: the server repeats Santa's state every second. Without it (disconnect, new session, role
	//! change, death) this machine is not Santa any more; this object outlives the session.
	protected void DropStaleClientState()
	{
		if (!m_bClientActive)
			return;

		float age = GetGame().GetWorld().GetWorldTime() - m_fClientStateStampMs;
		if (age >= 0 && age < CLIENT_STATE_TIMEOUT_MS)   // negative: the stamp is from an earlier world
			return;

		m_bClientActive = false;
		RemoveListeners();
		ClearHud();
		GetGame().GetCallqueue().Remove(ClientTick);
	}

	//------------------------------------------------------------------------------------------------
	bool IsLocalSuppressing()
	{
		return m_bClientActive && m_bClientSuppressing;
	}

	//------------------------------------------------------------------------------------------------
	//! Client: the state of Santa's shout (only Santa's machine gets it, once a second).
	void ClientState(bool active, int timerLeft, int interval, bool suppressing, int suppressLeft, int suppressCooldown, int manualCooldown)
	{
		if (System.IsConsoleApp())
			return;

		DropStaleClientState();   // also re-adds the key listeners in a new session
		m_bClientActive = active;
		m_iClientTimerLeft = timerLeft;
		m_iClientInterval = Math.Max(interval, 1);
		m_bClientSuppressing = suppressing;
		m_iClientSuppressLeft = suppressLeft;
		m_iClientSuppressCooldown = suppressCooldown;
		m_iClientManualCooldown = manualCooldown;
		m_fClientStateStampMs = GetGame().GetWorld().GetWorldTime();

		if (!active)
		{
			RemoveListeners();
			ClearHud();
			GetGame().GetCallqueue().Remove(ClientTick);
			return;
		}

		AddListeners();
		EnsureHud();

		// Ticks for the smooth bar and the stamina drain.
		GetGame().GetCallqueue().Remove(ClientTick);
		GetGame().GetCallqueue().CallLater(ClientTick, 200, true);
		UpdateHud();
	}

	//------------------------------------------------------------------------------------------------
	protected void AddListeners()
	{
		if (m_bListenersAdded)
			return;

		InputManager input = GetGame().GetInputManager();
		if (!input)
		{
			Print("GRAD_SITM Shout: no input manager, the shout keys do not work.", LogLevel.WARNING);
			return;
		}

		input.AddActionListener("GRAD_SITM_ShoutNow", EActionTrigger.DOWN, OnShoutNowKey);
		input.AddActionListener("GRAD_SITM_SuppressShout", EActionTrigger.DOWN, OnSuppressKey);
		m_bListenersAdded = true;
		Print("GRAD_SITM Shout: key listeners added (GRAD_SITM_ShoutNow, GRAD_SITM_SuppressShout).");
	}

	//------------------------------------------------------------------------------------------------
	protected void RemoveListeners()
	{
		if (!m_bListenersAdded)
			return;

		InputManager input = GetGame().GetInputManager();
		if (input)
		{
			input.RemoveActionListener("GRAD_SITM_ShoutNow", EActionTrigger.DOWN, OnShoutNowKey);
			input.RemoveActionListener("GRAD_SITM_SuppressShout", EActionTrigger.DOWN, OnSuppressKey);
		}
		m_bListenersAdded = false;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnShoutNowKey(float value = 0.0, EActionTrigger reason = 0)
	{
		Print(string.Format("GRAD_SITM Shout: shout-now key pressed (active %1, cooldown %2).", m_bClientActive, m_iClientManualCooldown));
		if (!m_bClientActive || m_iClientManualCooldown > 0)
			return;

		COA_PlayerRplToAuthorityManager requests = COA_PlayerRplToAuthorityManager.GetInstance();
		if (requests)
			requests.GRAD_SITM_RequestShoutNow();
		else
			Print("GRAD_SITM Shout: key pressed, but COA_PlayerRplToAuthorityManager is missing.", LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	//! Toggle: starts suppressing, or ends it.
	protected void OnSuppressKey(float value = 0.0, EActionTrigger reason = 0)
	{
		Print(string.Format("GRAD_SITM Shout: suppress key pressed (active %1, suppressing %2, cooldown %3).", m_bClientActive, m_bClientSuppressing, m_iClientSuppressCooldown));
		if (!m_bClientActive)
			return;

		bool wanted = !m_bClientSuppressing;
		if (wanted && (m_iClientSuppressCooldown > 0 || GetLocalStamina() < GRAD_SITM_Config.SHOUT_STAMINA_MIN * 2))
			return;

		COA_PlayerRplToAuthorityManager requests = COA_PlayerRplToAuthorityManager.GetInstance();
		if (requests)
			requests.GRAD_SITM_RequestSuppress(wanted);
		else
			Print("GRAD_SITM Shout: key pressed, but COA_PlayerRplToAuthorityManager is missing.", LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	//! Client, 5 times a second while Santa's machine is active: smooth bar, stamina drain.
	protected void ClientTick()
	{
		DropStaleClientState();
		if (!m_bClientActive)
			return;

		UpdateHud();

		if (!m_bClientSuppressing)
			return;

		CharacterStaminaComponent stamina;
		CharacterControllerComponent controller;
		GetLocalStaminaComponents(controller, stamina);
		if (!controller || !stamina)
			return;

		if (controller.GetStamina() <= GRAD_SITM_Config.SHOUT_STAMINA_MIN)
		{
			Print("GRAD_SITM Shout: Santa is out of stamina, suppressing ends.");
			COA_PlayerRplToAuthorityManager requests = COA_PlayerRplToAuthorityManager.GetInstance();
			if (requests)
				requests.GRAD_SITM_RequestSuppress(false, true);
			return;
		}

		stamina.AddStamina(-GRAD_SITM_Config.SHOUT_STAMINA_DRAIN_PER_S * 0.2);
	}

	//------------------------------------------------------------------------------------------------
	protected void GetLocalStaminaComponents(out CharacterControllerComponent controller, out CharacterStaminaComponent stamina)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());
		if (!character)
			return;

		controller = character.GetCharacterController();
		if (controller)
			stamina = controller.GetStaminaComponent();
	}

	//------------------------------------------------------------------------------------------------
	protected float GetLocalStamina()
	{
		CharacterStaminaComponent stamina;
		CharacterControllerComponent controller;
		GetLocalStaminaComponents(controller, stamina);
		if (!controller)
			return 1;
		return controller.GetStamina();
	}

	//------------------------------------------------------------------------------------------------
	//! Client: one solid coloured rectangle (an ImageWidget without a texture), pixel position and size.
	//! Same way GRAD_PreloadIndicator (GRADLoadout) builds its bar.
	protected Widget CreateRect(WorkspaceWidget workspace, Widget parent, Color colour, float x, float y, float w, float h)
	{
		Widget widget = workspace.CreateWidget(WidgetType.ImageWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.NOFOCUS | WidgetFlags.IGNORE_CURSOR, Color.White, 0, parent);
		ImageWidget image = ImageWidget.Cast(widget);
		if (image)
			image.SetColor(colour);
		FrameSlot.SetAnchorMin(widget, 0, 0);
		FrameSlot.SetAnchorMax(widget, 0, 0);
		FrameSlot.SetSizeToContent(widget, false);
		FrameSlot.SetSize(widget, w, h);
		FrameSlot.SetPos(widget, x, y);
		return widget;
	}

	//------------------------------------------------------------------------------------------------
	protected TextWidget CreateLabel(WorkspaceWidget workspace, Widget parent, float x, float y, float w, float h, int fontSize)
	{
		TextWidget label = TextWidget.Cast(workspace.CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.NOFOCUS | WidgetFlags.IGNORE_CURSOR, Color.White, 1, parent));
		if (!label)
			return null;
		FrameSlot.SetAnchorMin(label, 0, 0);
		FrameSlot.SetAnchorMax(label, 0, 0);
		FrameSlot.SetSizeToContent(label, false);
		FrameSlot.SetSize(label, w, h);
		FrameSlot.SetPos(label, x, y);
		label.SetExactFontSize(fontSize);
		return label;
	}

	//------------------------------------------------------------------------------------------------
	//! Client: the timeout bar, built in code, bottom centre: a dark panel, a small caption, a bar that
	//! shrinks as the time runs out and the seconds left next to it. While suppressing, the bar shows
	//! the time left of the suppress, in orange.
	protected void EnsureHud()
	{
		if (m_wRoot)
			return;

		WorkspaceWidget workspace = GetGame().GetWorkspace();
		if (!workspace)
			return;

		m_wRoot = workspace.CreateWidget(WidgetType.FrameWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.NOFOCUS | WidgetFlags.IGNORE_CURSOR, Color.White, 100);
		if (!m_wRoot)
		{
			Print("GRAD_SITM Shout: the timeout bar could not be created.", LogLevel.WARNING);
			return;
		}

		// Bottom centre: anchored at the middle of the bottom edge, the offsets move it from there.
		FrameSlot.SetAnchorMin(m_wRoot, 0.5, 1);
		FrameSlot.SetAnchorMax(m_wRoot, 0.5, 1);
		FrameSlot.SetSizeToContent(m_wRoot, false);
		FrameSlot.SetSize(m_wRoot, HUD_WIDTH, HUD_HEIGHT);
		FrameSlot.SetPos(m_wRoot, -HUD_WIDTH * 0.5, -150);

		// Dark panel and the empty track of the bar.
		CreateRect(workspace, m_wRoot, Color.FromRGBA(8, 8, 10, 200), 0, 0, HUD_WIDTH, HUD_HEIGHT);
		CreateRect(workspace, m_wRoot, Color.FromRGBA(60, 60, 66, 255), HUD_BAR_X, HUD_BAR_Y, HUD_BAR_WIDTH, HUD_BAR_HEIGHT);

		// The fill is created after the track, so it is drawn on top of it.
		m_wFill = CreateRect(workspace, m_wRoot, Color.FromRGBA(224, 48, 48, 255), HUD_BAR_X, HUD_BAR_Y, HUD_BAR_WIDTH, HUD_BAR_HEIGHT);

		if (m_bHudHidden)
			m_wRoot.SetVisible(false);

		m_wText = CreateLabel(workspace, m_wRoot, HUD_BAR_X, 4, HUD_WIDTH - HUD_BAR_X * 2, 18, 14);
		m_wCounter = CreateLabel(workspace, m_wRoot, HUD_BAR_X + HUD_BAR_WIDTH + 10, 22, 66, 28, 22);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateHud()
	{
		if (!m_wRoot)
			return;

		// The server sends the state once a second; between two messages the bar runs on locally.
		float elapsed = (GetGame().GetWorld().GetWorldTime() - m_fClientStateStampMs) * 0.001;
		elapsed = Math.Clamp(elapsed, 0, 1);

		string label;
		float seconds;
		float fraction;
		Color colour;

		if (m_bClientSuppressing)
		{
			seconds = Math.Max(m_iClientSuppressLeft - elapsed, 0);
			fraction = seconds / GRAD_SITM_Config.SHOUT_SUPPRESS_MAX_S;
			colour = Color.FromRGBA(255, 154, 31, 255);
			label = "HOLDING THE SHOUT BACK, RELEASED IN";
		}
		else
		{
			seconds = Math.Max(m_iClientTimerLeft - elapsed, 0);
			fraction = seconds / m_iClientInterval;
			colour = Color.FromRGBA(224, 48, 48, 255);
			label = "NEXT HO HO HO";
			if (m_iClientSuppressCooldown > 0)
				label = label + string.Format("   (cannot hold back for %1 s)", m_iClientSuppressCooldown);
		}

		fraction = Math.Clamp(fraction, 0, 1);

		if (m_wText)
		{
			m_wText.SetText(label);
			m_wText.SetColor(colour);
		}

		if (m_wCounter)
		{
			m_wCounter.SetText(string.Format("%1 s", Math.Ceil(seconds)));
			m_wCounter.SetColor(colour);
		}

		if (m_wFill)
		{
			ImageWidget fill = ImageWidget.Cast(m_wFill);
			if (fill)
				fill.SetColor(colour);
			FrameSlot.SetSize(m_wFill, HUD_BAR_WIDTH * fraction, HUD_BAR_HEIGHT);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ClearHud()
	{
		if (m_wRoot)
			m_wRoot.RemoveFromHierarchy();

		m_wRoot = null;
		m_wFill = null;
		m_wText = null;
		m_wCounter = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Client: a shout was made at pos. Everybody gets this call; each machine decides by distance
	//! whether it hears it.
	void ClientPlay(vector pos, int kindValue, int variant)
	{
		if (System.IsConsoleApp())
			return;

		GRAD_SITM_EShoutKind kind = kindValue;
		vector listener = GetListenerPosition();
		float distance = vector.Distance(listener, pos);
		Print(string.Format("GRAD_SITM Shout: client got kind %1, variant %2, %3 m away.", typename.EnumToString(GRAD_SITM_EShoutKind, kindValue), variant, Math.Round(distance)));

		ResourceName project;
		string eventName;
		string text;

		if (kind == GRAD_SITM_EShoutKind.SUPPRESS)
		{
			// Holding the shout back: only close by.
			if (distance > GRAD_SITM_Config.SHOUT_MUFFLED_HEARING_M)
				return;

			GRAD_SITM_Assets.GetSuppressSound(variant, project, eventName);
			if (m_bClientActive)
				text = "You hold the shout back.";
			else
				text = "A stifled sound very close by...";
		}
		else
		{
			if (distance > GRAD_SITM_Config.SHOUT_HEARING_M)
				return;

			int tier = 2;
			if (distance <= GRAD_SITM_Config.SHOUT_NEAR_M)
				tier = 0;
			else if (distance <= GRAD_SITM_Config.SHOUT_MID_M)
				tier = 1;

			int soundKind = 0;
			if (kind == GRAD_SITM_EShoutKind.RELEASE)
				soundKind = 1;
			GRAD_SITM_Assets.GetShoutSound(soundKind, variant, tier, project, eventName);

			if (IsLocalSantaActive())
				text = "You shouted HO HO HO!";
			else
				text = string.Format("HO HO HO! You hear Santa to the %1.", DirectionName(listener, pos));
		}

		if (project.IsEmpty() || eventName.IsEmpty())
		{
			Print("GRAD_SITM Shout: no sound defined for this shout (project or event name empty).", LogLevel.WARNING);
			return;
		}

		// Played near the listener, a few metres towards the shout, so it has a direction.
		vector transform[4];
		Math3D.MatrixIdentity4(transform);
		vector toShout = pos - listener;
		toShout[1] = 0;
		float length = toShout.Length();
		transform[3] = listener;
		if (length > 1)
			transform[3] = listener + toShout * (Math.Min(length, GRAD_SITM_Config.SHOUT_DIRECTION_CUE_M) / length);

		AudioSystem.PlayEvent(project, eventName, transform);
		Print(string.Format("GRAD_SITM Shout: play %1 (distance %2 m).", eventName, Math.Round(distance)));
		GRAD_SITM_Messages.ShowLocal(text);
	}

	//------------------------------------------------------------------------------------------------
	protected vector GetListenerPosition()
	{
		CameraManager cameraManager = GetGame().GetCameraManager();
		if (cameraManager && cameraManager.CurrentCamera())
			return cameraManager.CurrentCamera().GetOrigin();

		IEntity entity = SCR_PlayerController.GetLocalControlledEntity();
		if (entity)
			return entity.GetOrigin();

		return vector.Zero;
	}

	//------------------------------------------------------------------------------------------------
	//! "north", "north-east", ... from the listener to the point (north = +z, east = +x).
	protected string DirectionName(vector from, vector to)
	{
		array<string> names = {"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"};
		float angle = Math.Atan2(to[0] - from[0], to[2] - from[2]) * Math.RAD2DEG;
		if (angle < 0)
			angle += 360;
		int index = Math.Round(angle / 45.0);
		return names[index % 8];
	}
}

//------------------------------------------------------------------------------------------------
//! Client -> server requests for the shout (switch suppressing on or off, shout now). The caller is
//! the controller's player (GetCallerPlayerId), never a parameter. Same pattern as GRAD_SITM_SackRequests.
modded class COA_PlayerRplToAuthorityManager
{
	//------------------------------------------------------------------------------------------------
	//! Client: ask the server to start or stop holding the shout back.
	void GRAD_SITM_RequestSuppress(bool on, bool exhausted = false)
	{
		Print(string.Format("GRAD_SITM Shout: sending suppress request (on %1, exhausted %2).", on, exhausted));
		Rpc(RpcAsk_GRAD_SITM_Suppress, on, exhausted);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_GRAD_SITM_Suppress(bool on, bool exhausted)
	{
		GRAD_SITM_SantaShout.ServerRequestSuppress(GetCallerPlayerId(), on, exhausted);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: ask the server to shout now.
	void GRAD_SITM_RequestShoutNow()
	{
		Print("GRAD_SITM Shout: sending shout-now request.");
		Rpc(RpcAsk_GRAD_SITM_ShoutNow);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_GRAD_SITM_ShoutNow()
	{
		GRAD_SITM_SantaShout.ServerRequestShoutNow(GetCallerPlayerId());
	}
}

//------------------------------------------------------------------------------------------------
//! Server -> client calls for the shout. A player whose controller is the local one (listen server,
//! Workbench host) gets the call directly, like COALITION does.
modded class COA_PlayerRplToOwnerManager
{
	//------------------------------------------------------------------------------------------------
	//! Server: a shout was made at pos. kind = GRAD_SITM_EShoutKind, variant = which recording.
	void GRAD_SITM_PlayShout(vector pos, int kind, int variant)
	{
		PlayerController pc = PlayerController.Cast(GetOwner());
		if (pc && pc.GetPlayerId() == SCR_PlayerController.GetLocalPlayerId())
			RpcDo_GRAD_SITM_PlayShout(pos, kind, variant);
		else
			Rpc(RpcDo_GRAD_SITM_PlayShout, pos, kind, variant);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the shout state, to Santa only.
	void GRAD_SITM_ShoutState(bool active, int timerLeft, int interval, bool suppressing, int suppressLeft, int suppressCooldown, int manualCooldown)
	{
		PlayerController pc = PlayerController.Cast(GetOwner());
		if (pc && pc.GetPlayerId() == SCR_PlayerController.GetLocalPlayerId())
			RpcDo_GRAD_SITM_ShoutState(active, timerLeft, interval, suppressing, suppressLeft, suppressCooldown, manualCooldown);
		else
			Rpc(RpcDo_GRAD_SITM_ShoutState, active, timerLeft, interval, suppressing, suppressLeft, suppressCooldown, manualCooldown);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_GRAD_SITM_PlayShout(vector pos, int kind, int variant)
	{
		GRAD_SITM_SantaShout.GetInstance().ClientPlay(pos, kind, variant);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_GRAD_SITM_ShoutState(bool active, int timerLeft, int interval, bool suppressing, int suppressLeft, int suppressCooldown, int manualCooldown)
	{
		GRAD_SITM_SantaShout.GetInstance().ClientState(active, timerLeft, interval, suppressing, suppressLeft, suppressCooldown, manualCooldown);
	}
}
