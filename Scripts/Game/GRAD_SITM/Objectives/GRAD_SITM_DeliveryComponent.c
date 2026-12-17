//------------------------------------------------------------------------------------------------
class GRAD_SITM_DeliveryComponentClass : ScriptComponentClass
{
}

//------------------------------------------------------------------------------------------------
//! A delivery point placed in the world. Place at least 10 side points and 2 final points; each
//! match picks 6 and 1 (GRAD_SITM_DeliveryManager). Only the sack carrier from Santa's team can
//! deliver, by holding GRAD_SITM_DeliveryAction (20 s side, 90 s final). Letting go restarts the
//! hold (the engine's own hold behaviour, nothing to code).
//!
//! This component holds the per-point state and the rules for "may this character deliver here".
//! The match-wide logic (selection, counting, tasks, messages) lives in GRAD_SITM_DeliveryManager.
//!
//! Replication: one replicated flag, m_bOpen ("a delivery can be made here right now"), read by the
//! action on the clients. The prefab needs an RplComponent (added to both delivery prefabs).
//!
//! NOT COMPILED YET (written without Workbench).
class GRAD_SITM_DeliveryComponent : ScriptComponent
{
	//! Final point (true) or side point (false). Set on the placed prefab.
	[Attribute("0", UIWidgets.CheckBox, "Final delivery point", category: "Santa in the Mist")]
	protected bool m_bIsFinal;

	//! Replicated: a delivery can be made here right now (picked, not delivered yet, and for the
	//! final point: the final is open).
	[RplProp()]
	protected bool m_bOpen;

	//! Replicated: this hut is not in use in the current match and is hidden (see ServerSetHidden).
	[RplProp(onRplName: "OnHiddenChanged")]
	protected bool m_bHidden;

	//! Replicated: which Christmas song this hut plays (0..GRAD_SITM_Assets.SONG_COUNT-1), -1 = none
	//! (hidden hut). Chosen at random by the server whenever the hut is shown.
	[RplProp()]
	protected int m_iSong = -1;

	//! Replicated: the name tag on the present. -1 = no present, else the current partner
	//! (GRAD_SITM_ESide, NONE = no team named). The same on every present.
	[RplProp()]
	protected int m_iNameTag = -1;

	//! Local (every machine with sound): the music of this hut.
	protected AudioHandle m_hMusic = AudioHandle.Invalid;
	protected int m_iMusicSong = -1;
	protected const float MUSIC_START_M = 320.0;   //!< starts when the local player is this close
	protected const float MUSIC_STOP_M = 380.0;    //!< stops again beyond this (hysteresis)

	//! Local: the hut's parts are hidden right now, and the physics layers they had before.
	protected bool m_bPartsHidden;
	protected ref map<IEntity, int> m_mPhysicsLayers = new map<IEntity, int>();

	//! Server: picked for this match.
	protected bool m_bSelected;

	//! Server: already delivered. A delivered point stays delivered for the rest of the match.
	protected bool m_bDelivered;

	//! Server: index of this point among the picked side points (task id), -1 for the final / unpicked.
	protected int m_iPickIndex = -1;

	//! Server: the present prop left behind after the delivery (optional proof), deleted on reset.
	protected IEntity m_Present;

	protected static ref array<GRAD_SITM_DeliveryComponent> s_aAll = {};

	//------------------------------------------------------------------------------------------------
	bool IsFinal()
	{
		return m_bIsFinal;
	}

	//------------------------------------------------------------------------------------------------
	bool IsHidden()
	{
		return m_bHidden;
	}

	//------------------------------------------------------------------------------------------------
	bool IsSelected()
	{
		return m_bSelected;
	}

	//------------------------------------------------------------------------------------------------
	bool IsDelivered()
	{
		return m_bDelivered;
	}

	//------------------------------------------------------------------------------------------------
	//! A delivery can be made here now. Valid on the server and on clients.
	bool IsOpenForDelivery()
	{
		return m_bOpen;
	}

