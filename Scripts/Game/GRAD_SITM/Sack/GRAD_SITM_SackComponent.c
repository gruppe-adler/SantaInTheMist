//------------------------------------------------------------------------------------------------
class GRAD_SITM_SackComponentClass : ScriptComponentClass
{
}

//------------------------------------------------------------------------------------------------
//! The sack. One instance per match, on the sack entity (not an inventory item). Server stores
//! state and carrier; every client draws the sack from the replicated state.
//!
//! Rules (from the plan):
//!  - Pick up: anyone alive, when ON_GROUND.
//!  - Hand over: a teammate of the carrier. Enemies cannot take it from a living carrier, unless that
//!    carrier is tied up (ACE Captives), then anyone may.
//!  - Drop on purpose: input action GRAD_SITM_DropSack (default K, HUD hint). Forced drops: see GRAD_SITM_EDropReason.
//!  - Vehicles: lies on the roof (child of the vehicle root) while the carrier sits in it, back on the carrier on exit.
//!  - Carrier may drive, sprint, aim and swim. The sack only drops on purpose, on death, when unconscious, or on disconnect.
//!  - Forced drops (server): carrier dead / unconscious (life state event + backup check), weapon
//!    in hands (checked by the server tick, not on the first 3 s), disconnect (game mode event
//!    SCR_BaseGameMode.GetOnPlayerDisconnected), deep water (sack floats at the surface). A carrier
//!    in a vehicle drops it beside the vehicle. Positions per reason: ComputeDropPosition.
//!  - Every drop ends on a reachable spot (FindDropSpot). A floating sack washes ashore after
//!    SACK_ASHORE_SECONDS. A deleted sack is replaced by the game mode (ServerRestore).
//!  - Side effects of pickup / drop (server): announcement to everyone (GRAD_SITM_Messages), the
//!    dropped-sack task (GRAD_SITM_TaskService), the hunter-carried note for the timeout rule.
//!
//! How the sack is attached (day 1):
//!  - The server makes the sack entity a CHILD of the carrier's character (IEntity.AddChild, on the
//!    bone GRAD_SITM_Config.SACK_ATTACH_BONE). The sack prefab has an RplComponent with "Parent
//!    Node" ticked, so the replication hierarchy follows the entity hierarchy: clients (also late
//!    joiners) are expected to receive the sack already parented to the character.
//!  - While attached, the rigid body is switched off (SimulationState.NONE) so it cannot fight the
//!    attachment. Physics state is NOT replicated by the engine, so every machine does this itself
//!    from the replicated state (see ClientSync).
//!  - Safety net: if a client finds the sack not parented to the carrier although the replicated
//!    state says CARRIED, it attaches locally (and prints a warning, so the test shows whether the
//!    replicated hierarchy worked on its own).
//!
//! STUB. NOT COMPILED YET (written without Workbench).
class GRAD_SITM_SackComponent : ScriptComponent
{
	[RplProp(onRplName: "OnStateReplicated")]
	protected GRAD_SITM_ESackState m_eState = GRAD_SITM_ESackState.ON_GROUND;

	//! Player id of the carrier, -1 when nobody carries it.
	[RplProp(onRplName: "OnStateReplicated")]
	protected int m_iCarrierPlayerId = -1;

	//! Replication id of the carrier's character. Lets a client find the exact entity to attach to
	//! (a player id can be mapped to a new character after a respawn, this cannot).
	[RplProp(onRplName: "OnStateReplicated")]
	protected RplId m_CarrierRplId = RplId.Invalid();

	//! Replication id of the vehicle the sack sits on (state IN_VEHICLE), invalid otherwise.
	[RplProp(onRplName: "OnStateReplicated")]
	protected RplId m_VehicleRplId = RplId.Invalid();

	//! True while the sack floats at the water surface after a drop in deep water. Replicated so every
	//! machine keeps the rigid body switched off (it would sink on a client that restored it).
	[RplProp(onRplName: "OnStateReplicated")]
	protected bool m_bFloating;

	//! Where the sack was dropped (position and heading), zero before the first drop. The engine does
	//! not replicate the attachment, so a client takes the sack off and puts it there itself.
	[RplProp(onRplName: "OnStateReplicated")]
	protected vector m_vDropPos;
	[RplProp(onRplName: "OnStateReplicated")]
	protected float m_fDropYaw;

	//! The carrier is tied up (ACE Captives): anyone may take the sack. Replicated for the HUD hint.
	[RplProp()]
	protected bool m_bCarrierTied;

	protected float m_fFloatSeconds;                             //!< server: how long it has been floating

	protected static GRAD_SITM_SackComponent s_Instance;

	protected ref ScriptInvoker m_OnDropped = new ScriptInvoker();     //!< (GRAD_SITM_EDropReason reason, vector pos)
	protected ref ScriptInvoker m_OnPickedUp = new ScriptInvoker();    //!< (int playerId, bool handOver)

	//! Local (per machine) physics bookkeeping. Not replicated on purpose.
	protected SimulationState m_eSavedSimState;      //!< simulation state of the rigid body before it was frozen
	protected bool m_bSimStateSaved;
	protected bool m_bPhysicsFrozen;
	protected int m_iSolidLayer;                     //!< interaction layer while the sack lies on the ground

	//! Server only: forced-drop bookkeeping.
	protected IEntity m_Carrier;                                  //!< the character that carries it (weak)
	protected SCR_CharacterControllerComponent m_CarrierController;   //!< where the life state handler is registered
	protected float m_fCarriedSeconds;                           //!< time since the current carrier got it
	protected bool m_bDisconnectHooked;
	protected bool m_bSilentPickup;                               //!< ServerGiveToCharacter: no announcement
	protected bool m_bGroundTaskShown;                            //!< the dropped-sack task is up
	protected vector m_vTaskPos;                                  //!< where the task was last put
	protected float m_fFlareSeconds;
	protected bool m_bVehicleWarned;                              //!< "vehicle has no replication id" was logged
	protected float m_fGroundCheckSeconds;

	//! Local (per machine): the input action listeners are registered.
	protected bool m_bKeyListenersAdded;

	protected int m_iClientSyncTries;
	protected const int CLIENT_SYNC_RETRY_MS = 500;
	protected const int CLIENT_SYNC_MAX_TRIES = 20;   //!< 10 s, then give up with a warning

