//------------------------------------------------------------------------------------------------
//! All tuning values in one place. Everything marked (proposed) in the plan is not decided yet and
//! needs a playtest. Later these move to a config resource (like GRAD_Endgame_Config); constants
//! keep the first compile simple.
//!
//! NOT COMPILED YET (written without Workbench).
class GRAD_SITM_Config
{
	// --- Match ---------------------------------------------------------------------------------
	static const int   HEAD_START_SECONDS        = 60;
	static const int   MATCH_SECONDS             = 3600;  //!< 60 min, starts with HUNT (proposed)
	static const int   HEAD_START_MOVE_ALERT_M   = 100;   //!< hunters moving further are announced
	static const int   LAST_SIDE_ALIVE_SECONDS   = 10;
	static const int   WAKE_UP_MIN_SECONDS       = 10;    //!< unconscious players wake up by themselves ...
	static const int   WAKE_UP_MAX_SECONDS       = 30;    //!< ... after a random time in this range
	static const int   WARN_MINUTES_A            = 10;    //!< (proposed) "10 minutes left"
	static const int   WARN_MINUTES_B            = 5;     //!< (proposed) "5 minutes left"

	static const int   FREEZE_WAIT_MAX_SECONDS   = 15;    //!< no COALITION freeze after this long = none
	//! TEST ONLY. With nobody in the Santa slot (CIV, UNARMED), give the sack to the first slotted
	//! player instead, so one person can test alone. Set to false before a real match.
	static const bool  DEBUG_SACK_TO_ANY_PLAYER  = false;
	static const int   AMBIENT_VILLAGE_CARS      = 60;    //!< cars dropped randomly in villages (at least 2 per village found), 0 = none
	static const bool  AMBIENT_CARS_ENABLED      = true;  //!< parked civilian cars on every placed GRAD_SITM_AmbientCarSpot (proposed)

	// --- Deliveries ----------------------------------------------------------------------------
	static const int   SIDE_POINTS_PLACED_MIN    = 10;
	static const int   FINAL_POINTS_PLACED_MIN   = 2;
	static const int   SIDE_POINTS_PICKED        = 6;
	static const int   FINAL_POINTS_PICKED       = 1;
	static const int   SIDE_DELIVERIES_NEEDED    = 4;     //!< then the final one opens
	//! Hold times on a server: keep in step with the Duration of the delivery prefabs' server action.
	static const int   SIDE_HOLD_SECONDS         = 30;   // dedicated server testing (real: 20)
	static const int   FINAL_HOLD_SECONDS        = 30;   // dedicated server testing (real: 90)
	static const int   WORKBENCH_HOLD_SECONDS    = 5;    //!< alone in the Workbench (the other action)
	//! The last present is delivered: this long until the match is declared won (s).
	static const int   FINAL_VICTORY_DELAY_SECONDS = 5;
	static const bool  HOLD_RESTARTS_ON_RELEASE  = true;  //!< (proposed)
	static const int   POINT_MIN_SPACING_M       = 800;   //!< code minimum; plan target is 1-2 km
	static const float DELIVERY_ACTION_RANGE_M   = 8.0;   //!< server check: the carrier must be this close to the point when the hold completes

	// --- Distances (settings, tune in playtests) -----------------------------------------------
	static const int   HUNTER_START_MIN_SPACING_M = 1500;
	static const int   HUNTER_START_TO_AREA_MIN_M = 1500; //!< (proposed) 1.5-2.5 km
	static const int   HUNTER_START_TO_AREA_MAX_M = 2500;
	static const int   EXFIL_TO_AREA_MIN_M        = 1500; //!< (proposed) 1.5-2 km
	static const int   EXFIL_TO_AREA_MAX_M        = 2000;

	// --- Sack ----------------------------------------------------------------------------------
	static const float SACK_DROP_GRACE_SECONDS   = 3.0;   //!< after pickup, drawing a weapon does not drop it