	//------------------------------------------------------------------------------------------------
	int GetPickIndex()
	{
		return m_iPickIndex;
	}

	//------------------------------------------------------------------------------------------------
	//! Hold time of the delivery action in seconds (final or side).
	float GetHoldSeconds()
	{
		if (m_bIsFinal)
			return GRAD_SITM_Config.FINAL_HOLD_SECONDS;
		return GRAD_SITM_Config.SIDE_HOLD_SECONDS;
	}

	//------------------------------------------------------------------------------------------------
	static array<GRAD_SITM_DeliveryComponent> GetAll()
	{
		return s_aAll;
	}

	//------------------------------------------------------------------------------------------------
	//! 2D (ground plane) distance in metres.
	static float DistanceOnGround(vector a, vector b)
	{
		float dx = a[0] - b[0];
		float dz = a[2] - b[2];
		return Math.Sqrt(dx * dx + dz * dz);
	}

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		s_aAll.Insert(this);

		// Music: every machine that has sound checks once a second whether the local player is close.
		if (!System.IsConsoleApp())
			GetGame().GetCallqueue().CallLater(MusicTick, 1000, true);

		if (!owner.FindComponent(RplComponent))
			Print(string.Format("GRAD_SITM Delivery point at %1 has no RplComponent: clients will not see its state and the action will not work on a dedicated server. Add one to the prefab.", owner.GetOrigin()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		s_aAll.RemoveItem(this);
		GetGame().GetCallqueue().Remove(MusicTick);
		StopMusic();
		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	//! Is this character the current carrier of the sack (any side)? Valid on server and clients:
	//! the sack's state and carrier id are replicated.
	bool IsCarrier(IEntity user)
	{
		if (!user)
			return false;

		GRAD_SITM_SackComponent sack = GRAD_SITM_SackComponent.GetInstance();
		if (!sack || sack.GetState() != GRAD_SITM_ESackState.CARRIED)
			return false;

		int playerId = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(user);
		return playerId > 0 && sack.GetCarrierPlayerId() == playerId;
	}

	//------------------------------------------------------------------------------------------------
	//! Why this character cannot deliver here right now, or empty if it can. Runs on clients (to grey
	//! out the action) and on the server (to decide).
	string GetRefusalReason(IEntity user)
	{
		if (!m_bOpen)
			return "No delivery here now";

		if (!IsCarrier(user))
			return "You do not carry the sack";

		int playerId = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(user);
		if (GRAD_SITM_Sides.FromPlayer(playerId) != GRAD_SITM_ESide.SANTA)
			return "Only Santa's team can deliver";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the action's hold is complete. Checks everything again (the state may have changed
	//! during the hold) and reports to the manager.
	void ServerTryDeliver(IEntity user)
	{
		if (!Replication.IsServer() || !user)
			return;

		if (!GetRefusalReason(user).IsEmpty())
			return;

		if (vector.Distance(user.GetOrigin(), GetOwner().GetOrigin()) > GRAD_SITM_Config.DELIVERY_ACTION_RANGE_M)
			return;

		int playerId = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(user);
		GRAD_SITM_DeliveryManager.ServerReportDelivered(this, playerId);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: hide the hut (not picked for this match) or show it again. Replicated: clients do the
	//! same in OnHiddenChanged (see ApplyHidden).
	void ServerSetHidden(bool hidden)
	{
		if (!Replication.IsServer())
			return;

		bool changed;
		if (m_bHidden != hidden)
		{
			m_bHidden = hidden;
			ApplyHidden();
			changed = true;
		}

		// A shown hut plays one of the songs (random), a hidden one is silent.
		if (hidden)
		{
			if (m_iSong != -1)
			{
				m_iSong = -1;
				changed = true;
			}
		}
		else if (m_iSong < 0)
		{
			m_iSong = Math.RandomInt(0, GRAD_SITM_Assets.SONG_COUNT);
			changed = true;
		}

		if (changed)
			Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	//! Client (and listen server host), once a second: play the hut's song while the local player is
	//! within about 300 m, stop it when he is far away (the sound itself fades out towards 300 m).
	protected void MusicTick()
	{
		IEntity owner = GetOwner();
		if (!owner)
			return;

		// Again every second: a client can receive parts of the hut (or the flag) after the change.
		if (m_bHidden || m_bPartsHidden)
			ApplyHidden();

		// IsSoundPlayed is true once a sound has FINISHED. Read the other way round, a new copy of the
		// looping song was started every second on top of the running ones.
		bool playing = m_hMusic != AudioHandle.Invalid && !AudioSystem.IsSoundPlayed(m_hMusic);

		// The song of the hut changed (new round): start over with the new one.
		if (playing && m_iMusicSong != m_iSong)
		{
			StopMusic();
			playing = false;
		}

		bool want;
		IEntity local = SCR_PlayerController.GetLocalControlledEntity();
		if (local && !m_bHidden && m_iSong >= 0)
		{
			float distance = vector.Distance(local.GetOrigin(), owner.GetOrigin());
			if (playing)
				want = distance < MUSIC_STOP_M;
			else
				want = distance < MUSIC_START_M;
		}

		if (want && !playing)
			StartMusic();
		else if (!want && playing)
			StopMusic();
	}

	//------------------------------------------------------------------------------------------------
	protected void StartMusic()
	{
		ResourceName project;
		string eventName;
		GRAD_SITM_Assets.GetSongSound(m_iSong, project, eventName);

		vector mat[4];
		GetOwner().GetWorldTransform(mat);
		mat[3] = mat[3] + "0 3 0";

		m_hMusic = AudioSystem.PlayEvent(project, eventName, mat);
		m_iMusicSong = m_iSong;
		Print(string.Format("GRAD_SITM Music: song %1 starts at the hut at %2.", m_iSong + 1, GetOwner().GetOrigin()));
	}

	//------------------------------------------------------------------------------------------------
	protected void StopMusic()
	{
		if (m_hMusic != AudioHandle.Invalid)
			AudioSystem.TerminateSound(m_hMusic);

		m_hMusic = AudioHandle.Invalid;
		m_iMusicSong = -1;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnHiddenChanged()
	{
		ApplyHidden();
	}

	//------------------------------------------------------------------------------------------------
	//! Hide or show every part of the hut. The VISIBLE flag alone is not enough: the lamp in the hut
	//! keeps shining and the stall keeps its collision, so lights are switched off and the physics
	//! bodies taken out of every interaction layer as well.
	protected void ApplyHidden()
	{
		IEntity owner = GetOwner();
		if (!owner || (!m_bHidden && !m_bPartsHidden))
			return;

		array<IEntity> parts = {};
		CollectParts(owner, parts);

		int lights;
		int bodies;
		foreach (IEntity part : parts)
		{
			if (m_bHidden)
				part.ClearFlags(EntityFlags.VISIBLE | EntityFlags.TRACEABLE, false);
			else
				part.SetFlags(EntityFlags.VISIBLE | EntityFlags.TRACEABLE, false);

			LightEntity light = LightEntity.Cast(part);
			if (light)
			{
				light.SetEnabled(!m_bHidden);
				lights++;
			}

			Physics physics = part.GetPhysics();
			if (!physics)
				continue;

			bodies++;
			if (m_bHidden)
			{
				int layer = physics.GetInteractionLayer();
				if (layer != 0)
				{
					m_mPhysicsLayers.Set(part, layer);
					physics.SetInteractionLayer(0);
				}
			}
			else if (m_mPhysicsLayers.Contains(part))
			{
				physics.SetInteractionLayer(m_mPhysicsLayers.Get(part));
			}
		}

		if (!m_bHidden)
			m_mPhysicsLayers.Clear();

		// Once per change. A hut is made of the point, the stall, its decoration, the lamp and the
		// lamp's light: fewer parts than that means the prefab's children are not attached.
		if (m_bPartsHidden != m_bHidden)
			Print(string.Format("GRAD_SITM Delivery: hut at %1 hidden=%2, %3 parts, %4 lights, %5 physics bodies.", owner.GetOrigin(), m_bHidden, parts.Count(), lights, bodies));

		m_bPartsHidden = m_bHidden;
	}

	//------------------------------------------------------------------------------------------------
	//! The entity and all its children, depth first.
	protected void CollectParts(notnull IEntity entity, notnull array<IEntity> parts)
	{
		parts.Insert(entity);

		IEntity child = entity.GetChildren();
		while (child)
		{
			CollectParts(child, parts);
			child = child.GetSibling();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server: picked (or not) for this match. A picked point starts closed; the manager opens it.
	void ServerSetSelected(bool selected, int pickIndex)
	{
		if (!Replication.IsServer())
			return;

		m_bSelected = selected;
		m_iPickIndex = pickIndex;
		if (!selected)
			ServerSetOpen(false);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: allow or stop deliveries here.
	void ServerSetOpen(bool open)
	{
		if (!Replication.IsServer() || m_bOpen == open)
			return;

		m_bOpen = open;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the point was delivered. Stays delivered; leaves a present behind if one can be spawned.
	void ServerMarkDelivered()
	{
		if (!Replication.IsServer())
			return;

		m_bDelivered = true;
		ServerSetOpen(false);
		SpawnPresent();

		// The final delivery ends the match, only side presents get a name tag.
		if (!m_bIsFinal)
			ServerSetNameTag(GRAD_SITM_Alliance.GetPartner());
	}

	//------------------------------------------------------------------------------------------------
	//! Server: write on the present's name tag.
	void ServerSetNameTag(int side)
	{
		if (!Replication.IsServer() || m_iNameTag == side)
			return;

		m_iNameTag = side;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	bool HasNameTag()
	{
		return m_iNameTag >= 0;
	}

	//------------------------------------------------------------------------------------------------
	string GetNameTagText()
	{
		GRAD_SITM_ESide side = m_iNameTag;
		if (side == GRAD_SITM_ESide.NONE)
			return "The name tag reads: no team named.";
		return string.Format("The name tag reads: \"For the %1\".", GRAD_SITM_Sides.DisplayName(side));
	}

	//------------------------------------------------------------------------------------------------
	//! Server: new round. Back to "not picked, not delivered", present removed.
	void ServerResetState()
	{
		if (!Replication.IsServer())
			return;

		m_bSelected = false;
		m_bDelivered = false;
		m_iPickIndex = -1;
		ServerSetOpen(false);
		ServerSetHidden(false);
		ServerSetNameTag(-1);

		if (m_Present)
			SCR_EntityHelper.DeleteEntityAndChildren(m_Present);
		m_Present = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a random present prop inside the hut, on the counter (0.9 m above the point). It is a
	//! physics prop, so it settles on whatever is below. Failing to spawn it changes nothing else.
	protected void SpawnPresent()
	{
		if (m_Present)
			return;

		array<ResourceName> presents = {};
		GRAD_SITM_Assets.GetPresents(presents);
		if (presents.IsEmpty())
			return;

		Resource resource = Resource.Load(presents.GetRandomElement());
		if (!resource || !resource.IsValid())
		{
			Print("GRAD_SITM Delivery: present prefab does not load, no present left behind.", LogLevel.WARNING);
			return;
		}

		vector position = GetOwner().GetOrigin() + "0 0.9 0";

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(params.Transform);
		params.Transform[3] = position;

		m_Present = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
		if (m_Present)
			Print(string.Format("GRAD_SITM Delivery: present left in the hut at %1.", position), LogLevel.NORMAL);
		else
			Print("GRAD_SITM Delivery: the present could not be spawned.", LogLevel.WARNING);
	}
}