	//------------------------------------------------------------------------------------------------
	static GRAD_SITM_SackComponent GetInstance()
	{
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	GRAD_SITM_ESackState GetState()
	{
		return m_eState;
	}

	//------------------------------------------------------------------------------------------------
	//! Does somebody have it (on the back or on a vehicle roof)?
	bool IsCarried()
	{
		return m_eState == GRAD_SITM_ESackState.CARRIED || m_eState == GRAD_SITM_ESackState.IN_VEHICLE;
	}

	//------------------------------------------------------------------------------------------------
	int GetCarrierPlayerId()
	{
		return m_iCarrierPlayerId;
	}

	//------------------------------------------------------------------------------------------------
	ScriptInvoker GetOnDropped()
	{
		return m_OnDropped;
	}

	//------------------------------------------------------------------------------------------------
	ScriptInvoker GetOnPickedUp()
	{
		return m_OnPickedUp;
	}

	//------------------------------------------------------------------------------------------------
	//! World position of the sack (on the carrier's back, or where it lies).
	vector GetSackPosition()
	{
		return GetOwner().GetOrigin();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: is the carrier sitting in a vehicle right now? False on the ground and on clients.
	bool IsCarrierInVehicle()
	{
		if (m_eState == GRAD_SITM_ESackState.ON_GROUND || !m_Carrier)
			return false;

		return GetVehicleOf(m_Carrier) != null;
	}

	//------------------------------------------------------------------------------------------------
	//! ACE plays surrender, tied and carried as an invisible "helper compartment" the character sits
	//! in. Null when the character is in none. Looked up by class name, so no dependency on ACE.
	static IEntity GetAceHelper(IEntity character)
	{
		if (!character)
			return null;

		IEntity parent = character.GetParent();
		if (parent && parent.ClassName().Contains("HelperCompartment"))
			return parent;

		IEntity vehicle = CompartmentAccessComponent.GetVehicleIn(character);
		if (vehicle && vehicle.ClassName().Contains("HelperCompartment"))
			return vehicle;

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! The real vehicle the character sits in, null on foot (an ACE helper compartment is not one).
	static IEntity GetVehicleOf(IEntity character)
	{
		if (!character || GetAceHelper(character))
			return null;

		return CompartmentAccessComponent.GetVehicleIn(character);
	}

	//------------------------------------------------------------------------------------------------
	//! Can the sack be taken off its carrier at all right now? From a roof only if the carrier is tied.
	bool CanBeTakenNow()
	{
		if (m_eState == GRAD_SITM_ESackState.CARRIED)
			return true;

		return m_eState == GRAD_SITM_ESackState.IN_VEHICLE && m_bCarrierTied;
	}

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		s_Instance = this;

		// The physics body may not exist yet here; CaptureSimState retries when it is needed.
		CaptureSimState();

		// Scale is not replicated by us: every machine sets it itself (also on the dedicated server).
		ApplySackScale();

		// Keys (drop sack K, take sack O, rebindable). Every machine that has an input manager; the
		// handlers only ask the server, which decides.
		AddKeyListeners();

		// A client that joins late may not get the change callback for the first sync (same
		// experience as GRAD_Endgame_DocumentSiteComponent), so look once by hand.
		if (!Replication.IsServer())
			GetGame().GetCallqueue().CallLater(ClientSync, CLIENT_SYNC_RETRY_MS * 2, false);
		else
			ServerInit();
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		GetGame().GetCallqueue().Remove(ClientSync);
		GetGame().GetCallqueue().Remove(ServerTick);
		UnhookCarrier();
		UnhookDisconnect();
		RemoveKeyListeners();
		if (s_Instance == this)
			s_Instance = null;
		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	//! Set the configured scale on the sack entity. IEntity.SetScale(float) is an absolute scale.
	//! Called on every machine at start, after every attach (SetLocalTransform may reset it) and
	//! after a drop / on the ground, so the sack keeps its size.
	protected void ApplySackScale()
	{
		IEntity owner = GetOwner();
		if (owner)
			owner.SetScale(GRAD_SITM_Config.SACK_SCALE);
	}

	//------------------------------------------------------------------------------------------------
	//! Is this entity a character that is alive (not dead, not unconscious)? Same check as
	//! GRAD_Endgame_Cipher: SCR_ChimeraCharacter.GetCharacterController().GetLifeState().
	static bool IsCharacterAlive(IEntity entity)
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(entity);
		if (!character)
			return false;

		CharacterControllerComponent controller = character.GetCharacterController();
		if (!controller)
			return false;

		return controller.GetLifeState() == ECharacterLifeState.ALIVE;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: COALITION faction key of the player's slot ("" if unknown).
	protected static string GetPlayerFactionKey(int playerId)
	{
		COA_SlottingManager slottingManager = COA_SlottingManager.GetInstance();
		if (!slottingManager)
			return "";

		Faction faction = slottingManager.GetPlayerSlotFaction(playerId, true);
		if (!faction)
			return "";

		return faction.GetFactionKey();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: ground pickup, called by GRAD_SITM_PickupSackAction. Anyone alive, only when the sack
	//! lies on the ground. \param[in] user the character that used the action.
	void ServerRequestPickup(int playerId, IEntity user)
	{
		if (!Replication.IsServer())
			return;

		if (m_eState != GRAD_SITM_ESackState.ON_GROUND || playerId <= 0 || !user)
			return;

		if (!IsCharacterAlive(user))
			return;

		if (vector.Distance(user.GetOrigin(), GetOwner().GetOrigin()) > GRAD_SITM_Config.SACK_PICKUP_RANGE_M)
			return;

		ServerSetCarrier(playerId, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: "drop on purpose" request (key K). Only the current carrier may do it.
	void ServerRequestDrop(int requesterId)
	{
		if (!Replication.IsServer())
			return;

		if (m_eState != GRAD_SITM_ESackState.CARRIED || requesterId <= 0 || requesterId != m_iCarrierPlayerId)
			return;

		vector pos = GetOwner().GetOrigin();
		IEntity character = GetGame().GetPlayerManager().GetPlayerControlledEntity(requesterId);
		if (character)
		{
			// Character world transform: [2] is the forward axis, [3] the position (at the feet).
			vector mat[4];
			character.GetWorldTransform(mat);
			vector feet = mat[3];
			array<vector> wanted = new array<vector>();
			wanted.Insert(feet + mat[2] * GRAD_SITM_Config.SACK_DROP_FORWARD_M);
			wanted.Insert(feet);
			pos = FindDropSpot(feet + Vector(0, GRAD_SITM_Config.SACK_DROP_ANCHOR_M, 0), wanted, character, null);
		}

		ServerDrop(GRAD_SITM_EDropReason.ON_PURPOSE, pos);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: "take sack" request (hand over). The requester must be alive and free, within
	//! SACK_HANDOVER_RANGE_M of the living carrier and in the same COALITION faction as the carrier.
	//! Enemies can only take the sack from a carrier who is tied up.
	void ServerRequestTake(int requesterId)
	{
		if (!Replication.IsServer())
			return;

		if (!CanBeTakenNow())
			return;

		if (requesterId <= 0 || requesterId == m_iCarrierPlayerId || m_iCarrierPlayerId <= 0)
			return;

		PlayerManager playerManager = GetGame().GetPlayerManager();
		IEntity taker = playerManager.GetPlayerControlledEntity(requesterId);
		IEntity carrier = playerManager.GetPlayerControlledEntity(m_iCarrierPlayerId);
		if (!taker || !carrier)
			return;

		if (!IsCharacterAlive(taker) || !IsCharacterAlive(carrier) || GetAceHelper(taker))
			return;

		// In a vehicle the sack lies on the roof: measure to the sack, with a bit more reach.
		vector target = carrier.GetOrigin();
		float range = GRAD_SITM_Config.SACK_HANDOVER_RANGE_M;
		if (m_eState == GRAD_SITM_ESackState.IN_VEHICLE)
		{
			target = GetOwner().GetOrigin();
			range = GRAD_SITM_Config.SACK_PICKUP_RANGE_M;
		}

		if (GRAD_SITM_DeliveryComponent.DistanceOnGround(taker.GetOrigin(), target) > range)
			return;

		string takerFaction = GetPlayerFactionKey(requesterId);
		bool sameFaction = !takerFaction.IsEmpty() && takerFaction == GetPlayerFactionKey(m_iCarrierPlayerId);
		if (!sameFaction && !m_bCarrierTied)
			return;

		// Taken from a captive of another side: announced as picked up, not as handed over.
		ServerSetCarrier(requesterId, sameFaction);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: listen to the two input actions (defined in Configs/System/chimeraInputCommon.conf, named
	//! in Configs/System/keyBindingMenu.conf, shown as HUD hints by Configs/ControlHints/AvailableActions.conf
	//! and GRAD_SITM_SackHints.c). Not on a dedicated server (no input there). The handlers only ask
	//! the server, which decides.
	protected void AddKeyListeners()
	{
		if (m_bKeyListenersAdded)
			return;

		if (System.IsConsoleApp())
			return;

		InputManager input = GetGame().GetInputManager();
		if (!input)
		{
			Print("GRAD_SITM Sack: no input manager on this machine, key listeners NOT added.", LogLevel.WARNING);
			return;
		}

		input.AddActionListener("GRAD_SITM_DropSack", EActionTrigger.DOWN, OnDropSackKey);
		input.AddActionListener("GRAD_SITM_TakeSack", EActionTrigger.DOWN, OnTakeSackKey);
		input.AddActionListener("GRAD_SITM_ExplainerToggle", EActionTrigger.DOWN, OnExplainerToggleKey);
		input.AddActionListener("GRAD_SITM_ExplainerSkip", EActionTrigger.DOWN, OnExplainerSkipKey);
		m_bKeyListenersAdded = true;
		Print("GRAD_SITM Sack: key listeners added (GRAD_SITM_DropSack, GRAD_SITM_TakeSack). Default keys K / O, see Controls > Santa in the Mist.");
	}

	//------------------------------------------------------------------------------------------------
	protected void RemoveKeyListeners()
	{
		if (!m_bKeyListenersAdded)
			return;

		m_bKeyListenersAdded = false;
		InputManager input = GetGame().GetInputManager();
		if (!input)
			return;

		input.RemoveActionListener("GRAD_SITM_DropSack", EActionTrigger.DOWN, OnDropSackKey);
		input.RemoveActionListener("GRAD_SITM_TakeSack", EActionTrigger.DOWN, OnTakeSackKey);
		input.RemoveActionListener("GRAD_SITM_ExplainerToggle", EActionTrigger.DOWN, OnExplainerToggleKey);
		input.RemoveActionListener("GRAD_SITM_ExplainerSkip", EActionTrigger.DOWN, OnExplainerSkipKey);
	}

	//------------------------------------------------------------------------------------------------
	//! Key HOME: start / stop the explainer video camera (GRAD_SITM_Explainer).
	protected void OnExplainerToggleKey(float value = 0.0, EActionTrigger reason = 0)
	{
		GRAD_SITM_Explainer.GetInstance().Toggle();
	}

	//------------------------------------------------------------------------------------------------
	//! Key END: next shot of the explainer video.
	protected void OnExplainerSkipKey(float value = 0.0, EActionTrigger reason = 0)
	{
		GRAD_SITM_Explainer.GetInstance().Skip();
	}

	//------------------------------------------------------------------------------------------------
	//! Client HUD hint (GRAD_SITM_CanDropSackCondition): does the local player carry the sack? Same
	//! test as the key handler and the server (state CARRIED and the local player is the carrier).
	bool IsLocalPlayerCarrier()
	{
		if (m_eState != GRAD_SITM_ESackState.CARRIED)
			return false;

		int localId = SCR_PlayerController.GetLocalPlayerId();
		return localId > 0 && m_iCarrierPlayerId == localId;
	}

	//------------------------------------------------------------------------------------------------
	//! Client HUD hint (GRAD_SITM_CanTakeSackCondition), also the pre-check of the take key and the
	//! "Take sack" user action: somebody else carries it, the local character is alive, within
	//! GRAD_SITM_Config.SACK_HANDOVER_RANGE_M (planar, the sack hangs on the carrier) and not in a
	//! different COALITION faction. If a faction is unknown on this client the hint is still shown
	//! (the server has the last word, see ServerRequestTake).
	//! \param[in] localCharacter the character the local player controls
	bool CanLocalPlayerTake(IEntity localCharacter)
	{
		if (!CanBeTakenNow() || !localCharacter)
			return false;

		int localId = SCR_PlayerController.GetLocalPlayerId();
		if (localId <= 0 || m_iCarrierPlayerId <= 0 || m_iCarrierPlayerId == localId)
			return false;

		if (!IsCharacterAlive(localCharacter) || GetAceHelper(localCharacter))
			return false;

		float range = GRAD_SITM_Config.SACK_HANDOVER_RANGE_M;
		if (m_eState == GRAD_SITM_ESackState.IN_VEHICLE)
			range = GRAD_SITM_Config.SACK_PICKUP_RANGE_M;
		if (GRAD_SITM_DeliveryComponent.DistanceOnGround(localCharacter.GetOrigin(), GetOwner().GetOrigin()) > range)
			return false;

		if (m_bCarrierTied)
			return true;

		string localFaction = GetPlayerFactionKey(localId);
		string carrierFaction = GetPlayerFactionKey(m_iCarrierPlayerId);
		if (!localFaction.IsEmpty() && !carrierFaction.IsEmpty() && localFaction != carrierFaction)
			return false;

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Client: the drop key. Cheap local pre-check, the server checks again (and is the only authority).
	protected void OnDropSackKey(float value = 0.0, EActionTrigger reason = 0)
	{
		Print(string.Format("GRAD_SITM Sack: drop key pressed (state %1, carrier %2, local player %3).", typename.EnumToString(GRAD_SITM_ESackState, m_eState), m_iCarrierPlayerId, SCR_PlayerController.GetLocalPlayerId()));

		if (!IsLocalPlayerCarrier())
		{
			Print("GRAD_SITM Sack: drop key ignored, the local player does not carry the sack.");
			return;
		}

		COA_PlayerRplToAuthorityManager requests = COA_PlayerRplToAuthorityManager.GetInstance();
		if (!requests)
		{
			Print("GRAD_SITM Sack: drop key pressed, but COA_PlayerRplToAuthorityManager is missing.", LogLevel.WARNING);
			return;
		}

		requests.GRAD_SITM_RequestDropSack();
	}

	//------------------------------------------------------------------------------------------------
	//! Client: the take key. Only worth asking when somebody else carries it.
	protected void OnTakeSackKey(float value = 0.0, EActionTrigger reason = 0)
	{
		Print(string.Format("GRAD_SITM Sack: take key pressed (state %1, carrier %2, local player %3).", typename.EnumToString(GRAD_SITM_ESackState, m_eState), m_iCarrierPlayerId, SCR_PlayerController.GetLocalPlayerId()));

		if (!CanBeTakenNow())
		{
			Print("GRAD_SITM Sack: take key ignored, nobody carries the sack (or it is on a roof).");
			return;
		}

		if (m_iCarrierPlayerId == SCR_PlayerController.GetLocalPlayerId())
		{
			Print("GRAD_SITM Sack: take key ignored, the local player already carries the sack.");
			return;
		}

		COA_PlayerRplToAuthorityManager requests = COA_PlayerRplToAuthorityManager.GetInstance();
		if (!requests)
		{
			Print("GRAD_SITM Sack: take key pressed, but COA_PlayerRplToAuthorityManager is missing.", LogLevel.WARNING);
			return;
		}

		requests.GRAD_SITM_RequestTakeSack();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: give the sack to a player (pickup, hand over). The player must have a character.
	void ServerSetCarrier(int playerId, bool handOver)
	{
		if (!Replication.IsServer())
			return;

		IEntity character = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId);
		if (!character)
		{
			Print(string.Format("GRAD_SITM Sack: player %1 has no character, sack not attached.", playerId), LogLevel.ERROR);
			return;
		}

		AttachToCharacter(character, playerId, handOver);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: put the sack on a character's back, e.g. at match start for Santa's team. The
	//! character must belong to a player (for the carrier player id). Returns false if nothing was
	//! attached. No pickup message is meant by this (handOver = false); the game mode decides.
	bool ServerGiveToCharacter(IEntity character)
	{
		if (!Replication.IsServer() || !character)
			return false;

		int playerId = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(character);
		if (playerId <= 0)
		{
			Print("GRAD_SITM Sack: character is not controlled by a player, sack not attached.", LogLevel.ERROR);
			return false;
		}

		// The game mode decides what to announce for the first give: no pickup message here.
		m_bSilentPickup = true;
		bool attached = AttachToCharacter(character, playerId, false);
		m_bSilentPickup = false;
		return attached;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the sack leaves its carrier. \param[in] pos where it lands (world). In deep water the
	//! height is replaced by the water surface and the sack stays switched off there (floats).
	void ServerDrop(GRAD_SITM_EDropReason reason, vector pos)
	{
		if (!Replication.IsServer())
			return;

		IEntity owner = GetOwner();
		if (!owner || m_eState == GRAD_SITM_ESackState.ON_GROUND)
			return;

		// Deep water: float at the surface instead of sinking.
		bool floating = false;
		float waterY;
		// Not for a drop onto a bridge or pier above deep water: only when the spot is in the water.
		if (IsDeepWaterAt(pos, waterY) && pos[1] < waterY + GRAD_SITM_Config.SACK_FLOAT_MARGIN_M)
		{
			pos[1] = waterY;
			floating = true;
		}

		UnhookCarrier();
		DetachFromParent();

		// Upright at the drop position, keep the heading.
		vector angles = owner.GetAngles();
		owner.SetOrigin(pos);
		owner.SetAngles(Vector(0, angles[1], 0));

		// Keep the size on the ground (the detach / SetAngles may have changed it).
		ApplySackScale();

		// The rigid body stays OFF after a drop (it is already off while carried). Switched back on
		// next to the carrier it depenetrates against the character / vehicle colliders: constant
		// pushes, vehicles thrown around (1.0.4 playtest). A sack lying still needs no physics.
		FreezePhysics();
		SetSolid(true);

		m_iCarrierPlayerId = -1;
		m_CarrierRplId = RplId.Invalid();
		m_VehicleRplId = RplId.Invalid();
		m_bFloating = floating;
		m_fFloatSeconds = 0;
		m_bCarrierTied = false;
		m_vDropPos = pos;
		m_fDropYaw = angles[1];
		m_eState = GRAD_SITM_ESackState.ON_GROUND;
		Replication.BumpMe();
		m_OnDropped.Invoke(reason, pos);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: common part of ServerSetCarrier / ServerGiveToCharacter.
	protected bool AttachToCharacter(notnull IEntity character, int playerId, bool handOver)
	{
		IEntity owner = GetOwner();
		if (!owner)
			return false;

		RplId carrierId = Replication.FindItemId(character);
		if (!carrierId.IsValid())
		{
			Print("GRAD_SITM Sack: character has no replication id (no RplComponent?), sack not attached.", LogLevel.ERROR);
			return false;
		}

		// Physics first, so the body is off before the hierarchy changes.
		FreezePhysics();

		// Hand over: leave the old carrier first.
		DetachFromParent();
		AttachToEntity(character);

		HookCarrier(character);
		m_fCarriedSeconds = 0;

		m_iCarrierPlayerId = playerId;
		m_CarrierRplId = carrierId;
		m_VehicleRplId = RplId.Invalid();
		m_bFloating = false;
		m_bCarrierTied = false;
		m_eState = GRAD_SITM_ESackState.CARRIED;
		Replication.BumpMe();
		m_OnPickedUp.Invoke(playerId, handOver);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Solid (on the ground) or not (on a back or a roof). Switching the simulation off leaves the
	//! collision shape in place, and the sack on a back made vehicle doors "obstructed". Runs on every
	//! machine, like the simulation state.
	protected void SetSolid(bool solid)
	{
		IEntity owner = GetOwner();
		if (solid)
			owner.SetFlags(EntityFlags.TRACEABLE, false);
		else
			owner.ClearFlags(EntityFlags.TRACEABLE, false);

		Physics physics = owner.GetPhysics();
		if (!physics)
			return;

		int layer = physics.GetInteractionLayer();
		if (!solid && layer != 0)
		{
			m_iSolidLayer = layer;
			physics.SetInteractionLayer(0);
		}
		else if (solid && layer == 0 && m_iSolidLayer != 0)
		{
			physics.SetInteractionLayer(m_iSolidLayer);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Make the sack a child of the character, on the back bone, with the configured local offset.
	//! Same call order as ACE_CarriableEntityComponent: AddChild, then SetLocalTransform.
	protected void AttachToEntity(notnull IEntity character)
	{
		IEntity owner = GetOwner();

		TNodeId node = -1;
		Animation anim = character.GetAnimation();
		if (anim)
			node = anim.GetBoneIndex(GRAD_SITM_Config.SACK_ATTACH_BONE);
		if (node == -1)
			Print(string.Format("GRAD_SITM Sack: bone '%1' not found on the character, attaching to its root.", GRAD_SITM_Config.SACK_ATTACH_BONE), LogLevel.WARNING);

		character.AddChild(owner, node, EAddChildFlags.AUTO_TRANSFORM);

		vector rot[3];
		Math3D.AnglesToMatrix(Vector(GRAD_SITM_Config.SACK_ATTACH_PITCH, GRAD_SITM_Config.SACK_ATTACH_YAW, GRAD_SITM_Config.SACK_ATTACH_ROLL), rot);

		vector mat[4];
		mat[0] = rot[0];
		mat[1] = rot[1];
		mat[2] = rot[2];
		mat[3] = Vector(GRAD_SITM_Config.SACK_ATTACH_OFFSET_X, GRAD_SITM_Config.SACK_ATTACH_OFFSET_Y, GRAD_SITM_Config.SACK_ATTACH_OFFSET_Z);
		owner.SetLocalTransform(mat);

		// SetLocalTransform may reset the scale: apply it again.
		ApplySackScale();
		SetSolid(false);

		// Visible rendering is the default of the prefab; make sure nothing switched it off.
		owner.SetFlags(EntityFlags.VISIBLE, true);
	}

	//------------------------------------------------------------------------------------------------
	//! Make the sack a child of the vehicle root, lying on the roof: tipped 90 degrees forward (its
	//! top points to the front of the vehicle), in the middle of the bounding box, on top of it, plus
	//! GRAD_SITM_Config.SACK_ROOF_OFFSET_*. Needs checking per vehicle type.
	protected void AttachToVehicle(notnull IEntity vehicle)
	{
		IEntity owner = GetOwner();

		vector mins, maxs;
		vehicle.GetBounds(mins, maxs);

		TNodeId node = -1;
		vehicle.AddChild(owner, node, EAddChildFlags.AUTO_TRANSFORM);

		// The sack's own box, to rest it on its front side: tipped forward, that side is at the bottom
		// (maxs[2] below the origin) and its height runs along the vehicle.
		vector sackMins, sackMaxs;
		owner.GetBounds(sackMins, sackMaxs);
		float scale = GRAD_SITM_Config.SACK_SCALE;

		vector mat[4];
		mat[0] = "1 0 0";    // right stays right
		mat[1] = "0 0 1";    // the sack's top points forward
		mat[2] = "0 -1 0";   // the sack's front faces down
		mat[3] = Vector(
			(mins[0] + maxs[0]) * 0.5 + GRAD_SITM_Config.SACK_ROOF_OFFSET_X,
			maxs[1] + GRAD_SITM_Config.SACK_ROOF_OFFSET_Y + sackMaxs[2] * scale,
			(mins[2] + maxs[2]) * 0.5 - (sackMins[1] + sackMaxs[1]) * 0.5 * scale + GRAD_SITM_Config.SACK_ROOF_OFFSET_Z);
		owner.SetLocalTransform(mat);

		// SetLocalTransform may reset the scale: apply it again.
		ApplySackScale();
		SetSolid(false);
		owner.SetFlags(EntityFlags.VISIBLE, true);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the carrier sits in a vehicle now. The sack moves from the back to the vehicle roof.
	protected void ServerEnterVehicle()
	{
		IEntity vehicle = GetVehicleOf(m_Carrier);
		if (!vehicle)
			return;

		vehicle = vehicle.GetRootParent();
		RplId vehicleId = Replication.FindItemId(vehicle);
		if (!vehicleId.IsValid())
		{
			if (!m_bVehicleWarned)
			{
				m_bVehicleWarned = true;
				Print("GRAD_SITM Sack: the vehicle has no replication id (no RplComponent?), the sack stays on the carrier.", LogLevel.WARNING);
			}
			return;
		}

		DetachFromParent();
		AttachToVehicle(vehicle);

		m_VehicleRplId = vehicleId;
		m_eState = GRAD_SITM_ESackState.IN_VEHICLE;
		Replication.BumpMe();
		Print(string.Format("GRAD_SITM Sack: carrier %1 got into a vehicle, the sack is on its roof.", m_iCarrierPlayerId));
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the carrier left the vehicle. The sack goes back on the carrier's back (weapon grace time restarts).
	protected void ServerLeaveVehicle()
	{
		DetachFromParent();
		AttachToEntity(m_Carrier);

		m_fCarriedSeconds = 0;
		m_VehicleRplId = RplId.Invalid();
		m_eState = GRAD_SITM_ESackState.CARRIED;
		Replication.BumpMe();
		Print(string.Format("GRAD_SITM Sack: carrier %1 left the vehicle, the sack is on its back again.", m_iCarrierPlayerId));
	}

	//------------------------------------------------------------------------------------------------
	//! Leave the current parent (if any) and keep the world transform.
	protected void DetachFromParent()
	{
		IEntity owner = GetOwner();
		IEntity parent = owner.GetParent();
		if (parent)
			parent.RemoveChild(owner, true);
	}

	//------------------------------------------------------------------------------------------------
	//! Remember how the rigid body was simulated, so it can be restored on drop. Never remembers
	//! NONE (that would be a frozen body).
	protected void CaptureSimState()
	{
		if (m_bSimStateSaved)
			return;

		Physics physics = GetOwner().GetPhysics();
		if (!physics)
			return;

		SimulationState current = physics.GetSimulationState();
		if (current == SimulationState.NONE)
			return;

		m_eSavedSimState = current;
		m_bSimStateSaved = true;
	}

	//------------------------------------------------------------------------------------------------
	//! Switch the rigid body off while the sack hangs on someone. Runs on every machine (the engine
	//! does not replicate the simulation state). Pattern from GME_Modules_InitAction_EditorBrowserBase:
	//! GetSimulationState, ChangeSimulationState(NONE), later restore + SetActive.
	protected void FreezePhysics()
	{
		if (m_bPhysicsFrozen)
			return;

		Physics physics = GetOwner().GetPhysics();
		if (!physics)
			return;

		CaptureSimState();

		physics.SetVelocity(vector.Zero);
		physics.SetAngularVelocity(vector.Zero);
		physics.ChangeSimulationState(SimulationState.NONE);
		m_bPhysicsFrozen = true;
	}

	//------------------------------------------------------------------------------------------------
	//! Give the rigid body back its simulation (after a drop). Does nothing if it was never frozen.
	protected void RestorePhysics()
	{
		if (!m_bPhysicsFrozen)
			return;

		Physics physics = GetOwner().GetPhysics();
		if (!physics)
			return;

		if (m_bSimStateSaved)
		{
			physics.ChangeSimulationState(m_eSavedSimState);
		}
		else
		{
			// Could not read the original state. COLLISION is the only other value verified to exist;
			// the sack would not tumble. Should not happen: CaptureSimState runs in OnPostInit.
			Print("GRAD_SITM Sack: original simulation state unknown, falling back to COLLISION.", LogLevel.ERROR);
			physics.ChangeSimulationState(SimulationState.COLLISION);
		}

		physics.SetVelocity(vector.Zero);
		physics.SetAngularVelocity(vector.Zero);
		physics.SetActive(ActiveState.ACTIVE);
		m_bPhysicsFrozen = false;
	}

	//------------------------------------------------------------------------------------------------
	//! Client: the replicated state changed (or the first sync arrived).
	protected void OnStateReplicated()
	{
		m_iClientSyncTries = 0;
		ClientSync();
	}

	//------------------------------------------------------------------------------------------------
	//! Client: bring physics and hierarchy in line with the replicated state. Also the path of a
	//! late joiner or reconnect: the first sync arrives here (directly or via the delayed call from
	//! OnPostInit). Retries for a while, because the carrier's character may not be streamed in yet.
	protected void ClientSync()
	{
		if (Replication.IsServer())
			return;

		IEntity owner = GetOwner();
		if (!owner)
			return;

		GetGame().GetCallqueue().Remove(ClientSync);

		if (m_eState == GRAD_SITM_ESackState.ON_GROUND)
		{
			// This machine attached it, so this machine takes it off again.
			FreezePhysics();
			DetachFromParent();
			if (m_vDropPos != vector.Zero)
			{
				owner.SetOrigin(m_vDropPos);
				owner.SetAngles(Vector(0, m_fDropYaw, 0));
				owner.Update();
			}
			ApplySackScale();
			SetSolid(true);
			return;
		}

		// CARRIED or IN_VEHICLE: the body must be off on this machine too.
		FreezePhysics();
		SetSolid(false);

		// The thing it hangs on: the vehicle (roof) or the carrier (back).
		bool onVehicle = m_eState == GRAD_SITM_ESackState.IN_VEHICLE;
		RplId targetId = m_CarrierRplId;
		if (onVehicle)
			targetId = m_VehicleRplId;

		IEntity target = IEntity.Cast(Replication.FindItem(targetId));
		if (!target)
		{
			m_iClientSyncTries++;
			if (m_iClientSyncTries > CLIENT_SYNC_MAX_TRIES)
			{
				Print(string.Format("GRAD_SITM Sack: %1 never became available on this client.", targetId.AsString()), LogLevel.WARNING);
				return;
			}
			GetGame().GetCallqueue().CallLater(ClientSync, CLIENT_SYNC_RETRY_MS, false);
			return;
		}

		if (owner.GetParent() == target)
		{
			// Parented by the replicated hierarchy; make sure the scale is ours too.
			ApplySackScale();
			return;
		}

		// Replicated hierarchy did not parent it (yet). Attach locally so it is at least visible.
		Print("GRAD_SITM Sack: sack not parented to its carrier / vehicle on this client, attaching locally (safety net).", LogLevel.WARNING);
		DetachFromParent();
		if (onVehicle)
			AttachToVehicle(target);
		else
			AttachToEntity(target);
	}


	//------------------------------------------------------------------------------------------------
	// SERVER: FORCED DROPS, ANNOUNCEMENTS, DROPPED-SACK TASK
	//------------------------------------------------------------------------------------------------

	//! Server, from OnPostInit: watch tick, disconnect hook and the side effects of pickup / drop.
	protected void ServerInit()
	{
		GetGame().GetCallqueue().Remove(ServerTick);
		GetGame().GetCallqueue().CallLater(ServerTick, GRAD_SITM_Config.SACK_TICK_MS, true);

		m_OnDropped.Insert(OnDroppedServer);
		m_OnPickedUp.Insert(OnPickedUpServer);

		HookDisconnect();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the game mode may not exist yet in OnPostInit; HookDisconnect is retried from the tick.
	protected void HookDisconnect()
	{
		if (m_bDisconnectHooked)
			return;

		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (!gameMode)
			return;

		gameMode.GetOnPlayerDisconnected().Insert(OnPlayerDisconnectedServer);
		m_bDisconnectHooked = true;
	}

	//------------------------------------------------------------------------------------------------
	protected void UnhookDisconnect()
	{
		if (!m_bDisconnectHooked)
			return;

		m_bDisconnectHooked = false;
		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (gameMode)
			gameMode.GetOnPlayerDisconnected().Remove(OnPlayerDisconnectedServer);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: remember the carrier and listen to its life state (same pattern as
	//! ACE_CarriableEntityComponent: SCR_CharacterControllerComponent.m_OnLifeStateChanged).
	protected void HookCarrier(notnull IEntity character)
	{
		UnhookCarrier();
		m_Carrier = character;

		SCR_ChimeraCharacter chimeraCharacter = SCR_ChimeraCharacter.Cast(character);
		if (!chimeraCharacter)
			return;

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(chimeraCharacter.GetCharacterController());
		if (!controller)
			return;

		controller.m_OnLifeStateChanged.Insert(OnCarrierLifeStateChanged);
		m_CarrierController = controller;
	}

	//------------------------------------------------------------------------------------------------
	protected void UnhookCarrier()
	{
		if (m_CarrierController)
			m_CarrierController.m_OnLifeStateChanged.Remove(OnCarrierLifeStateChanged);

		m_CarrierController = null;
		m_Carrier = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the carrier's life state changed. Not ALIVE any more = dead or unconscious. (ACE medical
	//! can fire this without a change, so the state is read, not trusted.) The drop itself is deferred
	//! by a moment so the sack is not moved inside the damage / life state callback.
	protected void OnCarrierLifeStateChanged(ECharacterLifeState previousLifeState, ECharacterLifeState newLifeState)
	{
		if (m_eState == GRAD_SITM_ESackState.ON_GROUND)
			return;

		int reason;
		if (newLifeState == ECharacterLifeState.DEAD)
			reason = GRAD_SITM_EDropReason.DEATH;
		else if (newLifeState == ECharacterLifeState.INCAPACITATED)
			reason = GRAD_SITM_EDropReason.UNCONSCIOUS;
		else
			return;

		GetGame().GetCallqueue().CallLater(ServerDropFromEvent, 1, false, reason);
	}

	//------------------------------------------------------------------------------------------------
	protected void ServerDropFromEvent(int reason)
	{
		GRAD_SITM_EDropReason dropReason = reason;
		ServerForcedDrop(dropReason);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a player left (game mode event). Carrier gone = the sack falls where he stood.
	protected void OnPlayerDisconnectedServer(int playerId, KickCauseCode cause, int timeout)
	{
		if (m_eState == GRAD_SITM_ESackState.ON_GROUND || playerId != m_iCarrierPlayerId)
			return;

		ServerForcedDrop(GRAD_SITM_EDropReason.DISCONNECT);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: drop because a rule says so. Works out the position from the reason and the carrier.
	//! Death inside a vehicle becomes DEATH_IN_VEHICLE.
	protected void ServerForcedDrop(GRAD_SITM_EDropReason reason)
	{
		if (!Replication.IsServer() || m_eState == GRAD_SITM_ESackState.ON_GROUND)
			return;

		if (reason == GRAD_SITM_EDropReason.DEATH && IsCarrierInVehicle())
			reason = GRAD_SITM_EDropReason.DEATH_IN_VEHICLE;

		Print(string.Format("GRAD_SITM Sack: forced drop, reason %1 (carrier %2).", typename.EnumToString(GRAD_SITM_EDropReason, reason), m_iCarrierPlayerId));

		ServerDrop(reason, ComputeDropPosition(reason));
	}

	//------------------------------------------------------------------------------------------------
	//! Server: where the sack lands for a forced drop.
	//!  - carrier in a vehicle: beside the vehicle (any reason)
	//!  - dead / unconscious / disconnected: at the body, on the first solid surface below it
	//!  - deep water: at the body, ServerDrop moves it to the surface
	//! Falls back to below where the sack hangs now if the carrier is already gone.
	protected vector ComputeDropPosition(GRAD_SITM_EDropReason reason)
	{
		vector anchorUp = Vector(0, GRAD_SITM_Config.SACK_DROP_ANCHOR_M, 0);
		if (!m_Carrier)
		{
			array<IEntity> ignored = new array<IEntity>();
			ignored.Insert(GetOwner());
			return GroundBelow(GetOwner().GetOrigin() + anchorUp, ignored);
		}

		IEntity vehicle = GetVehicleOf(m_Carrier);
		if (vehicle)
			return PositionBesideVehicle(vehicle.GetRootParent());

		vector feet = m_Carrier.GetOrigin();
		array<vector> wanted = new array<vector>();
		wanted.Insert(feet);
		return FindDropSpot(feet + anchorUp, wanted, m_Carrier, null);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a spot beside the vehicle that can be reached: right, left, behind, in front. Also for
	//! a vehicle that lies on its side or roof.
	protected vector PositionBesideVehicle(notnull IEntity vehicle)
	{
		vector mat[4];
		vehicle.GetWorldTransform(mat);

		vector mins, maxs;
		vehicle.GetBounds(mins, maxs);
		vector center = vehicle.CoordToParent((mins + maxs) * 0.5);

		// Level directions: nose up or down, the roof axis says where "forward" is.
		vector forward = mat[2];
		forward[1] = 0;
		if (forward.LengthSq() < 0.1)
		{
			forward = mat[1];
			forward[1] = 0;
		}
		forward.Normalize();
		vector right = Vector(forward[2], 0, -forward[0]);

		float side = (maxs[0] - mins[0]) * 0.5 + GRAD_SITM_Config.SACK_BESIDE_VEHICLE_M;
		float ahead = (maxs[2] - mins[2]) * 0.5 + GRAD_SITM_Config.SACK_BESIDE_VEHICLE_M;
		array<vector> wanted = new array<vector>();
		wanted.Insert(center + right * side);
		wanted.Insert(center - right * side);
		wanted.Insert(center - forward * ahead);
		wanted.Insert(center + forward * ahead);

		vector anchor = center;
		anchor[1] = Math.Max(center[1], GetGame().GetWorld().GetSurfaceY(center[0], center[2]) + GRAD_SITM_Config.SACK_DROP_ANCHOR_M);
		return FindDropSpot(anchor, wanted, m_Carrier, vehicle);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the first of the wanted spots the sack can be reached at: nothing between it and the
	//! anchor (no drop through a wall), then down to the first solid surface (floor, bridge deck,
	//! ground). Falls back to straight below the anchor.
	//! \param[in] anchor a point known to be open: above the carrier's feet, middle of the vehicle
	protected vector FindDropSpot(vector anchor, notnull array<vector> wanted, IEntity carrier, IEntity vehicle)
	{
		array<IEntity> ignored = new array<IEntity>();
		ignored.Insert(GetOwner());
		if (carrier)
			ignored.Insert(carrier);
		AddWithChildren(vehicle, ignored);

		foreach (vector spot : wanted)
		{
			vector target = Vector(spot[0], anchor[1], spot[2]);
			if (vector.Distance(anchor, target) < 0.05 || TraceSolid(anchor, target, ignored) >= 1.0)
				return GroundBelow(target, ignored);
		}

		return GroundBelow(anchor, ignored);
	}

	//------------------------------------------------------------------------------------------------
	//! Doors, wheels and turrets are child entities and would block the trace from inside.
	protected void AddWithChildren(IEntity entity, notnull array<IEntity> list)
	{
		if (!entity)
			return;

		list.Insert(entity);
		IEntity child = entity.GetChildren();
		while (child)
		{
			AddWithChildren(child, list);
			child = child.GetSibling();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! How far a line gets before it hits something solid (0..1, 1 = nothing). Characters do not count.
	protected float TraceSolid(vector start, vector end, notnull array<IEntity> ignored)
	{
		TraceParam trace = new TraceParam();
		trace.Start = start;
		trace.End = end;
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.LayerMask = EPhysicsLayerPresets.Projectile;
		trace.ExcludeArray = ignored;
		return ChimeraCharacter.TraceMoveWithoutCharacters(GetGame().GetWorld(), trace);
	}

	//------------------------------------------------------------------------------------------------
	//! The first solid surface below a point, the terrain if the trace finds none.
	protected vector GroundBelow(vector from, notnull array<IEntity> ignored)
	{
		vector to = from - Vector(0, GRAD_SITM_Config.SACK_DROP_TRACE_M, 0);
		float hit = TraceSolid(from, to, ignored);

		vector pos = from;
		if (hit < 1.0)
			pos[1] = from[1] - GRAD_SITM_Config.SACK_DROP_TRACE_M * hit;
		else
			pos[1] = GetGame().GetWorld().GetSurfaceY(from[0], from[2]);

		pos[1] = pos[1] + GRAD_SITM_Config.SACK_DROP_HEIGHT_M;
		return pos;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: move the lying sack. Clients follow through m_vDropPos, the task through the tick.
	protected void MoveOnGround(vector pos)
	{
		IEntity owner = GetOwner();
		owner.SetOrigin(pos);
		owner.Update();
		m_vDropPos = pos;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a floating sack comes ashore at the nearest point where the ground reaches the water
	//! line. Searches rings around it; on open sea it stays where it is.
	protected void ServerWashAshore()
	{
		BaseWorld world = GetGame().GetWorld();
		vector from = GetOwner().GetOrigin();

		float radius = 3;
		while (radius <= GRAD_SITM_Config.SACK_ASHORE_MAX_M)
		{
			for (int i = 0; i < 32; i++)
			{
				float angle = i * Math.PI2 / 32;
				vector pos = from + Vector(Math.Cos(angle) * radius, 0, Math.Sin(angle) * radius);
				float groundY = world.GetSurfaceY(pos[0], pos[2]);
				float waterY;
				if (groundY < from[1] - 0.2 || IsDeepWaterAt(pos, waterY))
					continue;

				pos[1] = groundY + GRAD_SITM_Config.SACK_DROP_HEIGHT_M;
				m_bFloating = false;
				MoveOnGround(pos);
				Print(string.Format("GRAD_SITM Sack: washed ashore at %1.", pos.ToString()));
				return;
			}

			radius += Math.Max(2.0, radius * 0.1);
		}

		Print("GRAD_SITM Sack: no shore in reach, the sack stays afloat.", LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a freshly spawned sack takes the place of a lost one and lies where that one was last.
	void ServerRestore(vector pos)
	{
		if (!Replication.IsServer() || m_eState != GRAD_SITM_ESackState.ON_GROUND)
			return;

		array<IEntity> ignored = new array<IEntity>();
		ignored.Insert(GetOwner());
		pos = GroundBelow(pos + Vector(0, GRAD_SITM_Config.SACK_DROP_ANCHOR_M, 0), ignored);

		float waterY;
		m_bFloating = IsDeepWaterAt(pos, waterY) && pos[1] < waterY + GRAD_SITM_Config.SACK_FLOAT_MARGIN_M;
		if (m_bFloating)
			pos[1] = waterY;

		FreezePhysics();
		MoveOnGround(pos);
		m_OnDropped.Invoke(GRAD_SITM_EDropReason.DISCONNECT, pos);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: is there deep water (GRAD_SITM_Config.SACK_DEEP_WATER_DEPTH_M or more) at this x / z?
	//! \param[out] waterY height of the water surface. Same call as GRAD_BC_BreakingContactManager.SurfaceIsWater
	//! (ChimeraWorldUtils.TryGetWaterSurface at the terrain height); depth = surface minus terrain.
	protected bool IsDeepWaterAt(vector pos, out float waterY)
	{
		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return false;

		float groundY = world.GetSurfaceY(pos[0], pos[2]);
		vector probe = Vector(pos[0], groundY, pos[2]);

		vector waterPoint;
		EWaterSurfaceType surfaceType;
		vector transformWS[4];
		vector obbExtents;
		if (!ChimeraWorldUtils.TryGetWaterSurface(world, probe, waterPoint, surfaceType, transformWS, obbExtents))
			return false;

		if (surfaceType == EWaterSurfaceType.WST_NONE)
			return false;

		if (waterPoint[1] - groundY < GRAD_SITM_Config.SACK_DEEP_WATER_DEPTH_M)
			return false;

		waterY = waterPoint[1];
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Server watch tick (GRAD_SITM_Config.SACK_TICK_MS). Carried: life state backup, weapon in hands,
	//! deep water. On the ground: lets the dropped-sack task follow the sack.
	protected void ServerTick()
	{
		if (!Replication.IsServer())
			return;

		HookDisconnect();

		float tickSeconds = GRAD_SITM_Config.SACK_TICK_MS / 1000.0;
		if (m_eState == GRAD_SITM_ESackState.ON_GROUND)
			ServerTickGround(tickSeconds);
		else
			ServerTickCarried(tickSeconds);
	}

	//------------------------------------------------------------------------------------------------
	protected void ServerTickCarried(float tickSeconds)
	{
		m_fCarriedSeconds += tickSeconds;

		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(m_Carrier);
		if (!character)
			return;

		// Backup for the life state event.
		CharacterControllerComponent controller = character.GetCharacterController();
		if (controller)
		{
			ECharacterLifeState lifeState = controller.GetLifeState();
			if (lifeState == ECharacterLifeState.DEAD)
			{
				ServerForcedDrop(GRAD_SITM_EDropReason.DEATH);
				return;
			}
			if (lifeState != ECharacterLifeState.ALIVE)
			{
				ServerForcedDrop(GRAD_SITM_EDropReason.UNCONSCIOUS);
				return;
			}
		}

		// Tied up: anyone may take it. A tied carrier who is put into a vehicle stays tied.
		bool tied = m_bCarrierTied;
		IEntity helper = GetAceHelper(character);
		if (helper && helper.ClassName().Contains("Tied"))
			tied = true;
		else if (!GetVehicleOf(character))
			tied = false;
		if (tied != m_bCarrierTied)
		{
			m_bCarrierTied = tied;
			Replication.BumpMe();
		}

		// Boarding / leaving a vehicle moves the sack between the back and the roof.
		bool inVehicle = IsCarrierInVehicle();
		if (inVehicle && m_eState == GRAD_SITM_ESackState.CARRIED)
			ServerEnterVehicle();
		else if (!inVehicle && m_eState == GRAD_SITM_ESackState.IN_VEHICLE)
			ServerLeaveVehicle();

		// Nothing else drops the sack: only death or unconsciousness (above), a disconnect, or the drop key.
	}

	//------------------------------------------------------------------------------------------------
	//! Server, once a second while it lies on the ground: the task follows a sack that moved.
	protected void ServerTickGround(float tickSeconds)
	{
		if (!m_bGroundTaskShown)
			return;

		// A dropped sack shoots a flare up every SACK_FLARE_INTERVAL_S while the hunt runs.
		if (GRAD_SITM_SantaShout.IsRunning())
		{
			m_fFlareSeconds += tickSeconds;
			if (m_fFlareSeconds >= GRAD_SITM_Config.SACK_FLARE_INTERVAL_S)
			{
				m_fFlareSeconds = 0;
				ResourceName flarePrefab = GRAD_SITM_Assets.SACK_FLARE;
				if (flarePrefab.IsEmpty())
					flarePrefab = GRAD_SITM_Assets.SHOUT_FLARE;
				GRAD_SITM_Flare.Launch(flarePrefab, GetOwner().GetOrigin(), null, "sack");
			}
		}

		if (m_bFloating)
		{
			m_fFloatSeconds += tickSeconds;
			if (m_fFloatSeconds >= GRAD_SITM_Config.SACK_ASHORE_SECONDS)
			{
				m_fFloatSeconds = 0;
				ServerWashAshore();
			}
		}

		m_fGroundCheckSeconds += tickSeconds;
		if (m_fGroundCheckSeconds < 1.0)
			return;
		m_fGroundCheckSeconds = 0;

		vector pos = GetOwner().GetOrigin();

		// Safety net: below the terrain with no floor under it (a cellar has one) = fallen through.
		float surfaceY = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
		if (!m_bFloating && pos[1] < surfaceY - 2)
		{
			array<IEntity> ignored = new array<IEntity>();
			ignored.Insert(GetOwner());
			if (TraceSolid(pos + Vector(0, 0.3, 0), pos - Vector(0, 3, 0), ignored) >= 1.0)
			{
				pos[1] = surfaceY + GRAD_SITM_Config.SACK_DROP_HEIGHT_M;
				MoveOnGround(pos);
				Print("GRAD_SITM Sack: it was under the terrain, lifted back up.", LogLevel.WARNING);
			}
		}

		if (vector.Distance(pos, m_vTaskPos) <= GRAD_SITM_Config.SACK_TASK_MOVE_M)
			return;

		m_vTaskPos = pos;
		GRAD_SITM_TaskService.GetInstance().MoveSackTask(pos);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the sack lies on the ground (invoker m_OnDropped). Task at its position, announcement.
	protected void OnDroppedServer(GRAD_SITM_EDropReason reason, vector pos)
	{
		m_vTaskPos = pos;
		m_fGroundCheckSeconds = 0;
		m_fFlareSeconds = 0;
		m_bGroundTaskShown = true;
		GRAD_SITM_TaskService.GetInstance().ShowSackTask(pos);

		GRAD_SITM_Messages.Send(GRAD_SITM_EMessage.SACK_DROPPED);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: somebody has it (invoker m_OnPickedUp; pickup from the ground or hand over). Task gone,
	//! announcement (not for the first give at match start), timeout rule note for hunter sides.
	protected void OnPickedUpServer(int playerId, bool handOver)
	{
		m_bGroundTaskShown = false;
		GRAD_SITM_TaskService.GetInstance().RemoveSackTask();

		GRAD_SITM_ESide side = GRAD_SITM_Sides.FromPlayer(playerId);
		if (GRAD_SITM_Sides.IsHunter(side))
		{
			GRAD_SITM_GameModeComponent gameMode = GRAD_SITM_GameModeComponent.GetInstance();
			if (gameMode)
				gameMode.NotifyHunterCarried(side);
		}

		if (m_bSilentPickup)
			return;

		if (handOver)
			GRAD_SITM_Messages.Send(GRAD_SITM_EMessage.SACK_HANDED_OVER);
		else
			GRAD_SITM_Messages.Send(GRAD_SITM_EMessage.SACK_PICKED_UP);
	}

	// Done (still NOT COMPILED): ground pickup (GRAD_SITM_PickupSackAction), drop (key K) and "take
	//   sack" hand over (keys here, RPCs in GRAD_SITM_SackRequests.c), forced drops (death,
	//   unconscious, weapon drawn, disconnect, in vehicle, deep water), announcements, dropped-sack
	//   task, hunter-carrier note.
	// Vehicles: the sack sits on the roof (state IN_VEHICLE, ServerEnterVehicle / ServerLeaveVehicle).
	// TODO later: roof position per vehicle type (checked at night)
}
