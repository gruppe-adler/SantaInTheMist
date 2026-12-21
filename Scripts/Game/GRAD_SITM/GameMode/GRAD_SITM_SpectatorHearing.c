//------------------------------------------------------------------------------------------------
//! "Hear players": an extra row in the lobby's spectator channel list.
//!
//! COALITION Lobby (without COALITION VON) parks every spectator's character 100 km above the map
//! (COA_EntityHelper.ParkLocalSpectatorForVoN), so that spectators are never heard by the living.
//! The side effect is that the game's voice, which goes by the character's position, never
//! reaches a spectator either.
//!
//! Joining "Hear players" makes the character follow the spectator camera instead, and switches the
//! spectator's own microphone off, so nobody near the camera can be told anything. Joining any real
//! channel, or leaving the spectator screen, goes back to the lobby's parking and a working
//! microphone. The row is local to the player; no channel exists on the server.
//!
//! To go back to the lobby's behaviour, delete this file.
//!
//! NOT COMPILED YET (written without Workbench).
modded class COA_EntityHelper
{
	static const int GRAD_SITM_HEAR_CHANNEL_ID = 9999;
	protected static const float FOLLOW_DISTANCE_M = 5;
	protected static const int RELEASE_CHECK_MS = 1000;

	//! Local: this spectator is on the "Hear players" row.
	static bool s_bGRAD_SITM_HearPlayers;
	protected static bool s_bGRAD_SITM_MicOff;

	//------------------------------------------------------------------------------------------------
	static override void ParkLocalSpectatorForVoN()
	{
		IEntity specEntity = SCR_PlayerController.GetLocalMainEntity();
		if (!specEntity || !IsSpectator(specEntity))
			return;

		vector target;
		if (s_bGRAD_SITM_HearPlayers)
		{
			SetMicOff(true);

			CameraBase camera = GetGame().GetCameraManager().CurrentCamera();
			if (!camera)
				return;

			target = camera.GetOrigin();
			if (vector.DistanceSq(specEntity.GetOrigin(), target) < FOLLOW_DISTANCE_M * FOLLOW_DISTANCE_M)
				return;
		}
		else
		{
			SetMicOff(false);

			// The lobby's own parking: a cell of a 7x7x7 grid, 40 m apart, 100 km up
			int playerId = SCR_PlayerController.GetLocalPlayerId();
			int cell = playerId - (playerId / 343) * 343;
			int x = cell - (cell / 7) * 7;
			int y = (cell / 7) - (cell / 49) * 7;
			int z = cell / 49;
			target = Vector(40 * x, 100000 + 40 * y, 40 * z);

			if (vector.DistanceSq(specEntity.GetOrigin(), target) < 1)
				return;
		}

		vector mat[4];
		Math3D.MatrixIdentity4(mat);
		mat[3] = target;

		BaseGameEntity bgEntity = BaseGameEntity.Cast(specEntity);
		if (bgEntity)
			bgEntity.Teleport(mat);
		else
			specEntity.SetWorldTransform(mat);
	}

	//------------------------------------------------------------------------------------------------
	protected static void SetMicOff(bool off)
	{
		if (off == s_bGRAD_SITM_MicOff)
			return;

		PlayerController playerController = GetGame().GetPlayerController();
		if (!playerController)
			return;

		SCR_VONController von = SCR_VONController.Cast(playerController.FindComponent(SCR_VONController));
		if (!von)
			return;

		von.SetVONDisabled(off);
		s_bGRAD_SITM_MicOff = off;

		if (off)
			GetGame().GetCallqueue().CallLater(ReleaseWhenNoSpectator, RELEASE_CHECK_MS, true);
		else
			GetGame().GetCallqueue().Remove(ReleaseWhenNoSpectator);
	}

	//------------------------------------------------------------------------------------------------
	//! The player is no spectator any more (new round, respawn): speak again, and the row is off.
	protected static void ReleaseWhenNoSpectator()
	{
		IEntity main = SCR_PlayerController.GetLocalMainEntity();
		if (main && IsSpectator(main))
			return;

		s_bGRAD_SITM_HearPlayers = false;
		SetMicOff(false);
	}
}

//------------------------------------------------------------------------------------------------
//! The row in the channel list and its click.
modded class COA_SpectatorMenu
{
	override void UpdateChannel()
	{
		super.UpdateChannel();
		GRAD_SITM_EnsureHearRow();
	}

	//------------------------------------------------------------------------------------------------
	//! The lobby also patches the list row by row (a player moving channel rebuilds that block) and
	//! can rebuild it elsewhere; check every frame that the row is still there.
	override void OnMenuUpdate(float tDelta)
	{
		super.OnMenuUpdate(tDelta);
		GRAD_SITM_EnsureHearRow();
	}

	//------------------------------------------------------------------------------------------------
	protected void GRAD_SITM_EnsureHearRow()
	{
		// Without COALITION VON only: with it the spectator hears from the camera anyway
		if (!m_wVONChannels || CVON_VONGameModeComponent.GetInstance())
			return;

		string label = "Hear players (click to join)";
		if (COA_EntityHelper.s_bGRAD_SITM_HearPlayers)
			label = "Hear players (joined, mic off)";

		int count = m_wVONChannels.GetItemCount();
		for (int i = 0; i < count; i++)
		{
			COA_ListBoxElementComponent existing = m_wVONChannels.GetCRFElementComponent(i);
			if (existing && existing.m_iChannelId == COA_EntityHelper.GRAD_SITM_HEAR_CHANNEL_ID)
				return;
		}

		int rowIndex = m_wVONChannels.AddItemChannel(null, label);
		COA_ListBoxElementComponent row = m_wVONChannels.GetCRFElementComponent(rowIndex);
		if (!row)
			return;

		row.m_iChannelId = COA_EntityHelper.GRAD_SITM_HEAR_CHANNEL_ID;
		row.GetChannelButton().m_OnClicked.Insert(JoinChannelDelay);
	}

	//------------------------------------------------------------------------------------------------
	override void JoinChannel()
	{
		COA_ListBoxElementComponent selected = m_wVONChannels.GetCRFElementComponent(m_wVONChannels.GetSelectedItem());
		bool hearRow = selected && selected.m_iChannelId == COA_EntityHelper.GRAD_SITM_HEAR_CHANNEL_ID;

		COA_EntityHelper.s_bGRAD_SITM_HearPlayers = hearRow;

		if (hearRow)
		{
			m_iLocalChannelUpdates = -1;   // makes the lobby rebuild the list, with the new label
			return;
		}

		super.JoinChannel();
	}
}
