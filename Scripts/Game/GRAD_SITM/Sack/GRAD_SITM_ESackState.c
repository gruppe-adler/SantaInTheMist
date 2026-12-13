//------------------------------------------------------------------------------------------------
//! Where the sack is. The sack is never an inventory item: the server stores this state and every
//! client draws the sack in the matching place.
enum GRAD_SITM_ESackState
{
	CARRIED,      //!< on the carrier's back
	IN_VEHICLE,   //!< carrier seated: attached to the vehicle root, visible
	ON_GROUND     //!< lies where it fell, can be picked up
}

//------------------------------------------------------------------------------------------------
//! Why the sack left a carrier. Used for the drop table tests and the (side-less) messages.
enum GRAD_SITM_EDropReason
{
	ON_PURPOSE,       //!< Shift+G
	DEATH,            //!< falls at the body
	UNCONSCIOUS,      //!< falls at the body (unconscious is not dead, but still drops)
	WEAPON_DRAWN,     //!< no longer used (aiming does not drop the sack)
	DISCONNECT,       //!< falls at the last position
	DEATH_IN_VEHICLE, //!< falls beside the vehicle
	DEEP_WATER        //!< no longer used (swimming does not drop the sack)
}
