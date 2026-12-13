//------------------------------------------------------------------------------------------------
enum GRAD_SITM_EExplainerAnchor
{
	SANTA,      //!< Santa's character
	HUT,        //!< a delivery hut in use (side hut)
	FINAL_HUT,  //!< the final delivery hut
	EXFIL,      //!< an exfil point
	SACK,       //!< the sack
	PLAYER      //!< the local player's own character
}

//------------------------------------------------------------------------------------------------
//! Something that happens at the start of a shot (only on the server / host, it asks the game).
enum GRAD_SITM_EExplainerCue
{
	NONE,
	SHOUT,          //!< Santa shouts now (HO HO HO, flare, map circle)
	SUPPRESS_ON,    //!< Santa holds the shout back
	SUPPRESS_OFF
}

//------------------------------------------------------------------------------------------------
//! One camera shot of the explainer video.
class GRAD_SITM_ExplainerShot
{
	GRAD_SITM_EExplainerAnchor m_eAnchor;
	float m_fSeconds = 6;
	float m_fFov = 60;
	string m_sCaption;
	GRAD_SITM_EExplainerCue m_eCue;

	//! Straight move: camera offset and look-at offset from the start to the end of the shot, in the
	//! anchor's own axes (x right, y up, z forward).
	bool m_bOrbit;
	vector m_vFrom;
	vector m_vTo;
	vector m_vLookFrom;
	vector m_vLookTo;

	//! Orbit around the anchor (world axes): radius / height / angle (degrees, 0 = north) from -> to.
	float m_fRadiusFrom;
	float m_fRadiusTo;
	float m_fHeightFrom;
	float m_fHeightTo;
	float m_fAngleFrom;
	float m_fAngleTo;
	float m_fLookHeight = 1.5;

	//------------------------------------------------------------------------------------------------
	static GRAD_SITM_ExplainerShot Move(GRAD_SITM_EExplainerAnchor anchor, float seconds, float fov, vector from, vector to, vector lookFrom, vector lookTo, string caption, GRAD_SITM_EExplainerCue cue = GRAD_SITM_EExplainerCue.NONE)
	{
		GRAD_SITM_ExplainerShot shot = new GRAD_SITM_ExplainerShot();
		shot.m_eAnchor = anchor;
		shot.m_fSeconds = seconds;
		shot.m_fFov = fov;
		shot.m_vFrom = from;
		shot.m_vTo = to;
		shot.m_vLookFrom = lookFrom;
		shot.m_vLookTo = lookTo;
		shot.m_sCaption = caption;
		shot.m_eCue = cue;
		return shot;
	}

	//------------------------------------------------------------------------------------------------
	static GRAD_SITM_ExplainerShot Orbit(GRAD_SITM_EExplainerAnchor anchor, float seconds, float fov, float radiusFrom, float radiusTo, float heightFrom, float heightTo, float angleFrom, float angleTo, float lookHeight, string caption, GRAD_SITM_EExplainerCue cue = GRAD_SITM_EExplainerCue.NONE)
	{
		GRAD_SITM_ExplainerShot shot = new GRAD_SITM_ExplainerShot();
		shot.m_eAnchor = anchor;
		shot.m_fSeconds = seconds;
		shot.m_fFov = fov;
		shot.m_bOrbit = true;
		shot.m_fRadiusFrom = radiusFrom;
		shot.m_fRadiusTo = radiusTo;
		shot.m_fHeightFrom = heightFrom;
		shot.m_fHeightTo = heightTo;
		shot.m_fAngleFrom = angleFrom;
		shot.m_fAngleTo = angleTo;
		shot.m_fLookHeight = lookHeight;
		shot.m_sCaption = caption;
		shot.m_eCue = cue;
		return shot;
	}
}

//------------------------------------------------------------------------------------------------
//! The explainer video, shot in the game. A scripted camera flies the shot list (BuildShots, one shot
//! per scene of docs/gemini_video_prompt.md), tracking the real things of the running match (Santa,
//! a hut, the sack, an exfil), with the captions of the video as text and fades between the shots.
//! Record it with any screen recorder (OBS) and lay the narration over it.
//!
//! Start / stop: key HOME (GRAD_SITM_ExplainerToggle), skip a shot: END. Local to the machine that
//! presses it; the cues (Santa shouts, holds back) only work on the server / listen-server host and only
//! after the head start (the shout system runs from then on). Best staged with a few players or one
//! player with GRAD_SITM_Config.DEBUG_SACK_TO_ANY_PLAYER.
//!
//! NOT COMPILED YET (written without Workbench). The camera calls follow the tunnel tour camera of
//! EoHTunnelNetwork (SpawnEntity(SCR_CameraBase), SetVerticalFOV, CameraManager.SetCamera, SetWorldTransform).
class GRAD_SITM_Explainer
{
	protected static ref GRAD_SITM_Explainer s_Instance;

