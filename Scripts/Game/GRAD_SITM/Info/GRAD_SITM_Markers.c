//------------------------------------------------------------------------------------------------
//! One sack signal: where the marker sits, how far the real sack can be from it, its time stamp and
//! how many seconds it still lives. The marker is placed at a random point inside the radius around
//! the real sack position, so the real sack is always inside the circle around the marker.
class GRAD_SITM_SignalData
{
	int m_iId;
	vector m_vPos;          //!< marker position (the circle centre), NOT the real sack position
	float m_fRadius;        //!< circle radius in metres
	string m_sLabel;        //!< marker text with the time stamp
	int m_iRemainingS;      //!< seconds until the marker disappears

	static const string LABEL_SHOUT = "Santa's shout";   //!< gives Santa's position
	static const string LABEL_SACK = "Sack signal";      //!< gives a hunter carrier's position

	//------------------------------------------------------------------------------------------------
	void GRAD_SITM_SignalData(int id, vector pos, float radius, string label, int remainingS)
	{
		m_iId = id;
		m_vPos = pos;
		m_fRadius = radius;
		m_sLabel = label;
		m_iRemainingS = remainingS;
	}

	//------------------------------------------------------------------------------------------------
	bool IsShout()
	{
		return m_sLabel.StartsWith(LABEL_SHOUT);
	}
}

//------------------------------------------------------------------------------------------------
//! Sack signals: timer on the server, map markers and circles on every client.
//!
//! Interval and radius by situation (see GRAD_SITM_Config):
//!   Santa team carries    no timed signals (Santa's shout instead)
//!   Hunter carries        120-180 s while Santa lives, 60-90 s once he is dead, 240 m
//!   In a vehicle           interval x0.5 (min 30 s), radius x0.8   (proposed)
//!   On the ground          no timed signals, exact task instead    (proposed)
//! Markers disappear after GRAD_SITM_Config.SIGNAL_MARKER_LIFETIME_S (150 s, proposed).
//!
//! API for the game mode (all server only, all static):
//!   GRAD_SITM_Markers.ServerStart()   when the hunt begins (head start is over): timer runs, the
//!                                     first signal comes one interval after the sack is carried.
//!   GRAD_SITM_Markers.ServerStop()    end of the match: no new signals; existing markers still
//!                                     run out by themselves.
//!   GRAD_SITM_Markers.ServerReset()   new round: forgets everything and removes all markers on
//!                                     every client.
//! Everything else is automatic: late joiners / respawns get the live markers again (modded
//! COA_GamemodeManager.OnPlayerInitialized, as in GRAD_Endgame_InfoService); every new signal also
//! sends GRAD_SITM_EMessage.SACK_SIGNAL.
//!
//! How it travels: the server loops over all players and calls an owner RPC on each player's
//! COA_PlayerRplToOwnerManager (modded below, same as GRAD_Endgame_InfoClient). Clients keep their
//! own list, draw a vanilla map marker (SCR_MapMarkerManagerComponent, local to the client, copied
//! from GRAD_Endgame_ClientInfo.ShowOnMap) and the circle (GRAD_SITM_SignalCircles), and let each
//! signal run out by their own clock.
//!
//! NOT COMPILED YET (written without Workbench).
class GRAD_SITM_Markers
{
	protected static ref GRAD_SITM_Markers s_Instance;

	// Server
	protected ref array<ref GRAD_SITM_SignalData> m_aServerSignals = new array<ref GRAD_SITM_SignalData>();
	protected bool m_bRunning;            //!< new signals are created
	protected int m_iHuntSeconds;         //!< seconds since ServerStart (the time stamp)
	protected int m_iNextId;
	protected float m_fNextSignalIn = -1; //!< seconds until the next signal, < 0 = not scheduled (nobody carries it)
	protected bool m_bLastSantaAlive;
	protected bool m_bLastVehicle;

	// Client
	protected ref array<ref GRAD_SITM_SignalData> m_aClientSignals = new array<ref GRAD_SITM_SignalData>();
	protected ref map<int, ref SCR_MapMarkerBase> m_mMapMarkers = new map<int, ref SCR_MapMarkerBase>();