	//! Where the sack hangs on a carrier. Bone "Spine5" exists on the character skeleton (ACE uses it
	//! for its carry helper and for the heart hit zone, via PointInfo on the character). The offset
	//! and angles are the sack's LOCAL transform relative to that bone.
	//! TODO (needs Workbench, 2 clients): tune scale, offset and angles. All of this is a GUESS.
	//!
	//! Axis assumptions (unconfirmed, the first playtest showed the sack towering over the head):
	//!  - Sack mesh: origin at the BASE of the sack, +Y up. So the sack grows upwards from the
	//!    attach point, and the attach point has to be low (lower back), not at chest height.
	//!  - Bone Spine5 (chest height): Y up, +Z out of the chest (the heart hit zone sits at +Z of
	//!    Spine5), so -Z is the back and -Y is down towards the hip.
	//!  Tuning: sack too high / covers the head -> make OFFSET_Y more negative or SCALE smaller.
	//!  Sack inside the body -> OFFSET_Z more negative. Sack floats behind -> OFFSET_Z towards 0.
	//!  Sack lies sideways / wrong way up -> change PITCH/YAW/ROLL (90 steps).

	//! ABSOLUTE entity scale, applied on every machine (OnPostInit, after every attach, after a drop).
	//! 1.0 = the mesh as modelled. NOTE: the prefab file says "scale 2" (set in Workbench); SetScale
	//! replaces that value, so 2.0 here would be the old size. It stays after a drop.
	static const float  SACK_SCALE               = 0.6;

	static const string SACK_ATTACH_BONE         = "Spine5";
	static const float  SACK_ATTACH_OFFSET_X     = 0.0;
	static const float  SACK_ATTACH_OFFSET_Y     = -0.45;
	static const float  SACK_ATTACH_OFFSET_Z     = -0.25;
	static const float  SACK_ATTACH_PITCH        = 0.0;
	static const float  SACK_ATTACH_YAW          = 0.0;
	static const float  SACK_ATTACH_ROLL         = 0.0;

	//! Hand over ("Take sack"): the taker must stand within this distance (m) of the carrier.
	static const float  SACK_HANDOVER_RANGE_M    = 3.0;
	//! Drop on purpose: the sack lands this far in front of the carrier's feet, and this much above
	//! the feet origin (so it does not start inside the ground), then the physics settles it.
	static const float  SACK_DROP_FORWARD_M      = 0.7;
	static const float  SACK_DROP_HEIGHT_M       = 0.05;
	//! Ground pickup must also be within this distance (server check, the action radius is the
	//! normal limit; this is slack for latency).
	static const float  SACK_PICKUP_RANGE_M      = 4.0;
	//! Server watch tick of the sack (weapon in hands, life state backup, water, dropped-task follow).
	static const int    SACK_TICK_MS             = 250;
	//! Forced drops: a carrier in water at least this deep (m) drops the sack, it floats at the surface (proposed).
	static const float  SACK_DEEP_WATER_DEPTH_M  = 1.3;
	//! Dropped sack on the ground: the task follows it once it moved further than this (m).
	static const float  SACK_TASK_MOVE_M         = 3.0;
	//! Carrier dies / drops while in a vehicle: the sack lands this far (m) beside the vehicle's side.
	static const float  SACK_BESIDE_VEHICLE_M    = 1.5;
	//! Safe drop spot: height above the feet the reachability check starts from, and how far down it
	//! looks for a floor (a drop from a tower or cliff).
	static const float  SACK_DROP_ANCHOR_M       = 0.6;
	static const float  SACK_DROP_TRACE_M        = 200.0;
	//! In deep water the sack only floats if the drop spot is lower than this much above the surface
	//! (a pier or bridge is higher).
	static const float  SACK_FLOAT_MARGIN_M      = 0.3;
	//! A floating sack washes ashore after this long (s), searching this far for a shore (m).
	static const float  SACK_ASHORE_SECONDS      = 30.0;
	static const float  SACK_ASHORE_MAX_M        = 600.0;
	//! Where the sack lies on a vehicle: centre of the vehicle's bounding box, on top of it, plus these (metres, vehicle local).
	static const float  SACK_ROOF_OFFSET_X       = 0.0;
	static const float  SACK_ROOF_OFFSET_Y       = -0.2;
	static const float  SACK_ROOF_OFFSET_Z       = 0.0;
	//! How long an announcement stays on screen (s).
	static const float  MESSAGE_SECONDS          = 6.0;