	protected const int FRAME_MS = 16;
	protected const float FADE_IN_S = 0.6;
	protected const float FADE_OUT_S = 0.5;

	protected ref array<ref GRAD_SITM_ExplainerShot> m_aShots = {};
	protected bool m_bRunning;
	protected int m_iShot;
	protected int m_iShotStartMs;
	protected bool m_bShotCueDone;

	protected CameraBase m_Camera;
	protected CameraBase m_PreviousCamera;

	protected Widget m_wRoot;
	protected Widget m_wFade;
	protected TextWidget m_wCaption;
	protected TextWidget m_wCaptionShadow;

	//------------------------------------------------------------------------------------------------
	static GRAD_SITM_Explainer GetInstance()
	{
		if (!s_Instance)
			s_Instance = new GRAD_SITM_Explainer();
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	bool IsRunning()
	{
		return m_bRunning;
	}

	//------------------------------------------------------------------------------------------------
	//! Key HOME.
	void Toggle()
	{
		if (m_bRunning)
			Stop();
		else
			Start();
	}

	//------------------------------------------------------------------------------------------------
	//! Key END: next shot.
	void Skip()
	{
		if (m_bRunning)
			StartShot(m_iShot + 1);
	}

	//------------------------------------------------------------------------------------------------
	//! The shots of the video. Offsets are metres; camera and look-at offsets are in the anchor's axes
	//! (x right, y up, z forward), orbits in world axes. Tune them after the first take.
	protected void BuildShots()
	{
		m_aShots.Clear();
		GRAD_SITM_EExplainerAnchor santa = GRAD_SITM_EExplainerAnchor.SANTA;
		GRAD_SITM_EExplainerAnchor hut = GRAD_SITM_EExplainerAnchor.HUT;

		// 1 Title: slow drone shot towards a hut in the mist
		m_aShots.Insert(GRAD_SITM_ExplainerShot.Move(hut, 8, 55, "-140 70 -260", "-25 22 -70", "0 4 0", "0 3 0", "SANTA IN THE MIST"));

		// 2 The teams: Santa, close, a slow push in
		m_aShots.Insert(GRAD_SITM_ExplainerShot.Orbit(santa, 8, 50, 7, 4, 1.6, 1.8, 200, 130, 1.5, "10-20 PLAYERS - 4 TEAMS - ONE LIFE"));

		// 3 Head start: over the shoulder, following Santa
		m_aShots.Insert(GRAD_SITM_ExplainerShot.Move(santa, 8, 60, "0.8 2.0 -3.6", "0.8 1.8 -2.6", "0 1.5 2", "0 1.5 3", string.Format("SANTA GETS A %1 SECOND HEAD START", GRAD_SITM_Config.HEAD_START_SECONDS)));

		// 4 HO HO HO + flare: close orbit, Santa shouts (cue), the camera tilts up with the flare
		m_aShots.Insert(GRAD_SITM_ExplainerShot.Orbit(santa, 9, 45, 3.2, 4.5, 1.5, 1.0, 20, 100, 1.7, string.Format("EVERY %1 SECONDS: HO HO HO + RED FLARE + MAP CIRCLE", GRAD_SITM_Config.SHOUT_INTERVAL_S), GRAD_SITM_EExplainerCue.SHOUT));

		// 5 Hunters hear it: a distant telephoto view of the glow
		m_aShots.Insert(GRAD_SITM_ExplainerShot.Move(santa, 8, 22, "-320 45 120", "-320 45 120", "0 90 0", "0 70 0", "HEARD UP TO 10 KM - LOUDER CLOSE BY"));

		// 6 Holding the shout back (cue: suppress on during the shot)
		m_aShots.Insert(GRAD_SITM_ExplainerShot.Move(santa, 8, 40, "0.5 1.6 -1.7", "0.3 1.5 -1.3", "0 1.6 0", "0 1.55 0", string.Format("HOLD IT BACK FOR UP TO %1 S - IT DRAINS STAMINA", GRAD_SITM_Config.SHOUT_SUPPRESS_MAX_S), GRAD_SITM_EExplainerCue.SUPPRESS_ON));

		// 7 Delivering a present at a hut
		m_aShots.Insert(GRAD_SITM_ExplainerShot.Move(hut, 8, 50, "5 1.7 -6", "2.5 1.4 -3.5", "0 1.1 0", "0 1.2 0", string.Format("4 OF 6 HUTS (HOLD %1 S) - THEN THE FINAL HUT (HOLD %2 S)", GRAD_SITM_Config.SIDE_HOLD_SECONDS, GRAD_SITM_Config.FINAL_HOLD_SECONDS), GRAD_SITM_EExplainerCue.SUPPRESS_OFF));

		// 8 The sack and the exfil
		m_aShots.Insert(GRAD_SITM_ExplainerShot.Orbit(GRAD_SITM_EExplainerAnchor.EXFIL, 9, 55, 55, 35, 28, 16, 0, 140, 1.0, string.Format("TAKE THE SACK - HOLD YOUR EXFIL FOR %1 S", GRAD_SITM_Config.EXFIL_HOLD_SECONDS)));

		// 9 Outro: pull up and away
		m_aShots.Insert(GRAD_SITM_ExplainerShot.Move(hut, 8, 55, "-20 8 -40", "-110 90 -300", "0 3 0", "0 3 0", "[server name / Discord link]"));
	}

	//------------------------------------------------------------------------------------------------
	protected void Start()
	{
		if (System.IsConsoleApp())
			return;

		CameraManager cameras = GetGame().GetCameraManager();
		if (!cameras)
			return;

		BuildShots();

		m_PreviousCamera = cameras.CurrentCamera();
		m_Camera = CameraBase.Cast(GetGame().SpawnEntity(SCR_CameraBase, GetGame().GetWorld()));
		if (!m_Camera)
		{
			Print("GRAD_SITM Explainer: the camera could not be created.", LogLevel.WARNING);
			return;
		}

		m_Camera.SetVerticalFOV(55);
		m_Camera.SetNearPlane(0.1);
		m_Camera.SetFarPlane(4000);
		cameras.SetCamera(m_Camera);

		BuildOverlay();
		GRAD_SITM_SantaShout.SetHudVisible(false);

		m_bRunning = true;
		Print("GRAD_SITM Explainer: started.");
		StartShot(0);
		GetGame().GetCallqueue().CallLater(Frame, FRAME_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void Stop()
	{
		GetGame().GetCallqueue().Remove(Frame);
		m_bRunning = false;

		// Do not leave Santa holding back when the video stops in the middle of a shot.
		if (Replication.IsServer())
		{
			int santaId = GRAD_SITM_Sides.FindSantaPlayerId();
			if (santaId > 0)
				GRAD_SITM_SantaShout.ServerRequestSuppress(santaId, false);
		}

		CameraManager cameras = GetGame().GetCameraManager();
		if (cameras && m_PreviousCamera)
			cameras.SetCamera(m_PreviousCamera);
		m_PreviousCamera = null;

		if (m_Camera)
			SCR_EntityHelper.DeleteEntityAndChildren(m_Camera);
		m_Camera = null;

		if (m_wRoot)
			m_wRoot.RemoveFromHierarchy();
		m_wRoot = null;
		m_wFade = null;
		m_wCaption = null;
		m_wCaptionShadow = null;

		GRAD_SITM_SantaShout.SetHudVisible(true);
		Print("GRAD_SITM Explainer: stopped.");
	}

	//------------------------------------------------------------------------------------------------
	protected void StartShot(int index)
	{
		if (index >= m_aShots.Count())
		{
			Stop();
			return;
		}

		m_iShot = index;
		m_iShotStartMs = System.GetTickCount();
		m_bShotCueDone = false;

		GRAD_SITM_ExplainerShot shot = m_aShots[index];
		if (m_Camera)
			m_Camera.SetVerticalFOV(shot.m_fFov);

		string caption = shot.m_sCaption;
		if (m_wCaption)
			m_wCaption.SetText(caption);
		if (m_wCaptionShadow)
			m_wCaptionShadow.SetText(caption);

		Print(string.Format("GRAD_SITM Explainer: shot %1 of %2 (%3 s): %4", index + 1, m_aShots.Count(), shot.m_fSeconds, caption));
	}

	//------------------------------------------------------------------------------------------------
	//! Every frame while the video runs.
	protected void Frame()
	{
		if (!m_bRunning || !m_Camera)
			return;

		// Somebody else took the camera (respawn, menu): take it back.
		CameraManager cameras = GetGame().GetCameraManager();
		if (cameras && cameras.CurrentCamera() != m_Camera)
			cameras.SetCamera(m_Camera);

		GRAD_SITM_ExplainerShot shot = m_aShots[m_iShot];
		float elapsed = (System.GetTickCount() - m_iShotStartMs) * 0.001;
		if (elapsed >= shot.m_fSeconds)
		{
			StartShot(m_iShot + 1);
			return;
		}

		if (!m_bShotCueDone)
		{
			m_bShotCueDone = true;
			DoCue(shot.m_eCue);
		}

		float t = elapsed / shot.m_fSeconds;
		float ease = t * t * (3 - 2 * t);

		// Where the anchor is now (the camera tracks it while it moves).
		vector anchor[4];
		if (!GetAnchorTransform(shot.m_eAnchor, anchor))
			return;

		vector camPos;
		vector lookAt;
		if (shot.m_bOrbit)
		{
			float radius = Math.Lerp(shot.m_fRadiusFrom, shot.m_fRadiusTo, ease);
			float height = Math.Lerp(shot.m_fHeightFrom, shot.m_fHeightTo, ease);
			float angle = Math.Lerp(shot.m_fAngleFrom, shot.m_fAngleTo, ease) * Math.DEG2RAD;
			camPos = anchor[3] + Vector(Math.Sin(angle) * radius, height, Math.Cos(angle) * radius);
			lookAt = anchor[3] + Vector(0, shot.m_fLookHeight, 0);
		}
		else
		{
			vector offset = vector.Lerp(shot.m_vFrom, shot.m_vTo, ease);
			vector look = vector.Lerp(shot.m_vLookFrom, shot.m_vLookTo, ease);
			camPos = anchor[3] + anchor[0] * offset[0] + anchor[1] * offset[1] + anchor[2] * offset[2];
			lookAt = anchor[3] + anchor[0] * look[0] + anchor[1] * look[1] + anchor[2] * look[2];
		}

		// Not below the ground.
		float groundY = GetGame().GetWorld().GetSurfaceY(camPos[0], camPos[2]);
		if (camPos[1] < groundY + 0.6)
			camPos[1] = groundY + 0.6;

		vector direction = lookAt - camPos;
		direction.Normalize();
		vector transform[4];
		Math3D.AnglesToMatrix(direction.VectorToAngles(), transform);
		transform[3] = camPos;
		m_Camera.SetWorldTransform(transform);

		// Fade from / to black at the cuts.
		float alpha = Math.Max(1 - elapsed / FADE_IN_S, (elapsed - (shot.m_fSeconds - FADE_OUT_S)) / FADE_OUT_S);
		alpha = Math.Clamp(alpha, 0, 1);
		ImageWidget fade = ImageWidget.Cast(m_wFade);
		if (fade)
			fade.SetColor(Color.FromRGBA(0, 0, 0, alpha * 255));
	}

	//------------------------------------------------------------------------------------------------
	protected void DoCue(GRAD_SITM_EExplainerCue cue)
	{
		if (cue == GRAD_SITM_EExplainerCue.NONE || !Replication.IsServer())
			return;

		int santaId = GRAD_SITM_Sides.FindSantaPlayerId();
		if (santaId <= 0)
			return;

		if (cue == GRAD_SITM_EExplainerCue.SHOUT)
			GRAD_SITM_SantaShout.ServerRequestShoutNow(santaId);
		else if (cue == GRAD_SITM_EExplainerCue.SUPPRESS_ON)
			GRAD_SITM_SantaShout.ServerRequestSuppress(santaId, true);
		else if (cue == GRAD_SITM_EExplainerCue.SUPPRESS_OFF)
			GRAD_SITM_SantaShout.ServerRequestSuppress(santaId, false);
	}

	//------------------------------------------------------------------------------------------------
	//! World transform of the thing the shot is about (falls back to the local player, then to the
	//! origin of the first hut, so a shot never has nothing to look at).
	protected bool GetAnchorTransform(GRAD_SITM_EExplainerAnchor kind, out vector transform[4])
	{
		IEntity entity = FindAnchor(kind);
		if (!entity)
			entity = SCR_PlayerController.GetLocalControlledEntity();
		if (!entity)
			return false;

		entity.GetWorldTransform(transform);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity FindAnchor(GRAD_SITM_EExplainerAnchor kind)
	{
		switch (kind)
		{
			case GRAD_SITM_EExplainerAnchor.SANTA:
			{
				int santaId = GRAD_SITM_Sides.FindSantaPlayerId();
				if (santaId > 0)
					return GetGame().GetPlayerManager().GetPlayerControlledEntity(santaId);
				return null;
			}
			case GRAD_SITM_EExplainerAnchor.HUT:
			{
				IEntity fallback;
				foreach (GRAD_SITM_DeliveryComponent hut : GRAD_SITM_DeliveryComponent.GetAll())
				{
					if (hut.IsHidden() || hut.IsFinal())
						continue;
					if (hut.IsSelected())
						return hut.GetOwner();
					if (!fallback)
						fallback = hut.GetOwner();
				}
				return fallback;
			}
			case GRAD_SITM_EExplainerAnchor.FINAL_HUT:
			{
				foreach (GRAD_SITM_DeliveryComponent hut : GRAD_SITM_DeliveryComponent.GetAll())
				{
					if (!hut.IsHidden() && hut.IsFinal())
						return hut.GetOwner();
				}
				return null;
			}
			case GRAD_SITM_EExplainerAnchor.EXFIL:
			{
				array<GRAD_SITM_ExfilComponent> exfils = GRAD_SITM_ExfilComponent.GetAll();
				if (!exfils.IsEmpty())
					return exfils[0].GetOwner();
				return null;
			}
			case GRAD_SITM_EExplainerAnchor.SACK:
			{
				GRAD_SITM_SackComponent sack = GRAD_SITM_SackComponent.GetInstance();
				if (sack)
					return sack.GetOwner();
				return null;
			}
			case GRAD_SITM_EExplainerAnchor.PLAYER:
				return SCR_PlayerController.GetLocalControlledEntity();
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Black fade layer and the caption (white text with a dark shadow, bottom centre).
	protected void BuildOverlay()
	{
		WorkspaceWidget workspace = GetGame().GetWorkspace();
		if (!workspace)
			return;

		int flags = WidgetFlags.VISIBLE | WidgetFlags.NOFOCUS | WidgetFlags.IGNORE_CURSOR;
		m_wRoot = workspace.CreateWidget(WidgetType.FrameWidgetTypeID, flags, Color.White, 200);
		if (!m_wRoot)
			return;

		FrameSlot.SetAnchorMin(m_wRoot, 0, 0);
		FrameSlot.SetAnchorMax(m_wRoot, 1, 1);
		FrameSlot.SetOffsets(m_wRoot, 0, 0, 0, 0);

		// Caption (shadow first, so the text is drawn over it).
		m_wCaptionShadow = CreateCaption(workspace, flags, 2, 2, Color.FromRGBA(0, 0, 0, 220), 1);
		m_wCaption = CreateCaption(workspace, flags, 0, 0, Color.White, 2);

		// The fade layer covers everything, above the caption.
		m_wFade = workspace.CreateWidget(WidgetType.ImageWidgetTypeID, flags, Color.White, 3, m_wRoot);
		ImageWidget fade = ImageWidget.Cast(m_wFade);
		if (fade)
			fade.SetColor(Color.FromRGBA(0, 0, 0, 255));
		FrameSlot.SetAnchorMin(m_wFade, 0, 0);
		FrameSlot.SetAnchorMax(m_wFade, 1, 1);
		FrameSlot.SetOffsets(m_wFade, 0, 0, 0, 0);
	}

	//------------------------------------------------------------------------------------------------
	protected TextWidget CreateCaption(WorkspaceWidget workspace, int flags, float dx, float dy, Color colour, int zOrder)
	{
		TextWidget text = TextWidget.Cast(workspace.CreateWidget(WidgetType.TextWidgetTypeID, flags, colour, zOrder, m_wRoot));
		if (!text)
			return null;

		// A point at the bottom centre; the widget grows around it (alignment 0.5 / 0.5).
		FrameSlot.SetAnchorMin(text, 0.5, 0.88);
		FrameSlot.SetAnchorMax(text, 0.5, 0.88);
		FrameSlot.SetAlignment(text, 0.5, 0.5);
		FrameSlot.SetSizeToContent(text, true);
		FrameSlot.SetOffsets(text, dx, dy, 0, 0);
		text.SetExactFontSize(34);
		text.SetColor(colour);
		return text;
	}
}