	//------------------------------------------------------------------------------------------------
	static GRAD_SITM_Markers GetInstance()
	{
		if (!s_Instance)
			s_Instance = new GRAD_SITM_Markers();
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	//! Pure helper, no engine API: how long until the next signal, in seconds.
	//! For a hunter carrier. santaAlive: slower signals. inVehicle: halved with a floor.
	static float NextIntervalSeconds(bool santaAlive, bool inVehicle)
	{
		int minS = GRAD_SITM_Config.SIGNAL_NO_SANTA_INTERVAL_MIN;
		int maxS = GRAD_SITM_Config.SIGNAL_NO_SANTA_INTERVAL_MAX;
		if (santaAlive)
		{
			minS = GRAD_SITM_Config.SIGNAL_HUNTER_INTERVAL_MIN;
			maxS = GRAD_SITM_Config.SIGNAL_HUNTER_INTERVAL_MAX;
		}

		float interval = Math.RandomFloat(minS, maxS);
		if (inVehicle)
			interval = Math.Max(interval * GRAD_SITM_Config.SIGNAL_VEHICLE_INTERVAL_FACTOR, GRAD_SITM_Config.SIGNAL_VEHICLE_INTERVAL_FLOOR);
		return interval;
	}

	//------------------------------------------------------------------------------------------------
	//! Pure helper: signal radius in metres.
	static float RadiusMeters(bool carrierIsSanta, bool inVehicle)
	{
		float r = GRAD_SITM_Config.SIGNAL_HUNTER_RADIUS_M;
		if (carrierIsSanta)
			r = GRAD_SITM_Config.SIGNAL_SANTA_RADIUS_M;
		if (inVehicle)
			r = r * GRAD_SITM_Config.SIGNAL_VEHICLE_RADIUS_FACTOR;
		return r;
	}

	//------------------------------------------------------------------------------------------------
	//! Pure helper: "12:05" for 725 seconds.
	static string FormatTime(int seconds)
	{
		int minutes = Math.Floor(seconds / 60.0);
		int secs = seconds - minutes * 60;
		string secText = secs.ToString();
		if (secs < 10)
			secText = "0" + secText;
		return string.Format("%1:%2", minutes, secText);
	}

	//------------------------------------------------------------------------------------------------
	//------------------------------------------------------------------------------------------------
	// API FOR THE GAME MODE (server)
	//------------------------------------------------------------------------------------------------

	//! Server: the hunt begins. Starts the signal timer.
	static void ServerStart()
	{
		if (!Replication.IsServer())
			return;
		GetInstance().StartServer();
	}

	//! Server: end of the match. No new signals.
	static void ServerStop()
	{
		if (!Replication.IsServer())
			return;
		GetInstance().StopServer();
	}

	//! Server: new round. Forget everything, clear every client's markers.
	static void ServerReset()
	{
		if (!Replication.IsServer())
			return;
		GetInstance().ResetServer();
	}

	//! Server: a marker for Santa's shout. Accurate to GRAD_SITM_Config.SHOUT_MARKER_RADIUS_M (Santa is
	//! somewhere inside the circle). No separate announcement: the shout itself is the announcement.
	static void ServerAddShoutMarker(vector santaPos)
	{
		if (!Replication.IsServer())
			return;
		GetInstance().CreateSignal(santaPos, GRAD_SITM_Config.SHOUT_MARKER_RADIUS_M, GRAD_SITM_SignalData.LABEL_SHOUT, false);
	}

	//! Server: send a player all markers that are still alive (join, reconnect, respawn).
	static void ServerSyncPlayer(int playerId)
	{
		if (!Replication.IsServer())
			return;
		GetInstance().SyncPlayerServer(playerId);
	}

	//------------------------------------------------------------------------------------------------
	//------------------------------------------------------------------------------------------------
	// SERVER
	//------------------------------------------------------------------------------------------------

	//------------------------------------------------------------------------------------------------
	protected void StartServer()
	{
		m_bRunning = true;
		m_iHuntSeconds = 0;
		m_fNextSignalIn = -1;

		GetGame().GetCallqueue().Remove(ServerTick);
		GetGame().GetCallqueue().CallLater(ServerTick, 1000, true);
		Print("GRAD_SITM Markers: signals started.");
	}

	//------------------------------------------------------------------------------------------------
	protected void StopServer()
	{
		m_bRunning = false;
		Print("GRAD_SITM Markers: signals stopped.");
	}

	//------------------------------------------------------------------------------------------------
	protected void ResetServer()
	{
		m_bRunning = false;
		m_fNextSignalIn = -1;
		m_iHuntSeconds = 0;
		m_iNextId = 0;
		GetGame().GetCallqueue().Remove(ServerTick);
		m_aServerSignals.Clear();

		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int playerId : players)
		{
			COA_PlayerRplToOwnerManager owner = COA_PlayerRplToOwnerManager.GetForPlayer(playerId);
			if (owner)
				owner.GRAD_SITM_ClearSignals();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server, once a second from ServerStart until ServerReset: lets markers age (kept for late
	//! joiners) and, while the hunt runs, counts down to the next signal.
	protected void ServerTick()
	{
		for (int i = m_aServerSignals.Count() - 1; i >= 0; i--)
		{
			m_aServerSignals[i].m_iRemainingS = m_aServerSignals[i].m_iRemainingS - 1;
			if (m_aServerSignals[i].m_iRemainingS <= 0)
				m_aServerSignals.Remove(i);
		}

		if (!m_bRunning)
			return;

		m_iHuntSeconds++;

		// No timed signals while it lies on the ground (the dropped-sack task shows the exact spot),
		// or before anybody carries it. The next carrier starts a fresh countdown.
		GRAD_SITM_SackComponent sack = GRAD_SITM_SackComponent.GetInstance();
		if (!sack || sack.GetState() == GRAD_SITM_ESackState.ON_GROUND || sack.GetCarrierPlayerId() <= 0)
		{
			m_fNextSignalIn = -1;
			return;
		}

		bool carrierIsSanta = GRAD_SITM_Sides.FromPlayer(sack.GetCarrierPlayerId()) == GRAD_SITM_ESide.SANTA;
		bool inVehicle = sack.IsCarrierInVehicle();

		// Santa's team gives itself away by Santa's shout (GRAD_SITM_SantaShout), no timed sack signals.
		if (carrierIsSanta)
		{
			m_fNextSignalIn = -1;
			return;
		}

		bool santaAlive = GRAD_SITM_Sides.IsSantaAlive();

		if (m_fNextSignalIn < 0)
		{
			m_fNextSignalIn = NextIntervalSeconds(santaAlive, inVehicle);
			m_bLastSantaAlive = santaAlive;
			m_bLastVehicle = inVehicle;
			return;
		}

		// Santa died, or into / out of a vehicle: the new situation may shorten the wait.
		if (santaAlive != m_bLastSantaAlive || inVehicle != m_bLastVehicle)
		{
			m_fNextSignalIn = Math.Min(m_fNextSignalIn, NextIntervalSeconds(santaAlive, inVehicle));
			m_bLastSantaAlive = santaAlive;
			m_bLastVehicle = inVehicle;
		}

		m_fNextSignalIn = m_fNextSignalIn - 1;
		if (m_fNextSignalIn > 0)
			return;

		CreateSignal(sack.GetSackPosition(), RadiusMeters(carrierIsSanta, inVehicle));
		m_fNextSignalIn = NextIntervalSeconds(santaAlive, inVehicle);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a signal for the real sack position. The marker goes to a random point inside the
	//! radius (uniform over the disc), so the sack is somewhere inside the circle around the marker.
	protected void CreateSignal(vector sackPos, float radius, string labelText = GRAD_SITM_SignalData.LABEL_SACK, bool announce = true)
	{
		float angle = Math.RandomFloat(0, Math.PI2);
		float distance = radius * Math.Sqrt(Math.RandomFloat(0, 1));
		vector markerPos = sackPos + Vector(Math.Cos(angle) * distance, 0, Math.Sin(angle) * distance);

		m_iNextId++;
		string label = string.Format("%1 %2", labelText, FormatTime(m_iHuntSeconds));
		GRAD_SITM_SignalData data = new GRAD_SITM_SignalData(m_iNextId, markerPos, radius, label, GRAD_SITM_Config.SIGNAL_MARKER_LIFETIME_S);
		m_aServerSignals.Insert(data);

		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int playerId : players)
			SendSignal(playerId, data);

		Print(string.Format("GRAD_SITM Markers: signal %1 radius %2 m.", data.m_iId, Math.Round(radius)));
		if (announce)
			GRAD_SITM_Messages.Send(GRAD_SITM_EMessage.SACK_SIGNAL);
	}

	//------------------------------------------------------------------------------------------------
	protected void SendSignal(int playerId, GRAD_SITM_SignalData data)
	{
		COA_PlayerRplToOwnerManager owner = COA_PlayerRplToOwnerManager.GetForPlayer(playerId);
		if (owner)
			owner.GRAD_SITM_AddSignal(data.m_iId, data.m_vPos, data.m_fRadius, data.m_sLabel, data.m_iRemainingS);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: send the live markers to one player now and once more shortly after (the player's
	//! owner component may not be ready at the very moment of the call; a repeat is harmless, a
	//! marker is replaced by its id).
	protected void SyncPlayerServer(int playerId)
	{
		if (m_aServerSignals.IsEmpty())
			return;

		foreach (GRAD_SITM_SignalData data : m_aServerSignals)
			SendSignal(playerId, data);

		GetGame().GetCallqueue().CallLater(SyncPlayerAgain, 3000, false, playerId);
	}

	//------------------------------------------------------------------------------------------------
	protected void SyncPlayerAgain(int playerId)
	{
		foreach (GRAD_SITM_SignalData data : m_aServerSignals)
			SendSignal(playerId, data);
	}

	//------------------------------------------------------------------------------------------------
	//------------------------------------------------------------------------------------------------
	// CLIENT
	//------------------------------------------------------------------------------------------------

	//------------------------------------------------------------------------------------------------
	//! Client: the signals this client knows (read by the circle drawing).
	array<ref GRAD_SITM_SignalData> GetClientSignals()
	{
		return m_aClientSignals;
	}

	//------------------------------------------------------------------------------------------------
	//! Client: a signal arrived (or arrived again, e.g. after a respawn): same id replaces.
	void ClientAddSignal(int id, vector pos, float radius, string label, int remainingS)
	{
		RemoveClientSignal(id);

		m_aClientSignals.Insert(new GRAD_SITM_SignalData(id, pos, radius, label, remainingS));
		ShowOnMap(id, pos, label);

		GetGame().GetCallqueue().Remove(ClientTick);
		GetGame().GetCallqueue().CallLater(ClientTick, 1000, true);

		GRAD_SITM_SignalCircles.GetInstance().OnSignalsChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! Client: forget every signal (new round).
	void ClientClear()
	{
		for (int i = m_aClientSignals.Count() - 1; i >= 0; i--)
			RemoveClientSignal(m_aClientSignals[i].m_iId);

		GetGame().GetCallqueue().Remove(ClientTick);
		GRAD_SITM_SignalCircles.GetInstance().OnSignalsChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! Client, once a second while there are signals: lets each run out.
	protected void ClientTick()
	{
		bool removed = false;
		for (int i = m_aClientSignals.Count() - 1; i >= 0; i--)
		{
			GRAD_SITM_SignalData data = m_aClientSignals[i];
			data.m_iRemainingS = data.m_iRemainingS - 1;
			if (data.m_iRemainingS <= 0)
			{
				RemoveClientSignal(data.m_iId);
				removed = true;
			}
		}

		if (m_aClientSignals.IsEmpty())
			GetGame().GetCallqueue().Remove(ClientTick);

		if (removed)
			GRAD_SITM_SignalCircles.GetInstance().OnSignalsChanged();
	}

	//------------------------------------------------------------------------------------------------
	protected void RemoveClientSignal(int id)
	{
		HideOnMap(id);

		for (int i = m_aClientSignals.Count() - 1; i >= 0; i--)
		{
			if (m_aClientSignals[i].m_iId == id)
				m_aClientSignals.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Client: show a vanilla custom map marker that only this client has. Copied from
	//! GRAD_Endgame_ClientInfo.ShowOnMap / HideOnMap.
	protected void ShowOnMap(int id, vector position, string label)
	{
		HideOnMap(id);

		SCR_MapMarkerManagerComponent manager = SCR_MapMarkerManagerComponent.GetInstance();
		if (!manager)
		{
			Print("GRAD_SITM Markers: no map marker manager, signal " + id + " not drawn on the map.", LogLevel.WARNING);
			return;
		}

		SCR_MapMarkerBase marker = new SCR_MapMarkerBase();
		marker.SetType(SCR_EMapMarkerType.PLACED_CUSTOM);
		marker.SetWorldPos(position[0], position[2]);
		marker.SetCustomText(label);
		manager.InsertStaticMarker(marker, true);
		m_mMapMarkers.Set(id, marker);
	}

	//------------------------------------------------------------------------------------------------
	protected void HideOnMap(int id)
	{
		SCR_MapMarkerBase marker = m_mMapMarkers.Get(id);
		if (!marker)
			return;

		m_mMapMarkers.Remove(id);
		SCR_MapMarkerManagerComponent manager = SCR_MapMarkerManagerComponent.GetInstance();
		if (manager)
			manager.RemoveStaticMarker(marker);
	}
}

//------------------------------------------------------------------------------------------------
//! Owner RPCs for the signals, added to COALITION's server-to-owner component on each player's own
//! controller (same way as GRAD_Endgame_InfoClient; no prefab change). A player whose controller is
//! the local one (listen server, Workbench host) gets the call directly, like COALITION does.
modded class COA_PlayerRplToOwnerManager
{
	//------------------------------------------------------------------------------------------------
	//! Server: one signal for this player.
	void GRAD_SITM_AddSignal(int id, vector position, float radius, string label, int remainingSeconds)
	{
		PlayerController pc = PlayerController.Cast(GetOwner());
		if (pc && pc.GetPlayerId() == SCR_PlayerController.GetLocalPlayerId())
			RpcDo_GRAD_SITM_AddSignal(id, position, radius, label, remainingSeconds);
		else
			Rpc(RpcDo_GRAD_SITM_AddSignal, id, position, radius, label, remainingSeconds);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: remove every signal of this player.
	void GRAD_SITM_ClearSignals()
	{
		PlayerController pc = PlayerController.Cast(GetOwner());
		if (pc && pc.GetPlayerId() == SCR_PlayerController.GetLocalPlayerId())
			RpcDo_GRAD_SITM_ClearSignals();
		else
			Rpc(RpcDo_GRAD_SITM_ClearSignals);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_GRAD_SITM_AddSignal(int id, vector position, float radius, string label, int remainingSeconds)
	{
		GRAD_SITM_Markers.GetInstance().ClientAddSignal(id, position, radius, label, remainingSeconds);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_GRAD_SITM_ClearSignals()
	{
		GRAD_SITM_Markers.GetInstance().ClientClear();
	}
}

//------------------------------------------------------------------------------------------------
//! Late joiners, reconnects and respawns get the live markers again. OnPlayerInitialized is
//! COALITION's documented extension point for mods (same hook as GRAD_Endgame_InfoService).
modded class COA_GamemodeManager
{
	override protected void OnPlayerInitialized(int playerId, IEntity playerCharacter, RplComponent playerRplComp, bool isSpectator)
	{
		super.OnPlayerInitialized(playerId, playerCharacter, playerRplComp, isSpectator);
		GRAD_SITM_Markers.ServerSyncPlayer(playerId);
	}
}