	// --- Santa's shout (HO HO HO) ---
	//! Seconds between two automatic shouts.
	static const int    SHOUT_INTERVAL_S         = 60;
	//! A shout is audible this far (m). Tiers: near / mid / far sound with less volume.
	static const float  SHOUT_HEARING_M          = 10000;
	static const float  SHOUT_NEAR_M             = 1500;
	static const float  SHOUT_MID_M              = 4500;
	//! The muffled sound of a suppressed shout is audible this far (m).
	static const float  SHOUT_MUFFLED_HEARING_M  = 100;
	//! The map marker of a shout is placed at a random point this close (m) to Santa, so the circle is this big.
	static const int    SHOUT_MARKER_RADIUS_M    = 500;
	//! Holding the shout back freezes the countdown for at most this long (s), then the shout is released; a cooldown as long as the time used follows.
	static const int    SHOUT_SUPPRESS_MAX_S     = 60;
	//! Stamina drained per second while suppressing (stamina is 0..1) and the level below which suppressing ends.
	static const float  SHOUT_STAMINA_DRAIN_PER_S = 0.01;
	static const float  SHOUT_STAMINA_MIN        = 0.1;
	//! After any shout (also one made on purpose) the next shout on purpose needs this many seconds.
	static const int    SHOUT_MANUAL_COOLDOWN_S  = 10;
	//! The shout is played this far (m) from the listener, in the direction of Santa, so it has a direction.
	static const float  SHOUT_DIRECTION_CUE_M    = 20;
	//! Launch speed coefficient of the red flare (1 = the speed the projectile prefab defines).
	static const float  SHOUT_FLARE_SPEED_COEF   = 1.0;
	//! Height above Santa / the sack (m) where the flare starts, for the launched projectile and the fallback flare.
	static const float  FLARE_START_HEIGHT_M     = 80;
	static const float  FLARE_FALLBACK_HEIGHT_M  = 150;
	//! A dropped sack shoots a flare up every this many seconds (while the hunt runs), starting one interval after the drop.
	static const float  SACK_FLARE_INTERVAL_S    = 20;

	// --- Sack signals: [min, max] interval in seconds, radius in metres ------------------------
	static const int   SIGNAL_SANTA_RADIUS_M     = 300;
	//! A hunter carrier gives signals this often while Santa lives ...
	static const int   SIGNAL_HUNTER_INTERVAL_MIN = 120;
	static const int   SIGNAL_HUNTER_INTERVAL_MAX = 180;
	//! ... and this often once Santa is dead: the reason not to kill him (proposed).
	static const int   SIGNAL_NO_SANTA_INTERVAL_MIN = 60;
	static const int   SIGNAL_NO_SANTA_INTERVAL_MAX = 90;
	static const int   SIGNAL_HUNTER_RADIUS_M    = 240;
	static const float SIGNAL_VEHICLE_INTERVAL_FACTOR = 0.5;  //!< (proposed) halved ...
	static const int   SIGNAL_VEHICLE_INTERVAL_FLOOR  = 30;   //!< ... but never below this
	static const float SIGNAL_VEHICLE_RADIUS_FACTOR   = 0.8;
	static const int   SIGNAL_MARKER_LIFETIME_S  = 150;   //!< (proposed)
	//! Decided: timed signals stop while the dropped-sack task shows (exact position instead).

	// --- Exfil ---------------------------------------------------------------------------------
	static const int   EXFIL_RADIUS_M            = 120;
	static const int   EXFIL_HOLD_SECONDS        = 300;
	static const int   EXFIL_RESET_AFTER_LOST_S  = 40;
	static const bool  EXFIL_MAY_FINISH_AFTER_TIMEOUT = true; //!< decided

	// --- Replay --------------------------------------------------------------------------------
	//! Record the hunt and play it back on the map as soon as somebody has won, then the after
	//! action screen.
	static const bool  REPLAY_ENABLED            = true;
	static const bool  REPLAY_DEBUG              = false;  //!< verbose replay log
	//! Server: go to the after action screen anyway if the replay never finishes (s).
	static const int   REPLAY_FALLBACK_SECONDS   = 180;

	// --- Players -------------------------------------------------------------------------------
	static const int   PLAYERS_MIN               = 10;
	static const int   PLAYERS_MAX               = 20;

	//------------------------------------------------------------------------------------------------
	//! In a server session (dedicated or hosted), not alone in the Workbench.
	static bool IsServerSession()
	{
		return RplSession.Mode() != RplMode.None;
	}

	//------------------------------------------------------------------------------------------------
	//! How long a delivery has to be held right now (s).
	static int HoldSeconds(bool isFinal)
	{
		if (!IsServerSession())
			return WORKBENCH_HOLD_SECONDS;
		if (isFinal)
			return FINAL_HOLD_SECONDS;
		return SIDE_HOLD_SECONDS;
	}
}
